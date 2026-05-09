/*
 * Copyright (c) 2021 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager config.
*/

#ifndef __BT_MANAGER_CONFIG_H__
#define __BT_MANAGER_CONFIG_H__

// 蓝牙设备基本配置
/**
 * @brief Bluetooth Core Configuration Structure
 * 
 * Contains fundamental parameters for Bluetooth subsystem initialization and
 * hardware control. Configure before calling bt_manager_init().
 *
 * @usage Example - LE BQB Cetification mode configuration:
 * bt_manager_base_config_t config = {
 *     .bt_device_name = "ActionsBr",
 *     .bt_address = {0xAA, 0xBB, 0xCC, 0x00, 0x01, 0x02},
 *     .bt_max_rf_tx_power = 10,      // +10dBm
 *     .ad2p_bitpool = 53,            // Highest quality
 *     .bqb_test_mode = DUT_LE_TEST   // Enable BQB certification
 * };
 *
 * @note Critical configuration order:
 * 1. Set before any Bluetooth operations
 * 2. Modified via bt_manager_get_base_config()
 */
typedef struct 
{
    /** UTF-8 device name (max 32 chars + null) */
    unsigned char   bt_device_name[33];     // 蓝牙设备名称
 
    /** 
    * Bluetooth public address (6 bytes)
    * @note Little-endian format: [0]=LSB, [5]=MSB
    */
    unsigned char   bt_address[6];          // 蓝牙地址

    /** 
     * Address generation seed (0=use burned address)
     * When >0: Generates address using (burned_oui | random_number)
     */    
    unsigned int    bt_random_number;       // 蓝牙地址随机数: 如果值大于0, 则通过该随机数生成低 3 字节蓝牙地址
    /** Class of Device identifier (24-bit) */
    unsigned int    bt_device_class;        // 蓝牙设备类型
    /** 
     * BLE address type: 
     * 0=Public, 1=Static Random, 2=Private Resolvable
     */
    unsigned char   ble_address_type;       // BLE 地址类型, 0:public device address,1:static device address,2:Non-resolvable Private Address

    /** 
     * Frequency calibration capacitor (0xFF=use default)
     * Range: 0-24pF
     */
    unsigned char   default_hosc_capacity;  // 缺省频偏电容值 (pF), 0.0 ~ 24.0: 如果值不等于0xFF,则使用该频偏电容值

    // RF Power Settings
    unsigned char   bt_max_rf_tx_power;     // 蓝牙最大发射功率, 0 ~ 16
    unsigned char   ble_rf_tx_power;        // BLE 发射功率, 0 ~ 16
 
    /** A2DP audio quality (2-53, higher=better quality) */
    unsigned char   ad2p_bitpool;           // A2DP Bitpool, 2 ~ 53

    // Device Identification
    unsigned short  vendor_id;              // 厂商 ID
    unsigned short  product_id;             // 产品 ID
    unsigned short  version_id;             // 版本 ID

    unsigned char  btc_debug_log;           // BTC LOG输出方式,  值为 0 表示关闭, 1 表示通过BTC UART 输出,2表示通过系统打印	 
    unsigned char  btc_debug_signal;        //BTC 调试信号, 值为0表示禁止，1表示使能   

    /** Certification mode flags */
    unsigned char  bqb_test_mode : 2;       //0-disable test mode 1-DUT_TEST 2-LE_TEST 3-DUT_TEST&LE_TEST
    unsigned char  fcc_test_mode : 1;       //0-disable, 1-enter fcc test mode
    unsigned char  srrc_test_mode : 1;      //0-disable, 1-enter srrc test mode
    unsigned char  ns_test_mode : 1;      //0-disable, 1-enter Non-Signaling test mode
    unsigned char  factory_test_mode : 1;      //0-disable, 1-enter Factory test mode
} bt_manager_base_config_t;


//蓝牙功能配置
typedef enum
{
	DISABLE_TEST = 0,	/* 0: Bluetooth normal run, not enter BQB */
	DUT_TEST = 1,		/* 1: BR BQB test  */
	LE_TEST = 2,		/* 2: BLE only BQB test */
	DUT_LE_TEST =3, 	/* 3: BR/BLE dual BQB test */
} bqb_test_mode_e;


/**
 * @brief Bluetooth Feature Configuration Structure
 * 
 * Controls enablement of advanced Bluetooth profiles.
 * Configure before bt_manager_init() for runtime customization.
 *
 * @usage Example - Enable premium audio features:
 * bt_manager_feature_config_t config = {
 *     .sp_avdtp_aac = 1,          // Enable AAC support
 *     .sp_avrcp_vol_syn = 1,      // Sync volume with phones
 *     .sp_hfp_enable_nrec = 1,    // Enable noise reduction
 *     .enter_sniff_time = 30000,  // Enter sniff after 30s idle
 * };
 *
 * @note Configuration rules:
 * 1. Modified via bt_manager_get_feature_config()
 * 2. Features require corresponding Kconfig enables
 */
typedef struct
{
    // Audio Profile Support
    unsigned short sp_a2dp_cp: 2;               //是否支持A2DP内容保护，0-不支持，1-支持DTCP，2-支持SCMS-T
    unsigned short sp_avdtp_aac: 1;             //是否支持AAC格式蓝牙推歌，0-表示不支持，1-表示支持
    unsigned short sp_avrcp_vol_syn: 1;         //是否支持AVRCP音量同步服务，0-表示不支持，1-表示支持

     // Hands-Free Profile
    unsigned short sp_hfp_vol_syn: 1;           //是否支持HFP音量同步服务，0-表示不支持，1-表示支持
    unsigned short sp_hfp_bat_report: 1;        //是否支持HFP电量上报服务，0-表示不支持，1-表示支持
    unsigned short sp_hfp_3way_call: 1;	        //是否支持三方通话,0-表示不支持，1-表示支持
    unsigned short sp_hfp_siri: 1;              //是否支持siri功能,0-表示不支持，1-表示支持
    unsigned short sp_hfp_codec_negotiation :1; //是否启动 hfp codec negotiation 0-表示不启动；1-表示启动
    unsigned short sp_hfp_enable_nrec:1;       	//是否HF端支持回音取消和噪声削弱 0-表示不支持;1-表示支持

    // Advanced Features, be unsupported by zs288x
    unsigned short sp_tws: 1;                   //是否支持snoop tws功能，0-表示不支持，1-表示支持

    unsigned char sp_sniff_enable: 1;           //是否允许sniff功能，0-表示禁止; 1-表示使能
    unsigned char sp_dual_phone: 1;             //是否支持双手机设备连接，0表示不支持，1表示支持				
    unsigned char sp_phone_takeover: 1;         //是否支持手机抢占连接，0表示不支持，1表示支持
    unsigned char sp_linkkey_miss_reject: 1;    //回连时倘若手机取消配对了，则不弹出提示框并自动停止连接选项，0-默认行为;1-表示不弹出
    unsigned char sp_clear_linkkey:1;           //是否支持清除配对列表同时清除 LINKKEY,0表示不支持，1表示支持

    unsigned char  max_pair_list_num: 4;        //最多保存已配对设备连接信息个数

    unsigned char  phone_controler_role : 1;    //0-Master, 1-Slave, 2-Do not care

    unsigned char  sp_exit_sniff_when_bis:1;    /*BMS场景下，BR phone 禁止进入sniff*/

    unsigned short enter_sniff_time;         //闲置进入sniff的时间(ms)
    unsigned short sniff_interval;           //sniff 周期(ms)
} bt_manager_feature_config_t; 

/**
 * @brief Bluetooth Pairing Mode Configuration
 * 
 * Controls pairing mode behaviors and device visibility policies.
 * Configure before bt_manager_init() for persistent settings.
 *
 * @usage Example:
 * bt_manager_pair_config_t config = {
 *     .enter_pair_mode_when_paired_list_empty = 1, // Auto-pair if no devices
 *     .pair_mode_duration_sec = 180,             // 3-minute pairing window
 *     .bt_not_discoverable_when_connected = 1    // Hide when connected
 * };
 *
 * @note Configuration rules:
 * 1. Modified via bt_manager_get_pair_config()
 */
typedef struct
{
    unsigned char	default_state_discoverable :1; 		     // 默认状态可被搜索发现
    unsigned char	disconnect_all_phones_when_enter_pair_mode :1;  // 进入配对模式时断开所有已连接手机设备
    unsigned char	clear_paired_list_when_enter_pair_mode :1; 	 // 进入配对模式时清除配对列表
    unsigned char	clear_tws_When_key_clear_paired_list :1;		 // 按键清除配对列表同时清除 TWS 组对设备信息
    unsigned char	enter_pair_mode_when_key_clear_paired_list :1;  // 按键清除配对列表同时进入配对模式
    unsigned char	enter_pair_mode_when_paired_list_empty :1; 	 // 配对列表为空时开机进入配对模式
    unsigned char	bt_not_discoverable_when_connected :1; 		 // 蓝牙已连接后关闭可见性

    unsigned short	default_state_wait_connect_sec; 			 // 默认状态等待配对连接 (秒), 0 ~ 600, 设置为 0 时不限时间
    unsigned short	pair_mode_duration_sec; 					 // 配对模式持续时间 (秒), 	0 ~ 600, 设置为 0 时不限时间
}bt_manager_pair_config_t;



/**
 * @brief TWS PAwR Pairing Configuration
 * 
 * Controls True Wireless Stereo pairing parameters using Bluetooth LE Periodic
 * Advertising with Responses (PAwR) technology.
 *
 * @usage Example - Museum guide TWS setup:
 * bt_manager_tws_pawr_config_t config = {
 *     .pair_duration_sec = 180,  // 3-minute pairing window
 *     .pair_key_mode = 2         // Both devices press pairing key
 * };
 *
 * @note Configuration rules:
 * 1. Applies only to PAwR-based TWS implementations
 * 2. Modified via bt_manager_get_tws_pawr_config()
 * 3. Must be set before bt_manager_init()
 */
typedef struct
{
    /** 
     * Pairing mode duration in seconds (0=no timeout)
     * Range: 0-600 (10 minutes max)
     */    
    unsigned short	pair_duration_sec;	// 组队模式持续时间 (秒), 	0 ~ 600, 设置为 0 时不限时间

    /** 
     * Pairing trigger mode:
     * 1 = Single-device key press (anyone only)
     * 2 = Dual-device key press (both earbuds)
     */    
    unsigned char	pair_key_mode;		// 按键组对模式, 1:单方按键组对模式, 2:双方按键组对模式
}bt_manager_tws_pawr_config_t;



/**
 * @brief Audio Synchronization & Playback Control Configuration
 * 
 * Manages volume synchronization policies and media playback coordination
 * between connected devices. Configure before bt_manager_init().
 *
 * @note Configuration rules:
 * 1. Volume ranges: Music (0-16), Calls (0-15)
 * 2. Modified via bt_manager_get_sync_ctrl_config()
 */
typedef struct
{
    /*音乐音量同步*/
    unsigned char   a2dp_volume_sync_when_playing:1;     // 只在播放状态下同步音量
    unsigned char   a2dp_origin_volume_sync_to_remote:1; // 初始音量同步至远端设备, (连接时同步)
    unsigned short  a2dp_origin_volume_sync_delay_ms;    // 初始音量同步延迟时间 (毫秒), 2000 ~ 5000
    unsigned short  a2dp_playing_volume_sync_delay_ms;   // 播放音量同步延迟时间 (毫秒), 1000 ~ 3000	

    // 通话音量同步
    unsigned char	hfp_origin_volume_sync_to_remote :1;  // 初始音量同步至远端设备, (开始通话时同步)
    unsigned short	hfp_origin_volume_sync_delay_ms;      // 初始音量同步延迟时间 (毫秒), 1000 ~ 3000

    // 双手机播放控制
	unsigned char   double_phone_preempt_playing :1;     // 双手机抢占播放模式, (A手机为前台播放，B手机启动播放，B手机抢占为前台播放)
    unsigned char	stop_another_when_one_playing :1;	 // 开始播放时停止另一手机(给另一手机发暂停命令)
    unsigned short	a2dp_status_stopped_delay_ms;	     // 停止播放状态延迟时间 (毫秒), 500 ~ 5000

    unsigned char  bt_music_default_volume;  // 蓝牙音乐默认音量, 0 ~ 16
    unsigned char  bt_call_default_volume;   // 蓝牙通话默认音量, 0 ~ 15
    unsigned char  bt_music_default_volume_ex;  // 蓝牙音乐默认音量 (用于不支持音量同步的设备), 0 ~ 16
}bt_manager_sync_ctrl_config_t;


/**
 * @brief Bluetooth Auto-Reconnect Configuration
 * 
 * Controls policies for automatic reconnection to previously paired devices
 * after unexpected disconnections. 
 * Configure before bt_manager_init().
 *
 * @note Configuration rules:
 * 1. Modified via bt_manager_get_reconnect_config()
 */
typedef struct  
{
    unsigned char enable_auto_reconnect: 2; //启用自动回连, 0:不启用,1:开机自动回连,2:超时断开自动回连 ,       3:{1+2}

    unsigned char reconnect_phone_timeout;     // 单次连接手机设备超时 (秒)
    unsigned char reconnect_phone_interval;          // 重试回连手机设备间隔时间 (秒)
    unsigned char reconnect_phone_times_by_startup;  // 开机回连手机设备尝试次数,       0 ~ 100, 设置为 0 时不限次数

    // TWS Parameters (Currently unused)
    unsigned char reconnect_tws_timeout;             // 单次连接 TWS 设备超时 (秒)
    unsigned char reconnect_tws_interval;            // 重试回连 TWS 设备间隔时间 (秒)
    unsigned char reconnect_tws_times_by_startup;    // 开机回连 TWS 设备尝试次数,      0 ~ 100, 设置为 0 时不限次数

    unsigned char reconnect_times_by_timeout;        // 超时断开回连尝试次数,           0 ~ 100, 设置为 0 时不限次数

    unsigned char enter_pair_mode_when_startup_reconnect_fail;  // 开机回连失败时进入配对模式
    unsigned char always_reconnect_last_device;      // 只回连最后一个设备，即使支持多设备,0:不启用,1：启用

    // TWS Parameters (Currently unused)
    unsigned char tws_slave_disable_reconnect_phone: 1; //TWS SLAVE 禁止回连手机
} bt_manager_reconnect_config_t;


typedef struct
{
    /** 
     * Enable directional advertising for LE Audio 
     * 0=Disable, 1=Enable (reduces discovery range)
     */    
    unsigned char  leaudio_dir_adv_enable:1;  //启用定向广播

    /** 
     * Disconnect LE Audio when entering BR mode 
     * 0=Allow coexistence, 1=Disconnect LE Audio in BR mode
     */
    unsigned char  br_mode_disable_leaudio:1;   // 在经典蓝牙模式，是否断开LEAudio且禁止广播

    /** 
     * Initial active protocol (1=Force BR, 2=Force LE Audio)
     * 0=Automatic selection based on connections
     */    
	unsigned char  force_active_dev_type_init; //1:BR, 2:LEAUDIO

    /** 
     * BR handling strategy in LE Audio mode:
     * 0=Allow concurrent BR connections
     * 1=Pause BR via AVRCP when LE Audio active
     */
    unsigned char  br_strategy_when_leaudio_mode;   // 在LEAUDIO模式下,BR相关策略, 0 ~ 1, 0:不暂停BR,1:通过AVRCP PAUSE暂停BR
} bt_manager_leaudio_config_t;


/**
 * @brief System Audio Configuration Structure
 * 
 * Maintains runtime audio volume levels and battery status across all
 * Bluetooth audio profiles. Values persist through connection changes.
 *
 * @usage Example - volume limits:
 * bt_manager_system_config_t *cfg = bt_manager_get_syscfg();
 * cfg->btmusic_max_vol = 12;  // 75% max volume
 * cfg->leaudio_min_vol = 2;   // 12.5% minimum for LE Audio
 * 
 * @note Configuration rules:
 * 1. Volume range: 0-16 (0=mute, 16=max)
 * 2. Values take effect immediately
 * 3. Persists across reboots when set before bt_manager_init()
 */
typedef struct {
	uint8_t  btcall_vol;       ///< Current BR/EDR call volume (0-16)
	uint8_t  btmusic_vol;      ///< Current BR/EDR music volume (0-16)
	uint8_t  leaudio_vol;      ///< Current LE Audio volume (0-16)

	uint8_t  btcall_max_vol;   ///< Maximum allowed call volume
	uint8_t  btmusic_max_vol;  ///< Maximum allowed music volume
	uint8_t  leaudio_max_vol;  ///< Maximum LE Audio volume

	uint8_t  btcall_min_vol;   ///< Minimum allowed call volume
	uint8_t  btmusic_min_vol;  ///< Minimum allowed music volume
	uint8_t  leaudio_min_vol;  ///< Minimum LE Audio volume
	uint32_t battery_capacity; ///< Current battery level (0-100%)
}bt_manager_system_config_t;




/**
 * @brief Get Bluetooth base configuration handle
 * 
 * Provides direct access to the core Bluetooth configuration.
 * Modifications take effect on next initialization.
 * 
 * @return Mutable pointer to base configuration structure
 * 
 * @usage Example:
 *  bt_manager_base_config_t *config = bt_manager_get_base_config();
 *  memcpy(cfg->bt_device_name, "MyDevice", 8);
 *  cfg->bt_max_rf_tx_power = 10;  // +10dBm
 *  bt_manager_init(); 
 */
bt_manager_base_config_t * bt_manager_get_base_config(void);

/**
 * @brief Bluetooth Feature Configuration Handle
 * 
 * Provides access to the advanced Bluetooth profile enablement structure.
 * Modify before bt_manager_init() to enable/disable runtime features.
 *
 * @return Mutable pointer to feature configuration structure*
 * 
 * @usage Example - Enable audio features:
 * bt_manager_feature_config_t *config = bt_manager_get_feature_config();
 * config->sp_avdtp_aac = 1;      // Enable AAC support
 * config->sp_hfp_enable_nrec = 1; // Enable noise cancellation
 *
 * @note Critical configuration rules:
 * 1. Changes require corresponding Kconfig enables
 * 2. Must set before Bluetooth initialization
 */
bt_manager_feature_config_t * bt_manager_get_feature_config(void);

/**
 * @brief Bluetooth Pairing Configuration Handle
 * 
 * Provides access to pairing mode behaviors and visibility policies.
 * Configure before bt_manager_init() for persistent settings.
 *
 * @return Mutable pointer to pairing configuration structure
 * 
 * @usage Example - pairing setup:
 * bt_manager_pair_config_t *config = bt_manager_get_pair_config();
 * config->pair_mode_duration_sec = 300;  // 5-minute pairing window
 * config->enter_pair_mode_when_paired_list_empty = 1; // Auto-pair if no devices
 * 
 * @note Critical configuration rules:
 * 1. Must set before Bluetooth initialization
 * 2. Modified via this function only
 */
bt_manager_pair_config_t * bt_manager_get_pair_config(void);

/**
 * @brief Audio Synchronization Control Configuration Handle
 * 
 * Manages volume synchronization policies and media playback coordination
 * between connected devices. Configure before bt_manager_init().
 *
 * @usage Example:
 * bt_manager_feature_config_t *config = bt_manager_get_feature_config();
 * config->a2dp_volume_sync_when_playing = 1,    // Sync volume only during playback;
 * config->stop_another_when_one_playing = 1     // Auto-pause other devices
 *
 * @note Configuration rules:
 * 1. Volume ranges: Music (0-16), Calls (0-15)
 * 2. Modified via bt_manager_get_sync_ctrl_config()
 */
bt_manager_sync_ctrl_config_t * bt_manager_get_sync_ctrl_config(void);

/**
 * @brief Get reconnection policy configuration Handle
 * 
 * @return Mutable pointer to auto-reconnect configuration structure
 * Configure before bt_manager_init().
 * 
 * @usage Typical implementation pattern:
 * bt_manager_reconnect_config_t *config = bt_manager_get_reconnect_config();
 * config->enable_auto_reconnect = 3;          // Enable all auto-reconnect modes
 * config->reconnect_phone_timeout = 30;        // 30s per phone connection attempt
 * config->always_reconnect_last_device = 1;    // Prioritize last connected device
 *
 * @note Critical configuration rules:
 * 1. Must set before Bluetooth initialization
 * 2. Modified via this function only
 */
bt_manager_reconnect_config_t * bt_manager_get_reconnect_config(void);

/**
 * @brief LE Audio Coexistence Configuration
 * 
 * Controls interaction between LE Audio and Classic Bluetooth (BR/EDR).
 * Configure before bt_manager_init() for persistent settings.
 *
 * @return Mutable pointer to LE Audio configuration structure* 
 *
 * @usage Example:
 * bt_manager_leaudio_config_t *config = bt_manager_get_leaudio_config();
 * config->leaudio_dir_adv_enable = 1;       // Enable directional advertising
 * config->br_mode_disable_leaudio = 1;     // Disable LEAudio in BR mode
 * config->force_active_dev_type_init = 2;  // Prioritize LE Audio on startup
 *
 * @note Configuration rules:
 * 1. Applies to dual-mode (BR+LEAUDIO) devices only
 * 2. Modified via bt_manager_get_leaudio_config()
 */
bt_manager_leaudio_config_t *bt_manager_get_leaudio_config(void);

/**
 * @brief Get system audio configuration handle
 * 
 * @return Mutable pointer to system-wide audio configuration
 * Configure before bt_manager_init() for persistent settings.* 
 * 
 * @usage Typical pattern:
 * bt_manager_system_config_t *config = bt_manager_get_syscfg();
 * config->btmusic_vol = 12;  // 75% max volume;
 */
bt_manager_system_config_t* bt_manager_get_syscfg(void);



/**
 * @brief get Bluetooth Classic Scan Configuration Structure handle
 * 
 * Contains timing parameters for BR/EDR discovery (inquiry scan) and 
 * connection establishment (page scan) procedures.
 *  
 * @param mode One of BTSRV_SCAN_MODE_* values:
 *            - 0: Default discoverable/connectable
 *            - 1: Fast connection setup
 *            - 2: Extended fast connection
 *            - 3: Normal page
 *            - 4: S3 power saving
 *            - 5: Extended normal
 *            - 6: Fast discovery
 * 
 * @return Pointer to scan timing parameters for specified mode
 * 
 * typedef struct bt_scan_parameter {
 *   unsigned char   scan_mode;          ///< Predefined mode identifier
 *   unsigned short  inquiry_scan_window;  ///< Discovery scan duration (1.25ms-10.24s)
 *   unsigned short  inquiry_scan_interval; ///< Discovery scan frequency (1.25ms-10.24s)
 *   unsigned char   inquiry_scan_type;   ///< 0=Standard, 1=Interlaced discovery
 *   unsigned short  page_scan_window;    ///< Connection scan duration (1.25ms-10.24s) 
 *   unsigned short  page_scan_interval;   ///< Connection scan frequency (1.25ms-10.24s)
 *   unsigned char   page_scan_type;      ///< 0=Standard, 1=Interlaced connection
 * } bt_scan_parameter_t;* 
 * 
  * @usage Example - Fast connection setup:
 *  struct bt_scan_parameter *cfg = bt_manager_get_scan_param(BTSRV_SCAN_MODE_FAST_PAGE);
 *  // cfg will have:
 *  // - Page scan interval: 0x30 (48 * 0.625ms = 30ms)
 *  // - Page scan window: 0x180 (384 * 0.625ms = 240ms)* 
 * 
 * @note Configuration rules:
 * 1. All timing values in 0.625ms units
 * 2. Window must be ≤ Interval
 * 3. Modified via bt_manager_get_scan_param()* 
 */
struct bt_scan_parameter* bt_manager_get_scan_param(uint8_t mode);

/**
 * @brief Get TWS PAwR configuration handle
 * 
 * Controls True Wireless Stereo pairing parameters using Bluetooth LE Periodic
 * Advertising with Responses (PAwR) technology.
 * 
 * @return Mutable pointer to TWS pairing configuration structure
 *
 * @usage Example
 * bt_manager_tws_pawr_config_t *config = bt_manager_get_tws_pawr_config();
 * config->pair_duration_sec = 180;  // 3-minute pairing window
 * config->pair_key_mode = 2;        // Both devices press pairing key
 *
 * @note Configuration rules:
 * 1. Applies only to PAwR-based TWS implementations
 * 2. Modified via bt_manager_get_tws_pawr_config()
 * 3. Must be set before bt_manager_init()
 */
bt_manager_tws_pawr_config_t * bt_manager_get_tws_pawr_config(void);

#endif

