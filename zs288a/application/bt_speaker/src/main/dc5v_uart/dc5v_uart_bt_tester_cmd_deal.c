#include "dc5v_uart_bt_tester.h"
#include <dc5v_uart.h>


//static uint8_t g_dc5v_uart_ota_suc = 0;		/*useless*/

static uint8_t rsp_data[16];

#if 0
bt_tester_context_t bt_tester_context = {
    .cmd_id 				= -1,
    .status					= 0,
    .poweroff_when_detach	= 0,
    .tws_cmd_was_executed	= 0,
    .is_dut_mode			= 0
};


#if 0
/* bt tester dut timer handle */
void bt_tester_dut_timer_handle(struct k_timer *timer)
{
    if (bt_tester_context.poweroff_when_detach) 
	{
		SYS_LOG_INF("dut timer handle!\n");
        if (!system_check_dc5v_cmd_pending()) {
            SYS_LOG_INF("dut detach,stop timer!\n");
		    k_timer_stop(&bt_tester_dut_timer);
            bt_tester_context.status = BT_TESTER_CONTEXT_STATUS_IDLE;
			bt_tester_context.tws_cmd_was_executed = 0;
			bt_tester_context.is_dut_mode = 0;
            
			sys_pm_poweroff();
        }
    }
}
#endif  //0

typedef int (* cmd_proc_f)(bt_test_cmd_context_t * context);

/* bt tester command process */
void _bt_tester_cmd_deal_proc(bt_test_cmd_context_t * context,
            cmd_proc_f cmd_proc, cmd_proc_f check_proc)
{  
    rsp_param_default_t * rsp = (rsp_param_default_t *)rsp_data;

	memset(rsp_data,0,sizeof(rsp_data));

    if (bt_tester_context.cmd_id != context->cmd_id) {
        bt_tester_context.cmd_id = context->cmd_id;
        bt_tester_context.status = BT_TESTER_CONTEXT_STATUS_IDLE;
    }

    if (bt_tester_context.status == BT_TESTER_CONTEXT_STATUS_IDLE) {
        int status = BT_TESTER_CONTEXT_STATUS_OK;
        if (cmd_proc) {
            status = cmd_proc(context);
        }
        bt_tester_context.status = status;
        rsp->status = status;
		SYS_LOG_INF("status after run: %d\n", status);
    }

    if (bt_tester_context.status == BT_TESTER_CONTEXT_STATUS_PENDING) {
        int status = BT_TESTER_CONTEXT_STATUS_OK;
        if (check_proc) {
            status = check_proc(context);
        }
        bt_tester_context.status = status;
        rsp->status = status;
		SYS_LOG_INF("status after check: %d\n", status);
    }

    if (bt_tester_context.status == BT_TESTER_CONTEXT_STATUS_OK) {
        rsp->status = RSP_STATUS_OK;
    } else if (bt_tester_context.status == BT_TESTER_CONTEXT_STATUS_FAIL) {
        rsp->status = BT_TESTER_CONTEXT_STATUS_FAIL;
    }

}

/* clear paired list */
static int _cmd_clear_paired_list(bt_test_cmd_context_t * context)
{
    int clear_tws = YES;
	
    dc5v_io_cmd_clear_paired_list(clear_tws);

    return BT_TESTER_CONTEXT_STATUS_OK;
}

/* clear paired list */
static void cmd_clear_paired_list(bt_test_cmd_context_t * context)
{
    int size;

    _bt_tester_cmd_deal_proc(context, _cmd_clear_paired_list, NULL);

    size = sizeof(rsp_param_default_t);
    context->rsp_param_data = rsp_data;
    context->rsp_param_size = size;

    if (bt_tester_context.status != BT_TESTER_CONTEXT_STATUS_IDLE) {
        bt_tester_send_rsp(context);
    }
	
    bt_tester_context.poweroff_when_detach = 1;
}


/* start tws pair */
static int _cmd_tws_pair(bt_test_cmd_context_t * context)
{
	system_configs_t*  sys_configs = system_get_configs();	
	
    SYS_LOG_INF("_cmd_tws_pair   start \n");

    cmd_param_tws_pair_t * param = (cmd_param_tws_pair_t *)context->cmd_param_data;
    uint32_t keyword = param->key_word;   

    // 屏蔽 TWS同步关机 功能，避免另一只耳机重启后，再次进入组队时清除组队信息
    if (sys_configs->cfg_tws_sync.Sync_Mode & TWS_SYNC_POWER_OFF) {
		sys_configs->cfg_tws_sync.Sync_Mode &= ~TWS_SYNC_POWER_OFF;
    }

	bt_manager_auto_reconnect_stop();
    
    bt_manager_disconnect_all_device();

    /* Clear paired devices list and TWS device information?
     */
    dc5v_io_cmd_clear_paired_list(YES);
    
    bt_manager_tws_start_pair_search_ex(keyword);
	
	SYS_LOG_INF("keyword.. = 0x%08x", keyword);	
    SYS_LOG_INF("_cmd_tws_pair    end \n");	
	
    return BT_TESTER_CONTEXT_STATUS_PENDING;
}

/* check tws pair result */
static int _cmd_tws_pair_check(bt_test_cmd_context_t * context)
{
    uint8_t role;
	
	role = bt_manager_tws_get_dev_role();
	
    SYS_LOG_INF(" tws role: %d \n",role);
    if (role < BTSRV_TWS_MASTER) {
        return BT_TESTER_CONTEXT_STATUS_PENDING;
    }

	SYS_LOG_INF(" tws pair ok! \n");
    return BT_TESTER_CONTEXT_STATUS_OK;
}


/* cmd tws pair */
static void cmd_tws_pair(bt_test_cmd_context_t * context)
{
	audio_manager_configs_t*  cfg = audio_channel_get_config();
    rsp_param_tws_pair_t * rsp = (rsp_param_tws_pair_t *)rsp_data;
    int size;
	int ret;
	uint8_t role;
	char mac_str[MAC_STR_LEN];
	
    _bt_tester_cmd_deal_proc(context, _cmd_tws_pair, _cmd_tws_pair_check);

    size = sizeof(rsp_param_tws_pair_t);
    context->rsp_param_data = rsp_data;
    context->rsp_param_size = size;

    /* BT device address
     */
    ret = property_get(CFG_BT_MAC, mac_str, (MAC_STR_LEN-1));
    if (ret < (MAC_STR_LEN-1)) {
        memset(rsp->bt_addr_origin, 0, sizeof(rsp->bt_addr_origin));
    } else {
        hex2bin(mac_str, 12, rsp->bt_addr_origin, 6);
    }

    SYS_LOG_INF("BT MAC: %s", mac_str);
	print_hex("mac:", rsp->bt_addr_origin, 6);

    /* TWS device not shared address
     */
    memset(rsp->bt_addr_shared, 0, BT_DEV_ADDR_LEN);
    rsp->shared_addr_is_valid = 0;

    rsp->audio_channel = cfg->local_sel_dev_channel;

    role = bt_manager_tws_get_dev_role();
    if(BTSRV_TWS_MASTER == role) {
		rsp->tws_role = TWS_MASTER;
    } else if(BTSRV_TWS_SLAVE == role) {
        rsp->tws_role = TWS_SLAVE;
    } else {
		rsp->tws_role = TWS_NONE;
    }

    if (rsp->tws_role == TWS_NONE) {
        rsp->status = RSP_STATUS_PENDING;
    } else {
        rsp->status = RSP_STATUS_OK;
    }

    SYS_LOG_INF("channel:%d; role:%d, status:%d \n", rsp->audio_channel, rsp->tws_role,\
        rsp->status);
	
    if (bt_tester_context.status != BT_TESTER_CONTEXT_STATUS_IDLE) {
        bt_tester_send_rsp(context);
    }
    bt_tester_context.poweroff_when_detach = 1;	
}


static int _dut_connect_rsp(bt_test_cmd_context_t * context)
{   
	int size = 0;
	int ret;
	char mac_str[MAC_STR_LEN];
	rsp_param_tws_pair_t * rsp = (rsp_param_tws_pair_t *)rsp_data;
	
    memset(rsp_data,0,sizeof(rsp_data));
    
    /* BT device address
     */
    ret = property_get(CFG_BT_MAC, mac_str, (MAC_STR_LEN-1));
    if (ret < (MAC_STR_LEN-1)) {
        memset(rsp->bt_addr_origin, 0, sizeof(rsp->bt_addr_origin));
    } else {
        hex2bin(mac_str, 12, rsp->bt_addr_origin, 6);
    }

	rsp->status = RSP_STATUS_OK;
	size = sizeof(rsp_param_tws_pair_t);
	context->rsp_param_data = rsp_data;
	context->rsp_param_size = size;
	bt_tester_send_rsp(context);	
	
	if(bt_tester_context.status == BT_TESTER_CONTEXT_STATUS_OK) {
		SYS_LOG_INF("\n..One of the devices disconnects, clearing the another device state...\n");
		bt_tester_context.status = BT_TESTER_CONTEXT_STATUS_IDLE;
	}
	
    return BT_TESTER_CONTEXT_STATUS_OK;
}


/* cmd tws pair function */
static void _cmd_tws_pair_func(bt_test_cmd_context_t * context)
{
	bt_tester_context.is_dut_mode = 1;
	cmd_param_tws_pair_t * param = (cmd_param_tws_pair_t *)context->cmd_param_data;
	
	if(param->dut_connect_flag == 1) {
		cmd_tws_pair(context);/*组队*/ 
	} else {
		_dut_connect_rsp(context);/*检测是否在线*/
	}
    bt_tester_context.poweroff_when_detach = 1;	
}


/******获取版本信息******/
static void _firm_version_get(uint8_t * len)
{
	CFG_Struct_OTA_Settings cfg;
	rsp_param_get_version_t * rsp = (rsp_param_get_version_t *)rsp_data;

    app_config_read
    (
        CFG_ID_OTA_SETTINGS,
        &cfg,0,sizeof(CFG_Struct_OTA_Settings)
    );

    SYS_LOG_INF("Cfg ota ver: %s\n", cfg.Version_Number);

	*len = strlen(cfg.Version_Number);  // get the version length
	memcpy(&rsp->ver_param[0],cfg.Version_Number,*len);
	
}

static void _cmd_firm_version(bt_test_cmd_context_t * cmd_context)
{
	uint8_t len = 0;

	memset(rsp_data,0,sizeof(rsp_data));
	rsp_data[0] = RSP_STATUS_OK;
	_fire_version_get(&len);
    cmd_context->rsp_param_data = rsp_data;
    cmd_context->rsp_param_size = len+1;     //version len + 1byte status
    bt_tester_send_rsp(cmd_context);
	bt_tester_context.is_dut_mode = 1;
    bt_tester_context.poweroff_when_detach = 1;
}


/******获取电池电量信息******/

static u8_t _uart_5v_get_local_bat_level(void)
{
    u8_t  percent   = get_battery_percent();
    u8_t  bat_level;

    if (percent >= 100)
    {
        percent = 100;
    }

    bat_level = percent;

    return bat_level;
}


static u8_t _get_bat_level(void)
{
	static u8_t  local_bat_level = 0;
	system_app_context_t*  manager = system_app_get_context();	/*system_app_context_t  -->  main_context*/

	bat_charge_state_stop();
    if (!manager->sys_status.in_front_charge) 
	{        
          local_bat_level = _uart_5v_get_local_bat_level();
   		  //uint_t bat_mv  = bat_adc_get_voltage_mv(bat_adc_get_sample());
		  //log_debug("bat_mv:%d \n",bat_mv);
    }
    return local_bat_level;
}

static void _cmd_batt_level(bt_test_cmd_context_t * cmd_context)
{
	int size = 0;
	rsp_param_get_bat_level_t * rsp = (rsp_param_get_bat_level_t *)rsp_data;

	memset(rsp_data,0,sizeof(rsp_data));
	rsp->status = RSP_STATUS_OK;
	rsp->bat_leve = _get_bat_level();
	rsp->bat_mv  = bat_adc_get_voltage_mv(bat_adc_get_sample());
    size = sizeof(rsp_param_get_bat_level_t);
    cmd_context->rsp_param_data = rsp_data;
    cmd_context->rsp_param_size = size;
	
    SYS_LOG_INF("level:%d bat_mv:%d \n",rsp->bat_leve,rsp->bat_mv);
    bt_tester_send_rsp(cmd_context);
	bt_tester_context.is_dut_mode = 1;
    bt_tester_context.poweroff_when_detach = 1;

}
#endif  //0


static void _cmd_dc5v_uart_ota_upgrade(bt_test_cmd_context_t * context)
{
	int size = sizeof(rsp_param_default_t);

    rsp_param_default_t * rsp = (rsp_param_default_t *)rsp_data;

	rsp->status = RSP_STATUS_ONGOING;

/*
    if (g_dc5v_uart_ota_suc) {			
        rsp->status = RSP_STATUS_OK;
    } else {
        rsp->status = RSP_STATUS_PENDING;	
    }
*/

    context->rsp_param_data = rsp_data;
    context->rsp_param_size = size;

    //send rsp to bt tester
	bt_tester_send_rsp(context);

	if(0 != ota_app_init_uart())
	{
		SYS_LOG_INF("init uart OTA failed");
	}
}


/* bt tester cmd process */
void bt_tester_cmd_proc(bt_test_cmd_context_t * cmd_context)
{
    SYS_LOG_INF("BT Tester cmd: 0x%x\n", cmd_context->cmd_id);
	
    switch (cmd_context->cmd_id) {
        case FUNCTION_MODE_CLEAR_PAIRED_LIST: 
			SYS_LOG_INF("FUNCTION_MODE_CLEAR_PAIRED_LIST\n");
			//cmd_clear_paired_list(cmd_context); 
			break;
        case FUNCTION_MODE_TWS_PAIR:      
			SYS_LOG_INF("FUNCTION_MODE_TWS_PAIR\n");
			//_cmd_tws_pair_func(cmd_context); 
			break;
        case FUNCTION_MODE_FW_UPGRADE:        /*just this*/
			_cmd_dc5v_uart_ota_upgrade(cmd_context);
			break;
		case FUNCTION_MODE_GET_FW_VERSION: 	
			SYS_LOG_INF("FUNCTION_MODE_GET_FW_VERSION\n");
			//_cmd_firm_version(cmd_context);
			break;
		case FUNCTION_MODE_GET_DUT_BATTERY_LEVEL:
			SYS_LOG_INF("FUNCTION_MODE_GET_DUT_BATTERY_LEVEL\n");
			//_cmd_batt_level(cmd_context);				
			break;

        default :
			SYS_LOG_INF("Command 0x%08x not support!", cmd_context->cmd_id);
			break;
    }
}


