/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA bluetooth backend interface
 */

#ifndef __TOOL_BT_BACKEND_H__
#define __TOOL_BT_BACKEND_H__

#include <stream.h>
#include <bt_eg_api.h>
#include "tool_bt_inner_backend.h"

struct dae_backend_bt_init_param {
	const u8_t *spp_uuid;
	struct le_gatt_attr *le_gatt_attr;
	struct le_gatt_attr *tx_attr;
	struct le_gatt_attr *ccc_attr;
	struct le_gatt_attr *rx_attr;
};

struct tool_backend *tool_backend_bt_init(tool_backend_notify_cb_t cb,
		struct dae_backend_bt_init_param *param);
void tool_backend_bt_exit(struct tool_backend *backend);
int dae_process_command(u32_t *processed_cmd);
int dae_get_user_effect_by_eq_id(int eq_id, int sample_rate, char *buf, int buf_len);

#endif /* __TOOL_BT_BACKEND_H__ */
