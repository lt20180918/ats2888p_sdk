/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrv storage
 */
#include "bt_debug.h"
#include "bt_memory.h"

#include "host_interface.h"
#include "btsrv_message.h"

#include "btif_dm.h"
#include "btsrv_base.h"

static void stack_property_flush_req(const char *key)
{
#if 0
	uint16_t len = 0;
	uint8_t* msg = NULL;
	if (key) {
		len = strlen(key) + 1;
		msg = btsrv_message_alloc(len);
		if (!msg) {
			BT_LOG_ERR("OOM, len: %d", len);
			return;
		}
		bt_mem_set(msg, 0, len);
		strcpy(msg, key);
	}
	btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_FLUSH_NVRAM_REQ, msg, len);
#endif
	btsrv_base_notify_flush_property(key);
}

int btsrv_storage_init(void)
{
	return hostif_reg_flush_nvram_cb(stack_property_flush_req);
}

int btsrv_storage_get_linkkey(struct bt_link_key_info *info, uint8_t cnt)
{
	return hostif_bt_store_get_linkkey((struct br_linkkey_info *)info, cnt);
}

int btsrv_storage_update_linkkey(struct bt_link_key_info *info, uint8_t cnt)
{
	return hostif_bt_store_update_linkkey((struct br_linkkey_info *)info, cnt);
}

int btsrv_storage_write_ori_linkkey(bt_addr_t *addr, uint8_t *link_key)
{
	hostif_bt_store_write_ori_linkkey(addr, link_key);
	return 0;
}

int btsrv_storage_clear_linkkey(const bt_addr_t *addr)
{
	hostif_bt_store_clear_linkkey(addr);
	return 0;
}

void btsrv_storage_clean_all_linkkey(void)
{
	hostif_bt_store_clear_linkkey(NULL);
}
