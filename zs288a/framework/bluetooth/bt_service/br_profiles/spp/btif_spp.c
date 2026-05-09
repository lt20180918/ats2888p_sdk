/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt spp interface
 */
#include "btif_spp.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "btsrv_spp_internal.h"

bt_status_t btif_spp_start(btsrv_spp_evt_callback cb)
{
	int prio;

	prio = bt_os_thread_set_negative_prio();
	btsrv_spp_init(cb);
	bt_os_thread_revert_prio(prio);

	return BT_STATUS_SUCCESS;
}

bt_status_t btif_spp_register_service(btsrv_spp_reg_param_t *param)
{
	uint8_t* msg_param = NULL;
	uint8_t msg_len = sizeof(btsrv_spp_reg_param_t);

	if (!param || !param->app_id) {
		return BT_STATUS_INVALID_PARAM;
	}

	msg_param = btsrv_message_alloc(msg_len);
	if (!msg_param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	bt_mem_cpy(msg_param, param, msg_len);
	return btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_REGISTER, msg_param, msg_len);
}

bt_status_t btif_spp_connect(btsrv_spp_connect_param_t *param)
{
	uint8_t* msg_param = NULL;
	uint8_t msg_len = sizeof(btsrv_spp_connect_param_t);

	if (!param->app_id) {
		return BT_STATUS_INVALID_PARAM;
	}

	msg_param = btsrv_message_alloc(msg_len);
	if (!msg_param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	bt_mem_cpy(msg_param, param, msg_len);
	return btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_CONNECT, msg_param, msg_len);
}

bt_status_t btif_spp_send_data(uint8_t app_id, uint8_t *data, uint32_t len)
{
	bt_status_t status = BT_STATUS_FAIL;
	int prio = 0;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_spp_send_data(app_id, data, len);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_spp_disconnect(uint8_t app_id)
{
	uint8_t* param = btsrv_message_alloc(sizeof(uint8_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	*param = app_id;
	return btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_DISCONNECT, param, sizeof(uint8_t));
}

bt_status_t btif_spp_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_SPP, BTSRV_MSG_ID_SPP_STOP, NULL, 0);
}

