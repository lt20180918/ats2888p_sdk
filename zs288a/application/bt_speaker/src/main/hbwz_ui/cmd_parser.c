/**
 * @file    cmd_parser.c
 * @brief   统一指令解析器和执行器 —— 支持 UART 逐字节 / BLE 整包两种入口
 *
 * 帧格式：[HEAD 0xAA][LEN][CMD_ID][TYPE][PARAMS...][CHECKSUM]
 *   - HEAD:     帧头固定 0xAA
 *   - LEN:      从 CMD_ID 到 CHECKSUM（含）的字节数
 *   - CHECKSUM: 从 LEN 到最后一个 PARAM 的逐字节 XOR
 *
 * 本文件不包含任何平台头文件。
 */

#include "common_defs.h"

/* ========================================================================== */
/*  配置常量                                                                  */
/* ========================================================================== */

#define CMD_HANDLER_TABLE_SIZE   32     /* 指令 handler 表容量 */
#define CMD_RX_BUF_SIZE          64     /* UART 接收缓冲区大小 */

/* 帧解析状态 */
typedef enum {
    PARSE_STATE_IDLE = 0,              /* 等待帧头 */
    PARSE_STATE_LEN,                   /* 等待长度字节 */
    PARSE_STATE_DATA,                  /* 接收数据区（CMD_ID + TYPE + PARAMS） */
    PARSE_STATE_CHECKSUM               /* 等待校验字节 */
} parse_state_t;

/* ========================================================================== */
/*  内部状态                                                                  */
/* ========================================================================== */

/** handler 注册表项 */
typedef struct {
    cmd_id_t       cmd_id;
    cmd_handler_fn handler;
} cmd_handler_entry_t;

/** 解析器上下文 */
typedef struct {
    parse_state_t  state;              /* 当前解析状态 */
    uint8_t        buf[CMD_RX_BUF_SIZE]; /* 接收缓冲区 */
    uint8_t        expected_len;       /* 期望数据区长度 */
    uint8_t        rx_count;           /* 已接收字节计数 */
    uint8_t        xor_acc;            /* XOR 校验累加器 */
} cmd_parser_ctx_t;

static cmd_parser_ctx_t          g_parser;
static cmd_handler_entry_t       g_handler_table[CMD_HANDLER_TABLE_SIZE];
static uint8_t                   g_handler_count = 0;
static const ui_platform_ops_t  *g_ops = NULL;

/* ========================================================================== */
/*  内部辅助函数                                                              */
/* ========================================================================== */

/**
 * @brief 重置解析器状态机到空闲态
 */
static void parser_reset(void)
{
    g_parser.state        = PARSE_STATE_IDLE;
    g_parser.expected_len = 0;
    g_parser.rx_count     = 0;
    g_parser.xor_acc      = 0;
}

/**
 * @brief 从接收缓冲区构造 cmd_packet_t 结构体
 * @param[out] pkt  输出指令结构体
 *
 * 缓冲区布局：[CMD_ID][TYPE][PARAM0][PARAM1]...
 */
static void build_packet(cmd_packet_t *pkt)
{
    pkt->cmd_id    = (cmd_id_t)g_parser.buf[0];
    pkt->type      = (cmd_type_t)g_parser.buf[1];
    pkt->param_len = 0;

    /* 参数从第 3 字节开始（索引 2），长度 = 数据区总长 - 2(CMD_ID+TYPE) - 1(CHECKSUM) */
    if (g_parser.expected_len > 3) {
        pkt->param_len = g_parser.expected_len - 3;
        if (pkt->param_len > CMD_PARAMS_MAX_LEN) {
            pkt->param_len = CMD_PARAMS_MAX_LEN;
        }
        uint8_t i;
        for (i = 0; i < pkt->param_len; i++) {
            pkt->params[i] = g_parser.buf[2 + i];
        }
    }
}

/**
 * @brief 在 handler 表中查找并执行匹配的处理函数
 * @param pkt  解析完成的指令
 */
static void dispatch_command(const cmd_packet_t *pkt)
{
    uint8_t i;
    for (i = 0; i < g_handler_count; i++) {
        if (g_handler_table[i].cmd_id == pkt->cmd_id &&
            g_handler_table[i].handler != NULL) {
            g_handler_table[i].handler(pkt);
            return;
        }
    }
    /* 未注册的指令，静默丢弃（可扩展为错误上报） */
}

/**
 * @brief 处理一帧完整数据（校验通过后调用）
 */
static void process_complete_frame(void)
{
    cmd_packet_t pkt;
    build_packet(&pkt);
    dispatch_command(&pkt);
}

/* ========================================================================== */
/*  核心解析引擎（逐字节状态机）                                              */
/* ========================================================================== */

/**
 * @brief 向解析器喂入一个字节
 * @param byte  接收到的字节
 *
 * 内部维护一个有限状态机：
 *   IDLE → 检测到 0xAA → LEN
 *   LEN  → 读取长度字节 → DATA
 *   DATA → 累积数据字节 → CHECKSUM
 *   CHECKSUM → 校验通过则执行指令，否则丢弃
 */
static void parser_feed_byte(uint8_t byte)
{
    switch (g_parser.state) {
    case PARSE_STATE_IDLE:
        if (byte == CMD_FRAME_HEAD) {
            parser_reset();
            g_parser.state = PARSE_STATE_LEN;
        }
        break;

    case PARSE_STATE_LEN:
        if (byte < 3 || byte > CMD_RX_BUF_SIZE) {
            /* 长度不合理（至少 CMD_ID + TYPE + CHECKSUM = 3），丢弃 */
            parser_reset();
        } else {
            g_parser.expected_len = byte;
            g_parser.xor_acc     = byte;  /* 校验从 LEN 开始累积 */
            g_parser.rx_count    = 0;
            g_parser.state       = PARSE_STATE_DATA;
        }
        break;

    case PARSE_STATE_DATA:
        g_parser.buf[g_parser.rx_count++] = byte;
        g_parser.xor_acc ^= byte;

        /* 数据区 = expected_len - 1（最后一字节是 CHECKSUM） */
        if (g_parser.rx_count >= (uint8_t)(g_parser.expected_len - 1)) {
            g_parser.state = PARSE_STATE_CHECKSUM;
        }
        break;

    case PARSE_STATE_CHECKSUM:
        if (g_parser.xor_acc == byte) {
            /* 校验通过，处理指令 */
            process_complete_frame();
        }
        /* 无论校验成功与否，都复位解析器准备下一帧 */
        parser_reset();
        break;

    default:
        parser_reset();
        break;
    }
}

/* ========================================================================== */
/*  公共 API                                                                  */
/* ========================================================================== */

/**
 * @brief 初始化命令解析器
 * @param ops  平台操作函数指针表
 */
void cmd_parser_init(const ui_platform_ops_t *ops)
{
    g_ops = ops;
    g_handler_count = 0;
    parser_reset();

    /* 清空 handler 表 */
    uint8_t i;
    for (i = 0; i < CMD_HANDLER_TABLE_SIZE; i++) {
        g_handler_table[i].handler = NULL;
    }
}

/**
 * @brief UART 逐字节喂入接口
 * @param byte  从 UART 接收中断获取的单个字节
 *
 * 典型用法：在 UART 接收中断中调用 cmd_parse_uart_byte(rx_data);
 */
void cmd_parse_uart_byte(uint8_t byte)
{
    parser_feed_byte(byte);
}

/**
 * @brief BLE 整包喂入接口
 * @param data  BLE 特征值写入的数据指针
 * @param len   数据长度
 *
 * 将整包数据逐字节喂入解析器，适用于 BLE GATT Write 回调。
 */
void cmd_parse_ble_packet(const uint8_t *data, uint16_t len)
{
    uint16_t i;
    if (data == NULL || len == 0) {
        return;
    }

    for (i = 0; i < len; i++) {
        parser_feed_byte(data[i]);
    }
}

/**
 * @brief 注册指令处理函数
 * @param cmd_id   要注册的指令 ID
 * @param handler  处理回调函数
 * @return 0=成功, -1=表已满
 */
int cmd_register_handler(cmd_id_t cmd_id, cmd_handler_fn handler)
{
    if (g_handler_count >= CMD_HANDLER_TABLE_SIZE) {
        return -1; /* 注册表已满 */
    }

    /* 检查是否已注册（覆盖更新） */
    uint8_t i;
    for (i = 0; i < g_handler_count; i++) {
        if (g_handler_table[i].cmd_id == cmd_id) {
            g_handler_table[i].handler = handler;
            return 0;
        }
    }

    /* 新增注册 */
    g_handler_table[g_handler_count].cmd_id  = cmd_id;
    g_handler_table[g_handler_count].handler = handler;
    g_handler_count++;

    return 0;
}
