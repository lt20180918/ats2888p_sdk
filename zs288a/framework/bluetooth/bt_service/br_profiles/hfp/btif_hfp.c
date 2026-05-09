/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv hfp api interface
 */

#include "btsrv_inner.h"
#include "bt_os.h"
#include "btsrv_br_conn.h"
#include "btsrv_hfp_internal.h"

#include "btsrv_message.h"
#include "bt_status.h"
#include "bt_memory.h"
#include "btif_hfp.h"

bt_status_t btif_hfp_start(btsrv_hfp_init_t* init_param, btsrv_hfp_evt_callback hfp_cb)
{
	bt_status_t status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_hfp_init(init_param, hfp_cb);
	bt_os_thread_revert_prio(prio);
	return status;
}

bt_status_t btif_hfp_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_STOP, NULL, 0);
}

bt_status_t btif_hfp_connect(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	*p_handle = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_CONNECT_TO, (uint8_t*)p_handle, sizeof(uint16_t));
}


#if 0
int btif_sco_get_pending_pkt(uint16_t acl_handle, btsrv_sco_pending_pkt_t* pending_ptk /*Out Param*/)
{
	int status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_sco_get_pending_pkt(acl_handle, pending_ptk);
	bt_os_thread_revert_prio(prio);
	return status;
}
#endif

bt_status_t btif_hfp_dial_number(uint16_t acl_handle, const char* number, uint8_t number_len)
{
	if (!number || !number_len) {
		return BT_STATUS_INVALID_PARAM;
	}

	uint8_t len = number_len + 5;
	uint8_t* p_msg = btsrv_message_alloc(len);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	uint16_t* p_hdl = (uint16_t*)p_msg;
	p_hdl[0] = acl_handle;
	p_hdl[1] = number_len;
	strcpy(p_msg + (sizeof(uint16_t) * 2), number);
	p_msg[len - 1] = 0;

	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_DIAL_NUM, p_msg, len);
}

bt_status_t btif_hfp_dial_last_number(uint16_t acl_hdl)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_handle[0] = acl_hdl;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_DIAL_LAST_NUM, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_hfp_dial_memory(uint16_t acl_hdl, uint16_t location)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_msg[0] = acl_hdl;
	p_msg[1] = location;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_DIAL_MEMORY, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_sync_mic_gain(uint16_t acl_handle, uint8_t volume)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_msg[0] = acl_handle;
	p_msg[1] = volume;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_SYNC_MIC_GAIN, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_sync_speaker_gain(uint16_t acl_handle, uint8_t volume)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	p_msg[0] = acl_handle;
	p_msg[1] = volume;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_SYNC_SPEAKER_GAIN, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_accept_call(uint16_t acl_handle, bool accept)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_msg[0] = acl_handle;
	p_msg[1] = accept ? 1 : 0;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_ACCEPT_CALL, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_hangup_call(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_handle[0] = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_HANGUP_CALL, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_hfp_disable_nrec(uint16_t acl_handle)
{
	uint16_t* p_handle = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_handle) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_handle[0] = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_DISABLE_NREC, (uint8_t*)p_handle, sizeof(uint16_t));
}

bt_status_t btif_hfp_call_hold(uint16_t acl_handle, btsrv_hfp_chld_op_t op, uint8_t index)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 3);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_msg[0] = acl_handle;
	p_msg[1] = op;
	p_msg[2] = index;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_CALL_HOLD_OP, (uint8_t*)p_msg, sizeof(uint16_t) * 3);
}

bt_status_t btif_hfp_enable_voice_recognition(uint16_t acl_handle, bool enable)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_msg[0] = acl_handle;
	p_msg[1] = enable;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_ENABLE_VOICE_RECOGNITION, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_send_vendor_cmd(uint16_t acl_handle,btsrv_hfp_vendor_cmd_response_t rsp_type, const char* cmd, const char* rsp_prefix)
{
	if (!acl_handle || !cmd) {
		BT_LOG_ERR("Invalid param");
		return BT_STATUS_INVALID_PARAM;
	}
	uint16_t cmd_len = strlen(cmd);
	uint16_t prefix_len = strlen(rsp_prefix);
	uint8_t len = sizeof(uint16_t) + cmd_len + prefix_len + 8;
	uint8_t* p_cmd = btsrv_message_alloc(len);
	if (!p_cmd) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	bt_mem_set(p_cmd, 0, len);
	uint16_t* p_hdl = (uint16_t*)p_cmd;
	p_hdl[0] = acl_handle;
	p_hdl[1] = rsp_type;
	p_hdl[2] = cmd_len;
	bt_mem_cpy(&p_cmd[6], cmd, cmd_len);

	if (rsp_prefix) {
		bt_mem_cpy(&p_cmd[7 + cmd_len], rsp_prefix, prefix_len);
	}

	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_HF_SEND_AT_COMMAND, p_cmd, len);
}


bt_status_t btif_hfp_audio_transfer(uint16_t acl_handle, btsrv_hfp_audio_transfer_direction_t dir)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t) * 2);
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_msg[0] = acl_handle;
	p_msg[1] = dir;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_AUDIO_TRANSFER, (uint8_t*)p_msg, sizeof(uint16_t) * 2);
}

bt_status_t btif_hfp_audio_disconnect(uint16_t acl_handle)
{
	uint16_t* p_msg = (uint16_t*)btsrv_message_alloc(sizeof(uint16_t));
	if (!p_msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	p_msg[0] = acl_handle;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_SCO_DISCONNECT, (uint8_t*)p_msg, sizeof(uint16_t));
}

bt_status_t btif_hfp_audio_send_data(uint16_t acl_handle, uint8_t* data, uint16_t len)
{
	int status;
	int prio;

	prio = bt_os_thread_set_negative_prio();
	status = btsrv_hfp_audio_send_data(acl_handle, data, len);
	bt_os_thread_revert_prio(prio);
	return status;
}
