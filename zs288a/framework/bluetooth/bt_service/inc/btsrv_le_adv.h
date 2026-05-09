/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service le advertising head file
 */

#ifndef __BTSRV_LE_ADV_H__
#define __BTSRV_LE_ADV_H__

#include "btif_le_adv.h"

btsrv_le_adv_handle_t btsrv_le_adv_create(struct bt_le_adv_param *param, btsrv_le_adv_event_callback cb);

bt_status_t btsrv_le_adv_set_adv_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

bt_status_t btsrv_le_adv_set_scan_rsp_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

bt_status_t btsrv_le_adv_start(btsrv_le_adv_handle_t handle, btsrv_le_adv_start_pararm_t *param);

bt_status_t btsrv_le_adv_stop(btsrv_le_adv_handle_t handle);

bt_status_t btsrv_le_adv_update_param(btsrv_le_adv_handle_t handle, struct bt_le_adv_param *param);

bt_status_t btsrv_le_adv_delete(btsrv_le_adv_handle_t handle);

void *btsrv_le_adv_lookup(btsrv_le_adv_handle_t handle);

uint8_t btsrv_le_adv_is_start(btsrv_le_adv_handle_t handle);


#endif /*__BTSRV_LE_ADV_H__*/


