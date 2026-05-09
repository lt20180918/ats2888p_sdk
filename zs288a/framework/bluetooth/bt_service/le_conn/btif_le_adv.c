/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btif LE advertising interface
 */

#include "btif_le_adv.h"
#include "bt_memory.h"
#include "btsrv_le_adv.h"
#include "btsrv_message.h"
#include "bt_os.h"

btsrv_le_adv_handle_t btif_le_adv_create(struct bt_le_adv_param *param, btsrv_le_adv_event_callback cb)
{
	if (!param || !cb) {
		return BTSRV_LE_ADV_INVALID_HANDLE;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	btsrv_le_adv_handle_t handle = btsrv_le_adv_create(param, cb);

	bt_os_thread_revert_prio(prio);
	return handle;
}

bt_status_t btif_le_adv_delete(btsrv_le_adv_handle_t handle)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_adv_handle_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_adv_handle_t));
	offset += sizeof(btsrv_le_adv_handle_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_ADV, BTSRV_MSG_ID_LE_ADV_DELETE, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_adv_start(btsrv_le_adv_handle_t handle, btsrv_le_adv_start_pararm_t *param)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE || !param) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_adv_handle_t) + sizeof(btsrv_le_adv_start_pararm_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_adv_handle_t));
	offset += sizeof(btsrv_le_adv_handle_t);
	bt_mem_cpy(&buf[offset], (uint8_t *)param, sizeof(btsrv_le_adv_start_pararm_t));
	offset += sizeof(btsrv_le_adv_start_pararm_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_ADV, BTSRV_MSG_ID_LE_ADV_START, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_adv_stop(btsrv_le_adv_handle_t handle)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_adv_handle_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_adv_handle_t));
	offset += sizeof(btsrv_le_adv_handle_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_ADV, BTSRV_MSG_ID_LE_ADV_STOP, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_adv_set_adv_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	if (!data || data->count == 0) {
		return BT_STATUS_INVALID_PARAM;
	}
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t status = btsrv_le_adv_set_adv_data(handle, data);

	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_le_adv_set_scan_rsp_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	if (!data || data->count == 0) {
		return BT_STATUS_INVALID_PARAM;
	}
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t status = btsrv_le_adv_set_scan_rsp_data(handle, data);

	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_le_adv_update_param(btsrv_le_adv_handle_t handle, struct bt_le_adv_param *param)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (!param || handle == BTSRV_LE_ADV_INVALID_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_adv_handle_t) + sizeof(struct bt_le_adv_param));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_adv_handle_t));
	offset += sizeof(btsrv_le_adv_handle_t);
	bt_mem_cpy(&buf[offset], (uint8_t *)param, sizeof(struct bt_le_adv_param));
	offset += sizeof(struct bt_le_adv_param);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_ADV, BTSRV_MSG_ID_LE_ADV_UPDATE_PARAM, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;

}

