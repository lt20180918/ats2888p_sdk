/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service device manager
 */

#include "bt_memory.h"

#include "btsrv_dm_internal.h"

#include "btsrv_inner.h"
#include "bt_property.h"
#include <acts_bluetooth/host_interface.h>

typedef struct {
	uint8_t device_name[CONFIG_MAX_BT_NAME_LEN + 1];
	bt_addr_t addr;
} btsrv_dm_context_t;

static btsrv_dm_context_t s_btsrv_dm_ctx = {0};

void btsrv_get_local_mac(bt_addr_t *addr)
{
	bt_mem_cpy(addr, &s_btsrv_dm_ctx.addr, sizeof(bt_addr_t));
}

void btsrv_dm_init(void)
{
	char addr_str[BT_ADDR_STR_LEN];
	uint8_t i, value;

	if (bt_property_get(CFG_BT_NAME, s_btsrv_dm_ctx.device_name, sizeof(s_btsrv_dm_ctx.device_name) - 1) <=0) {
		BT_LOG_WRN("failed to get bt name");
	} else {
		BT_LOG_INF("bt name: %s", (char *)s_btsrv_dm_ctx.device_name);
	}

	if (BT_STATUS_SUCCESS != bt_property_get_byte_array(CFG_BT_MAC, s_btsrv_dm_ctx.addr.val, sizeof(s_btsrv_dm_ctx.addr), NULL)) {
		BT_LOG_WRN("failed to get BT_MAC");
	} else {
		/* Like stack, low mac address save in low memory address */
		for (i = 0; i < 3; i++) {
			value = s_btsrv_dm_ctx.addr.val[i];
			s_btsrv_dm_ctx.addr.val[i] = s_btsrv_dm_ctx.addr.val[5 -i];
			s_btsrv_dm_ctx.addr.val[5 -i] = value;
		}

		bt_mem_set(addr_str, 0, sizeof(addr_str));
		hostif_bt_addr_to_str(&s_btsrv_dm_ctx.addr, addr_str, BT_ADDR_STR_LEN);
		BT_LOG_INF("BT_MAC: %s", addr_str);
	}
	btsrv_storage_init();
}

bt_status_t btsrv_dm_br_write_local_device_name(char* name, uint8_t len)
{
	int ret = 0;
	if (!name || len == 0) {
		BT_LOG_ERR("Invalid param name: %p, len: %d", name, len);
		return BT_STATUS_INVALID_PARAM;
	}
	if (len > CFG_BT_NAME_LEN) {
		len = CFG_BT_NAME_LEN;
	}

	if (BT_STATUS_SUCCESS != bt_property_set_factory(CFG_BT_NAME, name, len)) {
		BT_LOG_ERR("[BTSRV][DM]w nv failed!");
		return BT_STATUS_FAIL;
	}

	ret = hostif_bt_write_br_name(name, len);
	if (ret) {
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}
