/**
 * @file    common_defs.h
 * @brief   跨平台通用定义 —— 类型、枚举、事件、命令协议、平台抽象接口
 *
 * 设计原则：
 *   1. 本文件不得包含任何厂家（Actions/Sunplus/RISC-V）专有头文件
 *   2. 所有硬件操作通过 struct ui_platform_ops 函数指针回调完成
 *   3. 可被 Common/ 下所有 .c 文件直接 include
 */

#ifndef COMMON_DEFS_H
#define COMMON_DEFS_H

#ifdef __cplusplus
extern "C" {
#endif

/* ========================================================================== */
/*  基础类型定义（避免依赖 <stdint.h>，部分嵌入式工具链可能缺失）              */
/* ========================================================================== */
#ifndef UINT8_T_DEFINED
#define UINT8_T_DEFINED
typedef unsigned char      uint8_t;
typedef unsigned short     uint16_t;
typedef unsigned int       uint32_t;
typedef signed   int       int32_t;
#endif

/* 布尔类型 */
#ifndef BOOL_DEFINED
#define BOOL_DEFINED
typedef uint8_t            bool_t;
#define TRUE               ((bool_t)1)
#define FALSE              ((bool_t)0)
#endif

/* 空指针 */
#ifndef NULL
#define NULL               ((void *)0)
#endif

/* ========================================================================== */
/*  系统状态枚举                                                              */
/* ========================================================================== */

/** 电源状态 */
typedef enum {
    POWER_STATE_OFF = 0,       /* 关机 */
    POWER_STATE_STANDBY,       /* 待机（低功耗） */
    POWER_STATE_ON             /* 正常工作 */
} sys_power_state_t;

/** 音源通道 */
typedef enum {
    AUDIO_SRC_SYSTEM = 0,      /* 系统流媒体 */
    AUDIO_SRC_BT,              /* 蓝牙 */
    AUDIO_SRC_HDMI,            /* HDMI ARC */
    AUDIO_SRC_AUX,             /* AUX 模拟输入 */
    AUDIO_SRC_USB,             /* USB 音频 */
    AUDIO_SRC_OPT,             /* 光纤 SPDIF */
    AUDIO_SRC_MAX              /* 音源数量上限（用于循环切换） */
} audio_source_t;

/** LED 显示模式 */
typedef enum {
    LED_MODE_OFF = 0,          /* 熄灭 */
    LED_MODE_SOLID,            /* 常亮 */
    LED_MODE_BLINK             /* 闪烁 */
} led_mode_t;

/** LED 颜色 */
typedef enum {
    LED_COLOR_NONE = 0,        /* 无（关闭） */
    LED_COLOR_RED,             /* 红色 */
    LED_COLOR_GREEN,           /* 绿色 */
    LED_COLOR_BLUE,            /* 蓝色 */
    LED_COLOR_WHITE            /* 白色 */
} led_color_t;

/* ========================================================================== */
/*  UI 事件系统                                                               */
/* ========================================================================== */

/** 事件类型 */
typedef enum {
    UI_EVT_NONE = 0,

    /* 触摸面板/按键事件 */
    UI_EVT_KEY_SHORT_PRESS,              /* 电源键短按 */
    UI_EVT_KEY_LONG_PRESS,               /* 电源键长按（≥3 秒） */
    UI_EVT_KEY_SOURCE,                   /* 音源切换键 */
    UI_EVT_KEY_BT_SHORT_PRESS,           /* 蓝牙键短按 */
    UI_EVT_KEY_BT_DOUBLE_PRESS,          /* 蓝牙键双击 */
    UI_EVT_KEY_BT_TRIPLE_PRESS,          /* 蓝牙键三击 */
    UI_EVT_KEY_BT_LONG_PRESS,            /* 蓝牙键长按 */
    UI_EVT_KEY_BASS_SHORT_PRESS,         /* Bass MAX短按 */
    UI_EVT_KEY_BASS_LONG_PRESS,          /* Bass MAX长按 */
    UI_EVT_KEY_VOICE_SHORT_PRESS,        /* Voice MAX短按 */
    UI_EVT_KEY_VOL_UP_SHORT_PRESS,       /* 音量+短按 */
    UI_EVT_KEY_VOL_UP_LONG_PRESS,        /* 音量+长按 */
    UI_EVT_KEY_VOL_DOWN_SHORT_PRESS,     /* 音量-短按 */
    UI_EVT_KEY_VOL_DOWN_LONG_PRESS,      /* 音量-长按 */

    /* 旋钮事件 */
    UI_EVT_KNOB_MIC_VOL,                 /* 麦克风音量调节 */
    UI_EVT_KNOB_REVERB,                  /* 混响强度调节 */
    UI_EVT_KNOB_SPEAKER_VOL,             /* 整体音量调节 */

    /* 其他按键事件 */
    UI_EVT_KEY_VOICE_EFFECT_SHORT_PRESS, /* 变声短按 */
    UI_EVT_KEY_VOICE_EFFECT_LONG_PRESS,  /* 变声长按(麦克风配对) */
    UI_EVT_KEY_VOCAL_CUT_PRESS,          /* 一键人声消除 */
    UI_EVT_KEY_RECORD_PRESS,             /* 一键录制 */
    UI_EVT_KEY_EQ_SHORT_PRESS,           /* EQ预设切换 */
    UI_EVT_KEY_EQ_LONG_PRESS,            /* EQ长按(恢复出厂) */
    UI_EVT_KEY_RGB_PRESS,                /* 灯效切换 */

    /* 插拔及电池事件 */
    UI_EVT_BATTERY_LEVEL,                /* 电量变化 */
    UI_EVT_CHARGE_STATE,                 /* 充电状态变化 */
    UI_EVT_USB_PLUG_IN,                  /* USB插入 */
    UI_EVT_USB_PLUG_OUT,                 /* USB拔出 */
    UI_EVT_AUX_PLUG_IN,                  /* AUX插入 */
    UI_EVT_AUX_PLUG_OUT,                 /* AUX拔出 */

    UI_EVT_MAX
} ui_event_type_t;

/** 事件结构体 */
typedef struct {
    ui_event_type_t type;      /* 事件类型 */
    uint32_t        param;     /* 事件参数（含义随类型变化） */
    uint32_t        timestamp; /* 事件时间戳（毫秒） */
} ui_event_t;

/* ========================================================================== */
/*  统一指令协议                                                              */
/* ========================================================================== */

/**
 * 帧格式：[HEAD 0xAA][LEN][CMD_ID][TYPE][PARAMS...][CHECKSUM]
 *   - HEAD:     帧头固定 0xAA
 *   - LEN:      从 CMD_ID 到 CHECKSUM（含）的字节数
 *   - CHECKSUM: 从 LEN 到 最后一个 PARAM 的 XOR
 */

#define CMD_FRAME_HEAD          0xAA
#define CMD_PARAMS_MAX_LEN      8      /* 参数字段最大长度 */

/** 指令 ID */
typedef enum {
    CMD_ID_POWER       = 0x01,         /* 电源控制 */
    CMD_ID_SOURCE      = 0x02,         /* 音源切换 */
    CMD_ID_VOLUME      = 0x03,         /* 音量控制 */
    CMD_ID_EQ          = 0x04,         /* EQ 设置 */
    CMD_ID_QUERY_STATE = 0x10,         /* 查询系统状态 */
    CMD_ID_FW_VERSION  = 0x11,         /* 查询固件版本 */
    CMD_ID_MAX
} cmd_id_t;

/** 指令类型 */
typedef enum {
    CMD_TYPE_QUERY  = 0x00,            /* 查询指令 */
    CMD_TYPE_SET    = 0x01,            /* 设置指令 */
    CMD_TYPE_NOTIFY = 0x02             /* 通知/上报指令 */
} cmd_type_t;

/** 解析后的指令结构体 */
typedef struct {
    cmd_id_t   cmd_id;                 /* 指令 ID */
    cmd_type_t type;                   /* 指令类型 */
    uint8_t    params[CMD_PARAMS_MAX_LEN]; /* 参数数据 */
    uint8_t    param_len;              /* 有效参数长度 */
} cmd_packet_t;

/** 指令处理回调函数类型 */
typedef void (*cmd_handler_fn)(const cmd_packet_t *cmd);

/* ========================================================================== */
/*  平台抽象接口（"接口类"模式）                                              */
/* ========================================================================== */

/**
 * @brief 平台操作函数指针表
 *
 * 所有与硬件相关的操作均通过此结构体的函数指针调用。
 * 各平台（Actions / Sunplus / RISC-V）需在 Platform/ 目录下
 * 提供各自的实现并在初始化时注册。
 */
typedef struct ui_platform_ops {
    /* ---------- LED及显示控制 ---------- */
    void (*led_set)(led_color_t color, led_mode_t mode);
    void (*set_rgb_lighting)(uint8_t mode);
    void (*play_animation)(uint8_t anim_id);

    /* ---------- 屏幕控制 ---------- */
    void (*screen_on)(void);
    void (*screen_off)(void);

    /* ---------- 电源及系统控制 ---------- */
    void (*power_on)(void);
    void (*power_off)(void);
    void (*factory_reset)(void);
    void (*start_usb_upgrade)(void);

    /* ---------- 音频及音效控制 ---------- */
    void (*source_switch)(audio_source_t src);
    void (*play_tone)(uint8_t tone_id);
    void (*set_volume)(uint8_t vol);
    void (*set_mute)(bool_t mute);
    void (*set_bass_enhance)(bool_t enable);
    void (*set_voice_enhance)(bool_t enable);
    void (*set_eq_mode)(uint8_t mode);
    void (*set_reverb)(uint8_t val);
    void (*set_mic_volume)(uint8_t vol);
    void (*set_vocal_cut)(uint8_t val);
    void (*set_voice_effect)(uint8_t effect);

    /* ---------- 蓝牙及录音功能 ---------- */
    void (*enter_bt_pairing)(void);
    void (*disconnect_bt)(void);
    void (*enter_auracast)(void);
    void (*exit_auracast)(void);
    void (*enter_tws_pairing)(void);
    void (*enter_mic_pairing)(void);
    void (*start_record)(void);
    void (*stop_record)(void);

    /* ---------- 数据发送（用于指令应答） ---------- */
    void (*send_response)(const uint8_t *data, uint16_t len);

    /* ---------- 系统时钟 ---------- */
    uint32_t (*get_tick_ms)(void);

} ui_platform_ops_t;

/* ========================================================================== */
/*  公共 API 声明                                                             */
/* ========================================================================== */

/* ---- 状态机 (ui_state_machine.c) ---- */

/** 初始化状态机，注册平台回调 */
void ui_sm_init(const ui_platform_ops_t *ops);

/** 向状态机投递一个事件 */
void ui_sm_handle_event(const ui_event_t *evt);

/** 获取当前电源状态 */
sys_power_state_t ui_sm_get_power_state(void);

/** 获取当前音源 */
audio_source_t ui_sm_get_audio_source(void);

/* ---- 协议解析 (cmd_parser.c) ---- */

/** 初始化命令解析器，注册平台回调 */
void cmd_parser_init(const ui_platform_ops_t *ops);

/** UART 逐字节喂入接口（适用于中断收字节场景） */
void cmd_parse_uart_byte(uint8_t byte);

/** BLE 整包喂入接口（BLE 特征值写入回调直接传入） */
void cmd_parse_ble_packet(const uint8_t *data, uint16_t len);

/** 注册指令处理函数 */
int cmd_register_handler(cmd_id_t cmd_id, cmd_handler_fn handler);

#ifdef __cplusplus
}
#endif

#endif /* COMMON_DEFS_H */
