 /*
  * Copyright (c) 2019 Actions Semi Co., Inc.
  *
  * SPDX-License-Identifier: Apache-2.0
  */
 
/**
 * @file
 * @brief bt inquiry/page scan enable manager.
 *   this is manager device discoverable/connectable.
 */

#define SYS_LOG_DOMAIN "autoconn"
#include "bt_manager_internal.h"


int32_t check_br_connectable_and_discoverable(uint8_t*           return_connectable, 
	uint8_t* return_discoverable, uint8_t* return_scan_mode )
{
	bt_manager_pair_config_t *cfg_pair = bt_manager_get_pair_config();
	bool reconnect_phone;
	uint8_t exp_discoverable = 0;
	uint8_t exp_connectable = 0;
	uint8_t max_device_num;
    uint8_t exp_scan_mode = BTSRV_SCAN_MODE_DEFAULT_INQUIRY_PAGE;
	uint8_t connected_dev;
	uint32_t link_status;
	bool tws_pawr_connected = false;
	uint8_t tws_pawr_role = TWS_PAWR_ROLE_NONE;
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();


	link_status = bt_manager_br_get_link_status();
	reconnect_phone = auto_reconnect_is_phone_connecting();

	connected_dev = btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_PHONE);
    max_device_num = bt_manager_config_connect_phone_num();


#ifdef CONFIG_BT_PAWR
	tws_pawr_connected = bt_manager_tws_pawr_is_connected();
	if (tws_pawr_connected){
		tws_pawr_role = bt_manager_tws_pawr_get_role();
	}
#endif

	if ((connected_dev == 1)&&(max_device_num == 2)&& 
		(bt_manager_audio_le_audio_is_connected() || tws_pawr_connected || bt_manager_in_auracast())){
		SYS_LOG_INF("Both LEA and BR are connected");
		connected_dev = 2;
	}

    if (connected_dev >= max_device_num){
		exp_discoverable = 0;
	} else if (auto_reconnect_is_pending()) {
		exp_discoverable = 0;
	} else if (tws_pawr_role == TWS_PAWR_ROLE_SECONDARY){
		exp_discoverable = 0;
	}else if(link_status & BT_LINK_STATUS_PAIR_MODE){
		if((connected_dev == 0) 
			|| ((a2dp_dev && !a2dp_dev->a2dp_status_playing)
			&& !bt_manager_hfp_is_audio_connected())){
			exp_scan_mode = BTSRV_SCAN_MODE_FAST_INQUIRY_PAGE;
		}else if(bt_manager_hfp_is_audio_connected()){
			exp_scan_mode = BTSRV_SCAN_MODE_NORMAL_PAGE_EX;
		}else{
			exp_scan_mode = BTSRV_SCAN_MODE_NORMAL_PAGE;
        }
		exp_discoverable = 1;
	}else if(link_status & BT_LINK_STATUS_RECONNECT){
        if(auto_reconnect_is_phone_first_reconnect()== true){
            exp_discoverable = 0;
        }else{
            exp_discoverable = 1;
        }
    }
	else if(link_status & BT_LINK_STATUS_WAIT_CONNECT){
        if(cfg_pair->default_state_discoverable){
            exp_discoverable = 1;
        }
        else{
            exp_discoverable = 0;
        }
	}else if(cfg_pair->default_state_discoverable 
		&& (cfg_pair->default_state_wait_connect_sec == 0)){
		if((connected_dev > 0) 
			&& (cfg_pair->bt_not_discoverable_when_connected)){
			exp_discoverable = 0;
		}else{
            exp_discoverable = 1;
		}
	}
	else{
		exp_discoverable = 0;
	}

    //connected_dev = btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_ALL);
    //max_device_num = CONFIG_SUPPORT_DEV_NUM;

    if(connected_dev >= max_device_num){
		exp_connectable = 0;
	}else if (auto_reconnect_is_pending()) {
	    exp_connectable = 0;
	} else if (tws_pawr_role == TWS_PAWR_ROLE_SECONDARY){
		exp_connectable = 0;
	}else if(link_status & BT_LINK_STATUS_PAIR_MODE){
		exp_connectable = 1;
	}else if(link_status & BT_LINK_STATUS_RECONNECT){
		exp_connectable = 1;
	}
	else if(link_status & BT_LINK_STATUS_WAIT_CONNECT){
		exp_connectable = 1;
	}
	else {
		exp_connectable = 1;
	}

	//TODO:
    //exp_scan_mode = BTSRV_SCAN_MODE_DEFAULT_INQUIRY_PAGE;

	if (return_connectable){
		*return_connectable = exp_connectable;
	}

	if (return_discoverable){
		*return_discoverable = exp_discoverable;
	}

	if (return_scan_mode){
		*return_scan_mode = exp_scan_mode;
	}

	SYS_LOG_INF("disc:%d conn:%d scan:%d state:%x",
		exp_discoverable,exp_connectable,exp_scan_mode, link_status);
		
	return 0;
}

typedef struct {
	btsrv_br_conn_scan_param_t param;
	bt_gap_scan_t cur_scan;
	bt_gap_scan_t except_scan;
} bt_manager_scan_context_t;

static bt_manager_scan_context_t s_bt_manager_scan_ctx = {0};

void bt_manager_scan_update(bt_gap_scan_t scan)
{
	SYS_LOG_INF("Scan: %d, cur: %d, exp: %d",scan, s_bt_manager_scan_ctx.cur_scan, s_bt_manager_scan_ctx.except_scan);
	s_bt_manager_scan_ctx.cur_scan = scan;
	if (s_bt_manager_scan_ctx.cur_scan == s_bt_manager_scan_ctx.except_scan) {
		return;
	}
	if (s_bt_manager_scan_ctx.cur_scan == BT_GAP_SCAN_DISABLED) {
		btif_br_conn_scan_enable(s_bt_manager_scan_ctx.except_scan, &s_bt_manager_scan_ctx.param);
	} else {
		btif_br_conn_scan_enable(BT_GAP_SCAN_DISABLED, NULL);
	}
}

void bt_manager_scan_set(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param)
{
	SYS_LOG_INF("Scan: %d, cur: %d",scan, s_bt_manager_scan_ctx.cur_scan);

	s_bt_manager_scan_ctx.except_scan = scan;
	if (scan == s_bt_manager_scan_ctx.cur_scan) {
		return;
	}
	if (param) {
		memcpy(&s_bt_manager_scan_ctx.param, param, sizeof(btsrv_br_conn_scan_param_t));
	}
	bt_manager_scan_update(s_bt_manager_scan_ctx.cur_scan);
}

void bt_manager_update_scan_mode(void)
{
	uint8_t  return_connectable = 0;
	uint8_t  return_discoverable = 0; 
	uint8_t  return_scan_mode = 0;
	struct bt_scan_parameter* scan_param;
	btsrv_br_conn_scan_param_t param;

	check_br_connectable_and_discoverable(&return_connectable, &return_discoverable, &return_scan_mode);

	scan_param = bt_manager_get_scan_param(return_scan_mode);
	
	param.inquiry_scan_type = scan_param->inquiry_scan_type;
	param.inquiry_scan_interval = scan_param->inquiry_scan_interval;
	param.inquiry_scan_window = scan_param->inquiry_scan_window;
	param.page_scan_type = scan_param->page_scan_type;
	param.page_scan_interval = scan_param->page_scan_interval;
	param.page_scan_window = scan_param->page_scan_window;

	bt_gap_scan_t scan = 0;
	scan |= return_connectable ? BT_GAP_SCAN_PAGE : 0;
	scan |= return_discoverable ? BT_GAP_SCAN_INQUIRY : 0;
	SYS_LOG_INF("update scan mode: %d", scan);
	bt_manager_scan_set(scan, &param);
}
