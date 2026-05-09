/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager A2DP.
*/

#ifndef __BT_MANAGER_A2DP_H__
#define __BT_MANAGER_A2DP_H__


/* bt_manager_avrcp.c */
int bt_manager_avrcp_profile_start(void);
int bt_manager_avrcp_profile_stop(void);
void bt_manager_avrcp_sync_vol_to_local(uint16_t hdl, uint8_t music_vol, bool sync_to_remote_pending);
void bt_manager_avrcp_sync_origin_vol(uint16_t hdl);
void bt_manager_avrcp_sync_playing_vol(uint16_t hdl);
int  bt_manager_avrcp_sync_vol_to_remote_by_addr(uint16_t hdl, uint32_t music_vol, uint16_t delay_ms);
int bt_manager_avrcp_sync_vol_to_remote(uint32_t music_vol);

int bt_manager_a2dp_profile_start(uint8_t max_bitpool);
int bt_manager_a2dp_profile_stop(void);
void bt_manager_a2dp_status_stopped(uint16_t handle);

void bt_manager_a2dp_stop_delay_proc(void* param, bt_manager_timer_id_t timer_id);
void bt_manager_auto_reconnect_resume_play(uint16_t hdl);
void bt_manager_resume_play_proc(void* param, bt_manager_timer_id_t timer_id);
void bt_manager_a2dp_cancel_hfp_status(uint16_t hdl);



/**
 * @brief check a2dp state
 *
 * This routine use by app to check a2dp playback
 * state,if state is playback ,trigger start event
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_a2dp_check_state(void);

/**
 * @brief Send delay report to a2dp active phone
 *
 * This routine Send delay report to a2dp active phone
 *
 * @param delay_time delay time (unit: 1/10 milliseconds)
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_a2dp_send_delay_report(uint16_t delay_time);

/**
 * @brief enable or disable aac codec
 *
 * This routine enable or disable aac codec
 *
 * @param halt enable or disable
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_a2dp_halt_aac(bool halt);

/**
 * @brief enable or disable ldac codec
 *
 * This routine enable or disable ldac codec
 *
 * @param halt enable or disable
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_a2dp_halt_ldac(bool halt);

/**
 * @brief Control Bluetooth to get current playback track's id3 info through AVRCP profile
 *
 * This routine provides to Control Bluetooth to get id3 info of cur track.
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_avrcp_get_id3_info(void);

/**
 * @brief Avrcp set absolute volume
 *
 * @param volume: absolute volume data (1~3byte)
 * @param len: 1~3byte
 *
 * @return 0 excute successed , others failed
 */
int bt_manager_avrcp_set_absolute_volume(uint8_t *data, uint8_t len);

void bt_manager_a2dp_user_pause(uint16_t hdl);

void bt_manager_a2dp_update_avrcp_playstate(uint16_t hdl, uint8_t avrcp_playing);



#endif

