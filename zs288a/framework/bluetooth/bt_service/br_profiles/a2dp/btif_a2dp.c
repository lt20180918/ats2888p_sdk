/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt a2dp interface
 */

#include "btsrv_inner.h"
#include "bt_os.h"
#include "btif_a2dp.h"
#include "btsrv_a2dp_internal.h"
#include "btsrv_message.h"

bt_status_t btif_a2dp_start(btsrv_a2dp_init_t* param, btsrv_a2dp_evt_callback cb)
{
	int32_t prio = bt_os_thread_set_negative_prio();
	bt_status_t status = btsrv_a2dp_init(param, cb);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_a2dp_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_STOP, NULL, 0);
}

bt_status_t btif_a2dp_connect(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_CONNECT_TO, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_a2dp_disconnect(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_DISCONNECT, (uint8_t*)p_handle, sizeof(uint16_t));
}

/* delay_time: 1/10 milliseconds */
bt_status_t btif_a2dp_send_delayreport(uint16_t acl_handle, uint16_t delay)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_handle[0] = acl_handle;
	p_handle[1] = delay;
	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_SEND_DELAY_REPORT, (uint8_t*)p_handle, sizeof(uint16_t) * 2);
}

bt_status_t btif_a2dp_set_codec_avaialbe(btsrv_a2dp_codec_t codec, bool avaliable)
{
	uint32_t param = codec << 16;
	param |= avaliable ? 0x1 : 0;

	uint32_t* p_data = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_data = param;
	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_SET_CODEC_AVALIABLE, (uint8_t*)p_data, sizeof(uint32_t));
}

uint16_t btif_a2dp_get_stream_channel_id(uint16_t hdl)
{
	int prio;
	uint16_t cid;

	prio = bt_os_thread_set_negative_prio();
	cid = btsrv_a2dp_get_stream_channel_cid(hdl);
	bt_os_thread_revert_prio(prio);
	return cid;
}


bt_status_t btif_a2dp_user_stream_start(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;

	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_USER_STREAM_START, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_a2dp_user_stream_suspend(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;

	return btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_USER_STREAM_SUSPEND, (uint8_t*)p_handle, sizeof(uint16_t));
}


