/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt pbap interface
 */
#include "btif_mapc.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_map_internal.h"

int btif_map_start(void)
{
	int status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_map_init();
	bt_os_thread_revert_prio(prio);
	return status;
}

int btif_map_client_connect(struct bt_map_connect_param *param)
{
	if (!param || !param->app_id || !param->cb) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(sizeof(struct bt_map_connect_param));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	bt_mem_cpy(p_param, param, sizeof(struct bt_map_connect_param));
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_CONNECT, p_param, sizeof(struct bt_map_connect_param));
}

int btif_map_client_set_folder(struct bt_map_set_folder_param *param)
{
	if (!param || !param->app_id) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(sizeof(struct bt_map_set_folder_param));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	bt_mem_cpy(p_param, param, sizeof(struct bt_map_set_folder_param));
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_SET_FOLDER, p_param, sizeof(struct bt_map_set_folder_param));
}

int btif_map_get_folder_listing(uint8_t app_id)
{
	int id = app_id;

	if (!id) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(1);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	p_param[0] = app_id;
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_GET_FOLDERLISTING, p_param, 1);
}

int btif_map_get_messages_listing(struct bt_map_get_messages_listing_param *param)
{
	if (!param || !param->app_id) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(sizeof(struct bt_map_get_messages_listing_param));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	bt_mem_cpy(p_param, param, sizeof(struct bt_map_get_messages_listing_param));
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_GET_MESSAGESLISTING, p_param, sizeof(struct bt_map_get_messages_listing_param));
}

int btif_map_get_message(struct bt_map_get_param *param)
{
	if (!param || !param->app_id ||
		!param->cb || !param->map_path) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(sizeof(struct bt_map_get_param));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	bt_mem_cpy(p_param, param, sizeof(struct bt_map_get_param));
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_GET_MESSAGE, p_param, sizeof(struct bt_map_get_param));
}

int btif_map_abort_get(uint8_t app_id)
{
	int id = app_id;

	if (id == 0) {
		return -EINVAL;
	}
	uint8_t* p_param = btsrv_message_alloc(1);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	p_param[0] = app_id;
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_ABORT_GET, p_param, 1);
}

int btif_map_client_disconnect(uint8_t app_id)
{
	int id = app_id;

	if (id == 0) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(1);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	p_param[0] = app_id;
	return btsrv_message_send(BTSRV_MSG_MODULE_MAPC, BTSRV_MSG_ID_MAPC_DISCONNECT, p_param, 1);
}

