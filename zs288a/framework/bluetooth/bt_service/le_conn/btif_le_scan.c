/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btif LE scan interface
 */

#include "btif_le_scan.h"
#include "btsrv_le_scan.h"
#include "bt_os.h"

btsrv_le_scan_handle_t btif_le_scan_start(const struct bt_le_scan_param *param, btsrv_le_scan_event_callback cb)
{
	if (!param || !cb) {
		return BTSRV_LE_SCAN_INVALID_HANDLE;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	btsrv_le_scan_handle_t handle = btsrv_le_scan_start(param, cb);

	bt_os_thread_revert_prio(prio);
	return handle;

}

bt_status_t btif_le_scan_stop(btsrv_le_scan_handle_t handle)
{
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t status = btsrv_le_scan_stop(handle);

	bt_os_thread_revert_prio(prio);
	return status;
}

