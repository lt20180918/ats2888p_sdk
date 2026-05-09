/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt avrcp interface
 */
#include "btsrv_avrcp_internal.h"
#include "btif_avrcp.h"
#include "bt_os.h"
#include "btsrv_message.h"

bt_status_t btif_avrcp_start(btsrv_avrcp_init_t* param, btsrv_avrcp_evt_callback cb)
{
	bt_status_t status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_avrcp_init(param, cb);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t	 btif_avrcp_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_STOP, NULL, 0);
}

bt_status_t btif_avrcp_connect(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_CONNECT_TO, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_avrcp_disconnect(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_DISCONNECT, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_avrcp_send_command(uint16_t acl_handle, btsrv_avrcp_cmd_t cmd)
{
	uint16_t* p_data = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_data[0] = acl_handle;
	p_data[1] = cmd;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_SEND_CMD, (uint8_t*)p_data, sizeof(uint16_t) * 2);
}

btsrv_avrcp_play_status_t btif_avrcp_get_current_play_status(uint16_t acl_handle)
{
	btsrv_avrcp_play_status_t status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_avrcp_get_current_play_status(acl_handle);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_avrcp_get_play_status(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS, (uint8_t*)p_handle, sizeof(uint16_t));
}


bt_status_t btif_avrcp_sync_volume(uint16_t acl_handle, uint8_t volume)
{
	uint16_t* p_data = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_data[0] = acl_handle;
	p_data[1] = volume;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_SYNC_VOLUME, (uint8_t*)p_data, sizeof(uint16_t) * 2);
}

bt_status_t btif_avrcp_set_absolute_volume(uint16_t acl_handle, uint8_t volume)
{
	uint16_t* p_data = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_data[0] = acl_handle;
	p_data[1] = volume;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_SET_ABSOLUTE_VOLUME, (uint8_t*)p_data, sizeof(uint16_t) * 2);
}

bt_status_t btif_avrcp_get_element_attributes(uint16_t acl_handle, uint32_t media_attr_id_mask)
{
	btsrv_avrcp_get_element_attr_param_t* p_data = (btsrv_avrcp_get_element_attr_param_t*)btsrv_message_alloc(sizeof(btsrv_avrcp_get_element_attr_param_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_data->acl_handle = acl_handle;
	p_data->media_attr_id_mask = media_attr_id_mask;
	return btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_GET_ELEMENT_ATTR, (uint8_t*)p_data, sizeof(btsrv_avrcp_get_element_attr_param_t));
}

