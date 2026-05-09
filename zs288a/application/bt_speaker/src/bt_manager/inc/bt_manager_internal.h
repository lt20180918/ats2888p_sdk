/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager.
*/

#ifndef __BT_MANAGER_INTERNAL_H__
#define __BT_MANAGER_INTERNAL_H__

#include <os_common_api.h>
#include "bt_manager_osal.h"
#include "bt_manager_utils.h"
#include <acts_bluetooth/host_interface.h>
#include <bt_manager.h>
#include <bt_manager_timer.h>
#include "btif_le_conn.h"
#include "bt_manager_auto_reconnect.h"
#include "bt_manager_profile_internal.h"
#include "bt_manager_audio_internal.h"
#include "bt_manager_le_audio_internal.h"
#include "bt_manager_auracast_internal.h"
#include "bt_manager_aal.h"
#include "bt_manager_hfp.h"
#include "bt_manager_a2dp.h"
#include "bt_manager_tws_internal.h"
#include "bt_manager_property.h"
#include "bt_manager_paired_info.h"


#ifndef __IN_BT_SECTION
#define __IN_BT_SECTION __in_section_unique(bthost_bss)
#endif

#define MAX_MGR_DEV               (3)
#define BT_MANAGER_INVALID_VOLUME  0xff
#define BT_MAX_SAVE_DEV_NUM 3


#define POWEROFF_WAIT_MIN_TIME			(1)			/* Just for change to process next state */
#define POWEROFF_WAIT_TIMEOUT			(3000)		/* 3s */
#define POWEROFF_WAIT_CONNECTING_TIMEOUT	(1000)		/* 1s */
#define POWEROFF_WAIT_INVISUAL_UNCONNECTABLE_TIMEOUT	(50)		/* 50ms */

typedef enum
{
    THREE_WAY_HOLD_NOT_EXIST,
    THREE_WAY_NEW_CALL_IN,
    THREE_WAY_HOLD_EXIST,
} bt_3way_status_e;

struct bt_scan_parameter {
	unsigned char   scan_mode;
	unsigned short	inquiry_scan_window;
	unsigned short	inquiry_scan_interval;
	unsigned char   inquiry_scan_type;
	unsigned short	page_scan_window;
	unsigned short	page_scan_interval;
	unsigned char	page_scan_type;
};

enum {
	BT_LINK_EV_ACL_CONNECT_REQ,
	BT_LINK_EV_ACL_CONNECTED,
	BT_LINK_EV_ACL_CONNECTED_FAILED,
	BT_LINK_EV_ACL_CONNECTED_TIMEOUT,	
	BT_LINK_EV_ACL_DISCONNECTED,	
	BT_LINK_EV_LINKKEY_MISS,
	BT_LINK_EV_GET_NAME,
	BT_LINK_EV_ROLE_CHANGE,
	BT_LINK_EV_SECURITY_CHANGED,
	BT_LINK_EV_HFP_CONNECTED,
	BT_LINK_EV_HFP_DISCONNECTED,
	BT_LINK_EV_A2DP_CONNECTED,
	BT_LINK_EV_A2DP_DISCONNECTED,
	BT_LINK_EV_AVRCP_CONNECTED,
	BT_LINK_EV_AVRCP_DISCONNECTED,
	BT_LINK_EV_SPP_CONNECTED,
	BT_LINK_EV_SPP_DISCONNECTED,
	BT_LINK_EV_PBAP_CONNECTED,
	BT_LINK_EV_PBAP_DISCONNECTED,
	BT_LINK_EV_MAP_CONNECTED,
	BT_LINK_EV_MAP_DISCONNECTED,	
	BT_LINK_EV_HID_CONNECTED,
	BT_LINK_EV_HID_DISCONNECTED,
	BT_LINK_EV_SNOOP_ROLE,
    BT_LINK_EV_TWS_CONNECTED,
    BT_LINK_EV_TWS_CONNECTED_TIMEOUT,	
};

enum bt_manager_scan_mode_e
{
    BTSRV_SCAN_MODE_DEFAULT_INQUIRY_PAGE,
    BTSRV_SCAN_MODE_FAST_PAGE,
    BTSRV_SCAN_MODE_FAST_PAGE_EX,
    BTSRV_SCAN_MODE_NORMAL_PAGE,
    BTSRV_SCAN_MODE_NORMAL_PAGE_S3,
    BTSRV_SCAN_MODE_NORMAL_PAGE_EX,
    BTSRV_SCAN_MODE_FAST_INQUIRY_PAGE,
    BTSRV_SCAN_MODE_MAX,
};

enum {
	POFF_STATE_NONE                   = 0,
	POFF_STATE_START                  = 1,
	POFF_STATE_TWS_PROC               = 2,
	POFF_STATE_DISCONNECT_PHONE       = 3,
	POFF_STATE_WAIT_DISCONNECT_PHONE  = 4,
	POFF_STATE_PHONE_DISCONNECTED     = 5,
	POFF_STATE_FINISH                 = 6,
};

typedef enum {
    BT_PAIR_MODE_STATE_NONE,
    BT_PAIR_MODE_DISCONNECT_PHONE,
	BT_PAIR_MODE_CHECK_PHONE,
    BT_PAIR_MODE_START_PAIR,
	BT_PAIR_MODE_RUNNING,
} bt_pair_mode_state_e;

typedef enum {
    BT_CLEAR_PAIRED_LIST_NONE,
    BT_CLEAR_PAIRED_LIST_DISCONNECT_PHONE,
    BT_CLEAR_PAIRED_LIST_PHONE_CLEAR,
    BT_CLEAR_PAIRED_LIST_COMPLETE,
    BT_CLEAR_PAIRED_LIST_RESTORE_STATE,
} bt_clear_paired_list_state_e;

/*bt_manager_evt2str.c*/
const char *bt_manager_event_evt2str(int num);
const char *bt_manager_link_evt2str(int num);
const char *bt_manager_link_status2str(int num);
const char *bt_manager_service_evt2str(int num);
const char *bt_manager_tws_evt2str(int num);
const char *bt_manager_a2dp_evt2str(int num);
const char *bt_manager_avrcp_evt2str(int num);
const char *bt_manager_avrcp_stat2str(int num);
const char *bt_manager_hfp_evt2str(int num);
const char *bt_manager_enter_pair_mode_state2str(int num);
const char *bt_manager_clear_paired_list_state2str(int num);

/*bt_manager.c*/
void bt_manager_record_halt_phone(void);
void *bt_manager_get_halt_phone(uint8_t *halt_cnt);
int bt_manager_set_link_status(int state, int set);
bool bt_manager_is_timeout_disconnected(uint32_t reason);
int bt_manager_set_mailbox_ctx(void);
int bt_manager_is_low_latency_mode(void);



/* bt_manager_pair.c*/
void bt_manager_enter_pair_mode_ex(void);
void bt_manager_check_visual_mode(void);
void bt_manager_clear_paired_list_ex(void);
void bt_manager_check_phone_connected(void);
void bt_manager_start_pair_mode_ex(bool stop_reconnect_tws);
bool bt_manager_is_pair_mode(void);


/* bt_manager_connect.c */
bool bt_manager_startup_reconnect(void);
void bt_manager_reconnect_by_disconnected(bd_address_t* addr, uint8_t reason);
/**
 * @param addr:  addr == NULL, reconnect phone in paired list
 *               addr != NULL, reconnect phone in addr
 *
 * @return 0: success,  other: failure.
 */
int bt_manager_reconnect_phone(bd_address_t *addr);



/* bt_manager_spp.c */
int bt_manager_spp_profile_start(void);
int bt_manager_spp_profile_stop(void);

/* bt_manager_hid.c */
int bt_manager_hid_profile_start(uint16_t disconnect_delay, uint16_t opt_delay);
int bt_manager_hid_profile_stop(void);
int bt_manager_hid_register_sdp();
int bt_manager_did_register_sdp();
void bt_manager_hid_connected_check_work(uint16_t hdl);
void bt_manager_hid_delay_work(void* param, bt_manager_timer_id_t timer_id);


/* bt_manager_config.c */
void bt_manager_config_set_pre_bt_mac(uint8_t *mac);
void bt_manager_updata_pre_bt_mac(uint8_t *mac);
uint8_t bt_manager_config_connect_phone_num(void);
bool bt_manager_config_support_a2dp_aac(void);
bool bt_manager_config_support_a2dp_ldac(void);
int bt_manager_config_support_cp_scms_t(void);
bool bt_manager_config_support_battery_report(void);
uint16_t bt_manager_config_volume_sync_delay_ms(void);
uint32_t bt_manager_config_bt_class(void);
uint16_t *bt_manager_config_get_device_id(void);
uint8_t bt_manager_config_get_gen_mac_method(uint8_t *mac);

/* bt_manager_map.c */
int btmgr_map_time_client_connect(bd_address_t *bd);

/* bt_manager_check_mac_name.c */
void bt_manager_check_mac_name(void);
void bt_manager_bt_mac(uint8_t *mac_str);


enum BT_MANAGER_AVRCP_EXT_STATUS {
    BT_MANAGER_AVRCP_EXT_STATUS_NONE    = 0,
    BT_MANAGER_AVRCP_EXT_STATUS_PLAYING = 1,
    BT_MANAGER_AVRCP_EXT_STATUS_PAUSED  = 2,
    BT_MANAGER_AVRCP_EXT_STATUS_SUSPEND = 4,
    BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY = 8,
};


enum {
	BT_HFP_DEV_DEACTIVE,
	BT_HFP_DEV_ACTIVED,
	BT_HFP_DEV_ACTIVE_PENDING,	
};


typedef struct
{
    bd_address_t  addr;
	uint16_t hdl;
    uint8_t  dev_role;/*Controler role. 0:master, 1:slave*/
    uint8_t  dev_type;/*BT_TYPE_BR/BT_TYPE_LE*/
	
	uint8_t  name[MAX_REMOTE_NAME_LEN];

    uint8_t acl_requested:1;
    uint8_t acl_connected:1;
	uint8_t a2dp_connected:1;
	uint8_t avrcp_connected:1;
	uint8_t hfp_connected:1;
	uint8_t sco_connected:1;
	uint8_t hid_connected:1;
	uint8_t spp_connected;
	
    uint8_t  a2dp_stream_started:1;
    uint8_t  a2dp_status_playing:1;
	uint8_t  a2dp_codec_format;
	uint16_t a2dp_sample_rate;
	/*For a2dp active device switch */
	uint8_t a2dp_pending_ahead_start:1;
	uint8_t a2dp_active:1;
	uint8_t a2dp_priority;
	uint32_t a2dp_start_time;
	uint32_t a2dp_stop_time;

    uint8_t  hfp_phone_number[MAX_PHONE_NUM_LEN + 1];  
	uint8_t  hfp_codec_id;
	uint8_t  hfp_sample_rate;
	/*see @bt_3way_status_e*/
    uint8_t  hfp_3way_status;
    uint8_t  hfp_status;
	uint8_t  hfp_siri_status;
    uint8_t  hfp_stack_status;
	uint32_t hfp_sco_connect_time;
	uint32_t hfp_send_atcmd_time;
	uint8_t  hfp_only_sco:1;
	uint8_t hfp_active_state:3;
	uint8_t hfp_state:6;
	uint8_t sco_state:2;
	uint8_t hfp_notify_phone_num:1;
	uint8_t active_call:1;		/* Just for debug */
	uint8_t held_call:1;
	uint8_t incoming_call:1;
	uint8_t outgoing_call:1;
	uint8_t vendor_cmd_idx;

	uint16_t used:1;
    uint16_t new_dev:1;
	uint16_t is_tws:1;
	uint16_t is_lea:1;	
	uint16_t snoop_role:3;
	
	uint16_t notify_connected:1;
    uint16_t security_changed:1;
	uint16_t halt_phone:1;
	
    uint16_t  force_disconnect_by_remote:1;
    uint16_t  timeout_disconnected:1;
    uint16_t  need_resume_play:1;
    uint16_t  a2dp_stream_is_check_started:1;
	uint16_t  avrcp_remote_support_vol_sync:1;
    uint16_t  avrcp_ext_status;  /* BT_MANAGER_AVRCP_EXT_STATUS */
	
	uint8_t  hid_state;
	uint8_t  hid_report_id;
	
    uint8_t  bt_music_vol;
    uint8_t  avrcp_remote_vol;
    uint8_t  bt_call_vol;
    uint8_t  hfp_remote_vol;

	uint32_t hid_delay_timer;
	uint32_t a2dp_stop_delay_timer;
	uint32_t hfp_vol_to_remote_timer;
	uint32_t resume_play_delay_timer;
	uint32_t sco_disconnect_delay_timer;
	uint32_t profile_disconnected_delay_timer;
	uint16_t link_time;
} bt_manager_dev_info_t;


typedef struct bt_manager_context_t {	
	uint16_t inited:1;
	uint16_t bt_ready:1;
	uint16_t support_device_num:4; //支持同时连接设备个数
	uint16_t connected_phone_num:2;
	uint16_t tws_mode:1;
    uint16_t wait_connect_work_vaild:1;
	uint16_t pair_mode_work_valid:1;
	uint16_t clear_paired_list_work_valid:1;
	uint16_t remote_in_pair_mode:1;
    uint16_t auto_reconnect_startup:1;
	uint16_t pair_mode_sync_wait_reply:1;
	uint16_t clear_paired_list_sync_wait_reply:1;
    uint16_t clear_paired_list_state_update:1;
	uint16_t enter_pair_mode_state_update:1;
	uint16_t wait_clear_paired_info:1;
	uint16_t connected_acl_num:2;	
	uint8_t  bt_state;
	uint8_t  pair_mode_state;
	uint8_t  clear_paired_list_state;
	uint16_t pair_mode_timeout;
	uint16_t clear_paired_list_timeout;
	uint8_t pair_status;
	uint8_t remote_pair_state;
	uint8_t visual_mode;
	uint8_t scan_mode;
	bt_manager_dev_info_t dev[MAX_MGR_DEV];
	bd_address_t halt_addr[MAX_MGR_DEV];
	int halt_dev_num;
	uint16_t cur_a2dp_hdl;

	bt_manager_timer_id_t wait_connect_work;
	bt_manager_timer_id_t pair_mode_work;
	bt_manager_timer_id_t tws_pair_search_work;
	bt_manager_timer_id_t clear_paired_list_work;
	bt_manager_timer_id_t role_switch_work;
	bt_manager_timer_id_t phone_volume_timer;

	bt_manager_event_callback_t event_callback;

	union{
		struct {
			uint8_t cur_bqb_mode:1;
			uint8_t cur_fcc_mode:1;
			uint8_t cur_srrc_mode:1;
			uint8_t cur_nst_mode:1;
			uint8_t cur_factory_mode:1;			
		};
		uint8_t cur_test_mode;
	};
}bt_manager_context_t;

struct bt_manager_context_t* bt_manager_get_context(void);

static inline uint32_t bt_manager_support_dev_num(void)
{
	struct bt_manager_context_t* ctx = bt_manager_get_context();
	return ctx->support_device_num;
}

#define CONFIG_SUPPORT_DEV_NUM (bt_manager_support_dev_num())

/* bt_manager_dev_info.c */
void bt_manager_init_dev_volume(void);
void bt_manager_save_dev_volume(void);
bt_manager_dev_info_t * bt_manager_add_dev_info(bd_address_t *addr, uint16_t hdl);
bt_manager_dev_info_t* bt_manager_get_dev_info(uint16_t hdl);
void bt_manager_link_adjust_quickly(void);

void bt_manager_free_dev_info(bt_manager_dev_info_t* info);
bt_manager_dev_info_t* bt_manager_find_dev_info(bd_address_t *addr);
bt_manager_dev_info_t* bt_manager_get_a2dp_active_dev(void);
bt_manager_dev_info_t *bt_manager_get_a2dp_second_dev(void);

bt_manager_dev_info_t* bt_manager_get_hfp_active_dev(void);
bt_manager_dev_info_t *bt_manager_get_hfp_second_dev(void);

bt_manager_dev_info_t* bt_manager_get_active_device(void);
bt_manager_dev_info_t *bt_manager_get_nonactived_device(void);

bool bt_manager_hfp_in_call_state(bt_manager_dev_info_t* dev);
uint8_t bt_manager_a2dp_get_active(bt_manager_dev_info_t *dev);

bool bt_manager_hfp_is_audio_connected();


int bt_manager_link_adjust_init(void);
void bt_manager_link_adjust_deinit(void);
void bt_manager_enable_sniff(bool enable);

bool btmgr_is_snoop_link_created(void);
void bt_manager_update_phone_volume(uint16_t hdl, int a2dp);
void phone_volume_notify_timer(void* param, bt_manager_timer_id_t timer_id);
void bt_manager_sync_volume_from_phone(bd_address_t *addr, bool is_avrcp/*true:avrcp,false:hfp*/, uint8_t volume, bool sync_wait, bool notify_app);
int  bt_manager_sync_volume_from_phone_leaudio(bd_address_t *addr, uint8_t volume);
void bt_manager_profile_disconnected_delay_proc(void* param, bt_manager_timer_id_t timer_id);

void bt_manager_notify_connected(bt_manager_dev_info_t* info);

/**
 * @brief Start br disover
 *
 * This routine Start br disover.
 *
 * @param disover parameter
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_br_start_discover(btsrv_br_conn_inquiry_param_t *param);

/**
 * @brief Stop br disover
 *
 * This routine Stop br disover.
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_br_stop_discover(void);

/**
 * @brief connect to target bluetooth device
 *
 * This routine connect to target bluetooth device with bluetooth mac addr.
 *
 * @param bd bluetooth addr of target bluetooth device
 *                 Mac low address store in low memory address
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_br_connect(bd_address_t *bd);

/**
 * @brief disconnect to target bluetooth device
 *
 * This routine disconnect to target bluetooth device with bluetooth mac addr.
 *
 * @param bd bluetooth addr of target bluetooth device
 *                 Mac low address store in low memory address
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_br_disconnect(uint16_t acl_handle);


void bt_manager_start_wait_connect(void);
void bt_manager_end_wait_connect(void);

typedef enum{
	/** all device */
	CLEAR_DEVICE_ALL,
	/** Just phone device*/
	CLEAR_DEVICE_PHONE,
	/** Just tws device*/
	CLEAR_DEVICE_TWS,
}bt_manager_clear_mode_e;
/**
 * @brief bt manager clear connected list
 *
 * This routine provides to clear connected list
 * if have bt device connected , disconnect it before clear connected list.
 * 
 * @param mode, see @bt_manager_clear_mode_e
 * @return 0 excute successed , others failed
 */
int bt_manager_clear_paired_list(int mode);




/**bt stream type*/
typedef enum {
    STREAM_TYPE_A2DP,
	STREAM_TYPE_LOCAL,
	STREAM_TYPE_SCO,
    STREAM_TYPE_SPP,
    STREAM_TYPE_MAX_NUM,
} bt_stream_type_e;

/**
 * @brief bt manager set target type stream
 *
 * This routine provides to set target type stream
 * @param type: type of stream, see @bt_stream_type_e
 * @param stream: handle of stream
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_set_stream(int type, io_stream_t stream);
/**
 * @brief bt manager get target type stream
 *
 * This routine provides to get target type stream
 * @param type: type of stream, see @bt_stream_type_e
 *
 * @return handle of stream
 */
io_stream_t bt_manager_get_stream(int type);


/** @brief check le ready for send data.
 *
 *  @param conn  Connection object.
 *
 *  @return  0: no ready , 1:  ready.
 */
int bt_manager_ble_ready_send_data(bt_addr_t* addr);

/**
 * @brief get ble wake lock
 *
 * This routine get ble wake lock
 *
 * @return  0: idle can sleep; other: busy can't sleep.
 */
int bt_manager_get_ble_wake_lock(void);

/**
 * @brief notify ble a2dp play state
 *
 * This routine notify ble a2dp play state
 *
 * @param play a2dp play or stop
 *
 * @return  N/A
 */
void bt_manager_ble_a2dp_play_notify(bool play);

/**
 * @brief notify ble hfp play state
 *
 * This routine notify ble hfp play state
 *
 * @param play hfp play or stop
 *
 * @return  N/A
 */
void bt_manager_ble_hfp_play_notify(bool play);

void bt_manager_ble_dump_info(void);

int bt_manager_pawr_deinit(void);

bool bt_manager_pawr_in_adv(void);


#endif
