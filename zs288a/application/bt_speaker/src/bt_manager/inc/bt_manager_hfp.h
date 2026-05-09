/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager hfp.
*/

#ifndef __BT_MANAGER_HFP_H__
#define __BT_MANAGER_HFP_H__

enum {
	SIRI_INIT_STATE,
	SIRI_START_STATE,
	SIRI_RUNNING_STATE,
	SIRI_STOP_STATE,
};

typedef struct bt_manager_hfp_info_t {
	uint8_t allow_sco:1;
}bt_manager_hfp_ctx_t;
union bt_manager_sync_info_t {
	struct {
		uint8_t siri_mode:3;
		uint8_t only_sco:1;
		uint16_t hfp_status;
	};
	int value;
};

enum bt_manager_hfp_state {
	BT_MANAGER_HFP_STATE_INIT                  = 0,
	BT_MANAGER_HFP_STATE_LINKED                = 1,
	BT_MANAGER_HFP_STATE_CALL_INCOMING         = 2,
	BT_MANAGER_HFP_STATE_CALL_OUTCOMING        = 3,
	BT_MANAGER_HFP_STATE_CALL_ALERTED          = 4,
	BT_MANAGER_HFP_STATE_CALL_ONGOING          = 5,
	BT_MANAGER_HFP_STATE_CALL_3WAYIN           = 6,
	BT_MANAGER_HFP_STATE_CALL_MULTIPARTY       = 7,
	BT_MANAGER_HFP_STATE_SCO_ESTABLISHED       = 8,
	BT_MANAGER_HFP_STATE_SCO_RELEASED          = 9,
	BT_MANAGER_HFP_STATE_CALL_EXITED           = 10,
	BT_MANAGER_HFP_STATE_CALL_SETUP_EXITED     = 11,
	BT_MANAGER_HFP_STATE_CALL_HELD             = 12,
	BT_MANAGER_HFP_STATE_CALL_MULTIPARTY_HELD  = 13,
	BT_MANAGER_HFP_STATE_CALL_HELD_EXITED      = 14,
};


bt_manager_hfp_ctx_t* bt_manager_get_hfp_context(void);


/* bt_manager_hfp.c */
int bt_manager_hfp_init(void);
int bt_manager_hfp_profile_start(void);
int bt_manager_hfp_profile_stop(void);
int bt_manager_hfp_set_hfp_status(uint16_t handle, uint32_t status);
int bt_manager_hfp_set_siri_status(uint16_t handle, uint32_t status);

void bt_manager_hfp_sync_vol_to_local(uint16_t hdl, uint8_t call_vol);
void bt_manager_hfp_sync_origin_vol(uint16_t hdl);
void bt_manager_hfp_sync_origin_vol_proc(void* param, bt_manager_timer_id_t timer_id);
void bt_manager_hfp_sco_disconnect_proc(void* param, bt_manager_timer_id_t timer_id);


/* bt_manager_sco.c */
int bt_manager_hfp_sco_init(void);
int bt_manager_hfp_sco_stop(void);
int bt_manager_hfp_disconnect_sco(uint16_t acl_hdl);

io_stream_t sco_upload_stream_create(uint8_t hfp_codec_id);


/**
 * @brief Control Bluetooth to dial target phone number through HFP profile
 *
 * This routine provides to Control Bluetooth to Control Bluetooth to dial target phone number through HFP profile .
 *
 * @param number number of target phone
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_dial_number(uint8_t *number);

/**
 * @brief Control Bluetooth to dial local memory phone number through HFP profile
 *
 * This routine provides to Control Bluetooth to Control Bluetooth to dial local memory phone number through HFP profile .
 *
 * @param location index of local memory phone number
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_dial_memory(int location);
/**
 * @brief Control Bluetooth to volume control through HFP profile
 *
 * This routine provides to Control Bluetooth to Control Bluetooth to volume control through HFP profile .
 *
 * @param type type of opertation
 * @param volume level of volume
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_volume_control(uint8_t type, uint8_t volume);


/** bt battery report mode*/
typedef enum BT_BATTERY_REPORT_MODE_E {
	/** bt manager battery report mode init*/
    BT_BATTERY_REPORT_INIT = 1,
	/** bt manager battery report mode report data*/
    BT_BATTERY_REPORT_VAL,
}bt_battery_report_mode_e;

/**
 * @brief Control Bluetooth to report battery state through HFP profile
 *
 * This routine provides to Control Bluetooth to Control Bluetooth to report battery state through HFP profile .
 *
 * @param mode mode of operation, 0 init mode , 1 report mode
 * @param bat_val battery level value
 *
 * @return 0 excute successed , others failed
 */
//int bt_manager_hfp_battery_report_ex(uint8_t mode, uint8_t bat_val);


/**
 * @brief Control Bluetooth to sycn time from phone through HFP profile
 *
 * This routine provides to sycn time from phone through HFP profile .
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_get_time(void);



void bt_manager_sco_set_codec_info(uint16_t handle,uint8_t codec_id, uint8_t sample_rate);

/**
 * @brief get profile hfp call state
 *
 * This routine provides to get profile hfp call state.
 * @param active_call to get active call or inactive call
 *
 * @return call state of call
 */
int bt_manager_hfp_get_call_state(uint8_t active_call);


/**
 * @brief set bt call indicator by app
 *
 * This routine provides to set bt call indicator by app through HFP profile .
 * @param index  call status index to set (enum btsrv_hfp_hf_ag_indicators)
 * @param value  call status
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_ag_update_indicator(enum btsrv_hfp_hf_ag_indicators index, uint8_t value);

/**
 * @brief send call event
 *
 * This routine provides to send call event through HFP profile .
 * @param event  call event
 * @param len  event len
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_ag_send_event(uint8_t *event, uint16_t len);

int bt_hfp_set_time(uint8_t *time);

/* bt_manager_hfp_ag.c */
int bt_manager_hfp_ag_init(void);
int bt_manager_hfp_ag_profile_start(void);
int bt_manager_hfp_ag_profile_stop(void);

void bt_manager_sco_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param);

int bt_manager_hfp_hf_switch_active_dev(uint16_t handle);

int bt_manager_hfp_hf_switch_sound_source(void);


int bt_manager_hfp_check_atcmd_time(uint32_t handle);

int bt_manager_hfp_get_call_state(uint8_t active_call);


#endif
