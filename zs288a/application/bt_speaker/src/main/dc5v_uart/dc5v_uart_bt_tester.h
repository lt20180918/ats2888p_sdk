#ifndef _SYSTEM_DC5V_BT_TESTER_H
#define _SYSTEM_DC5V_BT_TESTER_H

#include "../main.h"
#include <bt_manager.h>

#include <dc5v_uart.h>
//#include "app_config.h"
//#include "system_dc5v_io_cmd.h"
#include "tool_app.h"


#define _PACKED __attribute__ ((packed))

#define OFFSET_OF_STRUCT(c, stru)           ((int)&(((stru *)0)->c))
#define NEXT_OFFSET_OF_STRUCT(c, stru)      (OFFSET_OF_STRUCT(c, stru) + sizeof(((stru *)0)->c))


/* function mode define */
#define    FUNCTION_MODE_MODIFY_BT_NAME                0x00
#define    FUNCTION_MODE_MODIFY_BT_ADDRESS             0x01
#define    FUNCTION_MODE_FW_UPGRADE                    0x02
#define    FUNCTION_MODE_MODIFY_PARAM                  0x03
#define    FUNCTION_MODE_WRITE_SERIAL_NUMBER           0x04

#define    FUNCTION_MODE_ENTER_BQB_MODE                0x10
#define    FUNCTION_MODE_ENTER_PAIR_MODE               0x11
#define    FUNCTION_MODE_ENTER_TRANSPORT_MODE          0x12
#define    FUNCTION_MODE_TWS_PAIR                      0x13
#define    FUNCTION_MODE_TWS_CHECK                     0x14
#define    FUNCTION_MODE_CLEAR_PAIRED_LIST             0x15
#define    FUNCTION_MODE_RESET_FACTORY                 0x16
#define    FUNCTION_MODE_POWER_ON                      0x17
#define    FUNCTION_MODE_POWER_OFF                     0x18

#define    FUNCTION_MODE_ADJUST_FREQUENCY_DEVIATION    0x20
#define    FUNCTION_MODE_CHECK_FREQUENCY_DEVIATION     0x21
#define    FUNCTION_MODE_CHECK_TX_POWER                0x22
#define    FUNCTION_MODE_CHECK_RSSI                    0x23
#define    FUNCTION_MODE_LED_TEST                      0x24
#define    FUNCTION_MODE_NTC_TEST                      0x25
#define    FUNCTION_MODE_BT_MUSIC_TEST                 0x26
#define    FUNCTION_MODE_BT_CALL_TEST                  0x27
#define    FUNCTION_MODE_BT_LE_TEST                    0x28

#define    FUNCTION_MODE_GET_DUT_TYPE                  0x30		/*Device Under Test*/
#define    FUNCTION_MODE_GET_FW_VERSION                0x31
#define    FUNCTION_MODE_GET_SERIAL_NUMBER             0x32
#define    FUNCTION_MODE_GET_BT_NAME                   0x33
#define    FUNCTION_MODE_GET_BT_ADDRESS                0x34
#define    FUNCTION_MODE_GET_DUT_LR                    0x35		
#define    FUNCTION_MODE_GET_DUT_BATTERY_LEVEL         0x36		


/* bt tester cmd define */
#define BT_TESTER_CMD_MAGIC_ID1  0x08
#define BT_TESTER_CMD_MAGIC_ID2  0x1F

#define BT_TESTER_CMD_MAX_TOTAL_LEN         40
#define BT_TESTER_CMD_RX_BYTE_TIMEOUT_MS    2
#define BT_TESTER_CMD_TX_BYTE_INTERVAL_MS   2
#define BT_TESTER_CMD_REPLY_WAIT_MS         2

#define BT_TESTER_CRC_CALC(d, s)    crc32_calc(d, s)


#define TRANS_ORDER_TESTER_TO_DUT       0
#define TRANS_ORDER_DUT_TO_TESTER       1
#define TRANS_ORDER_TESTER_TO_PC        2
#define TRANS_ORDER_PC_TO_TESTER        3

#define BT_TESTER_TYPE_CMD              0
#define BT_TESTER_TYPE_RSP              1


#define RSP_STATUS_DETACH               0
#define RSP_STATUS_OK                   1
#define RSP_STATUS_FAIL                 2
#define RSP_STATUS_ONGOING              3


#define BT_TESTER_CONTEXT_STATUS_OK         0
#define BT_TESTER_CONTEXT_STATUS_FAIL       1
#define BT_TESTER_CONTEXT_STATUS_PENDING    2
#define BT_TESTER_CONTEXT_STATUS_IDLE       0xFF

#define BT_DEV_ADDR_LEN             (6)
#define MAC_STR_LEN		(12+1)	/* 12(len) + 1(NULL) */


typedef enum {
    TWS_NONE = 0,
    TWS_MASTER,
    TWS_SLAVE,
} bt_tester_tws_role_e;

typedef struct {
    uint32_t cmd_id;
    uint8_t  status;
    uint8_t  poweroff_when_detach;
	uint8_t  tws_cmd_was_executed;
	uint8_t  is_dut_mode;
} _PACKED bt_tester_context_t;

extern bt_tester_context_t bt_tester_context;

typedef struct protocal_flag {
    uint8_t dut_id : 4;			/*bit[0~3]，低位*/
    uint8_t trans_order : 2;
    uint8_t no_use : 1;
    uint8_t type : 1;
} protocal_flag_t;

typedef uint32_t check_sum_t;


typedef struct test_protocal {
    uint8_t  magic_id1;
    uint8_t  magic_id2;
    uint16_t size;
    protocal_flag_t  flag;
    uint32_t cmd;
    uint8_t  param[0];
    check_sum_t checksum;
} _PACKED bt_tester_cmd_head_t ;



typedef struct {
    uint32_t  cmd_id;
    uint8_t * cmd_param_data;
    uint32_t  cmd_param_size;
    uint8_t * rsp_param_data;
    uint32_t  rsp_param_size;
    protocal_flag_t  flag;
} _PACKED bt_test_cmd_context_t;

extern bt_test_cmd_context_t cmd_context;

typedef void ( * _cmd_proc_t )(bt_test_cmd_context_t * context);


typedef struct {
	uint8_t  dut_connect_flag;
    uint32_t key_word;
} _PACKED cmd_param_tws_pair_t;

typedef struct {
    uint32_t baudrate;
} _PACKED cmd_param_change_baudrate_t;

typedef struct {
    uint8_t status;
} _PACKED rsp_param_default_t;


/* rsp param for tws pair , 16 bytes */
typedef struct {
    uint8_t status;
    uint8_t tws_role;                           // TWS_NONE, TWS_MASTER, TWS_SLAVE,
    uint8_t audio_channel;                      // NONE, AUDIO_DEVICE_CHANNEL_L  AUDIO_DEVICE_CHANNEL_R 
    uint8_t bt_addr_origin[BT_DEV_ADDR_LEN];
    uint8_t bt_addr_shared[BT_DEV_ADDR_LEN];
    uint8_t shared_addr_is_valid;
} _PACKED rsp_param_tws_pair_t;


typedef struct {
    uint32_t cmd_id;
    _cmd_proc_t proc;
} bt_tester_cmd_t;




/***get battery level***/
typedef struct {
    uint8_t status;
	uint8_t bat_leve;
	uint32_t bat_mv; 
} _PACKED rsp_param_get_bat_level_t;

/***get version ***/
typedef struct {
    uint8_t status;
	uint8_t ver_param[12];
} _PACKED rsp_param_get_version_t;
extern struct k_timer bt_tester_dut_timer;

bool dc5v_bt_tester_rx_data_handler(u8_t byte);
void bt_tester_dut_timer_handle(struct k_timer *timer);
void bt_tester_cmd_proc(bt_test_cmd_context_t * cmd_context);
void bt_tester_send_rsp(bt_test_cmd_context_t * context);


int ota_app_init_uart(void);

uint32_t get_battery_percent(void);
void bat_charge_state_stop(void);
uint32_t bat_adc_get_voltage_mv(uint32_t adc_val);
int bat_adc_get_sample(void);

#endif  // _SYSTEM_DC5V_BT_TESTER_H


