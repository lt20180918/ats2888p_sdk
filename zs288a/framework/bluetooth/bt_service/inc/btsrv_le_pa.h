/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service le periodic advertising head file
 */

#ifndef __BTSRV_LE_PA_H__
#define __BTSRV_LE_PA_H__

#include "btif_le_pa.h"
#include <acts_bluetooth/le_adv.h>
#include "bt_net_buf.h"

#define BTSRV_LE_PA_BASE_BUF_LEN    220

bt_status_t btsrv_le_pa_set_param(btsrv_le_adv_handle_t handle, btsrv_le_pa_param_t *pa_param,
					btsrv_le_pawr_param_t *ext_pawr_param, btsrv_le_pa_event_callback cb);

bt_status_t btsrv_le_pa_start(btsrv_le_adv_handle_t handle);

bt_status_t btsrv_le_pa_stop(btsrv_le_adv_handle_t handle);

bt_status_t btsrv_le_pa_set_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

bt_status_t btsrv_le_pa_send_past_info(btsrv_le_adv_handle_t handle, uint16_t acl_handle, uint16_t service_data);

uint8_t btsrv_le_pa_is_start(btsrv_le_adv_handle_t handle);

uint8_t btsrv_le_pa_is_pawr(btsrv_le_adv_handle_t handle);

bt_status_t btsrv_le_pa_delete(btsrv_le_adv_handle_t handle);

void btsrv_le_pawr_data_req_cb(struct bt_le_ext_adv *adv,
						const struct bt_le_per_adv_data_request *request);

void btsrv_le_pawr_data_response_recv_cb(struct bt_le_ext_adv *adv,
						struct bt_le_per_adv_response_info *info, struct net_buf_simple *buf);

bt_status_t btsrv_le_pa_inner_cb_register(btsrv_le_adv_handle_t handle, btsrv_le_pa_event_callback cb);

bt_status_t btsrv_le_pa_inner_cb_unregister(btsrv_le_adv_handle_t handle);

#endif /*__BTSRV_LE_PA_H__*/



