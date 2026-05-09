/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service le scan inner head file
 */

#ifndef __BTSRV_LE_SCAN_H__
#define __BTSRV_LE_SCAN_H__

#include "btif_le_scan.h"

btsrv_le_scan_handle_t btsrv_le_scan_start(const struct bt_le_scan_param *param, btsrv_le_scan_event_callback cb);

bt_status_t btsrv_le_scan_stop(btsrv_le_scan_handle_t handle);

#endif /*__BTSRV_LE_SCAN_H__*/



