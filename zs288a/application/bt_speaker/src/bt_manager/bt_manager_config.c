/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager config.
*/
#define SYS_LOG_DOMAIN "bt manager"
#define SYS_LOG_LEVEL 4		/* 4, debug */
#include "bt_manager_internal.h"

#define BT_CLASE_OF_DEVICE  	0x240414	/* Rendering,Audio, Audio/Video, Wearable Headset Device, Loudspeake */
#define BT_DID_ACTIONS_COMPANY_ID		0x03E0
#define BT_DID_DEFAULT_COMPANY_ID		0xFFFF
#define BT_DID_PRODUCT_ID				0x0001
#define BT_DID_VERSION					0x0001
#define BT_DID_VENDOR_ID_SOURCE		    0x0001

static uint8_t default_pre_mac[3] = {0x50, 0xC0, 0xF0};


// SCAN 参数设置
struct bt_scan_parameter bt_manager_scan_params[BTSRV_SCAN_MODE_MAX] = {
	// { BTSRV_SCAN_MODE_DEFAULT_INQUIRY_PAGE, 0x12, 0x1000, 0,  0x12, 0x800, 0 },	
	{ BTSRV_SCAN_MODE_DEFAULT_INQUIRY_PAGE, 0x24, 0x1000,  1,  0x24, 0x800, 1 }, 
	{ BTSRV_SCAN_MODE_FAST_PAGE,			0x12, 0x1000,  0,  0x30, 0x180, 1 },
	{ BTSRV_SCAN_MODE_FAST_PAGE_EX, 		0x12, 0x1000,  0,  0x60, 0x200, 1 },
	{ BTSRV_SCAN_MODE_NORMAL_PAGE,			0x12, 0x1000,  0,  0x18, 0x380, 1 },
	{ BTSRV_SCAN_MODE_NORMAL_PAGE_S3,		0x12, 0x1000,  0,  0x12, 0x800, 1 },
	{ BTSRV_SCAN_MODE_NORMAL_PAGE_EX,		0x12, 0x1000,  0,  0x60, 0x500, 1 },
	{ BTSRV_SCAN_MODE_FAST_INQUIRY_PAGE,	0x60,  0x200,  1,  0x80, 0x480, 1 },
};




static bt_manager_base_config_t bt_manager_base_config = {
    .bt_device_name ={'B','T','X','\0'} ,  			 // 蓝牙设备名称
    .bt_address = {0x50,0xC0,0xF0,0x00,0x00,0x01},   // 蓝牙地址
    .bt_random_number = 0,							 // 蓝牙地址随机数: 如果值大于0, 则通过bt_random_number生成低 3 字节蓝牙地址 
	.bt_device_class = 	BT_CLASE_OF_DEVICE,  		 // 蓝牙设备类型

	.ble_address_type = 1,                           // BLE 地址类型, 0:public device address,1:static device address,2:Non-resolvable Private Address	

	.default_hosc_capacity = 0xFF,				     // 缺省频偏电容值 (pF), 0.0 ~ 24.0: 如果值不等于0xFF,则使用该频偏电容值

	.bt_max_rf_tx_power = 0xff, 					 // 蓝牙最大发射功率, 0 ~ 16 (0xff invalid)
	.ble_rf_tx_power = 0xff,						 // BLE 发射功率, 0 ~ 16 (0xff invalid)

#ifdef CONFIG_BT_A2DP_MAX_BITPOOL
	.ad2p_bitpool = CONFIG_BT_A2DP_MAX_BITPOOL,		 // A2DP Bitpool, 2 ~ 53
#else
	.ad2p_bitpool = 0x35,							 // A2DP Bitpool, 2 ~ 53
#endif

	.vendor_id =  BT_DID_ACTIONS_COMPANY_ID,		 // 厂商 ID
	.product_id = BT_DID_PRODUCT_ID, 				 // 产品 ID
	.version_id = BT_DID_VERSION, 					 // 版本 ID

    .btc_debug_log = 1,           // BTC LOG输出方式,  值为 0 表示关闭, 1 表示通过BTC UART 输出,2表示通过系统打印	 
    .btc_debug_signal = 0,        //BTC 调试信号, 值为0表示禁止，1表示使能   

	.bqb_test_mode = 0,		//0-disable test mode 1-DUT_TEST 2-LE_TEST 3-DUT_TEST&LE_TEST

	.fcc_test_mode = 0, //0-disable, 1-enter fcc test mode
 	.srrc_test_mode = 0, //0-disable, 1-enter srrc test mode
    .ns_test_mode = 0,      //0-disable, 1-enter Non-Signaling test mode
    .factory_test_mode = 0,      //0-disable, 1-enter factory test mode
};


static bt_manager_pair_config_t bt_manager_pair_config = {
    .default_state_discoverable  = 0, 		         // 默认状态可被搜索发现
    .disconnect_all_phones_when_enter_pair_mode = 0,  // 进入配对模式时断开所有已连接手机设备
    .clear_paired_list_when_enter_pair_mode = 0, 	 // 进入配对模式时清除配对列表
    .clear_tws_When_key_clear_paired_list = 0,		 // 按键清除配对列表同时清除 TWS 组对设备信息
    .enter_pair_mode_when_key_clear_paired_list = 1,  // 按键清除配对列表同时进入配对模式
    .enter_pair_mode_when_paired_list_empty = 1, 	 // 配对列表为空时开机进入配对模式
    .bt_not_discoverable_when_connected = 0, 		 // 蓝牙已连接后关闭可见性

    .default_state_wait_connect_sec= 0,			     // 默认状态等待配对连接 (秒), 0 ~ 600, 设置为 0 时不限时间
    .pair_mode_duration_sec= 180,					 // 配对模式持续时间 (秒), 	0 ~ 600, 设置为 0 时不限时间
};




static bt_manager_tws_pawr_config_t bt_manager_tws_pawr_config = {
    .pair_duration_sec = 0,					// 组队模式持续时间 (秒), 	0 ~ 600, 设置为 0 时不限时间
    .pair_key_mode = 2,		// 按键组对模式, 1:单方按键组对模式, 2:双方按键组对模式
};


static bt_manager_feature_config_t bt_manager_feature_config = {
    .sp_a2dp_cp = 0, 			  //是否支持A2DP内容保护，0-不支持，1-支持DTCP，2-支持SCMS-T
    .sp_avdtp_aac = 1,			  //是否支持AAC格式蓝牙推歌，0-表示不支持，1-表示支持
    .sp_avrcp_vol_syn = 1,         //是否支持AVRCP音量同步服务，0-表示不支持，1-表示支持

    .sp_hfp_vol_syn = 1,           //是否支持HFP音量同步服务，0-表示不支持，1-表示支持
    .sp_hfp_bat_report = 1,        //是否支持HFP电量上报服务，0-表示不支持，1-表示支持
    .sp_hfp_3way_call = 1,	        //是否支持三方通话,0-表示不支持，1-表示支持
    .sp_hfp_siri = 0,               //是否支持siri功能,0-表示不支持，1-表示支持
    .sp_hfp_codec_negotiation =1,  //是否启动 hfp codec negotiatuon 0-表示不启动；1-表示启动
    .sp_hfp_enable_nrec = 1,       	//是否HF端支持回音取消和噪声削弱 0-表示不支持;1-表示支持

    .sp_tws = 0,                   //是否支持tws功能，0-表示不支持，1-表示支持
    .sp_sniff_enable = 1,          //是否允许sniff功能，0-表示禁止; 1-表示使能

    .sp_dual_phone = 0, 		   //是否支持双手机设备连接，0表示不支持，1表示支持				
    .sp_phone_takeover = 0,        //是否支持手机抢占连接，0表示不支持，1表示支持

    .sp_linkkey_miss_reject = 1,   //回连时倘若手机取消配对了，则不弹出提示框并自动停止连接选项，0-默认行为;1-表示不弹出
    .sp_clear_linkkey = 0,          //是否支持清除配对列表同时清除 LINKKEY,0表示不支持，1表示支持
    .max_pair_list_num = 3,       //最多保存已配对设备连接信息个数
    
	.phone_controler_role = 0,     //0-Master, 1-Slave, 2-Do not care

	.sp_exit_sniff_when_bis = 1,   //BMS场景下，BR phone 禁止进入sniff
    .enter_sniff_time = 5000,         //闲置进入sniff的时间(ms)
    .sniff_interval = 500,           //sniff 周期(ms)
};
static bt_manager_sync_ctrl_config_t bt_manager_sync_ctrl_config = {
    /*音乐音量同步*/
    .a2dp_volume_sync_when_playing = 1,     // 只在播放状态下同步音量
    .a2dp_origin_volume_sync_to_remote = 1, // 初始音量同步至远端设备, (连接时同步)
    .a2dp_origin_volume_sync_delay_ms = 3000,    // 初始音量同步延迟时间 (毫秒), 2000 ~ 5000
    .a2dp_playing_volume_sync_delay_ms= 3000,   // 播放音量同步延迟时间 (毫秒), 1000 ~ 3000	

    // 通话音量同步
    .hfp_origin_volume_sync_to_remote = 1,  // 初始音量同步至远端设备, (开始通话时同步)
    .hfp_origin_volume_sync_delay_ms = 1000,      // 初始音量同步延迟时间 (毫秒), 1000 ~ 3000

    // 双手机播放控制
    .double_phone_preempt_playing = 0,  // 双手机抢占播放模式, (A手机为前台播放，B手机启动播放，B手机抢占为前台播放)
    .stop_another_when_one_playing = 1,	   // 开始播放时停止另一手机
    .a2dp_status_stopped_delay_ms = 1500,  // 停止播放状态延迟时间 (毫秒), 500 ~ 5000

    .bt_music_default_volume = 8,  // 蓝牙音乐默认音量, 0 ~ 16
    .bt_call_default_volume = 8,   // 蓝牙通话默认音量, 0 ~ 15
    .bt_music_default_volume_ex = 8,  // 蓝牙音乐默认音量 (用于不支持音量同步的设备), 0 ~ 16
};
static bt_manager_reconnect_config_t bt_manager_reconnect_config = {
    .enable_auto_reconnect = 3, //启用自动回连, 0:不启用,     1:开机自动回连,2:超时断开自动回连 ,       3:{1+2}

    .reconnect_phone_timeout = 50,     // 单次连接手机设备超时 (秒)
    .reconnect_phone_interval = 10,          // 重试回连手机设备间隔时间 (秒)
    .reconnect_phone_times_by_startup =5,  // 开机回连手机设备尝试次数,       0 ~ 100, 设置为 0 时不限次数
    .reconnect_tws_timeout = 20,             // 单次连接 TWS 设备超时 (秒)
    .reconnect_tws_interval = 10,            // 重试回连 TWS 设备间隔时间 (秒)
    .reconnect_tws_times_by_startup = 5,    // 开机回连 TWS 设备尝试次数,      0 ~ 100, 设置为 0 时不限次数
    .reconnect_times_by_timeout = 30,        // 超时断开回连尝试次数,           0 ~ 100, 设置为 0 时不限次数

    .enter_pair_mode_when_startup_reconnect_fail = 0,  // 开机回连失败时进入配对模式
    .always_reconnect_last_device = 1,      // 只回连最后一个设备，即使支持多设备,0:不启用,1：启用

    .tws_slave_disable_reconnect_phone = 0, //TWS SLAVE 禁止回连手机
};
	

static bt_manager_leaudio_config_t leaudio_config = {
    .leaudio_dir_adv_enable = 0,  //启用定向广播
    .br_mode_disable_leaudio = 0,   // 在经典蓝牙模式，是否断开LEAudio且禁止广播
	.force_active_dev_type_init = 0, //1:BR, 2:LEAUDIO

    .br_strategy_when_leaudio_mode = 0,   // 在LEAUDIO模式下,BR相关策略, 0 ~ 1, 0:不暂停BR,1:通过AVRCP PAUSE暂停BR
};


static bt_manager_system_config_t bt_manager_syscfg = {
	.btcall_vol = 8,
	.btmusic_vol = 8,
	.leaudio_vol = 8,
	.btcall_max_vol = 16,
	.btmusic_max_vol = 16,
	.leaudio_max_vol = 16,
	.btcall_min_vol = 2,
	.btmusic_min_vol = 0,
	.leaudio_min_vol = 0,
	.battery_capacity = 80,
};



bt_manager_base_config_t * bt_manager_get_base_config(void)
{
    bt_manager_base_config_t*  base_config = &bt_manager_base_config;

    return base_config;
}

bt_manager_pair_config_t * bt_manager_get_pair_config(void)
{
    bt_manager_pair_config_t*  pair_config = &bt_manager_pair_config;

    return pair_config;
}


bt_manager_tws_pawr_config_t * bt_manager_get_tws_pawr_config(void)
{
    bt_manager_tws_pawr_config_t*  tws_pawr_config = &bt_manager_tws_pawr_config;

    return tws_pawr_config;
}



bt_manager_reconnect_config_t * bt_manager_get_reconnect_config(void)
{
    bt_manager_reconnect_config_t*  reconnect_config = &bt_manager_reconnect_config;

    return reconnect_config;
}

bt_manager_feature_config_t * bt_manager_get_feature_config(void)
{
    bt_manager_feature_config_t*  feature_config = &bt_manager_feature_config;

    return feature_config;
}

bt_manager_sync_ctrl_config_t * bt_manager_get_sync_ctrl_config(void)
{
    return &bt_manager_sync_ctrl_config;
}


bt_manager_leaudio_config_t *bt_manager_get_leaudio_config(void)
{
    return &leaudio_config;
}

bt_manager_system_config_t* bt_manager_get_syscfg(void)
{
    return &bt_manager_syscfg;
}


void bt_manager_config_set_pre_bt_mac(uint8_t *mac)
{
	memcpy(mac, default_pre_mac, sizeof(default_pre_mac));
}

void bt_manager_updata_pre_bt_mac(uint8_t *mac)
{
	memcpy(default_pre_mac, mac, sizeof(default_pre_mac));
}

uint8_t bt_manager_config_connect_phone_num(void)
{
	uint8_t num;

	bt_manager_feature_config_t * cfg =  bt_manager_get_feature_config();

	if (cfg->sp_dual_phone) {
		num = 2;
	} else {
		num = 1;
	}

	if (cfg->sp_phone_takeover) {
		num++;
	}

	return num;
}

bool bt_manager_config_support_a2dp_aac(void)
{
	bt_manager_feature_config_t * cfg =  bt_manager_get_feature_config();

	if (cfg->sp_avdtp_aac){
		return true;
	}
	return false;
}

bool bt_manager_config_support_a2dp_ldac(void)
{
#ifdef CONFIG_BT_A2DP_LDAC
	return true;
#else
	return false;
#endif
}

int bt_manager_config_support_cp_scms_t(void)
{
	bt_manager_feature_config_t * cfg =  bt_manager_get_feature_config();
	if (cfg->sp_a2dp_cp == 2){
		return 1;
	}
	return 0;
}

bool bt_manager_config_support_battery_report(void)
{
	bt_manager_feature_config_t * cfg =  bt_manager_get_feature_config();
	if (cfg->sp_hfp_bat_report){
		return true;
	}
	return false;
}


uint16_t bt_manager_config_volume_sync_delay_ms(void)
{
	bt_manager_sync_ctrl_config_t* cfg =  bt_manager_get_sync_ctrl_config();
	if (cfg->a2dp_volume_sync_when_playing){
		return cfg->a2dp_playing_volume_sync_delay_ms;
	}else if (cfg->a2dp_origin_volume_sync_to_remote){
		return cfg->a2dp_origin_volume_sync_delay_ms;
	}else{
		return 3000;
	}
}

uint32_t bt_manager_config_bt_class(void)
{
	bt_manager_base_config_t* cfg =  bt_manager_get_base_config();
	return cfg->bt_device_class;
}

uint16_t *bt_manager_config_get_device_id(void)
{
	/*vendor id Source,default_vendor_id,product_id,version_id*/
	bt_manager_base_config_t* cfg =  bt_manager_get_base_config();
	static uint16_t device_id[4];
	device_id[0] = BT_DID_VENDOR_ID_SOURCE;
	device_id[1] = cfg->vendor_id;
	device_id[2] = cfg->product_id;
	device_id[3] = cfg->version_id;

	return (uint16_t *)device_id;
}



/* mac: High mac address in low address.
 * Return: 0: not use random address, other: use random address.
 */
uint8_t bt_manager_config_get_gen_mac_method(uint8_t *mac)
{
	bt_manager_base_config_t *cfg = bt_manager_get_base_config();
	uint8_t i;

	for (i = 0; i < 6; i++) {
		mac[i] = cfg->bt_address[5 - i];
	}
	return cfg->bt_random_number;
}

struct bt_scan_parameter* bt_manager_get_scan_param(uint8_t mode)
{
	return &bt_manager_scan_params[mode];
}


