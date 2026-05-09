/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt hid interface
 */

#include "btif_hid.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_hid_internal.h"

int btif_hid_register_sdp(struct bt_sdp_attribute *hid_attrs, uint8_t attrs_size)
{
	uint32_t* p_param = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t) * 2);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_param[0] = (uint32_t)hid_attrs;
	p_param[1] = attrs_size;
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_REGISTER, (uint8_t*)p_param, sizeof(uint32_t) * 2);
}

int btif_hid_send_ctrl_data(uint16_t hdl, uint8_t report_type, uint8_t *data, uint32_t len)
{
	struct bt_hid_report* repo = (struct bt_hid_report*)btsrv_message_alloc(sizeof(struct bt_hid_report));
	if (!repo) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	repo->hdl = hdl;
	repo->report_type = report_type;
	repo->len = len;
	bt_mem_cpy(repo->data, data, len);
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_SEND_CTRL_DATA, (uint8_t*)repo, sizeof(struct bt_hid_report));
}

int btif_hid_send_intr_data(uint16_t hdl, uint8_t report_type,uint8_t *data, uint32_t len)
{
	struct bt_hid_report* repo = (struct bt_hid_report*)btsrv_message_alloc(sizeof(struct bt_hid_report));
	if (!repo) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	repo->hdl = hdl;
	repo->report_type = report_type;
	repo->len = len;
	bt_mem_cpy(repo->data, data, len);
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_SEND_INTR_DATA, (uint8_t*)repo, sizeof(struct bt_hid_report));
}

int btif_hid_send_rsp(uint16_t hdl, uint8_t status)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_handle[0] = hdl;
	p_handle[1] = status;
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_SEND_RSP, (uint8_t*)p_handle, sizeof(uint16_t) * 2);
}

int btif_hid_connect(uint16_t hdl)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = hdl;
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_CONNECT, (uint8_t*)p_handle, sizeof(uint16_t));
}

int btif_hid_disconnect(uint16_t hdl)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = hdl;
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_DISCONNECT, (uint8_t*)p_handle, sizeof(uint16_t));
}

int btif_hid_start(btsrv_hid_callback cb)
{
	int status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_hid_init(cb);
	bt_os_thread_revert_prio(prio);
	return status;
}

int btif_hid_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_STOP, NULL, 0);
}
