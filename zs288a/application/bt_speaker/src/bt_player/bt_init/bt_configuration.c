/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 */

#include <bt_manager.h>
#include <thread_timer.h>
#include <ctype.h>
#include <mem_manager.h>
#include <bt_manager_ble.h>
#include <stdlib.h>
#include <property_manager.h>
#include <audio_system.h>
#include <power_manager.h>
#include <audio_policy.h>
#include <app_manager.h>
#include <sys_manager.h>
#include <msg_manager.h>
#include "bt_player_private.h"
#include <zephyr/drivers/gpio.h>
#include <soc_atp.h>

#define CFG_BTC_DEBUG_LOG                 "BTC_DEBUG_LOG"
#define CFG_BTC_DEBUG_SIGNAL              "BTC_DEBUG_SIGNAL"
#define CFG_BTC_TEST_CORE	              "BT_TEST_CORE"
#define CFG_BTC_HOSC_CAPACITY             "BT_HOSC_CAPACITY"



int _bt_manager_parameters_setting_part1(void)
{
	int ret = 0;
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();
	bt_manager_feature_config_t *feature_config = bt_manager_get_feature_config();
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	memset(base_config->bt_device_name, 0, sizeof(base_config->bt_device_name));
	ret = property_get(CFG_BT_NAME, base_config->bt_device_name, sizeof(base_config->bt_device_name) - 1);
	if (ret < 0) {
		strcpy(base_config->bt_device_name, "Falcon_BR");
	}

	unsigned int uuid_low = 0;
	unsigned int uuid_high = 0;
	if (soc_atp_get_uuid(&uuid_low, &uuid_high) == 0){
		SYS_LOG_INF("uuid_low:%x,uuid_high:%x", uuid_low, uuid_high);
	}

	if (uuid_low == 0 || uuid_high == 0){
		base_config->bt_random_number = os_cycle_get_32();
	}else{
		base_config->bt_random_number = uuid_low;
	}
    SYS_LOG_INF("bt_random_number:%x", base_config->bt_random_number);

	base_config->bt_max_rf_tx_power = property_get_int(CFG_BT_RX_TXPOWER, base_config->bt_max_rf_tx_power);
	base_config->ble_rf_tx_power = property_get_int(CFG_BT_RX_TXPOWER_LE, 0xff);
	if (base_config->ble_rf_tx_power == 0xff){
		base_config->ble_rf_tx_power = base_config->bt_max_rf_tx_power;
	}

    SYS_LOG_INF("bt_max_rf_tx_power:%d dB,ble_rf_tx_power:%d dB",base_config->bt_max_rf_tx_power,base_config->ble_rf_tx_power);

    base_config->ad2p_bitpool = 0x35;

	base_config->btc_debug_log = property_get_int(CFG_BTC_DEBUG_LOG, base_config->btc_debug_log);
	base_config->btc_debug_signal = property_get_int(CFG_BTC_DEBUG_SIGNAL, base_config->btc_debug_signal);

    SYS_LOG_INF("vendor:%x,product:%x,version:%x\n",base_config->vendor_id,base_config->product_id,base_config->version_id);
    SYS_LOG_INF("btc log:%d,signal:%d\n",base_config->btc_debug_log,base_config->btc_debug_signal);

	int cfo_val = property_get_int(CFG_BTC_HOSC_CAPACITY, 0xffff);
	if (cfo_val != 0xffff) {
		base_config->default_hosc_capacity = cfo_val;
	}	
    SYS_LOG_INF("default_hosc_capacity:0x%x\n",base_config->default_hosc_capacity);
	
	uint8_t test_mode = 0;
	test_mode = property_get_int(CFG_BT_TEST_MODE, test_mode);
	if (test_mode == 4){
		base_config->fcc_test_mode = 1;
	}else if (test_mode == 5){
		base_config->srrc_test_mode = 1;
	}else if (test_mode == 6){
		base_config->ns_test_mode = 1;
	}else if (test_mode == 7){
		base_config->factory_test_mode = 1;
	}else if( test_mode > 0 && test_mode < 4){
		base_config->bqb_test_mode = test_mode;
	}
	SYS_LOG_INF("test mode:%d\n",test_mode);

	feature_config->sp_dual_phone = 1; //是否支持双手机设备连接，0表示不支持，1表示支持
	feature_config->sp_phone_takeover = 0; //是否支持手机抢占连接，0表示不支持，1表示支持

	feature_config->sp_exit_sniff_when_bis	= 1;
	feature_config->enter_sniff_time 		 = 5000;
	feature_config->sniff_interval			 = 500;
	feature_config->sp_avdtp_aac			 = 1; //是否支持AAC格式蓝牙推歌，0-表示不支持，1-表示支持
	feature_config->sp_hfp_codec_negotiation = 1; //是否启动 hfp codec negotiatuon 0-表示不启动；1-表示启动
    feature_config->max_pair_list_num = 8;       //最多保存已配对设备连接信息个数

	syscfg->btcall_vol = audio_system_get_stream_volume(AUDIO_STREAM_VOICE);
	syscfg->btmusic_vol = audio_system_get_stream_volume(AUDIO_STREAM_MUSIC);
	syscfg->leaudio_vol = audio_system_get_stream_volume(AUDIO_STREAM_LE_AUDIO_MUSIC);
	syscfg->btcall_max_vol = audio_policy_get_max_volume(AUDIO_STREAM_VOICE);
	syscfg->btmusic_max_vol = audio_policy_get_max_volume(AUDIO_STREAM_MUSIC);
	syscfg->leaudio_max_vol = audio_policy_get_max_volume(AUDIO_STREAM_LE_AUDIO_MUSIC);
	syscfg->btcall_min_vol = audio_policy_get_min_volume(AUDIO_STREAM_VOICE);
	syscfg->btmusic_min_vol = audio_policy_get_min_volume(AUDIO_STREAM_MUSIC);
	syscfg->leaudio_min_vol = audio_policy_get_min_volume(AUDIO_STREAM_LE_AUDIO_MUSIC);
#ifdef CONFIG_POWER
	syscfg->battery_capacity = power_manager_get_battery_capacity();
#endif
	return 0;
}

int _bt_manager_parameters_setting_part2(void)
{
    int ret = 0;
    bt_manager_pair_config_t *pair_config = bt_manager_get_pair_config();
    bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
    bt_manager_reconnect_config_t *reconnect_config = bt_manager_get_reconnect_config();
    bt_manager_tws_pawr_config_t * tws_pawr_config = bt_manager_get_tws_pawr_config();
	
	pair_config->default_state_discoverable = 1;
	pair_config->default_state_wait_connect_sec = 120;
	pair_config->pair_mode_duration_sec = 120;
	pair_config->disconnect_all_phones_when_enter_pair_mode = 0;
	pair_config->clear_paired_list_when_enter_pair_mode = 0;
	pair_config->clear_tws_When_key_clear_paired_list = 0;
	pair_config->enter_pair_mode_when_key_clear_paired_list = 1;
	pair_config->enter_pair_mode_when_paired_list_empty = 1;
	pair_config->bt_not_discoverable_when_connected = 0;


	sync_ctrl_config->a2dp_volume_sync_when_playing = 1;
	sync_ctrl_config->a2dp_origin_volume_sync_to_remote = 1;
	sync_ctrl_config->a2dp_origin_volume_sync_delay_ms = 3000;
	sync_ctrl_config->a2dp_playing_volume_sync_delay_ms = 3000;
		

	sync_ctrl_config->hfp_origin_volume_sync_to_remote = 1;
	sync_ctrl_config->hfp_origin_volume_sync_delay_ms = 1000;

	sync_ctrl_config->bt_music_default_volume = 10;
	sync_ctrl_config->bt_call_default_volume = 10;
	sync_ctrl_config->bt_music_default_volume_ex = 10;
	
	sync_ctrl_config->double_phone_preempt_playing = 0;
	sync_ctrl_config->stop_another_when_one_playing = 1;
	sync_ctrl_config->a2dp_status_stopped_delay_ms = 1500;


	reconnect_config->enable_auto_reconnect = 3;
	reconnect_config->reconnect_phone_timeout = 50;
	reconnect_config->reconnect_phone_interval = 10;
	reconnect_config->reconnect_phone_times_by_startup = 5;
	reconnect_config->reconnect_tws_timeout = 20;
	reconnect_config->reconnect_tws_interval = 10;
	reconnect_config->reconnect_tws_times_by_startup = 5;
	reconnect_config->reconnect_times_by_timeout = 30;
	reconnect_config->enter_pair_mode_when_startup_reconnect_fail = 0;
    
	reconnect_config->always_reconnect_last_device = 1; // 只回连最后一个设备，即使支持多设备,0:不启用,1：启用

    if(reconnect_config->reconnect_phone_interval <= reconnect_config->reconnect_phone_timeout){
        reconnect_config->reconnect_phone_interval = reconnect_config->reconnect_phone_timeout + 10;
	}
    if(reconnect_config->reconnect_tws_interval <= reconnect_config->reconnect_tws_timeout){
        reconnect_config->reconnect_tws_interval = reconnect_config->reconnect_tws_timeout + 10;
	}

	tws_pawr_config->pair_duration_sec = 120; // 组队模式持续时间 (秒), 	0 ~ 600, 设置为 0 时不限时间
	tws_pawr_config->pair_key_mode = 2;		// 按键组对模式, 1:单方按键组对模式, 2:双方按键组对模式

    return ret;
}

int bt_enter_bqb_test_mode(uint8_t mode)
{
	uint8_t  enter_bqb_test_mode_flag = mode; //0-disable test mode 1-DUT_TEST 2-LE_TEST 3-DUT_TEST&LE_TEST
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

    if (mode == 0)
    {
        enter_bqb_test_mode_flag = DUT_LE_TEST;
    }
    SYS_LOG_INF("enter_bqb_test_mode:%d",enter_bqb_test_mode_flag);

	sys_wakelock_lock(STANDBY_NORMAL);

	bt_manager_deinit();
	_bt_manager_parameters_setting_part1();	
	_bt_manager_parameters_setting_part2(); 
	base_config->bqb_test_mode = enter_bqb_test_mode_flag;

	bt_manager_init(bt_event_callback);

	return 0;
}


int bt_exit_bqb_test_mode(void)
{
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

    SYS_LOG_INF("%d",base_config->bqb_test_mode);

    if (base_config->bqb_test_mode == DISABLE_TEST)
    {    
        return 0;
    }

	struct app_msg  msg = {0};
	msg.type = MSG_REBOOT;
	msg.cmd = REBOOT_REASON_NORMAL;
	send_async_msg("main", &msg); 
	return 0;
}


int bt_enter_fcc_test_mode(void)
{
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

	sys_wakelock_lock(STANDBY_NORMAL);

	bt_manager_deinit();
	_bt_manager_parameters_setting_part1();	
	_bt_manager_parameters_setting_part2(); 
	base_config->fcc_test_mode = 1;

	bt_manager_init(bt_event_callback);

	return 0;
}


int bt_exit_fcc_test_mode(void)
{
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

    SYS_LOG_INF("%d",base_config->fcc_test_mode);

    if (!base_config->fcc_test_mode)
    {    
        return 0;
    }

	struct app_msg  msg = {0};
	msg.type = MSG_REBOOT;
	msg.cmd = REBOOT_REASON_NORMAL;
	send_async_msg("main", &msg); 
	return 0;
}


int bt_enter_srrc_test_mode(void)
{
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

	sys_wakelock_lock(STANDBY_NORMAL);

	bt_manager_deinit();
	_bt_manager_parameters_setting_part1();	
	_bt_manager_parameters_setting_part2(); 
	base_config->srrc_test_mode = 1;

	bt_manager_init(bt_event_callback);

	return 0;
}


int bt_exit_srrc_test_mode(void)
{
	bt_manager_base_config_t *base_config = bt_manager_get_base_config();

    SYS_LOG_INF("%d",base_config->srrc_test_mode);

    if (!base_config->srrc_test_mode)
    {    
        return 0;
    }

	struct app_msg  msg = {0};
	msg.type = MSG_REBOOT;
	msg.cmd = REBOOT_REASON_NORMAL;
	send_async_msg("main", &msg); 
	return 0;
}




