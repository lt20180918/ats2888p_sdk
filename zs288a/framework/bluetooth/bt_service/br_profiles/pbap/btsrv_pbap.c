/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice pbap
 */
#include "btsrv_inner.h"

#include "btif_pbapc.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_pbapc_internal.h"
#include "btsrv_br_conn.h"

#define BTSRV_PBAP_AUTO_GET_PB  (0x1 << 7)

struct btsrv_pbap_priv {
	struct bt_conn *conn;
	uint8_t app_id;	/* ID from bt manager */
	uint8_t user_id;	/* ID from pbap client */
	char *path;
	uint8_t connected:1;
	uint8_t auto_getpb:1;
	btsrv_pbap_callback cb;
};

struct btsrv_pbap_stack_info {
	struct bt_conn *conn;
	uint8_t user_id;
	uint32_t data;
};

static struct btsrv_pbap_priv pbap_priv[CONFIG_MAX_PBAP_CONNECT];

static bt_status_t btsrv_pbap_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void *btsrv_pbap_find_free_priv(void)
{
	int i;

	for (i = 0; i < CONFIG_MAX_PBAP_CONNECT; i++) {
		if (pbap_priv[i].app_id == 0) {
			return &pbap_priv[i];
		}
	}

	return NULL;
}

static void btsrv_pbap_free_priv(struct btsrv_pbap_priv *info)
{
	bt_mem_set(info, 0, sizeof(struct btsrv_pbap_priv));
}

static void *btsrv_pbap_find_priv_by_app_id(uint8_t app_id)
{
	int i;

	for (i = 0; i < CONFIG_MAX_PBAP_CONNECT; i++) {
		if (pbap_priv[i].app_id == app_id) {
			return &pbap_priv[i];
		}
	}

	return NULL;
}

static void *btsrv_pbap_find_priv_by_user_id(struct bt_conn *conn, uint8_t user_id)
{
	int i;

	for (i = 0; i < CONFIG_MAX_PBAP_CONNECT; i++) {
		if (pbap_priv[i].user_id == user_id && pbap_priv[i].conn == conn) {
			return &pbap_priv[i];
		}
	}

	return NULL;
}

static void btsrv_pbap_connect_failed_cb(struct bt_conn *conn, uint8_t user_id)
{
	struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)btsrv_message_alloc(sizeof(struct btsrv_pbap_stack_info));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->user_id = user_id;
	btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_CONNECT_FAILED, (uint8_t*)param, sizeof(struct btsrv_pbap_stack_info));
}

static void btsrv_pbap_connected_cb(struct bt_conn *conn, uint8_t user_id)
{
	struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)btsrv_message_alloc(sizeof(struct btsrv_pbap_stack_info));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->user_id = user_id;
	btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_CONNECTED, (uint8_t*)param, sizeof(struct btsrv_pbap_stack_info));
}

void btsrv_pbap_disconnected_cb(struct bt_conn *conn, uint8_t user_id)
{
	BT_LOG_INF("disconn id: %d", user_id);
	struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)btsrv_message_alloc(sizeof(struct btsrv_pbap_stack_info));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->user_id = user_id;
	btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_DISCONNECTED, (uint8_t*)param, sizeof(struct btsrv_pbap_stack_info));
}

static void btsrv_pbap_recv_cb(struct bt_conn *conn, uint8_t user_id, struct parse_vcard_result *result, uint8_t array_size)
{
	/* Callback by hci_rx thread, in negative priority,
	 * is better send message to bt service, process by btservice??
	 */
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_user_id(conn, user_id);

	if (!info) {
		return;
	}

	info->cb(BTSRV_PBAP_VCARD_RESULT, info->app_id, result, array_size);
}

static void btsrv_pbap_notify_pb_size(struct bt_conn *conn, uint8_t user_id, const char* path, uint16_t size)
{
	struct btsrv_pbap_stack_info* stack_info = (struct btsrv_pbap_stack_info*)btsrv_message_alloc(sizeof(struct btsrv_pbap_stack_info));
	stack_info->conn = conn;
	stack_info->user_id = user_id;
	stack_info->data = size;
	btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_GET_PB_SIZE_RESULT, (uint8_t*)stack_info, sizeof(struct btsrv_pbap_stack_info));
}

static const struct bt_pbap_client_user_cb pbap_client_cb = {
	.connect_failed = btsrv_pbap_connect_failed_cb,
	.connected = btsrv_pbap_connected_cb,
	.disconnected = btsrv_pbap_disconnected_cb,
	.recv = btsrv_pbap_recv_cb,
	.notify_pb_size = btsrv_pbap_notify_pb_size,
};

void btsrv_pbap_get_phonebook(uint8_t app_id, uint16_t max_size)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_app_id(app_id);

	if (!info) {
		info->cb(BTSRV_PBAP_DISCONNECTED, app_id, NULL, 0);
		return;
	}

	hostif_bt_pbap_client_get_phonebook(info->conn,info->user_id, info->path, max_size);
}

void btsrv_pbap_get_phonebook_size(uint8_t app_id)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_app_id(app_id);

	if (!info) {
		info->cb(BTSRV_PBAP_DISCONNECTED, app_id, NULL, 0);
		return;
	}

	hostif_bt_pbap_client_get_phonebook_size(info->conn, info->user_id, info->path);
}

static void btsrv_pbap_abort_get(uint8_t app_id)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_app_id(app_id);

	if (!info) {
		return;
	}

	hostif_bt_pbap_client_abort_get(info->conn, info->user_id);
}

void btsrv_pbap_disconnect(uint8_t app_id)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_app_id(app_id);

	if (!info) {
		BT_LOG_ERR("No info, appid: %d", app_id);
		return;
	}
	BT_LOG_INF("disc, appid: %d", app_id);
	hostif_bt_pbap_client_disconnect(info->conn, info->user_id);
}

static void btsrv_pbap_connect_failed(struct bt_conn *conn, uint8_t user_id)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_user_id(conn, user_id);

	if (!info) {
		return;
	}

	info->cb(BTSRV_PBAP_CONNECT_FAILED, info->app_id, NULL, 0);
	btsrv_pbap_free_priv(info);
}

static void btsrv_pbap_connected(struct bt_conn *conn, uint8_t user_id)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_user_id(conn, user_id);

	if (!info) {
		return;
	}

	if (info->connected) {
		BT_LOG_INF("Already connected\n");
		return;
	}

	info->connected = 1;
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_PBAPC, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	btsrv_pbap_evt_connect_cfm_t conn_cfm;
	conn_cfm.acl_handle = hostif_bt_conn_get_handle(conn);
	info->cb(BTSRV_PBAP_CONNECTED, info->app_id, &conn_cfm, sizeof(conn_cfm));
	if (info->auto_getpb) {
		btsrv_pbap_get_phonebook(info->app_id, 0xFFFF);
	}
}

static void btsrv_pbap_disconnected(struct bt_conn *conn, uint8_t user_id)
{
	BT_LOG_INF("disconn id: %d", user_id);
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_user_id(conn, user_id);

	if (!info) {
		return;
	}

	if (!info->connected) {
		BT_LOG_INF("Connect failed\n");
	}

	info->connected = 0;

	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_PBAPC, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	btsrv_pbap_evt_disconnect_ind_t disconn_ind;
	disconn_ind.acl_handle = hostif_bt_conn_get_handle(conn);
	info->cb(BTSRV_PBAP_DISCONNECTED, info->app_id, &disconn_ind, sizeof(disconn_ind));
	btsrv_pbap_free_priv(info);
}

static void btsrv_pbap_get_phonebook_size_result(struct btsrv_pbap_stack_info* stack_info)
{
	struct btsrv_pbap_priv *info = btsrv_pbap_find_priv_by_user_id(stack_info->conn, stack_info->user_id);
	if (!info) {
		return;
	}
	//info->cb(BTSRV_PBAP_PHONEBOOK_SIZE, info->app_id, (uint8_t*)&stack_info->data, sizeof(uint16_t));
}


void btsrv_pbap_connect(struct bt_get_pb_param* param)
{
	BT_LOG_INF("path: %s\n", param->pb_path);
	struct btsrv_pbap_priv *info = btsrv_pbap_find_free_priv();
	struct bt_conn *conn = btsrv_rdm_find_conn_by_addr(&param->bd);

	if (!info || !conn) {
		param->cb(BTSRV_PBAP_CONNECT_FAILED, param->app_id, NULL, 0);
		return;
	}

	if (param->app_id & BTSRV_PBAP_AUTO_GET_PB) {
		info->auto_getpb = 1;
		param->app_id &= ~BTSRV_PBAP_AUTO_GET_PB;
	}
	info->conn = conn;
	info->app_id = param->app_id;
	info->path = param->pb_path;
	info->cb = param->cb;
	info->user_id = hostif_bt_pbap_client_connect(info->conn, (struct bt_pbap_client_user_cb *)&pbap_client_cb);
	if (!info->user_id) {
		info->cb(BTSRV_PBAP_CONNECT_FAILED, param->app_id, NULL, 0);
		btsrv_pbap_free_priv(info);
	}
}

int btsrv_pbap_init(void)
{
	btsrv_message_handler_register(BTSRV_MSG_MODULE_PBAPC, btsrv_pbap_message_handler);
	return 0;
}

static bt_status_t btsrv_pbap_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	BT_LOG_INF("Id: %x, data: %x, len: %d", id, (uint32_t)data, len);
	switch (id) {
		case BTSRV_MSG_ID_PBAPC_CONNECT_FAILED:
		{
			struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)data;
			btsrv_pbap_connect_failed(param->conn, param->user_id);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_CONNECTED:
		{
			struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)data;
			btsrv_pbap_connected(param->conn, param->user_id);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_DISCONNECTED:
		{
			struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)data;
			btsrv_pbap_disconnected(param->conn, param->user_id);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_GET_PB_SIZE:
		{
			btsrv_pbap_get_phonebook_size(data[0]);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_GET_PB_SIZE_RESULT:
		{
			struct btsrv_pbap_stack_info* param = (struct btsrv_pbap_stack_info*)data;
			btsrv_pbap_get_phonebook_size_result(param);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_GET_PB:
		{
			struct bt_get_pb_param* param = (struct bt_get_pb_param *)data;
			param->app_id |= BTSRV_PBAP_AUTO_GET_PB;
			btsrv_pbap_connect(param);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_ABORT_GET:
		{
			btsrv_pbap_abort_get(data[0]);
			break;
		}
		case BTSRV_MSG_ID_PBAPC_DISCONNECT:
		{
			btsrv_pbap_disconnect(data[0]);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

