/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service le periodic advertising sync head file
 */

#ifndef __BTSRV_LE_PA_SYNC_H__
#define __BTSRV_LE_PA_SYNC_H__

#include "btif_le_pa_sync.h"

bt_status_t btsrv_le_pa_sync_register_callback(btsrv_le_pa_sync_event_callback cb);

bt_status_t btsrv_le_pa_sync_unregister_callback(btsrv_le_pa_sync_event_callback cb);

btsrv_le_pa_sync_handle_t btsrv_le_pa_sync_create(struct bt_le_per_adv_sync_param *param);

bt_status_t btsrv_le_pa_sync_data_recv_start(btsrv_le_pa_sync_handle_t handle);

bt_status_t btsrv_le_pa_sync_data_recv_stop(btsrv_le_pa_sync_handle_t handle);

bt_status_t btsrv_le_pa_sync_terminate(btsrv_le_pa_sync_handle_t handle);

bt_status_t btsrv_le_pawr_sync_subevent(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_sync_subevent_params *param);

bt_status_t btsrv_le_pawr_send_rsp_data(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_response_params *param, bt_le_ad_data_t *data);

bt_status_t btsrv_le_pa_sync_send_past_info(btsrv_le_pa_sync_handle_t handle, uint16_t acl_handle, uint16_t service_data);

bt_status_t btsrv_le_pa_sync_past_create(struct bt_le_per_adv_sync_transfer_param *param, uint16_t acl_handle);

bt_status_t btsrv_le_pa_sync_past_create_cancel(uint16_t acl_handle);

void *btsrv_le_pa_sync_lookup(btsrv_le_pa_sync_handle_t handle);

#endif /*__BTSRV_LE_PA_SYNC_H__*/




