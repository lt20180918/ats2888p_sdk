/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv br connection api interface
 */
#include "bt_os.h"
#include "bt_memory.h"
#include "btsrv_inner.h"
#include "btif_br_conn.h"
#include "btsrv_message.h"
#include "btsrv_br_connect_internal.h"
#include "btsrv_br_inquiry.h"

bt_status_t btif_br_conn_start(btsrv_br_conn_init_t* param, btsrv_br_evt_callback cb)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_init(param, cb);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_CONNECT_STOP, NULL, 0);
}


bt_status_t btif_br_conn_inquiry_enable(btsrv_br_conn_inquiry_param_t* param)
{
	uint32_t len = sizeof(btsrv_br_conn_inquiry_param_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, param, len);
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ENABLE_INQUIRY, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_conn_inquiry_disable(void)
{
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_DISABLE_INQUIRY, NULL, 0);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
	}
	return ret;
}

bt_status_t btif_br_conn_scan_enable(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param)
{
	uint32_t len = sizeof(btsrv_br_conn_scan_param_t) + sizeof(bt_gap_scan_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, param, sizeof(btsrv_br_conn_scan_param_t));
	msg[sizeof(btsrv_br_conn_scan_param_t)] = scan;
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ENABLE_SCAN, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_connect(bt_addr_t *bd)
{
	uint32_t len = sizeof(bt_addr_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, bd, len);
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_CONNECT_TO, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_disconnect(uint16_t acl_handle)
{
	uint8_t* msg = btsrv_message_alloc(sizeof(uint16_t));
	if (!msg) {
		return BT_STATUS_OOM;
	}
	uint16_t* handle = (uint16_t*)msg;
	*handle = acl_handle;
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_DISCONNECT, msg, sizeof(msg));
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_connect_cancel(bt_addr_t *bd)
{
	uint32_t len = sizeof(bt_addr_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, bd, len);
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_CANCEL_CONNECT, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_conn_read_remote_name(bt_addr_t* addr)
{
	uint32_t len = sizeof(bt_addr_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, addr, len);
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_READ_REMOTE_NAME, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_conn_read_remote_name_cancel(bt_addr_t* addr)
{
	uint32_t len = sizeof(bt_addr_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	bt_mem_cpy(msg, addr, len);
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_READ_REMOTE_NAME_CANCEL, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_conn_switch_role(uint16_t acl_handle, bt_gap_role_t role)
{
	uint32_t len = sizeof(uint16_t) + sizeof(bt_gap_role_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	uint16_t* handle = (uint16_t*)msg;
	*handle = acl_handle;
	bt_gap_role_t* _role = (bt_gap_role_t*)&msg[sizeof(uint16_t)];
	*_role = role;

	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SWITCH_ROLE, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_gap_role_t btif_br_conn_get_role(uint16_t acl_handle)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_get_role(acl_handle);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_global_sniff_enable(bool enable, btsrv_br_conn_sniff_param_t* sniff)
{
	uint8_t len = 1;
	if (sniff) {
		len += sizeof(btsrv_br_conn_sniff_param_t);
	}
	uint8_t* msg = (uint8_t*)btsrv_message_alloc(2 + sizeof(btsrv_br_conn_sniff_param_t));
	if (!msg) {
		return BT_STATUS_OOM;
	}
	msg[0] = len;
	msg[1] = enable ? 1: 0;
	if (sniff) {
		bt_mem_cpy(msg + 2, sniff, sizeof(btsrv_br_conn_sniff_param_t));
	}
	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_GLOABL_SNIFF_ENABLE, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}


bt_status_t btif_br_conn_sniff_enable(uint16_t acl_handle, bool enable)
{
	uint32_t len = sizeof(uint16_t) + sizeof(bool);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	uint16_t* handle = (uint16_t*)msg;
	*handle = acl_handle;
	bool* _enable = (bool*)&msg[sizeof(uint16_t)];
	*_enable = enable;

	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ENABLE_SNIFF, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bt_status_t btif_br_conn_set_connection_timeout(uint16_t acl_handle, uint16_t timeout)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_set_connection_timeout(acl_handle, timeout);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_link_key_response(btsrv_br_conn_link_key_t* key)
{
	return BT_STATUS_SUCCESS;
}

bt_status_t btif_br_conn_user_confirm_response(bt_addr_t* addr, bool accept)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_user_confirm_response(addr, accept);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_passkey_confirm_response(bt_addr_t* addr, uint32_t value)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_passkey_confirm_response(addr, value);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_pin_code_confirm_response(bt_addr_t* addr, uint8_t len, uint8_t* pin_code)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_pin_code_confirm_response(addr, len, pin_code);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_disconnect_by_type(btsrv_br_conn_type_t type)
{
	uint32_t len = sizeof(btsrv_br_conn_type_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	btsrv_br_conn_type_t* _type = (btsrv_br_conn_type_t*)msg;
	*_type = type;

	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_DISCONNECT_BY_TYPE, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return BT_STATUS_SUCCESS;
}

uint8_t btif_br_conn_get_connected_device_num(btsrv_br_conn_type_t type)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = btsrv_br_conn_get_connected_device_num(type);
	bt_os_thread_revert_prio(flags);
	return ret;
}

btsrv_br_conn_profile_mask_t btif_br_conn_get_connected_profile_state(uint16_t acl_handle)
{
	int flags;
	btsrv_br_conn_profile_mask_t state;
	flags = bt_os_thread_set_negative_prio();
	state = btsrv_br_conn_get_connected_profile_state(acl_handle);
	bt_os_thread_revert_prio(flags);
	return state;
}

bt_status_t btif_br_conn_setup_qos(uint16_t acl_handle, btsrv_br_conn_qos_param_t* param)
{
	if (!param) {
		return BT_STATUS_INVALID_PARAM;
	}
	uint32_t len = sizeof(uint16_t) + sizeof(btsrv_br_conn_qos_param_t);
	uint8_t* msg = btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	uint16_t* handle = (uint16_t*)msg;
	*handle = acl_handle;
	bt_mem_cpy(&msg[sizeof(uint16_t)], param, sizeof(btsrv_br_conn_qos_param_t));

	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SETUP_QOS, msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free(msg);
	}
	return ret;
}

bool btif_br_conn_link_is_idle(void)
{
	int flags;

	flags = bt_os_thread_set_negative_prio();
	bool idle = btsrv_br_conn_link_is_idle();
	bt_os_thread_revert_prio(flags);
	return idle;
}

bt_gap_conn_type_t btif_br_conn_get_type(uint16_t handle)
{
	int ret, flags;

	flags = bt_os_thread_set_negative_prio();
	ret = hostif_bt_conn_get_type_by_handle(handle);
	bt_os_thread_revert_prio(flags);
	return ret;
}

bt_status_t btif_br_conn_adjust_link_time(uint16_t acl_handle, uint16_t time)
{
	uint32_t len = sizeof(uint16_t) * 2;
	uint16_t* msg = (uint16_t*)btsrv_message_alloc(len);
	if (!msg) {
		return BT_STATUS_OOM;
	}
	msg[0] = acl_handle;
	msg[1] = time;

	bt_status_t ret = btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ADJUST_LINK_TIME, (uint8_t*)msg, len);
	if (ret) {
		BT_LOG_ERR("Send msg failed");
		btsrv_message_free((uint8_t*)msg);
	}
	return ret;
}

