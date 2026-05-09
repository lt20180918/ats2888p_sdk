/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv api interface
 */
#include <acts_bluetooth/host_interface.h>
#include "btif_le_conn.h"
#include "bt_gap.h"
#include "btsrv_inner.h"
#include "bt_os.h"

bt_addr_le_t *btif_get_le_addr_by_handle(uint16_t handle)
{
	struct bt_conn_info info;

	if (bt_conn_get_info_by_handle(handle, &info) >= 0) {
		if (info.type == BT_GAP_CONN_TYPE_LE) {
			return (bt_addr_le_t *)info.le.dst;
		}
	}

	return NULL;
}
