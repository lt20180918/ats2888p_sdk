/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice hfp
 */
#include "bt_types.h"

#include "btsrv_inner.h"
#include "btsrv_base.h"
#include "btsrv_hfp_internal.h"
#include "btsrv_message.h"
#include "bt_status.h"
#include "bt_memory.h"
#include "btif_hfp.h"
#include "btsrv_br_conn.h"

#define BTSRV_HFP_MAX_CONN 2
#define BTSRV_HFP_MAX_RSP_FERFIX_LEN 32

typedef enum {
	BTSRV_HFP_CONN_STATE_DISCONNECTED = 0,
	BTSRV_HFP_CONN_STATE_CONNECTING,
	BTSRV_HFP_CONN_STATE_DISCONNECTING,
	BTSRV_HFP_CONN_STATE_CONNECTED,
	BTSRV_HFP_CONN_STATE_CALL_ONGOING,
} btsrv_hfp_conn_state_t;

typedef enum {
	BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED =    0x01,
	BTSRV_HFP_CONN_FLAG_VR_ENABLE          = 0x02,
	BTSRV_HFP_CONN_FLAG_PHONE_NUM_NOTIFY   = 0x04,
	BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK      = 0x08,
	BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE   = 0x10,
} btsrv_hfp_conn_flag_t;

typedef enum  {
	/* CIEV call_setup */
	BTSRV_HFP_EVENT_CALL_SETUP_EXITED      = 0,
	BTSRV_HFP_EVENT_CALL_INCOMING          = 1,
	BTSRV_HFP_EVENT_CALL_OUTCOMING         = 2,
	BTSRV_HFP_EVENT_CALL_ALERTED           = 3,
	/* CIEV call */
	BTSRV_HFP_EVENT_CALL_EXITED            = 10,
	BTSRV_HFP_EVENT_CALL_ONGOING           = 11,
	/* CIEV call_held */
	BTSRV_HFP_EVENT_CALL_HELD_EXITED       = 20,
	BTSRV_HFP_EVENT_CALL_MULTIPARTY_HELD   = 21,
	BTSRV_HFP_EVENT_CALL_HELD              = 22,
	/* Sco event */
	BTSRV_HFP_EVENT_SCO_ESTABLISHED        = 30,
	BTSRV_HFP_EVENT_SCO_RELEASED           = 31,
}btsrv_hfp_stack_event;

typedef enum
{
    BTSRV_3WAY_HOLD_NOT_EXIST,
    BTSRV_3WAY_NEW_CALL_IN,
    BTSRV_3WAY_HOLD_EXIST,
} btsrv_3way_status;


typedef enum  {
	BTSRV_HFP_STATE_CALL_IDLE             = 0,
	BTSRV_HFP_STATE_CALL_INCOMING         = 2,
	BTSRV_HFP_STATE_CALL_OUTCOMING        = 3,
	BTSRV_HFP_STATE_CALL_ALERTED          = 4,
	BTSRV_HFP_STATE_CALL_ONGOING          = 5,
	BTSRV_HFP_STATE_CALL_3WAYIN           = 6,
	BTSRV_HFP_STATE_CALL_MULTIPARTY       = 7,
	BTSRV_HFP_STATE_CALL_EXITED           = 10,
	BTSRV_HFP_STATE_CALL_SETUP_EXITED     = 11,
	BTSRV_HFP_STATE_CALL_HELD             = 12,
	BTSRV_HFP_STATE_CALL_MULTIPARTY_HELD  = 13,
	BTSRV_HFP_STATE_CALL_HELD_EXITED      = 14,
}btsrv_hfp_call_state_t;

#define btsrv_hfp_set_flag(flag, bit) ({\
	(flag) |= (bit); \
})

#define btsrv_hfp_reset_flag(flag, bit) ({\
	(flag) &= ~(bit); \
})

#define btsrv_hfp_is_flag(flag, bit)({\
	((flag) & (bit)) ? true : false; \
})

typedef struct {
	btsrv_hfp_conn_state_t state;
	uint8_t active_call:1;		/* Just for debug */
	uint8_t held_call:1;
	uint8_t incoming_call:1;
	uint8_t outgoing_call:1;
	uint8_t three_way_status;
	btsrv_hfp_call_state_t call_state;
	btsrv_hfp_codec_info_t codec;
	uint8_t flag;
	uint16_t acl_handle;
	struct bt_conn* conn;
	struct bt_conn* sco_conn;
	uint8_t rsp_prefix[BTSRV_HFP_MAX_RSP_FERFIX_LEN];
	uint8_t send_cmd[BTSRV_HFP_MAX_RSP_FERFIX_LEN];
} btsrv_hfp_conn_t;

typedef struct {
	btsrv_hfp_codec_mask_t codec_mask;
	btsrv_hfp_evt_callback cb;
	btsrv_hfp_conn_t hfp_conns[BTSRV_HFP_MAX_CONN];
}btsrv_hfp_context_t;

static btsrv_hfp_context_t s_btsrv_hfp_context;

typedef struct {
	struct bt_conn* conn;
	uint32_t val;
	uint32_t type;
	bt_status_t status;
} btsrv_hfp_stack_data_t;


static btsrv_hfp_conn_t* btsrv_hfp_conn_malloc(uint16_t acl_handle)
{
	if (0 == acl_handle) {
		BT_LOG_ERR("Invalid Acl Handle 0");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_HFP_MAX_CONN; i++) {
		if (0 == s_btsrv_hfp_context.hfp_conns[i].acl_handle) {
			s_btsrv_hfp_context.hfp_conns[i].acl_handle = acl_handle;
			return &s_btsrv_hfp_context.hfp_conns[i];
		}
	}

	BT_LOG_ERR("OOM");
	return NULL;
}

static btsrv_hfp_conn_t* btsrv_hfp_conn_find_by_handle(uint16_t acl_handle)
{
	if (0 == acl_handle) {
		BT_LOG_ERR("Invalid Acl Handle 0");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_HFP_MAX_CONN; i++) {
		if (acl_handle == s_btsrv_hfp_context.hfp_conns[i].acl_handle) {
			return &s_btsrv_hfp_context.hfp_conns[i];
		}
	}
	return NULL;
}

static btsrv_hfp_conn_t* btsrv_hfp_conn_find(struct bt_conn* conn)
{
	if (!conn) {
		BT_LOG_ERR("Invalid conn NULL");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_HFP_MAX_CONN; i++) {
		if (conn == s_btsrv_hfp_context.hfp_conns[i].conn) {
			return &s_btsrv_hfp_context.hfp_conns[i];
		}
	}
	return NULL;
}

static void btsrv_hfp_conn_free(btsrv_hfp_conn_t* hfp_conn) {
	if (hfp_conn) {
		bt_mem_set(hfp_conn, 0, sizeof(btsrv_hfp_conn_t));
	}
}

static void _btsrv_hfp_connected_cb(struct bt_conn *conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("Hfp connected %s, conn: %x", addr_str, (uint32_t)conn);
	btsrv_base_set_system_performance(true);
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(hostif_bt_conn_get_handle(conn));
	if (!hfp_conn) {
		hfp_conn = btsrv_hfp_conn_malloc(hostif_bt_conn_get_handle(conn));
		if (!hfp_conn) {
			BT_LOG_ERR("Conn OOM");
			return;
		}
		hfp_conn->conn = conn;
	}
	btsrv_hfp_stack_data_t* p_msg = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!p_msg) {
		BT_LOG_ERR("MSG OOM");
		return;
	}
	p_msg->conn = conn;
	p_msg->status = BT_STATUS_SUCCESS;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_CONNECTED, (uint8_t*)p_msg, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_connected_failed_cb(struct bt_conn *conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("Hfp connected failed %s, conn: %x", addr_str, (uint32_t)conn);

	btsrv_hfp_stack_data_t* p_msg = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!p_msg) {
		BT_LOG_ERR("MSG OOM");
		return;
	}
	p_msg->conn = conn;
	p_msg->status = BT_STATUS_FAIL;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_CONNECTED, (uint8_t*)p_msg, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_disconnected_cb(struct bt_conn *conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("Hfp disconnected %s", addr_str);
	btsrv_base_set_system_performance(true);

	uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
	if (!p_conn) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_conn[0] = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_DISCONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
}

static void _btsrv_hfp_service_cb(struct bt_conn *conn, uint32_t value)
{
	/* CIEV service
	 * 0: No Home/Roam network available.
	 * 1: Home/Roam network available.
	 */
	BT_LOG_INF("hf service %d", value);
}

static void _btsrv_hfp_call_cb(struct bt_conn *conn, uint32_t value)
{
	/* CIEV call
	 * 0: there are no calls in progress
	 * 1: at least one call is in progress
	 */
	BT_LOG_INF("hf call %d", value);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;

	if (value == 0) {
		param->val = BTSRV_HFP_EVENT_CALL_EXITED;
	} else if (value == 1) {
		param->val = BTSRV_HFP_EVENT_CALL_ONGOING;
	}

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_STACK_EVENT, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_call_setup_cb(struct bt_conn *conn, uint32_t value)
{
	/* CIEV call_setup
	 * 0: not currently in call set up
	 * 1: an incoming call process ongoing
	 * 2: an outgoing call set up is ongoing
	 * 3: remote party being alerted in an outgoing call
	 */
	BT_LOG_INF("hf call_setup %d", value);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;

	switch (value) {
	case 0:
		param->val = BTSRV_HFP_EVENT_CALL_SETUP_EXITED;
		break;
	case 1:
		param->val = BTSRV_HFP_EVENT_CALL_INCOMING;
		break;
	case 2:
		param->val = BTSRV_HFP_EVENT_CALL_OUTCOMING;
		break;
	case 3:
		param->val = BTSRV_HFP_EVENT_CALL_ALERTED;
		break;
	}
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_STACK_EVENT, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_call_held_cb(struct bt_conn *conn, uint32_t value)
{
	/* CIEV call_held
	 * 0: No calls held
	 * 1: Call is placed on hold or active/held calls swapped
	 * 2: Call on hold, no active call
	 */
	BT_LOG_INF("hf call_held %d", value);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	switch (value) {
	case 0:
		param->val = BTSRV_HFP_EVENT_CALL_HELD_EXITED;
		break;
	case 1:
		param->val = BTSRV_HFP_EVENT_CALL_MULTIPARTY_HELD;
		break;
	case 2:
		param->val = BTSRV_HFP_EVENT_CALL_HELD;
		break;
	}

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_STACK_EVENT, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_signal_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("hfp signal %u", value);
}

static void _btsrv_hfp_roam_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("Roaming is %s active", value ? "" : "not");
}

static void _btsrv_hfp_battery_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("Battery value: %u", value);
}

static void _btsrv_hfp_ring_cb(struct bt_conn *conn, bool inband)
{
	BT_LOG_INF("Incoming Call...");
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->val = inband;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_RING_INDICATION, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_bsir_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("%s provide in-band ring tones", value ? "" : "not");
}

static void _btsrv_hfp_ccwa_cb(struct bt_conn *conn, uint8_t *buf, uint32_t value)
{
	BT_LOG_INF("Call waiting phone number:%s, type:%d", buf, value);
}

static void _btsrv_hfp_clip_cb(struct bt_conn *conn, uint8_t *buf, uint32_t value)
{
	uint8_t* buffer = btsrv_message_alloc(48);
	int len = 0;

	BT_LOG_INF("Calling line identification phone number:%s, type:%d", buf, value);
	((uint32_t*)buffer)[0] = (uint32_t)conn;
	len = snprintf((char *)&buffer[4], sizeof(buffer) - 4, "%s", buf) + 4;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_PHONE_NUM, buffer, 48);
}

static void _btsrv_hfp_bcs_cb(struct bt_conn *conn, uint32_t codec_id)
{
	BT_LOG_INF("hdl 0x%x codec_id %d", hostif_bt_conn_get_handle(conn), codec_id);

	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->val = codec_id;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_CODEC_INFO, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_bvra_cb(struct bt_conn *conn, uint32_t active)
{
	BT_LOG_INF("Voice recognition is %s in the AG", active ? "enabled" : "disabled");

	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->val = active;

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_SIRI_STATE, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_vgs_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("Gain of Speaker %d", value);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->val = value;

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_SPEAKER_VOLUME_CHANGE, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_vgm_cb(struct bt_conn *conn, uint32_t value)
{
	BT_LOG_INF("Gain of Microphone %d", value);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}
	param->conn = conn;
	param->val = value;

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_MIC_VOLUME_CHANGE, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
}

static void _btsrv_hfp_btrh_cb(struct bt_conn *conn, uint32_t value)
{
	/* CIEV btrh
	 * 0: Incoming call is put on hold in the AG
	 * 1: Held incoming call is accepted in the AG
	 * 2: Held incoming call is rejected in the AG
	 */
	BT_LOG_INF("hf btrh %d", value);
}

static void _btsrv_hfp_cops_cb(struct bt_conn *conn, uint32_t mode, uint32_t format, uint8_t *opt)
{
	BT_LOG_INF("Cops mode %d, format: %d, operator: %s", mode, format, opt);
}

static void _btsrv_hfp_cnum_cb(struct bt_conn *conn, uint8_t *buf, uint32_t value)
{
	BT_LOG_INF("Subscriber Number Information phone number:%s, type:%d", buf, value);
}

static void _btsrv_hfp_clcc_cb(struct bt_conn *conn, uint32_t idx, uint32_t dir, uint32_t status, uint32_t mode, uint32_t mpty)
{
	BT_LOG_INF("list current calls result code, idx: %d, dir: %d,"
				"status: %d, mode: %d, mpty: %d", idx, dir, status, mode, mpty);
}

static void _btsrv_hfp_cmd_complete_cb(struct bt_conn *conn, char* cmd,
				  struct bt_hfp_hf_cmd_complete *cmpl)
{
	uint8_t cmd_len = strlen(cmd);
	int len = cmd_len + 6;
	uint8_t* buffer = btsrv_message_alloc(len);
	memset(buffer, 0, len);

	uint32_t* p_conn = (uint32_t*)buffer;
	p_conn[0] = (uint32_t)conn;
	buffer[4] = cmpl->type;
	bt_mem_cpy(&buffer[5], cmd, cmd_len);

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_CMD_COMPLETE, buffer, len);
}

static void _btsrv_hfp_unsolicited_vendor_cmd_rsp_cb(struct bt_conn *conn, char* cmd, char* data)
{
	uint8_t cmd_len = strlen(cmd);
	uint8_t data_len = strlen(data);
	int len = cmd_len + data_len + 7;
	uint8_t* buffer = btsrv_message_alloc(len);
	memset(buffer, 0, len);

	uint32_t* p_conn = (uint32_t*)buffer;
	p_conn[0] = (uint32_t)conn;
	buffer[4] = cmd_len;
	bt_mem_cpy(&buffer[5], cmd, cmd_len);
	bt_mem_cpy(&buffer[6 + cmd_len], data, data_len);

	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_VENDOR_CMD_RSP, buffer, len);
}


static const struct bt_hfp_hf_cb btsrv_hf_cb = {
	.connect_failed = _btsrv_hfp_connected_failed_cb,
	.connected = _btsrv_hfp_connected_cb,
	.disconnected = _btsrv_hfp_disconnected_cb,
	.service = _btsrv_hfp_service_cb,
	.call = _btsrv_hfp_call_cb,
	.call_setup = _btsrv_hfp_call_setup_cb,
	.call_held = _btsrv_hfp_call_held_cb,
	.signal = _btsrv_hfp_signal_cb,
	.roam = _btsrv_hfp_roam_cb,
	.battery = _btsrv_hfp_battery_cb,
	.ring_indication = _btsrv_hfp_ring_cb,
	.bsir = _btsrv_hfp_bsir_cb,
	.ccwa = _btsrv_hfp_ccwa_cb,
	.clip = _btsrv_hfp_clip_cb,
	.bcs = _btsrv_hfp_bcs_cb,
	.bvra = _btsrv_hfp_bvra_cb,
	.vgs = _btsrv_hfp_vgs_cb,
	.vgm = _btsrv_hfp_vgm_cb,
	.btrh = _btsrv_hfp_btrh_cb,
	.cops = _btsrv_hfp_cops_cb,
	.cnum = _btsrv_hfp_cnum_cb,
	.clcc = _btsrv_hfp_clcc_cb,
	.cmd_complete_cb = _btsrv_hfp_cmd_complete_cb,
	.unsolicited_vendor_cmd_rsp = _btsrv_hfp_unsolicited_vendor_cmd_rsp_cb,
};

bt_status_t btsrv_hfp_user_callback(btsrv_hfp_conn_t *hfp_conn, btsrv_hfp_evt_t event,  void *param)
{
	BT_LOG_DBG("0x%x %d", hfp_conn->acl_handle,event);

	switch (event) {
#if 0
	case BTSRV_HFP_CODEC_INFO:		/* Not need sync codec info */
	case BTSRV_HFP_TIME_UPDATE:		/* Wait todo */
	case BTSRV_HFP_VOLUME_CHANGE:	/* Bt manager sync volume new, is better bt service do it ? */
	case BTSRV_HFP_PHONE_NUM:		/* Phone number direct sync */
	case BTSRV_HFP_GET_BTMGR_STATE:	/* Just for local device */
	case BTSRV_HFP_SET_BTMGR_STATE: /* Just for local device */
	case BTSRV_HFP_SCO:				/* Sync after sco snoop link create */
	case BTSRV_SCO_CONNECTED:		/* Sync after sco snoop link create */
		break;
#endif
	default:
		btsrv_tws_sync_info_type(hfp_conn->conn, BTSRV_SYNC_TYPE_HFP, event);
		break;
	}
	if (s_btsrv_hfp_context.cb) {
		return s_btsrv_hfp_context.cb(hfp_conn->acl_handle, event, param);
	}
	return BT_STATUS_SUCCESS;
}

#if 0
static int _btsrv_hfp_tws_start_call(void)
{
#ifdef CONFIG_SUPPORT_TWS
	uint8_t codec_info[2] = {BT_CODEC_ID_CVSD, 8};
	struct bt_conn *conn = btsrv_rdm_hfp_get_actived_dev();
	if(btsrv_rdm_get_dev_role() == BTSRV_TWS_MASTER){
		btsrv_rdm_hfp_get_codec_info(conn, codec_info, &codec_info[1]);

		btsrv_tws_hfp_start_callout(codec_info[0]);
	}
#endif
	return 0;
}
#endif

int btsrv_hfp_proc_event(struct bt_conn *conn, uint8_t event)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		//BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}

	int old_state = hfp_conn->call_state;
	int new_state = -1;
	int cb_event = -1;
	uint8_t active_call, held_call, incoming_call, outgoing_call;

	int old_three_way_status = hfp_conn->three_way_status;;
	int three_way_status = hfp_conn->three_way_status;;
	active_call = hfp_conn->active_call;
	held_call = hfp_conn->held_call;
	incoming_call = hfp_conn->incoming_call;
	outgoing_call = hfp_conn->outgoing_call;


	switch (event) {
	case BTSRV_HFP_EVENT_CALL_EXITED:
		active_call = 0;
		held_call = 0;
		if (old_state > BTSRV_HFP_STATE_CALL_IDLE) {
			if (!incoming_call && !outgoing_call) {
				new_state = BTSRV_HFP_STATE_CALL_IDLE;
				cb_event = BTSRV_HFP_CALL_STATUS_IDLE;
			} else if (incoming_call == 1) {
				new_state = BTSRV_HFP_STATE_CALL_INCOMING;
				cb_event = BTSRV_HFP_CALL_STATUS_INCOMING;
			} else if (outgoing_call == 1) {
				new_state = BTSRV_HFP_STATE_CALL_OUTCOMING;
				cb_event = BTSRV_HFP_CALL_STATUS_OUTGOING;
			}
		}
		break;
	case BTSRV_HFP_EVENT_CALL_SETUP_EXITED:
		if (incoming_call > 0)
			incoming_call = 0;
		else if (outgoing_call > 0)
			outgoing_call = 0;
		if (old_state == BTSRV_HFP_STATE_CALL_INCOMING ||
			old_state == BTSRV_HFP_STATE_CALL_OUTCOMING ||
			old_state == BTSRV_HFP_STATE_CALL_ALERTED) {
			new_state = BTSRV_HFP_STATE_CALL_IDLE;
			cb_event = BTSRV_HFP_CALL_STATUS_IDLE;
		} else if (old_state == BTSRV_HFP_STATE_CALL_3WAYIN) {
			new_state = BTSRV_HFP_STATE_CALL_ONGOING;
			cb_event = BTSRV_HFP_CALL_STATUS_ACTIVE;
		}
		break;
	case BTSRV_HFP_EVENT_CALL_HELD_EXITED:
		held_call = 0;
		three_way_status = BTSRV_3WAY_HOLD_NOT_EXIST;
		if (old_state == BTSRV_HFP_STATE_CALL_MULTIPARTY) {
			if ((incoming_call + outgoing_call > 0)
				&& active_call){
				new_state = BTSRV_HFP_STATE_CALL_3WAYIN;
				cb_event = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
				three_way_status = BTSRV_3WAY_NEW_CALL_IN;
			} else if (incoming_call == 1) {
				new_state = BTSRV_HFP_STATE_CALL_INCOMING;
				cb_event = BTSRV_HFP_CALL_STATUS_INCOMING;
			} else if (outgoing_call == 1) {
				new_state = BTSRV_HFP_STATE_CALL_OUTCOMING;
				cb_event = BTSRV_HFP_CALL_STATUS_OUTGOING;
			} else {/* to do : held call --> active call */
				new_state = BTSRV_HFP_STATE_CALL_ONGOING;
				cb_event = BTSRV_HFP_CALL_STATUS_ACTIVE;
				active_call = 1;
			}
		}
		break;
	case BTSRV_HFP_EVENT_CALL_HELD:
		new_state = BTSRV_HFP_STATE_CALL_MULTIPARTY;
		cb_event = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
		three_way_status = BTSRV_3WAY_HOLD_EXIST;
		active_call = 0;
		held_call = 1;
		break;
	case BTSRV_HFP_EVENT_CALL_MULTIPARTY_HELD:
		active_call = 1;
		held_call = 1;
		new_state = BTSRV_HFP_STATE_CALL_MULTIPARTY;
		cb_event = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
		three_way_status = BTSRV_3WAY_HOLD_EXIST;
		break;
	case BTSRV_HFP_EVENT_CALL_INCOMING:
		incoming_call = 1;
		if (old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_IDLE) {
			new_state = BTSRV_HFP_STATE_CALL_INCOMING;
			cb_event = BTSRV_HFP_CALL_STATUS_INCOMING;
		} else if (old_state >= BTSRV_HFP_STATE_CALL_ONGOING && old_state <= BTSRV_HFP_STATE_CALL_3WAYIN) {
			new_state = BTSRV_HFP_STATE_CALL_3WAYIN;
			cb_event =BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
			three_way_status = BTSRV_3WAY_NEW_CALL_IN;
		}
		break;
	case BTSRV_HFP_EVENT_CALL_OUTCOMING:
		outgoing_call = 1;
		if (old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_IDLE) {
			new_state = BTSRV_HFP_STATE_CALL_OUTCOMING;
			cb_event = BTSRV_HFP_CALL_STATUS_OUTGOING;
		} else if (old_state >= BTSRV_HFP_STATE_CALL_ONGOING && old_state <= BTSRV_HFP_STATE_CALL_3WAYIN) {
			new_state = BTSRV_HFP_STATE_CALL_3WAYIN;
			cb_event = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
			three_way_status = BTSRV_3WAY_NEW_CALL_IN;
		}
		break;
	case BTSRV_HFP_EVENT_CALL_ONGOING:
		active_call = 1;
		if (old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_INCOMING ||
			old_state == BTSRV_HFP_STATE_CALL_OUTCOMING ||
			old_state == BTSRV_HFP_STATE_CALL_ALERTED) {
			new_state = BTSRV_HFP_STATE_CALL_ONGOING;
			cb_event = BTSRV_HFP_CALL_STATUS_ACTIVE;
		} else if (old_state == BTSRV_HFP_STATE_CALL_3WAYIN) {
			new_state = BTSRV_HFP_STATE_CALL_MULTIPARTY;
			cb_event = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
			three_way_status = BTSRV_3WAY_HOLD_EXIST;
		}
		break;
	case BTSRV_HFP_EVENT_CALL_ALERTED:
		outgoing_call = 1;
		if (old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_IDLE ||
			old_state == BTSRV_HFP_STATE_CALL_OUTCOMING) {
			new_state = BTSRV_HFP_STATE_CALL_ALERTED;
			//cb_event = BTSRV_HFP_CALL_ALERTED;
		} else if (old_state >= BTSRV_HFP_STATE_CALL_ONGOING && old_state <= BTSRV_HFP_STATE_CALL_3WAYIN) {
			new_state = BTSRV_HFP_STATE_CALL_3WAYIN;
			cb_event = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
			three_way_status = BTSRV_3WAY_NEW_CALL_IN;
		}
		break;
	}
	BT_LOG_INF("hdl 0x%x event %d old state %d new state %d", hfp_conn->acl_handle,
				event, old_state, ((new_state >= 0) ? new_state : old_state));
	BT_LOG_INF("active %d hold %d incoming %d outgoing %d",
				active_call, held_call, incoming_call, outgoing_call);

	if(three_way_status != old_three_way_status){
		hfp_conn->three_way_status = three_way_status;
	}

	if (new_state >= 0) {
		hfp_conn->call_state = new_state;
		btsrv_hfp_evt_call_status_change_ind_t call_status_chg;
		call_status_chg.call_status = cb_event;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_status_chg);
	}

	hfp_conn->active_call = active_call;
	hfp_conn->held_call = held_call;
	hfp_conn->incoming_call = incoming_call;
	hfp_conn->outgoing_call = outgoing_call;
	btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_JUST_SNOOP_SYNC_INFO);
	return 0;
}

static int btsrv_hfp_connect(uint16_t acl_handle)
{
	btsrv_hfp_evt_connect_cfm_t conn_cfm;
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (hfp_conn) {
		BT_LOG_WRN("Conn exist %x", acl_handle);
		conn_cfm.status = BT_STATUS_CONN_EXIST;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_CONNECT_CFM, &conn_cfm);
		return -1;
	}

	hfp_conn = btsrv_hfp_conn_malloc(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("OOM");
		conn_cfm.status = BT_STATUS_OOM;
		if (s_btsrv_hfp_context.cb) {
			s_btsrv_hfp_context.cb(acl_handle, BTSRV_HFP_EVT_CONNECT_CFM, &conn_cfm);
		}
		return -1;
	}

	hfp_conn->conn = hostif_bt_conn_lookup_by_handle(acl_handle);
	if (!hostif_bt_hfp_hf_connect(hfp_conn->conn)) {
		BT_LOG_INF("Connect acl_handle:%x\n", acl_handle);
		hfp_conn->state = BTSRV_HFP_CONN_STATE_CONNECTING;
	} else {
		BT_LOG_ERR("cmd_bredr_hfp_connect failed\n");
		conn_cfm.status = BT_STATUS_FAIL;
		if (s_btsrv_hfp_context.cb) {
			s_btsrv_hfp_context.cb(acl_handle, BTSRV_HFP_EVT_CONNECT_CFM, &conn_cfm);
		}
		btsrv_hfp_conn_free(hfp_conn);
	}

	return 0;
}

static int btsrv_hfp_disconnect(uint16_t acl_handle)
{
	btsrv_hfp_evt_disconnect_ind_t disconn_ind;
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_WRN("No conn exist %x", acl_handle);
		disconn_ind.status = BT_STATUS_CONN_NOT_EXIST;
		if (s_btsrv_hfp_context.cb) {
			s_btsrv_hfp_context.cb(hfp_conn->acl_handle, BTSRV_HFP_EVT_DISCONNECT_IND, &disconn_ind);
		}
		return -1;
	}
	if (hostif_bt_hfp_hf_disconnect(hfp_conn->conn)) {
		BT_LOG_ERR("disconnect failed");
		disconn_ind.status = BT_STATUS_FAIL;
		btsrv_hfp_user_callback(hfp_conn,BTSRV_HFP_EVT_DISCONNECT_IND, &disconn_ind);
		return -1;
	}
	hfp_conn->state = BTSRV_HFP_CONN_STATE_DISCONNECTING;
	return 0;
}

bt_status_t btsrv_hfp_init(btsrv_hfp_init_t* init_param, btsrv_hfp_evt_callback hfp_cb)
{
	if (!init_param || !hfp_cb) {
		BT_LOG_ERR("Invalid Param %x, %x", (uint32_t)init_param, (uint32_t)hfp_cb);
		return BT_STATUS_INVALID_PARAM;
	}
	BT_LOG_INF("feature 0x%x", (uint32_t)init_param->feature_mask);

	struct bt_stack_config_hfp_param stack_param;
	stack_param.hfp_sp_codec_neg = init_param->feature_mask & BTSRV_HFP_FEATURE_MASK_CODEC_NEGOIATION ? 1 : 0;
	stack_param.hfp_sp_voice_recg = init_param->feature_mask & BTSRV_HFP_FEATURE_MASK_VOICE_RECOGNITION ? 1 : 0;
	stack_param.hfp_sp_3way_call = init_param->feature_mask & BTSRV_HFP_FEATURE_MASK_VOICE_THREEWAY_CALL  ? 1 : 0;
	stack_param.hfp_sp_volume = init_param->feature_mask & BTSRV_HFP_FEATURE_MASK_VOICE_VOLUME_CONTROL ? 1 : 0;
	stack_param.hfp_sp_ecnr = init_param->feature_mask & BTSRV_HFP_FEATURE_MASK_VOICE_ECNR ? 1 : 0;
	stack_param.hfp_codec = init_param->codec_mask;
	hostif_bt_init_config_hfp_param(&stack_param);

	bt_mem_set(&s_btsrv_hfp_context, 0, sizeof(s_btsrv_hfp_context));
	hostif_bt_hfp_hf_register_cb((struct bt_hfp_hf_cb *)&btsrv_hf_cb);
	s_btsrv_hfp_context.cb = hfp_cb;

	btsrv_sco_init();

	btsrv_message_handler_register(BTSRV_MSG_MODULE_HFP, btsrv_hfp_message_handler);
	btsrv_message_handler_register(BTSRV_MSG_MODULE_SCO, btsrv_sco_message_handler);

	return 0;
}


int btsrv_hfp_deinit(void)
{
	hostif_bt_hfp_hf_register_cb(NULL);
	btsrv_sco_deinit();
	return 0;
}

static inline void btsrv_hfp_disable_nrec(uint16_t acl_handle)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)acl_handle);
		return;
	}
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+NREC=0");
}

static int btsrv_hfp_handle_evt_connected(struct bt_conn *conn, bt_status_t status)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}

	BT_LOG_INF("status: %d", status);
	btsrv_hfp_evt_connect_cfm_t conn_cfm;
	if (status == BT_STATUS_SUCCESS) {
		hfp_conn->codec.codec = BTSRV_HFP_CODEC_MASK_CVSD;
		hfp_conn->codec.sampling_rate = 8;
		hfp_conn->state = BTSRV_HFP_CONN_STATE_CONNECTED;
		conn_cfm.status = BT_STATUS_SUCCESS;
		btsrv_br_conn_set_profile_state(hfp_conn->conn, BTSRV_BR_CONN_PROFILE_ID_HFP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	} else {
		hfp_conn->state = BTSRV_HFP_CONN_STATE_DISCONNECTED;
		conn_cfm.status = BT_STATUS_FAIL;
	}
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_CONNECT_CFM, &conn_cfm);

	if (status != BT_STATUS_SUCCESS) {
		btsrv_hfp_conn_free(hfp_conn);
	}
	return 0;
}

static int btsrv_hfp_handle_evt_disconnected(struct bt_conn *conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}
	BT_LOG_INF("disconnected %x, %x", hfp_conn->acl_handle, (uint32_t)hfp_conn);
	if (hfp_conn->flag & BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED) {
		btsrv_sco_do_disconnect(hfp_conn->sco_conn);
	}
	hfp_conn->state = BTSRV_HFP_CONN_STATE_DISCONNECTED;

	btsrv_hfp_evt_disconnect_ind_t disc_ind;
	disc_ind.status = BT_STATUS_SUCCESS;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_DISCONNECT_IND, &disc_ind);
	btsrv_br_conn_set_profile_state(hfp_conn->conn, BTSRV_BR_CONN_PROFILE_ID_HFP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	btsrv_hfp_conn_free(hfp_conn);

	return 0;
}

static int btsrv_hfp_handle_evt_notify_phone_num(struct bt_conn *conn, char *data)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}
	if (btsrv_hfp_is_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_PHONE_NUM_NOTIFY)) {
		return 0;
	}
	btsrv_hfp_evt_phone_num_ind_t phone_num_ind;
	phone_num_ind.phone_num = data;
	/* call back to uplayer , play tts deceide by up layer*/
	btsrv_tws_sync_hfp_cbev_data(conn, BTSRV_HFP_PHONE_NUM, data, strlen(data));
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_PHONE_NUMBER_IND, &phone_num_ind);
	btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_PHONE_NUM_NOTIFY);

	return 0;
}

static int btsrv_hfp_handle_evt_codec_conn(struct bt_conn *conn, uint8_t codec_id)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}

	hfp_conn->codec.sampling_rate = 8;
	hfp_conn->codec.codec = BTSRV_HFP_CODEC_MASK_CVSD;

    if (codec_id == BT_CODEC_ID_MSBC) {
		hfp_conn->codec.codec = BTSRV_HFP_CODEC_MASK_MSBC;
		hfp_conn->codec.sampling_rate = 16;
	} else if (codec_id == BT_CODEC_ID_LC3_SWB) {
		hfp_conn->codec.codec = BTSRV_HFP_CODEC_MASK_LC3_SWB;
		hfp_conn->codec.sampling_rate = 32;
	}

	BT_LOG_INF("Set 0x%x codec %d", hfp_conn->acl_handle, codec_id);
	return 0;
}

static int btsrv_hfp_handle_evt_speaker_gain_change(struct bt_conn *conn, uint8_t volume)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}

	btsrv_hfp_evt_sync_speaker_gain_ind_t speaker_gain_ind;
	speaker_gain_ind.speaker_gain = volume;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_IND, &speaker_gain_ind);
	return 0;
}

static int btsrv_hfp_handle_evt_mic_gain_change(struct bt_conn *conn, uint8_t volume)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid Conn: %x", (uint32_t)conn);
		return -1;
	}

	btsrv_hfp_evt_sync_mic_gain_ind_t mic_gain_ind;
	mic_gain_ind.mic_gain = volume;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_SYNC_MIC_GAIN_IND, &mic_gain_ind);
	return 0;
}

static int btsrv_hfp_handle_evt_vr_change(struct bt_conn *conn, uint8_t state)
{
	btsrv_hfp_evt_voice_recognition_ind_t vr_ind;
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		return -1;
	}
	vr_ind.enable = state ? true: false;
	if (state) {
		vr_ind.enable = true;
		btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VR_ENABLE);
	} else {
		vr_ind.enable = false;
		btsrv_hfp_reset_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VR_ENABLE);
	}
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_VOICE_RECOGNITION_IND, &vr_ind);
	return 0;
}

static int btsrv_hfp_dial_number(uint16_t acl_handle, const char *number, uint8_t len)
{
	char at_command[32] = {0};
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		return -ESRCH;
	}

	if (len >= (sizeof(at_command) - 5)) {
		BT_LOG_WRN("The num too long : %d", len);
	}

	snprintf(at_command, sizeof(at_command), "ATD%s;\r", number);
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);

	return 0;
}

static int btsrv_hfp_dial_last_number(uint16_t acl_hdl)
{
	char at_command[32];
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_hdl);
	if (!hfp_conn) {
		return -ESRCH;
	}

	snprintf(at_command, sizeof(at_command), "AT+BLDN");
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);

	return 0;
}

static int btsrv_hfp_dial_memory(uint16_t acl_hdl, uint16_t idx)
{
	char at_command[32];
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_hdl);
	if (!hfp_conn) {
		return -ESRCH;
	}

	snprintf(at_command, sizeof(at_command), "ATD>%u;", idx);
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);

	return 0;
}

static int btsrv_hfp_sync_mic_gain(uint16_t acl_hdl, uint8_t volume)
{
	char at_command[32];
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_hdl);
	if (!hfp_conn) {
		return -ESRCH;
	}

	snprintf(at_command, sizeof(at_command), "AT+VGM=%u", volume);

	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);
	btsrv_hfp_evt_sync_mic_gain_cfm_t mic_gain_cfm;
	mic_gain_cfm.status = BT_STATUS_SUCCESS;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_SYNC_MIC_GAIN_CFM, &mic_gain_cfm);
	return 0;
}

static int btsrv_hfp_sync_speaker_gain(uint16_t acl_hdl, uint8_t volume)
{
	char at_command[32] = {0};
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_hdl);
	if (!hfp_conn) {
		return -ESRCH;
	}

	snprintf(at_command, sizeof(at_command), "AT+VGS=%u", volume);

	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);
	btsrv_hfp_evt_sync_speaker_gain_cfm_t speaker_gain_cfm;
	speaker_gain_cfm.status = BT_STATUS_SUCCESS;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_SYNC_MIC_GAIN_CFM, &speaker_gain_cfm);

	return 0;
}

static int btsrv_hfp_accept_call(uint16_t handle, bool accept)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(handle);
	if (!hfp_conn)
		return -ESRCH;

	if (!hfp_conn->incoming_call) {
		return -1;
	}

	if (accept) {
		hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "ATA");
	} else {
		hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+CHUP");
	}

	return 0;
}

static int btsrv_hfp_hangup_call(uint16_t handle)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(handle);
	if (!hfp_conn)
		return -ESRCH;

	if (!hfp_conn->active_call) {
		return -1;
	}
	if (hfp_conn->three_way_status > 0) {
		hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+CHLD=0");
	}
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+CHUP");

	return 0;
}

static int btsrv_hfp_enable_voice_recognition(uint16_t acl_hdl, bool enable)
{
	char at_command[32] = {0};
	btsrv_hfp_evt_enable_voice_recognition_cfm_t vr_cfm;
	vr_cfm.enable = enable;

	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_hdl);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_hdl);
		if (s_btsrv_hfp_context.cb) {
			vr_cfm.status = BT_STATUS_CONN_NOT_EXIST;
			s_btsrv_hfp_context.cb(acl_hdl, BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM, &vr_cfm);
		}
		return -1;
	}

	if (hfp_conn->state == BTSRV_HFP_CONN_STATE_CALL_ONGOING) {
		vr_cfm.status = BT_STATUS_BUSY;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM, &vr_cfm);
		return -EBUSY;
	}

	snprintf(at_command, sizeof(at_command), "AT+BVRA=%u", enable ? 1: 0);
	hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_command);
	if (enable) {
		btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VR_ENABLE);
	} else {
		btsrv_hfp_reset_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VR_ENABLE);
	}

	vr_cfm.status = BT_STATUS_SUCCESS;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM, &vr_cfm);
	return 0;
}

static int btsrv_hfp_send_vendor_command(uint16_t acl_handle, btsrv_hfp_vendor_cmd_response_t rsp_type, uint8_t *command,  uint8_t* rsp_prefix)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_handle);
		return -1;
	}

	if (hfp_conn->flag & (BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK | BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE)) {
		BT_LOG_ERR("Vendor CMD Busy");
		btsrv_hfp_evt_vendor_cmd_cfm_t cmd_cfm;
		cmd_cfm.cmd = command;
		cmd_cfm.status = BT_STATUS_BUSY;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_VENDOR_CMD_CFM, &cmd_cfm);
		return -1;
	}

	if (rsp_type & BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK) {
		btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK);
	}

	if (rsp_type & BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE) {
		btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE);
		uint16_t perfix_len = strlen(rsp_prefix);
		uint16_t len = perfix_len >= BTSRV_HFP_MAX_RSP_FERFIX_LEN ? BTSRV_HFP_MAX_RSP_FERFIX_LEN : perfix_len;
		bt_mem_cpy(hfp_conn->rsp_prefix, rsp_prefix,  len);
	}
	uint16_t cmd_len = strlen(command);
	bt_mem_cpy(hfp_conn->send_cmd, command, cmd_len > BTSRV_HFP_MAX_RSP_FERFIX_LEN ? BTSRV_HFP_MAX_RSP_FERFIX_LEN : cmd_len);

	int ret = hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, command);
	BT_LOG_INF("type: %d, cmd: %s, rsp: %s, ret: %d", rsp_type, command, rsp_prefix, ret);
	return ret;
}

int btsrv_hfp_event_from_tws_cb(struct bt_conn *conn, btsrv_hfp_evt_t event)
{
	BT_LOG_INF("ev:%d",event);
	btsrv_hfp_stack_data_t* param = (btsrv_hfp_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_hfp_stack_data_t));
	if (!param) {
		BT_LOG_ERR("OOM");
		return -1;
	}
	param->conn = conn;
	param->val = event;
	btsrv_message_send(BTSRV_MSG_MODULE_HFP, BTSRV_MSG_ID_HFP_EVENT_FROM_TWS, (uint8_t*)param, sizeof(btsrv_hfp_stack_data_t));
	return 0;
}

static int btsrv_hfp_call_hold(uint16_t acl_handle, btsrv_hfp_chld_op_t op, uint8_t index)
{
	char at_cmd[32] = {0};
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_handle);
		return -1;
	}

	BT_LOG_INF("hdl: %d, op: %d, idx:%d", acl_handle, op, index);
	if (!hfp_conn->three_way_status) {
		return -1;
	} else if (op == BTSRV_HFP_CHLD_HOLD_INCOMING && hfp_conn->incoming_call){
		hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+BTRH=0");
		return 0;
	}

	switch (op)
	{
		case BTSRV_HFP_CHLD_RELEASE_ACTIVE_ACCEPT_OTHER:
		{
			if (index > 0) {
				snprintf(at_cmd, sizeof(at_cmd), "AT+CHLD=1%u",index);
			} else {
				snprintf(at_cmd, sizeof(at_cmd), "AT+CHLD=1");
			}
			hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_cmd);
			break;
		}
		case BTSRV_HFP_CHLD_HOLD_ACTIVE_SWITCH:
		case BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER:
		{
			if (index > 0) {
				snprintf(at_cmd, sizeof(at_cmd), "AT+CHLD=2%u",index);
			} else {
				snprintf(at_cmd, sizeof(at_cmd), "AT+CHLD=2");
			}
			hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, at_cmd);
			break;
		}
		case BTSRV_HFP_CHLD_ADD_HOLD_TO_MULIPARTY:
		{
			hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+CHLD=3");
			break;
		}
		case BTSRV_HFP_CHLD_BOTH_CONNECT_AND_CALL_TRANSFER:
		{
			hostif_bt_hfp_hf_send_cmd(hfp_conn->conn, "AT+CHLD=4");
			break;
		}
		default:
			break;
	}
	return 0;
}

bool btsrv_hfp_is_hfp_role(struct bt_conn* conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid conn %x", (uint32_t)conn);
		return false;
	}

	return true;
}

bt_status_t btsrv_hfp_handle_evt_audio_connected(struct bt_conn* conn, struct bt_conn* sco_conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid conn %x", (uint32_t)conn);
		return BT_STATUS_FAIL;
	}
	btsrv_hfp_set_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED);
	hfp_conn->sco_conn = sco_conn;

	btsrv_hfp_evt_audio_connect_ind_t audio_conn;
	audio_conn.codec.codec = hfp_conn->codec.codec;
	audio_conn.codec.sampling_rate = hfp_conn->codec.sampling_rate;
	audio_conn.status = BT_STATUS_SUCCESS;

	if (audio_conn.codec.codec == 0 || audio_conn.codec.sampling_rate == 0){
		BT_LOG_ERR("Invalid codec %d, sampling_rate %d", audio_conn.codec.codec, audio_conn.codec.sampling_rate);		
		audio_conn.codec.codec = BTSRV_HFP_CODEC_MASK_CVSD;
		audio_conn.codec.sampling_rate = 8;
	}
	

	return btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_AUDIO_CONNECT_IND, &audio_conn);
}

bt_status_t btsrv_hfp_handle_evt_audio_disconnected(struct bt_conn* sco_conn)
{
	if (!sco_conn) {
		BT_LOG_ERR("Invalid conn NULL");
		return BT_STATUS_SUCCESS;
	}
	btsrv_hfp_conn_t* hfp_conn = NULL;

	for(uint8_t i = 0; i < BTSRV_HFP_MAX_CONN; i++) {
		if (sco_conn == s_btsrv_hfp_context.hfp_conns[i].sco_conn) {
			hfp_conn = &s_btsrv_hfp_context.hfp_conns[i];
			break;
		}
	}

	if (!hfp_conn) {
		BT_LOG_ERR("Invalid sco_conn %x", (uint32_t)sco_conn);
		return BT_STATUS_FAIL;
	}
	btsrv_hfp_reset_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED);
	hfp_conn->sco_conn = NULL;

	btsrv_hfp_evt_audio_disconnect_ind_t audio_disconn;
	audio_disconn.status = BT_STATUS_SUCCESS;
	return btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND, &audio_disconn);
}

bt_status_t btsrv_hfp_handle_evt_audio_data(struct bt_conn* sco_conn, uint8_t* data, uint16_t len)
{
	if (!sco_conn) {
		BT_LOG_ERR("Invalid conn NULL");
		return BT_STATUS_SUCCESS;
	}
	btsrv_hfp_conn_t* hfp_conn = NULL;

	for(uint8_t i = 0; i < BTSRV_HFP_MAX_CONN; i++) {
		if (sco_conn == s_btsrv_hfp_context.hfp_conns[i].sco_conn) {
			hfp_conn = &s_btsrv_hfp_context.hfp_conns[i];
			break;
		}
	}

	if (!hfp_conn) {
		BT_LOG_ERR("Invalid sco_conn %x", (uint32_t)sco_conn);
		return BT_STATUS_FAIL;
	}

	btsrv_hfp_evt_audio_data_ind_t audio_data_ind;
	audio_data_ind.data = data;
	audio_data_ind.len = len;

	return btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_AUDIO_DATA_IND, &audio_data_ind);
}

bool btsrv_hfp_handle_evt_audio_connect_req(struct bt_conn* conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("No ACL Connected");
		return false;
	}

	bt_status_t ret = btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_AUDIO_CONNECT_REQUEST_IND, NULL);
	return ret == BT_STATUS_SUCCESS ? true : false;
}

static int btsrv_hfp_handle_evt_vendor_cmd_cmpl(struct bt_conn* conn, char* cmd, uint8_t result)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", (uint32_t)conn);
		return -1;
	}
	if (!btsrv_hfp_is_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK) || !cmd || bt_mem_cmp(hfp_conn->send_cmd, cmd, strlen(cmd))) {
		return -1;
	}

	if (btsrv_hfp_is_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK)) {
		btsrv_hfp_reset_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_OK);
		btsrv_hfp_evt_vendor_cmd_cfm_t cmd_cfm;
		if (HFP_HF_CMD_OK == result){
			cmd_cfm.status = BT_STATUS_SUCCESS;
		} else {
			btsrv_hfp_reset_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE);
			cmd_cfm.status = BT_STATUS_FAIL;
		}
		cmd_cfm.cmd = hfp_conn->send_cmd;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_VENDOR_CMD_CFM, &cmd_cfm);
		bt_mem_set(hfp_conn->send_cmd, 0, BTSRV_HFP_MAX_RSP_FERFIX_LEN);
	}

	return -1;
}

static int btsrv_hfp_handle_evt_vendor_cmd_rsp(struct bt_conn* conn, char* cmd,char* data)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("vendor rsp Invalid handle %x", (uint32_t)conn);
		return -1;
	}

	BT_LOG_INF("cmd: %s, val: %s", cmd, data);
	if (btsrv_hfp_is_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE)) {
		if (!strstr(hfp_conn->rsp_prefix, cmd)) {
			BT_LOG_WRN("not user vendor cmd: %s, c: %s,rsp: %s", hfp_conn->rsp_prefix, cmd, data);
			return -1;
		}
		btsrv_hfp_reset_flag(hfp_conn->flag , BTSRV_HFP_CONN_FLAG_VENDOR_RSP_VALUE);
		btsrv_hfp_evt_vendor_cmd_rsp_ind rsp_ind;
		rsp_ind.rsp_perfix = cmd;
		rsp_ind.value = data;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_VENDOR_CMD_RSP_IND, &rsp_ind);
		bt_mem_set(hfp_conn->rsp_prefix, 0, BTSRV_HFP_MAX_RSP_FERFIX_LEN);
	}
	return 0;
}


static int btsrv_hfp_handle_evt_ring_ind(struct bt_conn* conn, bool inband)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("ring Invalid handle %x", (uint32_t)conn);
		return -1;
	}

	btsrv_hfp_evt_call_ring_ind_t ring_ind;
	ring_ind.inband_ring = inband;
	btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_CALL_RING_IND, &ring_ind);
	return 0;
}

static int btsrv_hfp_transfer_audio(uint16_t acl_handle, btsrv_hfp_audio_transfer_direction_t dir)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_handle);
		return -1;
	}

	if (btsrv_hfp_is_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED)) {
		if (BTSRV_HFP_AUDIO_TRANSFER_TO_AG == dir) {
			btsrv_sco_do_disconnect(hfp_conn->sco_conn);
		}
	} else {
		if (BTSRV_HFP_AUDIO_TRANSFER_TO_HFP == dir) {
			if (hostif_bt_hfp_hf_req_codec_connection(hfp_conn->conn)) {
				hostif_bt_conn_create_sco(hfp_conn->conn);
			}
		}
	}
	return 0;
}

static int btsrv_hfp_audio_disconnect(uint16_t acl_handle)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_handle);
		return -1;
	}
	if (!btsrv_hfp_is_flag(hfp_conn->flag, BTSRV_HFP_CONN_FLAG_AUDIO_CONNECTED)) {
		btsrv_hfp_evt_disconnect_ind_t disc_ind;
		disc_ind.status = BT_STATUS_INVALID_STATE;
		btsrv_hfp_user_callback(hfp_conn, BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND, &disc_ind);
	} else {
		btsrv_sco_do_disconnect(hfp_conn->sco_conn);
	}
	return 0;
}

bt_status_t btsrv_hfp_audio_send_data(uint16_t acl_handle, uint8_t* data, uint16_t len)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find_by_handle(acl_handle);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid handle %x", acl_handle);
		return BT_STATUS_INVALID_PARAM;
	}

	if (!hfp_conn->sco_conn) {
		BT_LOG_ERR("audio not exist %x", acl_handle);
		return BT_STATUS_INVALID_PARAM;
	}
	btsrv_sco_send_data(hfp_conn->sco_conn, data, len);
	return BT_STATUS_SUCCESS;
}

uint8_t btsrv_hfp_get_codec_id(struct bt_conn* conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		BT_LOG_ERR("Invalid conn %x", (uint32_t)conn);
		return 0;
	}

	if (hfp_conn->codec.codec == BTSRV_HFP_CODEC_MASK_CVSD) {
		return BT_CODEC_ID_CVSD;
	} else if (hfp_conn->codec.codec == BTSRV_HFP_CODEC_MASK_MSBC) {
		return BT_CODEC_ID_MSBC;
	} else if (hfp_conn->codec.codec == BTSRV_HFP_CODEC_MASK_LC3_SWB) {
		return BT_CODEC_ID_LC3_SWB;
	}
	return 0;
}

bool btsrv_hfp_is_call_state(struct bt_conn* conn)
{
	btsrv_hfp_conn_t* hfp_conn = btsrv_hfp_conn_find(conn);
	if (!hfp_conn) {
		//BT_LOG_ERR("Invalid handle %x", (uint32_t)conn);
		return false;
	}

	if (hfp_conn->call_state > BTSRV_HFP_STATE_CALL_IDLE) {
		return true;
	}
	return false;
}

bt_status_t btsrv_hfp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_HFP_STOP:
			BT_LOG_INF("BHF stop");
			btsrv_hfp_deinit();
			break;

		case BTSRV_MSG_ID_HFP_CONNECT_TO:
		{
			BT_LOG_INF("BHF CONNECT_TO");
			uint16_t *p_handle = (uint16_t*)data;
			btsrv_hfp_connect(p_handle[0]);
			break;
		}
		case BTSRV_MSG_ID_HFP_DISCONNECT:
		{
			uint16_t *p_handle = (uint16_t*)data;
			btsrv_hfp_disconnect(p_handle[0]);
			break;
		}
		case BTSRV_MSG_ID_HFP_CONNECTED:
		{
			btsrv_hfp_stack_data_t * p_msg = (btsrv_hfp_stack_data_t*)data;
			btsrv_hfp_handle_evt_connected(p_msg->conn, p_msg->status);
			btsrv_base_set_system_performance(false);
			break;
		}
		case BTSRV_MSG_ID_HFP_DISCONNECTED:
		{
			uint32_t* p_conn = (uint32_t*)data;
			struct bt_conn* conn = (struct bt_conn*)(p_conn[0]);
			btsrv_hfp_handle_evt_disconnected(conn);
			break;
		}
		case BTSRV_MSG_ID_HFP_STACK_EVENT:
		{
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			btsrv_hfp_proc_event(p_data->conn, p_data->val);
			break;
		}
		case BTSRV_MSG_ID_HFP_SPEAKER_VOLUME_CHANGE:
		{
			BT_LOG_INF("BHF speaker vol change");
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			btsrv_hfp_handle_evt_speaker_gain_change(p_data->conn, p_data->val);
			break;
		}
		case BTSRV_MSG_ID_HFP_MIC_VOLUME_CHANGE:
		{
			BT_LOG_INF("BHF speaker vol change");
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			btsrv_hfp_handle_evt_mic_gain_change(p_data->conn, p_data->val);
		}
		case BTSRV_MSG_ID_HFP_PHONE_NUM:
		{
			BT_LOG_INF("BHF phone num");
			struct bt_conn* param = (struct bt_conn *) *(int *)(data);
			btsrv_hfp_handle_evt_notify_phone_num(param, &data[4]);
			break;
		}
		case BTSRV_MSG_ID_HFP_CODEC_INFO:
		{
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			btsrv_hfp_handle_evt_codec_conn(p_data->conn, p_data->val);
			break;
		}
		case BTSRV_MSG_ID_HFP_SIRI_STATE:
		{
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			BT_LOG_INF("BHF siri state %d", p_data->val);
			btsrv_hfp_handle_evt_vr_change(p_data->conn, p_data->val);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_DIAL_NUM:
		{
			BT_LOG_INF("BHF dial num");
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_dial_number(msg[0], data + 4, msg[1]);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_DIAL_LAST_NUM:
		{
			BT_LOG_INF("BHF dial last num");
			uint16_t* p_data = (uint16_t*)data;
			btsrv_hfp_dial_last_number(p_data[0]);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_DIAL_MEMORY:
		{
			BT_LOG_INF("BHF dial mem");
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_dial_memory(msg[0], msg[1]);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_SYNC_MIC_GAIN:
		{
			BT_LOG_INF("BHF mic gain");
			uint16_t* p_data = (uint16_t*)data;
			btsrv_hfp_sync_mic_gain(p_data[0], p_data[1]);
			break;
		}

		case BTSRV_MSG_ID_HFP_HF_SYNC_SPEAKER_GAIN:
		{
			BT_LOG_INF("BHF speaker gain");
			uint16_t* p_data = (uint16_t*)data;
			btsrv_hfp_sync_speaker_gain(p_data[0], p_data[1]);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_ACCEPT_CALL:
		{
			BT_LOG_INF("BHF accept call");
			uint16_t* msg = (uint16_t*)data;
			bool accept = msg[1] ? true : false;
			btsrv_hfp_accept_call(msg[0], accept);
			break;
		}

		case BTSRV_MSG_ID_HFP_HF_DISABLE_NREC:
		{
			BT_LOG_INF("BHF disable ecnr");
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_disable_nrec(msg[0]);
			break;
		}

		case BTSRV_MSG_ID_HFP_HF_HANGUP_CALL:
		{
			BT_LOG_INF("BHF hangup call");
			uint16_t* p_handle = (uint16_t*)data;
			btsrv_hfp_hangup_call(p_handle[0]);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_ENABLE_VOICE_RECOGNITION:
		{
			BT_LOG_INF("BHF voice rec enable");
			uint16_t* p_msg = (uint16_t*)data;
			bool enable = p_msg[1] ? true: false;
			btsrv_hfp_enable_voice_recognition(p_msg[0], enable);
			break;
		}

		case BTSRV_MSG_ID_HFP_HF_SEND_AT_COMMAND:
		{
			BT_LOG_INF("BHF send at cmd");
			uint16_t* p_msg = (uint16_t*)data;
			uint16_t hdl = p_msg[0];
			btsrv_hfp_vendor_cmd_response_t type = p_msg[1];
			uint16_t cmd_len = p_msg[2];
			uint8_t* cmd = data + 6;
			uint8_t* prefix = data + cmd_len + 7;
			btsrv_hfp_send_vendor_command(hdl, type, cmd, prefix);
			break;
		}

		case BTSRV_MSG_ID_HFP_EVENT_FROM_TWS:
		{
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			BT_LOG_INF("BHF event from tws %d", p_data->val);
			//btsrv_hfp_user_callback(p_data->conn, p_data->val, NULL,0);
			break;
		}
		case BTSRV_MSG_ID_HFP_RING_INDICATION:
		{
			btsrv_hfp_stack_data_t* p_data = (btsrv_hfp_stack_data_t*)data;
			BT_LOG_INF("BHF ring %d", p_data->val);
			bool inband = p_data->val == 1 ? true: false;
			btsrv_hfp_handle_evt_ring_ind(p_data->conn, inband);
			break;
		}
		case BTSRV_MSG_ID_HFP_HF_CALL_HOLD_OP:
		{
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_call_hold(msg[0], msg[1], msg[2]);
			break;
		}

		case BTSRV_MSG_ID_AUDIO_TRANSFER:
		{
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_transfer_audio(msg[0], msg[1]);
			break;
		}

		case BTSRV_MSG_ID_SCO_DISCONNECT:
		{
			uint16_t* msg = (uint16_t*)data;
			btsrv_hfp_audio_disconnect(msg[0]);
			break;
		}
		case BTSRV_MSG_ID_HFP_CMD_COMPLETE:
		{
			uint32_t* p_conn = (uint32_t*)data;
			uint8_t result = data[4];
			char* cmd = data + 5;
			btsrv_hfp_handle_evt_vendor_cmd_cmpl((struct bt_conn*)p_conn[0], cmd, result);
			break;
		}
		case BTSRV_MSG_ID_HFP_VENDOR_CMD_RSP:
		{
			uint32_t* p_conn = (uint32_t*)data;
			uint8_t cmd_len = data[4];
			char* cmd = data + 5;
			char* val = data + 6 + cmd_len;
			btsrv_hfp_handle_evt_vendor_cmd_rsp((struct bt_conn*)p_conn[0], cmd, val);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

