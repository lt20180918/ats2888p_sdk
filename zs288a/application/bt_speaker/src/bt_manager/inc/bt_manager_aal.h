/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __BT_MANAGER_APP_ADAPTER_LAYER_H__
#define __BT_MANAGER_APP_ADAPTER_LAYER_H__

#include <bt_manager.h>

int  bt_manager_aal_tws_prepare_sel_channel
(
    int tws_pair_search, 
    int* local_ch, int* remote_ch);


int  bt_manager_aal_tws_confirm_sel_channel
(
    int local_acl_requested,
    int remote_sw_sel_dev_channel, int tws_sel_channel);

int  bt_manager_aal_tws_sync_app_status_info(void* param);


int bt_manager_sysinfo_init(void);


/**
 * @brief get max volume
 *
 * @return >=0: volume,  other: fail.
 */
int bt_manager_aal_get_max_volume(bt_audio_stream_e source);

/**
 * @brief get min volume
 *
 * @return >=0: volume,  other: fail.
 */
int bt_manager_aal_get_min_volume(bt_audio_stream_e source);


/**
 * @brief get volume
 *
 * @return >=0: volume,  other: fail.
 */
int bt_manager_aal_get_volume(bt_audio_stream_e source);


int bt_manager_update_system_volume(bt_audio_stream_e source, uint8_t volume);

/**
 * @brief set volume
 *
 * @return >=0: volume after set success,  other: fail.
 */
int bt_manager_aal_set_volume(uint16_t handle, uint8_t from_phone, bt_audio_stream_e source, int volume);


/**
 * @brief get current battery capacity
 *
 * @return >=0: volume,  other: fail.
 */
int bt_manager_aal_get_battery_capacity(void);


/**
 * @brief update time
 *
 * @return 0: success,  other: fail.
 */

int bt_manager_aal_set_time(struct bt_manager_rtc_report *tm);


/**
 * @brief request cpu up frequency
 *
 * @return 0: success,  other: fail.
 */
int bt_manager_aal_request_high_preformance(void);

/**
 * @brief request cpu down frequency
 *
 * @return 0: success,  other: fail.
 */

int bt_manager_aal_release_high_preformance(void);


/**
 * @brief bt manager event notify
 *
 * This routine provides to notify bt event .
 *
 * @param event_id  id of bt event
 * @param event_data param of bt event
 * @param event_data_size param size of bt event
 *
 * @return 0 excute successed , others failed
 */

int bt_manager_event_notify(int event_id, void *event_data, int event_data_size);



#endif /*__BT_MANAGER_APP_ADAPTER_LAYER_H__*/

