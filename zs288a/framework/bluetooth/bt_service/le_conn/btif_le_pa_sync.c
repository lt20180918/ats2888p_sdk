/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btif LE periodic advertising interface
 */

#include "bt_types.h"
#include "bt_memory.h"
#include "bt_os.h"

#include "btsrv_message.h"

#include "btif_le_pa_sync.h"
#include "btsrv_le_pa_sync.h"

bt_status_t btif_le_pa_sync_register_callback(btsrv_le_pa_sync_event_callback cb)
{
	if (!cb) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_sync_register_callback(cb);

	bt_os_thread_revert_prio(prio);
	return ret;
}

bt_status_t btif_le_pa_sync_unregister_callback(btsrv_le_pa_sync_event_callback cb)
{
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_sync_unregister_callback(cb);

	bt_os_thread_revert_prio(prio);
	return ret;
}

btsrv_le_pa_sync_handle_t btif_le_pa_sync_create(struct bt_le_per_adv_sync_param *param)
{
	if (!param) {
		return BTSRV_LE_INVALID_PA_SYNC_HANDLE;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	btsrv_le_pa_sync_handle_t handle = btsrv_le_pa_sync_create(param);

	bt_os_thread_revert_prio(prio);
	return handle;
}

bt_status_t btif_le_pa_sync_data_recv_start(btsrv_le_pa_sync_handle_t handle)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_pa_sync_handle_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_pa_sync_handle_t));
	offset += sizeof(btsrv_le_pa_sync_handle_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA_SYNC, BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_START, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_pa_sync_data_recv_stop(btsrv_le_pa_sync_handle_t handle)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_pa_sync_handle_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_pa_sync_handle_t));
	offset += sizeof(btsrv_le_pa_sync_handle_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA_SYNC, BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_STOP, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_pa_sync_terminate(btsrv_le_pa_sync_handle_t handle)
{
	bt_status_t err = 0;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_pa_sync_handle_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_pa_sync_handle_t));
	offset += sizeof(btsrv_le_pa_sync_handle_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA_SYNC, BTSRV_MSG_ID_LE_PA_SYNC_TERMINATE, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_pawr_sync_subevent(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_sync_subevent_params *param)
{
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE || !param) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pawr_sync_subevent(handle, param);

	bt_os_thread_revert_prio(prio);
	return ret;
}

bt_status_t btif_le_pawr_send_rsp_data(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_response_params *param, bt_le_ad_data_t *data)
{
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE || !param
		|| !data || !data->count || !data->data) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pawr_send_rsp_data(handle, param, data);

	bt_os_thread_revert_prio(prio);
	return ret;
}

bt_status_t btif_le_pa_sync_send_past_info(btsrv_le_pa_sync_handle_t handle, uint16_t acl_handle, uint16_t service_data)
{
	if (handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_sync_send_past_info(handle, acl_handle, service_data);

	bt_os_thread_revert_prio(prio);
	return ret;
}

bt_status_t btif_le_pa_sync_past_create(struct bt_le_per_adv_sync_transfer_param *param, uint16_t acl_handle)
{
	if (!param) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_sync_past_create(param, acl_handle);

	bt_os_thread_revert_prio(prio);
	return ret;
}

bt_status_t btif_le_pa_sync_past_create_cancel(uint16_t acl_handle)
{
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_sync_past_create_cancel(acl_handle);

	bt_os_thread_revert_prio(prio);
	return ret;
}

