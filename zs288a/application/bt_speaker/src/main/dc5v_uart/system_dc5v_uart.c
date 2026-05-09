#include <bt_manager.h>
#include <msg_manager.h>
#include <app_msg.h>
#include <ui_event.h>

#include <dc5v_uart.h>
#include <tool_app.h>
#include "dc5v_uart_bt_tester.h"

extern int print_hex(const char* prefix, const void* data, size_t size);

#define CHG_BOX_CMD_MAGIC_ID1  0x07
#define CHG_BOX_CMD_MAGIC_ID2  0x1E

#define CHG_BOX_CMD_RX_SINGLE_BYTE_READ_TIMEOUT_MS   10  
#define CHG_BOX_CMD_TX_BYTE_INTERVAL_MS  2
#define CHG_BOX_CMD_REPLY_WAIT_MS        2

#define CHG_BOX_CMD_MAX_PARAM_LEN  40

#define CHG_BOX_CMD_MAX_TOTAL_LEN  \
    (sizeof(chg_box_cmd_head_t) + CHG_BOX_CMD_MAX_PARAM_LEN + 1)

static CFG_Type_DC5V_UART_Comm_Settings  dc5v_uart_config = {
	.Enable_DC5V_UART_Comm_Mode = 1,  							// 启用 DC5V_COM 通讯模式, CFG_TYPE_BOOL
	.DC5V_UART_Switch_Voltage = DC5V_UART_SWITCH_VOLT_4_5_V,    // DC5V_COM 切换电压,	  CFG_TYPE_DC5V_UART_SWITCH_VOLT
	.Redirect_Console_Print = 0,	   							// 重定向控制台打印, 	  CFG_TYPE_BOOL
	.DC5V_UART_Parity_Select = 0,	   							// DC5V_COM 奇偶校验位,    CFG_TYPE_UART_PARITY_BIT
	.DC5V_UART_Comm_Baudrate = 9600,	   						// DC5V_COM 通讯波特率 (bps)
};

static inline u8_t CHG_BOX_CMD_CRC(u8_t* data, int len)
{
    u8_t  crc = 0;
    int   i;

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
    }

    return crc;
}

static inline bool CHG_BOX_CMD_CHECK_DIRECTION(u8_t direction)
{
    if ((direction & 0xF0) != 0x00)
    {
        return NO;
    }

    return YES;
}


static inline u8_t CHG_BOX_CMD_REPLY_DIRECTION(void)
{
    return 0x60;
}


typedef struct
{
    u8_t  magic_id1;
    u8_t  magic_id2;
    u8_t  direction;
    u8_t  cmd_id;
    u8_t  param_len;
    
} __packed chg_box_cmd_head_t;


typedef struct
{
    u8_t  cmd_id;
    u8_t  param[1];
    u8_t  complete;
    u8_t  ongoing;
    
} dc5v_uart_cmd_context_t;

void _dc5v_uart_delay_proc(MSG_CALLBAK fn, void *arg)
{
    struct app_msg msg = {0};

    msg.type = MSG_DC5V_IO_CMD;
	msg.cmd = 0xff;
    msg.ptr = arg;
    msg.callback = fn;
	send_async_msg("main", &msg);
}

static void _dc5v_uart_chg_box_cmd_reply(uint32_t cmd_id, void* param, int param_len)
{
    u8_t  data[CHG_BOX_CMD_MAX_TOTAL_LEN];
    int   len;
    int   i;
    
    chg_box_cmd_head_t*  head = (void*)data;
    
    printk("id: 0x%x", cmd_id);

    memset(data, 0, sizeof(data));

    head->magic_id1 = CHG_BOX_CMD_MAGIC_ID1;
    head->magic_id2 = CHG_BOX_CMD_MAGIC_ID2;
    head->direction = CHG_BOX_CMD_REPLY_DIRECTION();
    head->cmd_id    = cmd_id;
    head->param_len = param_len;

    len = sizeof(chg_box_cmd_head_t);

    memcpy(&data[len], param, param_len);
    len += param_len;

	#if 1
	SYS_LOG_INF("DC5V_UART calculated crc: 0x%x", CHG_BOX_CMD_CRC(data, len));
	#endif
    data[len] = CHG_BOX_CMD_CRC(data, len);
    len += 1;

    os_sleep(CHG_BOX_CMD_REPLY_WAIT_MS);

    for (i = 0; i < len; i++)
    {
        dc5v_uart_operate(DC5V_UART_WRITE, &data[i], 1, 0);

        os_sleep(CHG_BOX_CMD_TX_BYTE_INTERVAL_MS);
    }
}


/*static inline*/ void _dc5v_uart_chg_box_cmd_reply_ok(uint32_t cmd_id)
{
    u8_t  ok = 0x00;
    
    _dc5v_uart_chg_box_cmd_reply(cmd_id, &ok, 1);
}


static void _dc5v_uart_cmd_enter_bqb_mode(uint32_t cmd_id, uint32_t bqb_mode)
{
    static dc5v_uart_cmd_context_t  cmd;

    SYS_LOG_INF("EXECUTE DC5V_UART BQB CMD, cmd_id: 0x%x\n", cmd_id);
	
	cmd.complete = YES; 

    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }
    /*cmd.complete = YES;*/

    /*dc5v_io_cmd_enter_bqb_mode(bqb_mode);*/
}

static void _dc5v_uart_cmd_complete(struct app_msg *msg, int result, void *reply)
{
    
}

static void _dc5v_uart_cmd_clear_paired_list_ex(uint32_t cmd_id, uint32_t clear_tws)
{
   
}


static void _dc5v_uart_cmd_enter_tws_pair_mode(struct app_msg *msg, int result, void *reply)
{
    
}


static void _dc5v_uart_cmd_enter_tws_pair_mode_ex(uint32_t cmd_id, uint32_t keyword)
{
    static dc5v_uart_cmd_context_t  cmd;
    
    SYS_LOG_INF("0x%x", keyword);

    if (!bt_manager_is_ready())
        return;

    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }

    cmd.cmd_id   = cmd_id;
    cmd.param[0] = keyword;
    
    _dc5v_uart_delay_proc(_dc5v_uart_cmd_enter_tws_pair_mode, &cmd);
}


static void _dc5v_uart_cmd_power_off(uint32_t cmd_id)
{
    static dc5v_uart_cmd_context_t  cmd;
    
    SYS_LOG_INF("%d", cmd_id);

    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }
    
    cmd.complete = YES;

    _dc5v_uart_delay_proc(_dc5v_uart_cmd_complete, NULL);

}


static void _dc5v_uart_cmd_enter_pair_mode(struct app_msg *msg, int result, void *reply)
{
    
}


static void _dc5v_uart_cmd_enter_pair_mode_ex(uint32_t cmd_id)
{
    static dc5v_uart_cmd_context_t  cmd;
    
    SYS_LOG_INF("");

    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }

    cmd.cmd_id = cmd_id;
    
    _dc5v_uart_delay_proc(_dc5v_uart_cmd_enter_pair_mode, &cmd);
}

static void _dc5v_uart_cmd_enter_ota_mode_ex(uint32_t cmd_id)
{
	SYS_LOG_INF("_dc5v_uart_cmd_enter_ota_mode_ex\n");
    static dc5v_uart_cmd_context_t  cmd;
    
    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }
    
    cmd.complete = YES;
    
}

static void _dc5v_uart_cmd_search_ble_adv(struct app_msg *msg, int result, void *reply)
{
    
}

static void _dc5v_uart_cmd_search_ble_adv_ex(uint32_t cmd_id)
{
    static dc5v_uart_cmd_context_t  cmd;
    
    if (cmd.complete)
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
        return;
    }
    if (cmd.ongoing)
    {
        return;
    }
    cmd.ongoing = YES;
    
    _dc5v_uart_delay_proc(_dc5v_uart_cmd_search_ble_adv, &cmd);
}


static void _dc5v_uart_cmd_chg_box_opened(uint32_t cmd_id, uint32_t chg_box_bat_level)
{
    
}


static void _dc5v_uart_cmd_chg_box_bat_level(uint32_t cmd_id, uint32_t chg_box_bat_level)
{
    
}


static void _dc5v_uart_cmd_chg_box_bat_query(uint32_t cmd_id, uint32_t chg_box_bat_level)
{
    
}


static void _dc5v_uart_cmd_chg_box_ctrl_powoff(uint32_t cmd_id)
{
    
}

static void _dc5v_uart_cmd_chg_box_closed(uint32_t cmd_id)
{
    _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
    
    struct app_msg msg = {0};
    msg.type = MSG_DC5V_IO_CMD;
    msg.cmd = 0x71;
    send_async_msg("main", &msg);
}


static void _dc5v_uart_cmd_chg_box_bat_low(uint32_t cmd_id)
{
    _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);

}


static void _dc5v_uart_cmd_chg_box_key_pressed(uint32_t cmd_id, uint32_t pressed)
{
    _dc5v_uart_chg_box_cmd_reply(cmd_id, &pressed, 1);
}


static void _dc5v_uart_cmd_ota_board_connect(uint32_t cmd_id)
{
	SYS_LOG_INF("_dc5v_uart_cmd_ota_board_connect\n");
    if (bt_manager_is_ready())
    {
        _dc5v_uart_chg_box_cmd_reply_ok(cmd_id);
    }
}


static void _dc5v_uart_cmd_ota_board_get_info(uint32_t cmd_id)
{
    SYS_LOG_INF("_dc5v_uart_cmd_ota_board_get_info\n");
}

/**
**	DC5V Uart charge box command process
**/
static void _dc5v_uart_chg_box_cmd_proc(u8_t cmd_id, u8_t* param)
{
    printk("dc5v_uart_chg_box_cmd_proc, cmd: 0x%x\n", cmd_id);

    switch (cmd_id)
    {
        case 0x16: _dc5v_uart_cmd_enter_bqb_mode(cmd_id, 3);                break;  
        case 0x1a: _dc5v_uart_cmd_enter_tws_pair_mode_ex(cmd_id, 1);        break;
        case 0x50: _dc5v_uart_cmd_enter_tws_pair_mode_ex(cmd_id, param ? param[0] : 0xff); break;
        case 0x60: _dc5v_uart_cmd_clear_paired_list_ex(cmd_id, param ? param[0] : 0xff);   break;
        case 0x20: _dc5v_uart_cmd_power_off(cmd_id);                        break;
        case 0x21: _dc5v_uart_cmd_enter_ota_mode_ex(cmd_id);                break;
        case 0x22: _dc5v_uart_cmd_search_ble_adv_ex(cmd_id);                break;
        case 0x23: _dc5v_uart_cmd_enter_pair_mode_ex(cmd_id);               break;

        case 0x11: _dc5v_uart_cmd_chg_box_opened(cmd_id, param ? param[0] : 0xff);    break;
        case 0x12: _dc5v_uart_cmd_chg_box_closed(cmd_id);                             break;
        case 0x13: _dc5v_uart_cmd_chg_box_ctrl_powoff(cmd_id);                        break;
        case 0x14: _dc5v_uart_cmd_chg_box_bat_low(cmd_id);                            break;
        case 0x1b: _dc5v_uart_cmd_chg_box_bat_level(cmd_id, param ? param[0] : 0xff);                break;
        case 0x1c: _dc5v_uart_cmd_chg_box_bat_query(cmd_id, param ? param[0] : 0xff); break;
        case 0x73: _dc5v_uart_cmd_chg_box_key_pressed(cmd_id, param ? param[0] : 0xff);              break;
        
        case 0x31: _dc5v_uart_cmd_ota_board_connect(cmd_id);                break;
        case 0x32: _dc5v_uart_cmd_ota_board_get_info(cmd_id);               break;

    }
}


static bool _dc5v_uart_chg_box_rx_data_proc(uint8_t byte)
{
    u8_t  data[CHG_BOX_CMD_MAX_TOTAL_LEN];
    int   len;
    int   n;

    chg_box_cmd_head_t*  frame_header = (void*)data;
	u8_t* frame_parameter = &data[sizeof(chg_box_cmd_head_t)];
    const char*  err_str = NULL;

    memset(data, 0, sizeof(data));

    frame_header->magic_id1 = byte;
    
    len = 1;
    n = sizeof(chg_box_cmd_head_t) - 1;

    //read cmd header
    n = dc5v_uart_operate(DC5V_UART_READ, &frame_header->magic_id2, n, n * CHG_BOX_CMD_RX_SINGLE_BYTE_READ_TIMEOUT_MS);
    
    len += n;

    if (n != sizeof(chg_box_cmd_head_t) - 1 ||
        frame_header->magic_id2 != CHG_BOX_CMD_MAGIC_ID2 ||
        frame_header->param_len >  CHG_BOX_CMD_MAX_PARAM_LEN)
    {
        err_str = "ERR_HEAD";
        goto err;
    }

    n = frame_header->param_len + 1;

    //read params and one byte CRC
    n = dc5v_uart_operate(DC5V_UART_READ, &frame_parameter[0], n, n * CHG_BOX_CMD_RX_SINGLE_BYTE_READ_TIMEOUT_MS);
    
    len += n;
	
    if (n != frame_header->param_len + 1)
    {
        err_str = "ERR_PARAM";
        goto err;
    }

    if (CHG_BOX_CMD_CRC(data, len - 1) != data[len - 1])
    {
    	SYS_LOG_INF("Calculated CRC: 0x%x\n", CHG_BOX_CMD_CRC(data, len - 1));
        err_str = "ERR_CRC";
        goto err;
    }

    if (!CHG_BOX_CMD_CHECK_DIRECTION(frame_header->direction))
    {
        err_str = "ERR_DIR";
        goto err;
    }

    //data validation pass, process cmd
    _dc5v_uart_chg_box_cmd_proc
    (
        frame_header->cmd_id,
        (frame_header->param_len != 0) ? (&data[sizeof(chg_box_cmd_head_t)]) : NULL
    );
    
    return true;

err:
	SYS_LOG_ERR("Err: %s", err_str);
    return false;
}

static bool _dc5v_uart_rx_data_handler(u8_t byte)
{
    SYS_LOG_INF("DC5V uart RX: 0x%x\n", byte);

    if (byte == CHG_BOX_CMD_MAGIC_ID1) 
	{
        SYS_LOG_INF("ChargeBox CMD!\n\n");
        _dc5v_uart_chg_box_rx_data_proc(byte);
        return true;
    }
	else if(byte == BT_TESTER_CMD_MAGIC_ID1)
	{
		SYS_LOG_INF("BTTester CMD!\n\n");
		dc5v_bt_tester_rx_data_handler(byte);
		return true;
	}
	
    return false;
}


bool system_dc5v_uart_init(void)
{    
    if (!dc5v_uart_operate(DC5V_UART_INIT, &dc5v_uart_config, 0, 0))
    {
    	SYS_LOG_INF("dc5v_uart init failed\n");
        return false;
    }

    dc5v_uart_operate
    (
        DC5V_UART_SET_RX_DATA_HANDLER,
        _dc5v_uart_rx_data_handler, 0, 0
    );
	
    dc5v_uart_operate
    (
        DC5V_UART_RUN_RXDEAL,
        0, 0, 0
    );
	
	SYS_LOG_INF("dc5v_uart init finished. \n");
		
    return true;
}
