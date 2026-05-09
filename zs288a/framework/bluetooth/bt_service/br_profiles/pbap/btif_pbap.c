/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt pbap interface
 */

#include "btif_pbapc.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_pbapc_internal.h"

int btif_pbap_start(void)
{
	int status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_pbap_init();
	bt_os_thread_revert_prio(prio);
	return status;
}

int btif_pbap_get_phonebook(struct bt_get_pb_param *param)
{
	if (!param || !param->app_id ||
		!param->cb || !param->pb_path) {
		return -EINVAL;
	}
	uint8_t* p_param = btsrv_message_alloc(sizeof(struct bt_get_pb_param));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	bt_mem_cpy(p_param, param, sizeof(struct bt_get_pb_param));
	return btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_GET_PB, p_param, sizeof(struct bt_get_pb_param));
}

int btif_pbap_abort_get(uint8_t app_id)
{
	int id = app_id;

	if (id == 0) {
		return -EINVAL;
	}

	uint8_t* p_param = btsrv_message_alloc(sizeof(uint8_t));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return -ENOMEM;
	}
	p_param[0] = app_id;
	return btsrv_message_send(BTSRV_MSG_MODULE_PBAPC, BTSRV_MSG_ID_PBAPC_ABORT_GET, p_param, sizeof(uint8_t));
}
