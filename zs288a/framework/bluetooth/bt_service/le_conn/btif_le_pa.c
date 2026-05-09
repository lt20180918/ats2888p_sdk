/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btif LE periodic advertising interface
 */

#include "btif_le_pa.h"
#include "bt_memory.h"
#include "btsrv_le_pa.h"
#include "btsrv_message.h"
#include "bt_os.h"

bt_status_t btif_le_pa_set_param(btsrv_le_adv_handle_t handle, btsrv_le_pa_param_t *pa_param,
					btsrv_le_pawr_param_t *ext_pawr_param, btsrv_le_pa_event_callback cb)
{
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE || !pa_param || !cb) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_set_param(handle, pa_param, ext_pawr_param, cb);

	bt_os_thread_revert_prio(prio);

	return ret;
}

bt_status_t btif_le_pa_start(btsrv_le_adv_handle_t handle)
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

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA, BTSRV_MSG_ID_LE_PA_START, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_pa_stop(btsrv_le_adv_handle_t handle)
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

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA, BTSRV_MSG_ID_LE_PA_STOP, buf, offset);
	if (err) {
		btsrv_message_free(buf);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t btif_le_pa_set_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE || !data) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_set_data(handle, data);

	bt_os_thread_revert_prio(prio);

	return ret;
}

bt_status_t btif_le_pa_send_past_info(btsrv_le_adv_handle_t handle, uint16_t acl_handle, uint16_t service_data)
{
	if (handle == BTSRV_LE_ADV_INVALID_HANDLE) {
		return BT_STATUS_INVALID_PARAM;
	}

	int32_t prio = bt_os_thread_set_negative_prio();

	bt_status_t ret = btsrv_le_pa_send_past_info(handle, acl_handle, service_data);

	bt_os_thread_revert_prio(prio);

	return ret;
}

