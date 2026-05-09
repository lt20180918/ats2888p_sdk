/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt hid interface
 */

#include "btsrv_inner.h"
#include "btsrv_message.h"
#include "bt_status.h"
#include "bt_memory.h"
#include "bt_os.h"
#include "btsrv_message.h"
#include "btsrv_did_internal.h"

bt_status_t btif_did_start(btsrv_did_evt_callback cb)
{
	int32_t prio = bt_os_thread_set_negative_prio();
	bt_status_t status = btsrv_did_init(cb);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_did_register_sdp(uint8_t *data, uint32_t len)
{
	uint8_t* p_param = btsrv_message_alloc(len);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(p_param, data, len);
	return btsrv_message_send(BTSRV_MSG_MODULE_DID, BTSRV_MSG_ID_DID_REGISTER, p_param,len);
}

bt_status_t btif_did_discover(uint16_t acl_handle)
{
	uint16_t* p_param = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_param[0] = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_DID, BTSRV_MSG_ID_DID_DISCOVER, (uint8_t*)p_param, sizeof(uint16_t));
}

