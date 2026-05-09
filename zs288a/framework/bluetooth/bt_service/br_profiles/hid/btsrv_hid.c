/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice hid
 */
#include "btsrv_inner.h"
#include "btif_hid.h"
#include "btsrv_base.h"
#include "btsrv_message.h"
#include "bt_debug.h"
#include "btsrv_br_conn.h"
#include <acts_bluetooth/hid.h>

static btsrv_hid_callback hid_user_callback;
static bt_status_t btsrv_hid_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void btsrv_hid_user_callback(struct bt_conn *conn, btsrv_hid_event_e event, void *packet, int size)
{
	if (hid_user_callback) {
		hid_user_callback(hostif_bt_conn_get_handle(conn), event, packet, size);
	}
}

static void hid_connected_cb(struct bt_conn *conn)
{
	uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
	if (!p_conn) {
		BT_LOG_ERR("OOM");
		return;
	}
	*p_conn = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_CONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
}

static void hid_disconnected_cb(struct bt_conn *conn)
{
	uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
	if (!p_conn) {
		BT_LOG_ERR("OOM");
		return;
	}
	*p_conn = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_DISCONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
}

static void hid_event_cb(struct bt_conn *conn, uint8_t event, uint8_t *data, uint16_t len)
{
	BT_LOG_INF("evt: %d, len: %d", event, len);
	uint8_t buf_len = sizeof(struct hid_stack_report) + 4;
	uint8_t* param = btsrv_message_alloc(buf_len);
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}

	bt_mem_set(param, 0, buf_len);
	param[0] = event;
	struct hid_stack_report* repo = (struct hid_stack_report*)&param[4];
	if (data) {
		bt_mem_cpy(repo, data, sizeof(struct hid_stack_report));
	}

	repo->conn = conn;

	btsrv_message_send(BTSRV_MSG_MODULE_HID, BTSRV_MSG_ID_HID_EVENT_CB, (uint8_t*)repo, buf_len);
}

static void hid_event_proc(void *data, uint8_t event)
{
	int cb_ev = -1;
	struct hid_stack_report *stack_report = data;
	struct bt_hid_report hid_report;

	/* Callback by hci_rx thread, in negative priority,
	 * just check hid_user_callback is enough, not need to lock.
	 */
	switch(event){
	case BT_HID_EVENT_GET_REPORT:
		cb_ev = BTSRV_HID_GET_REPORT;
		break;
	case BT_HID_EVENT_SET_REPORT:
		cb_ev = BTSRV_HID_SET_REPORT;
		break;
	case BT_HID_EVENT_GET_PROTOCOL:
		cb_ev = BTSRV_HID_GET_PROTOCOL;
		break;
	case BT_HID_EVENT_SET_PROTOCOL:
		cb_ev = BTSRV_HID_SET_PROTOCOL;
		break;
	case BT_HID_EVENT_INTR_DATA:
		cb_ev = BTSRV_HID_INTR_DATA;
		break;
	case BT_HID_EVENT_UNPLUG:
		cb_ev = BTSRV_HID_UNPLUG;
		break;
	case BT_HID_EVENT_SUSPEND:
		cb_ev = BTSRV_HID_SUSPEND;
		break;
	case BT_HID_EVENT_EXIT_SUSPEND:
		cb_ev = BTSRV_HID_EXIT_SUSPEND;
		break;
	}

	if (cb_ev >= 0) {
		bt_mem_set(&hid_report, 0, sizeof(hid_report));
		hid_report.hdl = hostif_bt_conn_get_handle(stack_report->conn);
		hid_report.report_type = stack_report->report_type;
		hid_report.has_size = stack_report->has_size;
		hid_report.len = stack_report->len;
		if (stack_report->len) {
			bt_mem_cpy(hid_report.data, stack_report->data, stack_report->len);
		}

		btsrv_hid_user_callback(stack_report->conn, cb_ev, &hid_report, sizeof(hid_report));
	}
}

static const struct bt_hid_app_cb hid_app_cb = {
	.connected = hid_connected_cb,
	.disconnected = hid_disconnected_cb,
	.event_cb = hid_event_cb,
};

void btsrv_hid_connect(struct bt_conn *conn)
{
	int ret;

	if (conn && !btsrv_rdm_is_hid_connected(conn)) {
		ret = hostif_bt_hid_connect(conn);
		if (!ret) {
			BT_LOG_INF("Connect hid");
		} else {
			BT_LOG_ERR("Connect hid failed %d", ret);
		}
	}
}

static void btsrv_hid_connect_by_hdl(uint16_t hdl)
{
	struct bt_conn *conn;

	if (!hdl) {
		return;
	}

	conn = btsrv_rdm_find_conn_by_hdl(hdl);
	if (conn) {
		btsrv_hid_connect(conn);
	}
}

static void btsrv_hid_disconnect_by_hdl(uint16_t hdl)
{
	struct bt_conn *conn;

	if (hdl) {
		conn = btsrv_rdm_find_conn_by_hdl(hdl);
		if (conn && btsrv_rdm_is_hid_connected(conn)) {
			BT_LOG_INF("hid_disconnect");
			hostif_bt_hid_disconnect(conn);
		}
	}
}

static void btsrv_hid_connected(struct bt_conn *conn)
{
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_HID, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);

	btsrv_hid_evt_connect_cfm_t conn_cfm;
	conn_cfm.acl_handle = hostif_bt_conn_get_handle(conn);
	btsrv_hid_user_callback(conn, BTSRV_HID_CONNECTED, &conn_cfm, sizeof(conn_cfm));
}

static void btsrv_hid_disconnected(struct bt_conn *conn)
{
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_HID, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);

	btsrv_hid_evt_disconnect_ind_t disconn_ind;
	disconn_ind.acl_handle = hostif_bt_conn_get_handle(conn);
	btsrv_hid_user_callback(conn, BTSRV_HID_DISCONNECTED, &disconn_ind, sizeof(disconn_ind));
}

static int btsrv_hid_send_ctrl_data(struct bt_hid_report *report)
{
	struct bt_conn *conn;

	if (report->hdl) {
		conn = btsrv_rdm_find_conn_by_hdl(report->hdl);
	} else {
		conn = btsrv_rdm_hid_get_actived();
	}

	if(conn) {
		return hostif_bt_hid_send_ctrl_data(conn, report->report_type, report->data, report->len);
	}

	return 0;
}

static int btsrv_hid_send_intr_data(struct bt_hid_report * report)
{
	struct bt_conn *conn;

	if (report->hdl) {
		conn = btsrv_rdm_find_conn_by_hdl(report->hdl);
	} else {
		conn = btsrv_rdm_hid_get_actived();
	}

	if (!btsrv_rdm_is_hid_connected(conn)) {
		return -EIO;
	}

	if(conn) {
		return hostif_bt_hid_send_intr_data(conn,report->report_type, report->data, report->len);
	}

	return 0;
}

static int btsrv_hid_send_rsp(uint16_t hdl, uint8_t status)
{
	struct bt_conn *conn = btsrv_rdm_find_conn_by_hdl(hdl);

	return hostif_bt_hid_send_rsp(conn, status);
}

int btsrv_hid_init(btsrv_hid_callback cb)
{
	hid_user_callback = cb;
	btsrv_message_handler_register(BTSRV_MSG_MODULE_HID, btsrv_hid_message_handler);
	hostif_bt_hid_register_cb((struct bt_hid_app_cb *)&hid_app_cb);
	return 0;
}

static bt_status_t btsrv_hid_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_HID_STOP:
		{
			hid_user_callback = NULL;
			break;
		}
		case BTSRV_MSG_ID_HID_REGISTER:
		{
			uint32_t* p_param = (uint32_t*)data;
			hostif_bt_hid_register_sdp((struct bt_sdp_attribute *)p_param[0], p_param[1]);
			break;
		}
		case BTSRV_MSG_ID_HID_CONNECT:
		{
			BT_LOG_INF("BHID connect");
			uint16_t* p_handle = (uint16_t*)data;
			btsrv_hid_connect_by_hdl(p_handle[0]);
			break;
		}
		case BTSRV_MSG_ID_HID_DISCONNECT:
		{
			BT_LOG_INF("BHID disconnect");
			uint16_t* p_handle = (uint16_t*)data;
			btsrv_hid_disconnect_by_hdl(p_handle[0]);
			break;
		}
		case BTSRV_MSG_ID_HID_SEND_RSP:
		{
			uint16_t* p_handle = (uint16_t*)data;
			BT_LOG_INF("BHID send rsp");
			btsrv_hid_send_rsp(p_handle[0], p_handle[1]);
			break;
		}
		case BTSRV_MSG_ID_HID_SEND_INTR_DATA:
		{
			BT_LOG_INF("BHID send intr data");
			btsrv_hid_send_intr_data((struct bt_hid_report*)data);
			break;
		}
		case BTSRV_MSG_ID_HID_SEND_CTRL_DATA:
		{
			BT_LOG_INF("BHID send ctrl data");
			btsrv_hid_send_ctrl_data((struct bt_hid_report*)data);
			break;
		}
		case BTSRV_MSG_ID_HID_CONNECTED:
		{
			BT_LOG_INF("BHID connected");
			uint32_t* p_conn = (uint32_t*)data;
			btsrv_hid_connected((struct bt_conn*)p_conn[0]);
			btsrv_base_set_system_performance(false);
			break;
		}
		case BTSRV_MSG_ID_HID_DISCONNECTED:
		{
			BT_LOG_INF("BHID disconnected");
			uint32_t* p_conn = (uint32_t*)data;
			btsrv_hid_disconnected((struct bt_conn*)p_conn[0]);
			btsrv_base_set_system_performance(false);
			break;
		}
		case BTSRV_MSG_ID_HID_EVENT_CB:
		{
			BT_LOG_INF("BHID event cb");
			hid_event_proc(data + 4, data[0]);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

