/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager connect.
 */
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"

static bool halted_phone = false;

static int check_profiles(paired_dev_info_t* pdevinfo)
{
	uint8_t profile = 0;

	if (!pdevinfo){
		return 0;
	}
	
	if (pdevinfo->a2dp){
		profile |= BT_MANAGER_PROFILE_A2DP;
	}

	if (pdevinfo->avrcp){
		profile |= BT_MANAGER_PROFILE_AVRCP;
	}

	if (pdevinfo->hfp){
		profile |= BT_MANAGER_PROFILE_HFP;
	}

	if (pdevinfo->hfp_first){
		profile |= BT_MANAGER_PROFILE_HFP_FIRST;
	}
	return profile;
}

int bt_manager_dev_found_in_paired_list(bd_address_t *addr)
{
	int cnt, i;
	bt_phone_paired_info_t phone_paired_info; 
	uint8_t profile = 0;
		
	cnt =  bt_manager_get_phone_paired_info(&phone_paired_info);
		
	for (i = 0; i < phone_paired_info.dev_num; i++) {
		if (memcmp(&(phone_paired_info.dev[i].addr), addr, sizeof(bd_address_t)) == 0)
		{
			profile = check_profiles(&(phone_paired_info.dev[i]));
			break;
		}
	}
	return profile;
}



bool bt_manager_startup_reconnect(void)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_pair_config_t * cfg_pair = bt_manager_get_pair_config();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	bt_manager_reconnect_config_t *cfg_reconnect = bt_manager_get_reconnect_config();
	uint8_t phone_num;
	uint8_t i;
	uint8_t phone_cnt = 0;
	int cnt = 0;
	bt_phone_paired_info_t phone_paired_info; 
	uint8_t profile = 0;	
    
	phone_cnt = 0;
	phone_num = bt_manager_config_connect_phone_num();

	if (cfg_feature->sp_phone_takeover) {
		if (phone_num > 0)
			  phone_num--;
	}
	SYS_LOG_INF("s3:%d %d\n",phone_num,cfg_reconnect->enable_auto_reconnect);
	
	cnt =  bt_manager_get_phone_paired_info(&phone_paired_info);

	if(cnt > 0 && (cfg_reconnect->enable_auto_reconnect & (1 << 0)) != 0){
		for (i = 0; i < phone_paired_info.dev_num; i++) {

			profile = check_profiles(&(phone_paired_info.dev[i]));
		
			if (profile) {
				if (phone_cnt == phone_num){
					break;
				}

				if ((phone_num > 1) && (cfg_reconnect->always_reconnect_last_device) && (phone_cnt == 1)) {
					break;
				}
		
				bt_manager->auto_reconnect_startup = 1;
				auto_reconnect_phone_dev(&phone_paired_info.dev[i].addr, profile, AUTO_RECONNECT_BY_STARTUP);
				phone_cnt++;
			}
		}
	}

	if((phone_cnt == 0) && (cfg_pair->enter_pair_mode_when_paired_list_empty)){
		if(cfg_pair->clear_paired_list_when_enter_pair_mode){
			auto_reconnect_clear_list(BTSRV_BR_CONN_DEVICE_PHONE);
		}
		bt_manager->pair_mode_state = BT_PAIR_MODE_START_PAIR;
		bt_manager->enter_pair_mode_state_update = true;
		bt_manager_enter_pair_mode_ex();
	}
	return true;
}


int bt_manager_br_start_reconnect(void)
{
	if (!bt_manager_is_ready()){
        return 0;
	}

    if (bt_manager_is_pair_mode()){
        return 0;
    }

    bt_manager_startup_reconnect();

	return 0;
}

int bt_manager_br_stop_reconnect(void)
{
	if (auto_reconnect_is_runing()) {
		auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
	}

    if (bt_manager_is_pair_mode()){
	//	bt_manager_br_stop_pair();
    }

	return 0;
}




int bt_manager_reconnect_phone(bd_address_t *addr)
{
	uint8_t phone_num;
	int cnt, i, phone_cnt;
	bt_phone_paired_info_t phone_paired_info; 
	uint8_t profile = 0;

	if (addr){
		SYS_LOG_INF("addr:%x:%x:%x:%x:%x:%x",addr->val[5],addr->val[4],addr->val[3],
			addr->val[2],addr->val[1],addr->val[0]);
		
		profile = bt_manager_dev_found_in_paired_list(addr);
		auto_reconnect_phone_dev(addr, profile, AUTO_RECONNECT_BY_STARTUP);
		return 0;
	}

	phone_cnt = 0;
	phone_num = bt_manager_config_connect_phone_num();
	cnt =  bt_manager_get_phone_paired_info(&phone_paired_info);

	for (i = 0; i < phone_paired_info.dev_num; i++) {		
		profile = check_profiles(&(phone_paired_info.dev[i]));
		if (profile) {
			if (phone_cnt == phone_num){
				break;
			}
	
			auto_reconnect_phone_dev(&phone_paired_info.dev[i].addr, profile, AUTO_RECONNECT_BY_STARTUP);
			phone_cnt++;
		}
	}

	return 0;
}



void bt_manager_reconnect_by_disconnected(bd_address_t* addr, uint8_t reason)
{
	bt_manager_reconnect_config_t *cfg_reconnect = bt_manager_get_reconnect_config();

	SYS_LOG_INF("reason 0x%x", reason);

	if(!bt_manager_is_ready())
		return;

    if(reason != BT_HCI_ERR_REMOTE_POWER_OFF
        && reason != BT_HCI_ERR_LOCALHOST_TERM_CONN
        && reason != BT_HCI_ERR_REMOTE_USER_TERM_CONN
        && reason != BT_HCI_ERR_CONN_ALREADY_EXISTS){

        if ((reason == BT_HCI_ERR_CONN_TIMEOUT
			|| reason == BT_HCI_ERR_LL_RESP_TIMEOUT)
		    && ((cfg_reconnect->enable_auto_reconnect & (1 << 1)) == 0)){
		    return;
		}

		uint8_t profile = bt_manager_dev_found_in_paired_list(addr);
		auto_reconnect_phone_dev(addr, profile, AUTO_RECONNECT_BY_TIMEOUT);
    }
}


static void bt_manager_reconnect_halt_phone(void)
{
	uint8_t phone_num;
	int i;
	
	bd_address_t * addr = bt_manager_get_halt_phone(&phone_num);
	phone_num = (phone_num > BT_TRY_AUTOCONN_DEV) ? BT_TRY_AUTOCONN_DEV : phone_num;
	
	for(i = 0; i < phone_num;i++){
		bt_manager_reconnect_phone(&addr[i]);
	}
}


void bt_manager_record_halt_phone(void)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	uint8_t i;

	memset(bt_manager->halt_addr, 0, sizeof(bt_manager->halt_addr));
	bt_manager->halt_dev_num = 0;
	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used && !bt_manager->dev[i].is_tws && bt_manager->dev[i].hdl
			&& (bt_manager->dev[i].a2dp_connected || bt_manager->dev[i].hfp_connected)) {
			memcpy(&bt_manager->halt_addr[bt_manager->halt_dev_num], &bt_manager->dev[i].addr, sizeof(bd_address_t));
			bt_manager->dev[i].halt_phone = 1;
			bt_manager->dev[i].need_resume_play = bt_manager->dev[i].a2dp_status_playing;
			bt_manager->halt_dev_num++;
		}
	}
}

void *bt_manager_get_halt_phone(uint8_t *halt_cnt)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	*halt_cnt = bt_manager->halt_dev_num;
	return bt_manager->halt_addr;
}


int bt_manager_br_halt_phone(void)
{
    bt_manager_br_set_visual(1,0,0);
	auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
	bt_manager_record_halt_phone();
	btif_br_disconnect_by_type(BTSRV_BR_CONN_DEVICE_PHONE);
	halted_phone = true;
	SYS_LOG_INF("");
	return 0;
}

int bt_manager_br_resume_phone(void)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	if(halted_phone) {
		bt_manager_br_set_visual(0,0,0);
		bt_manager_reconnect_halt_phone();
		memset(bt_manager->halt_addr, 0, sizeof(bt_manager->halt_addr));
		bt_manager->halt_dev_num = 0;
		halted_phone = false;
		SYS_LOG_INF("");
	}
	return 0;	
}

void bt_manager_br_set_visual(bool enable,bool discoverable, bool connectable)
{
	uint8_t  return_scan_mode = 0;
	struct bt_scan_parameter* scan_param ;
	btsrv_br_conn_scan_param_t param;

	check_br_connectable_and_discoverable(NULL, NULL, &return_scan_mode);

	scan_param = bt_manager_get_scan_param(return_scan_mode);
	
	param.inquiry_scan_type = scan_param->inquiry_scan_type;
	param.inquiry_scan_interval = scan_param->inquiry_scan_interval;
	param.inquiry_scan_window = scan_param->inquiry_scan_window;
	param.page_scan_type = scan_param->page_scan_type;
	param.page_scan_interval = scan_param->page_scan_interval;
	param.page_scan_window = scan_param->page_scan_window;

	bt_gap_scan_t scan = 0;
	if (enable) {
		scan |= discoverable ? BT_GAP_SCAN_INQUIRY : 0;
		scan |= connectable ? BT_GAP_SCAN_PAGE : 0;
	}
	SYS_LOG_INF("update scan mode: %d", scan);
	bt_manager_scan_set(scan, &param);
}

int bt_manager_br_disconnect_all_phones(void)
{
	int time_out = 0;

	btif_br_disconnect_by_type(BTSRV_BR_CONN_DEVICE_PHONE);

	while (btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_ALL) && time_out++ < 500) {
		os_sleep(10);
	}
	return 0;
}

void bt_manager_profile_disconnected_delay_proc(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_dev_info_t *dev_info = (bt_manager_dev_info_t*)param;

	/* if main profiles disconnected, but ACL not disconnected yet, will force disconnect
	 */
    if (!dev_info->hfp_connected &&
        !dev_info->a2dp_connected &&
        !dev_info->spp_connected)
    {
        SYS_LOG_INF("");
        dev_info->force_disconnect_by_remote = true;
        btif_br_disconnect(dev_info->hdl);
    }
}
