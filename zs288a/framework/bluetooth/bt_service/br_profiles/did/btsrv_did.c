/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice did
 */
#include "btsrv_inner.h"
#include "btsrv_message.h"
#include "bt_status.h"
#include "btsrv_did_internal.h"
#include <acts_bluetooth/host_interface.h>

static btsrv_did_evt_callback s_did_evt_cb = NULL;

static bt_status_t btsrv_did_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void _btsrv_did_sdp_complete_cb(struct bt_conn *conn,uint16_t vendor_id,uint16_t product_id)
{
	BT_LOG_INF("VID: %x, PID: %x", vendor_id, product_id);
	uint32_t* p_param = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t)* 3);
	if (!p_param) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_param[0] = (uint32_t)conn;
	p_param[1] = vendor_id;
	p_param[2] = product_id;
	btsrv_message_send(BTSRV_MSG_MODULE_DID, BTSRV_MSG_ID_DID_DISCOVER_COMPLETE, (uint8_t *)p_param, sizeof(uint32_t) * 3);
}

bt_status_t btsrv_did_init(btsrv_did_evt_callback cb)
{
	s_did_evt_cb = cb;
	return btsrv_message_handler_register(BTSRV_MSG_MODULE_DID, btsrv_did_message_handler);
}

static bt_status_t btsrv_did_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_DID_REGISTER:
			hostif_bt_did_register_sdp((struct device_id_info *)data);
			break;
		case BTSRV_MSG_ID_DID_DISCOVER:
		{
			uint16_t* p_handle = (uint16_t*)data;
			struct bt_conn* conn  = hostif_bt_conn_lookup_by_handle(p_handle[0]);
			if (!conn) {
				BT_LOG_ERR("NO This Conn: %d", p_handle[0]);
				btsrv_did_evt_discover_complete_cfm_t disc_cmpl;
				disc_cmpl.status = BT_STATUS_CONN_NOT_EXIST;
				disc_cmpl.vendor_id = 0;
				disc_cmpl.product_id = 0;
				if (s_did_evt_cb){
					s_did_evt_cb(p_handle[0], BTSRV_DID_EVT_DISCOVER_COMPLETE_CFM, &disc_cmpl);
				}
				break;
			}
			hostif_bt_did_discover(conn, _btsrv_did_sdp_complete_cb);
			break;
		}
		case BTSRV_MSG_ID_DID_DISCOVER_COMPLETE:
		{
			if (!s_did_evt_cb) {
				break;
			}
			uint32_t* p_param = (uint32_t*)data;
			uint16_t acl_handle = hostif_bt_conn_get_handle((struct bt_conn*)p_param[0]);
			btsrv_did_evt_discover_complete_cfm_t disc_cmpl;
			disc_cmpl.status = BT_STATUS_SUCCESS;
			disc_cmpl.vendor_id = p_param[1];
			disc_cmpl.product_id = p_param[2];
			s_did_evt_cb(acl_handle, BTSRV_DID_EVT_DISCOVER_COMPLETE_CFM, &disc_cmpl);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

