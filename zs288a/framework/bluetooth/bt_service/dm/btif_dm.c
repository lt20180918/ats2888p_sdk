/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv device manager interface
 */

#include "bt_os.h"

#include "host_interface.h"

#include "btif_dm.h"
#include "btsrv_dm_internal.h"

uint8_t btif_dm_br_read_link_key(bt_link_key_info_t *info, uint8_t cnt)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_storage_get_linkkey(info, cnt);
	bt_os_thread_revert_prio(flags);

	return (uint8_t)ret;
}

bt_status_t btif_dm_br_write_link_key(bt_link_key_info_t *info)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;
	flags = bt_os_thread_set_negative_prio();
	btsrv_storage_write_ori_linkkey(&info->addr, info->link_key);
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_dm_br_clean_link_key(const bt_addr_t *addr)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	btsrv_storage_clear_linkkey(addr);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_dm_br_clean_all_link_key(void)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	btsrv_storage_clean_all_linkkey();
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_dm_br_read_local_mac(bt_addr_t *addr)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	btsrv_get_local_mac(addr);
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_dm_br_write_local_device_name(char* name, uint8_t len)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_dm_br_write_local_device_name(name, len);
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_dm_le_read_local_mac(bt_addr_le_t *addr)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	hostif_bt_read_ble_mac(addr);
	bt_os_thread_revert_prio(flags);

	return ret;
}

