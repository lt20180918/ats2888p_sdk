/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice spp
 */
#include "btsrv_inner.h"

#include "btif_spp.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_br_conn.h"

struct btsrv_spp_priv {
	uint8_t spp_id;		/* spp_id from spp stack */
	uint8_t app_id;		/* app_id from spp manager */
	uint8_t connected:1;
	uint8_t active_connect:1;
	uint8_t uuid[BTSRV_SPP_UUID_LEN];
	struct bt_conn *conn;
};

static struct btsrv_spp_priv spp_priv[CONFIG_MAX_SPP_CHANNEL];
static btsrv_spp_evt_callback spp_user_callback;

typedef struct {
	struct bt_conn* conn;
	uint32_t val;
} btsrv_spp_stack_data_t;

static bt_status_t btsrv_spp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static struct btsrv_spp_priv *btsrv_spp_find(uint8_t spp_id, uint8_t app_id, uint8_t *uuid)
{
	int i;
	struct btsrv_spp_priv *spp_info = NULL;

	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		if (spp_id) {
			if (spp_priv[i].spp_id == spp_id) {
				spp_info = &spp_priv[i];
				break;
			}
		} else if (app_id) {
			if (spp_priv[i].app_id == app_id) {
				spp_info = &spp_priv[i];
				break;
			}
		} else if (uuid) {
			if (!bt_mem_cmp(spp_priv[i].uuid, uuid, BTSRV_SPP_UUID_LEN)) {
				spp_info = &spp_priv[i];
				break;
			}
		} else {
			if (!spp_priv[i].app_id) {
				spp_info = &spp_priv[i];
				spp_info->active_connect = 0;
				break;
			}
		}
	}

	return spp_info;
}

static void btsrv_spp_free(struct btsrv_spp_priv *spp_info)
{
	bt_mem_set(spp_info, 0, sizeof(struct btsrv_spp_priv));
}

static void spp_connect_failed(struct bt_conn *conn, uint8_t spp_id)
{
	btsrv_spp_stack_data_t* param = (btsrv_spp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_spp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("[BTSRV][SPP]conn fail, OOM");
		return;
	}
	param->conn = conn;
	param->val = spp_id;
	btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_CONNECT_FAILED, (uint8_t*)param, sizeof(btsrv_spp_stack_data_t));
}

static void spp_connected_cb(struct bt_conn *conn, uint8_t spp_id)
{
	btsrv_spp_stack_data_t* param = (btsrv_spp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_spp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("[BTSRV][SPP]conn cb, OOM");
		return;
	}
	param->conn = conn;
	param->val = spp_id;
	btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_CONNECTED, (uint8_t*)param, sizeof(btsrv_spp_stack_data_t));
}

static void spp_disconnected_cb(struct bt_conn *conn, uint8_t spp_id)
{
	btsrv_spp_stack_data_t* param = (btsrv_spp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_spp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("[BTSRV][SPP]disc cb, OOM");
		return;
	}
	param->conn = conn;
	param->val = spp_id;
	btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_DISCONNECTED, (uint8_t*)param, sizeof(btsrv_spp_stack_data_t));
}

static void spp_recv_cb(struct bt_conn *conn, uint8_t spp_id, uint8_t *data, uint16_t len)
{
	/* Callback by hci_rx thread, in negative priority,
	 * just check spp_user_callback is enough, not need to lock.
	 */

	struct btsrv_spp_priv *p_spp;

	p_spp = btsrv_spp_find(spp_id, 0, NULL);
	if (p_spp && spp_user_callback) {
		btsrv_spp_evt_received_data_ind_t event = {0};
		event.app_id = p_spp->app_id;
		event.data = data;
		event.len = (uint32_t)len;
		spp_user_callback(BTSRV_SPP_EVENT_RECEIVED_DATA_IND, (void*)&event);
	}
}

static const struct bt_spp_app_cb spp_app_cb = {
	.connect_failed = spp_connect_failed,
	.connected = spp_connected_cb,
	.disconnected = spp_disconnected_cb,
	.recv = spp_recv_cb,
};

static void btsrv_spp_reg(btsrv_spp_reg_param_t *param)
{
	struct btsrv_spp_priv *p_spp;
	btsrv_spp_evt_register_cnf_t event = {0};

	p_spp = btsrv_spp_find(0, 0, param->uuid);
	if (p_spp) {
		event.app_id = param->app_id;
		event.result = BT_STATUS_DISALLOW;
		spp_user_callback(BTSRV_SPP_EVENT_REGISTER_CFM, (void*)&event);
		BT_LOG_WRN("[BTSRV][SPP]Already Reg.");
		return;
	}

	p_spp = btsrv_spp_find(0, 0, NULL);
	if (!p_spp) {
		event.app_id = param->app_id;
		event.result = BT_STATUS_CONN_NOT_EXIST;
		spp_user_callback(BTSRV_SPP_EVENT_REGISTER_CFM, (void*)&event);
		BT_LOG_WRN("[BTSRV][SPP]Reg fail, no idle");
		return;
	}

	p_spp->connected = 0;
	p_spp->conn = NULL;
	bt_mem_cpy(p_spp->uuid, param->uuid, BTSRV_SPP_UUID_LEN);

	p_spp->app_id = param->app_id;
	p_spp->spp_id = hostif_bt_spp_register_service(param->uuid);
	if (p_spp->spp_id == 0) {
		btsrv_spp_free(p_spp);
		if (spp_user_callback) {
			event.app_id = param->app_id;
			event.result = BT_STATUS_DEVICE_NOT_EXIST;
			spp_user_callback(BTSRV_SPP_EVENT_REGISTER_CFM, (void*)&event);
		}
		BT_LOG_WRN("[BTSRV][SPP]Reg fail.");
	} else {
		if (spp_user_callback) {
			event.app_id = param->app_id;
			event.result = BT_STATUS_SUCCESS;
			spp_user_callback(BTSRV_SPP_EVENT_REGISTER_CFM, (void*)&event);
		}
		BT_LOG_INF("[BTSRV][SPP]Reg, app_id %d, spp_id 0x%x", p_spp->app_id, p_spp->spp_id);
	}
}

static void btsrv_spp_connect(btsrv_spp_connect_param_t *param)
{
	struct btsrv_spp_priv *p_spp;
	struct bt_conn *conn;
	uint8_t connect_uuid[16], i;
	btsrv_spp_evt_connect_cnf_t event = {0};

	char addr_str[BT_ADDR_STR_LEN];
	hostif_bt_addr_to_str(&param->addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("[BTSRV][SPP]conn addr: %s", addr_str);

	conn = btsrv_rdm_find_conn_by_addr(&param->addr);
	if (conn == NULL) {
		BT_LOG_WRN("[BTSRV][SPP]BR not connected");
		event.result = BT_STATUS_CONN_NOT_EXIST;
		goto connect_failed;
	}

	p_spp = btsrv_spp_find(0, 0, NULL);
	if (!p_spp) {
		BT_LOG_WRN("[BTSRV][SPP] Not more dev");
		event.result = BT_STATUS_DEVICE_NOT_EXIST;
		goto connect_failed;
	}

	for (i = 0; i < 16; i++) {
		connect_uuid[i] = param->uuid[15 - i];
	}

	p_spp->connected = 0;
	p_spp->conn = NULL;
	p_spp->active_connect = 1;
	bt_mem_cpy(p_spp->uuid, param->uuid, BTSRV_SPP_UUID_LEN);
	p_spp->app_id = param->app_id;
	p_spp->spp_id = hostif_bt_spp_connect(conn, connect_uuid);
	if (p_spp->spp_id == 0) {
		BT_LOG_WRN("[BTSRV][SPP]no spp id!");
		btsrv_spp_free(p_spp);
		event.result = BT_STATUS_FAIL;
		goto connect_failed;
	}

	return;

connect_failed:
	{
		event.app_id = param->app_id;
		spp_user_callback(BTSRV_SPP_EVENT_CONNECT_CFM, (void*)&event);
	}
}

static void btsrv_spp_disconnect(uint8_t app_id)
{
	struct btsrv_spp_priv *p_spp;
	bt_status_t ret = BT_STATUS_FAIL;
	p_spp = btsrv_spp_find(0, app_id, NULL);
	if (p_spp) {
		ret = hostif_bt_spp_disconnect(p_spp->spp_id);
		BT_LOG_INF("[BTSRV][SPP]disc req, app:%d, spp:0x%x, ret:0x%x", app_id, p_spp->spp_id, ret);
	} else {
		BT_LOG_WRN("[BTSRV][SPP]not found!");
	}
}

static void btsrv_spp_connect_failed(struct bt_conn *conn, uint8_t spp_id)
{
	struct btsrv_spp_priv *spp_info = NULL;

	spp_info = btsrv_spp_find(spp_id, 0, NULL);
	if (!spp_info) {
		BT_LOG_WRN("[BTSRV][SPP]conn fail, Not find: %d", spp_id);
		return;
	}

	if (spp_user_callback) {
		btsrv_spp_evt_connect_cnf_t event = {0};
		event.app_id = spp_info->app_id;
		event.result = BT_STATUS_FAIL;
		spp_user_callback(BTSRV_SPP_EVENT_CONNECT_CFM, (void*)&event);
	}

	if (spp_info->active_connect) {
		btsrv_spp_free(spp_info);
	}
}

static void btsrv_spp_connected(struct bt_conn *conn, uint8_t spp_id)
{
	struct btsrv_spp_priv *spp_info = NULL;

	spp_info = btsrv_spp_find(spp_id, 0, NULL);
	if (!spp_info) {
		BT_LOG_WRN("[BTSRV][SPP]connected,Not find %d.", spp_id);
		return;
	}

	if (spp_info->connected) {
		BT_LOG_INF("[BTSRV][SPP]Connected yet.");
		return;
	}

	spp_info->connected = 1;
	spp_info->conn = conn;

	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_SPP,  BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	if (spp_user_callback) {
		btsrv_spp_evt_connect_cnf_t event = {0};
		void *peer_addr = btsrv_rdm_get_addr_by_conn(conn);
		event.app_id = spp_info->app_id;
		event.result = BT_STATUS_SUCCESS;
		bt_mem_cpy(event.addr.val, (uint8_t*)peer_addr, BT_ADDR_SIZE);
		spp_user_callback(BTSRV_SPP_EVENT_CONNECT_CFM, (void*)&event);
	}

	btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_SPP, 0);
}

static void btsrv_spp_disconnected(struct bt_conn *conn, uint8_t spp_id)
{
	struct btsrv_spp_priv *spp_info = NULL;

	spp_info = btsrv_spp_find(spp_id, 0, NULL);
	if (!spp_info) {
		BT_LOG_WRN("[BTSRV][SPP] disc, no found:%d", spp_id);
		return;
	}

	if (!spp_info->connected) {
		BT_LOG_INF("[BTSRV][SPP]Already disc.");
		if (spp_info->active_connect) {
			if (spp_user_callback) {
				btsrv_spp_evt_connect_cnf_t event = {0};
				event.app_id = spp_info->app_id;
				event.result = BT_STATUS_CONN_NOT_EXIST;
				spp_user_callback(BTSRV_SPP_EVENT_CONNECT_CFM, (void*)&event);
			}
			btsrv_spp_free(spp_info);
		}
		return;
	}

	spp_info->connected = 0;
	spp_info->conn = NULL;

	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_SPP,  BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	if (spp_user_callback) {
		btsrv_spp_evt_disconnect_ind_t event = {0};
		event.app_id = spp_info->app_id;
		event.result = BT_STATUS_SUCCESS;
		spp_user_callback(BTSRV_SPP_EVENT_DISCONNECT_IND, (void*)&event);
	}

	if (spp_info->active_connect) {
		btsrv_spp_free(spp_info);
	}

	btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_SPP, 0);
}

bt_status_t btsrv_spp_send_data(uint8_t app_id, uint8_t *data, uint32_t len)
{
	struct btsrv_spp_priv *p_spp;
	bt_status_t ret = BT_STATUS_SUCCESS;

	p_spp = btsrv_spp_find(0, app_id, NULL);
	if (p_spp) {
		ret = hostif_bt_spp_send_data(p_spp->spp_id, data, len);
	} else {
		ret = BT_STATUS_CONN_NOT_EXIST;
	}

	return ret;
}

int btsrv_spp_init(btsrv_spp_evt_callback cb)
{
	BT_LOG_INF("[BTSRV][SPP] init.");
	spp_user_callback = cb;
	btsrv_message_handler_register(BTSRV_MSG_MODULE_SPP, btsrv_spp_message_handler);
	hostif_bt_spp_register_cb((struct bt_spp_app_cb *)&spp_app_cb);
	return 0;
}

static bt_status_t btsrv_spp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	BT_LOG_INF("[BTSRV][SPP]recv msg, id:0x%x, data:0x%x, len:%d", id, data, len);

	switch (id) {
		case BTSRV_MSG_ID_SPP_STOP:
		{
			spp_user_callback = NULL;
			break;
		}
		case BTSRV_MSG_ID_SPP_REGISTER:
		{
			btsrv_spp_reg((btsrv_spp_reg_param_t *)data);
			break;
		}
		case BTSRV_MSG_ID_SPP_CONNECT:
		{
			btsrv_spp_connect((btsrv_spp_connect_param_t *)data);
			break;
		}
		case BTSRV_MSG_ID_SPP_DISCONNECT:
		{
			btsrv_spp_disconnect(data[0]);
			break;
		}
		case BTSRV_MSG_ID_SPP_CONNECT_FAILED:
		{
			//BT_LOG_INF("MSG_BTSRV_SPP_CONNECT_FAILED\n");
			btsrv_spp_stack_data_t* p_param = (btsrv_spp_stack_data_t*)data;
			btsrv_spp_connect_failed(p_param->conn, p_param->val);
			break;
		}
		case BTSRV_MSG_ID_SPP_CONNECTED:
		{
			BT_LOG_INF("MSG_BTSRV_SPP_CONNECTED\n");
			btsrv_spp_stack_data_t* p_param = (btsrv_spp_stack_data_t*)data;
			btsrv_spp_connected(p_param->conn, p_param->val);
			break;
		}
		case BTSRV_MSG_ID_SPP_DISCONNECTED:
		{
			//BT_LOG_INF("MSG_BTSRV_SPP_DISCONNECTED\n");
			btsrv_spp_stack_data_t* p_param = (btsrv_spp_stack_data_t*)data;
			btsrv_spp_disconnected(p_param->conn, p_param->val);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}


int btsrv_spp_sync_get_info(struct bt_conn *conn, void *info)
{
	int i;
	struct btsrv_sync_spp_info *local_info = info;

	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		local_info->info[i].spp_id = spp_priv[i].spp_id;
		local_info->info[i].app_id = spp_priv[i].app_id;
		local_info->info[i].connected = spp_priv[i].connected;
		local_info->info[i].active_connect = spp_priv[i].active_connect;
		local_info->info[i].conn_for_spp = (conn == spp_priv[i].conn) ? 1 : 0;
	}

	return 0;
}

int btsrv_spp_sync_set_info(struct bt_conn *conn, void *info)
{
	int i, j, still_connected;
	struct btsrv_spp_priv *spp_info;
	struct btsrv_sync_spp_info *remote_info = info;
	uint8_t local_pre_connected;

	/* Check connected */
	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		if (remote_info->info[i].spp_id && remote_info->info[i].connected && remote_info->info[i].conn_for_spp) {
			spp_info = btsrv_spp_find(remote_info->info[i].spp_id, 0, NULL);
			if(!spp_info){
				return -1;
			}
			local_pre_connected = spp_info->connected;
			spp_info->spp_id = remote_info->info[i].spp_id;
			spp_info->app_id = remote_info->info[i].app_id;
			spp_info->connected = remote_info->info[i].connected;
			spp_info->active_connect = remote_info->info[i].active_connect;
			spp_info->conn = conn;

			if (local_pre_connected != spp_info->connected) {
				uint32_t *p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
				if (!p_conn) {
					BT_LOG_ERR("OOM");
					return -1;
				}
				p_conn[0] = (uint32_t)conn;
				btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SPP_CONNECTED, (uint8_t*)p_conn, sizeof(void*));
				if (spp_user_callback) {
					btsrv_spp_evt_snoop_connected_ind_t event = {0};
					event.app_id = spp_info->app_id;
					event.active_connect = (bool)spp_info->active_connect;
					spp_user_callback(BTSRV_SPP_EVENT_SNOOP_CONNECTED_IND, (void*)&event);
				}
			}
		}
	}

	/* Check disconnected */
	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		spp_info = &spp_priv[i];
		if (spp_info->spp_id && spp_info->connected && spp_info->conn == conn) {
			still_connected = 0;
			for (j = 0; j < CONFIG_MAX_SPP_CHANNEL; j++) {
				if (spp_info->spp_id == remote_info->info[j].spp_id &&
					remote_info->info[j].connected && remote_info->info[j].conn_for_spp) {
					still_connected = 1;
					break;
				}
			}

			if (!still_connected) {
				spp_info->connected = 0;
				spp_info->conn = NULL;

				uint32_t *p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
				if (!p_conn) {
					BT_LOG_ERR("OOM");
					return -1;
				}
				p_conn[0] = (uint32_t)conn;
				btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SPP_DISCONNECTED, (uint8_t*)p_conn, sizeof(void*));

				if (spp_user_callback) {
					btsrv_spp_evt_snoop_disconnect_ind_t event = {0};
					event.app_id = spp_info->app_id;
					spp_user_callback(BTSRV_SPP_EVENT_SNOOP_DISCONNECT_IND, (void*)&event);
				}

				if (spp_info->active_connect) {
					btsrv_spp_free(spp_info);
				}
			}
		}
	}

	return 0;
}

void btsrv_spp_snoop_link_disconnected_clear(struct bt_conn *conn)
{
	int i;
	struct btsrv_spp_priv *spp_info;

	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		spp_info = &spp_priv[i];
		if (spp_info->spp_id && spp_info->connected && spp_info->conn == conn) {
			spp_info->connected = 0;
			spp_info->conn = NULL;
			uint32_t *p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
			if (!p_conn) {
				BT_LOG_ERR("OOM");
				return;
			}
			p_conn[0] = (uint32_t)conn;
			btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SPP_DISCONNECTED, (uint8_t*)p_conn, sizeof(void*));

			if (spp_user_callback) {
				btsrv_spp_evt_snoop_disconnect_ind_t event = {0};
				event.app_id = spp_info->app_id;
				spp_user_callback(BTSRV_SPP_EVENT_SNOOP_DISCONNECT_IND, (void*)&event);
			}

			if (spp_info->active_connect) {
				btsrv_spp_free(spp_info);
			}
		}
	}
}

void btsrv_spp_dump_info(void)
{
	int i;
	struct btsrv_spp_priv *spp_info;

	bt_printf("Btsrv spp info\n");
	for (i = 0; i < CONFIG_MAX_SPP_CHANNEL; i++) {
		spp_info = &spp_priv[i];
		if (spp_info->conn) {
			bt_printf("Spp hdl 0x%x spp_id %d app_id %d connected %d active_connect %d\n",
					hostif_bt_conn_get_handle(spp_info->conn), spp_info->app_id, spp_info->app_id,
					spp_info->connected, spp_info->active_connect);
		}
	}
	bt_printf("\n");
}
