/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice hfp ag
 */
#include "btsrv_inner.h"
#include "btif_hfg.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "btsrv_hfp_internal.h"

struct btsrv_hfp_ag_context_info {
	btsrv_hfp_ag_callback hfp_user_callback;
};

extern void btsrv_sco_disconnect(struct bt_conn *sco_conn);
static bt_status_t btsrv_hfp_ag_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static struct btsrv_hfp_ag_context_info hfp_ag_context;

static void _btsrv_hfp_ag_connect_failed_cb(struct bt_conn *conn)
{
	BT_LOG_INF("AG connect failed\n");
}

static void _btsrv_hfp_ag_connected_cb(struct bt_conn *conn)
{
	uint32_t* param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}

	param[0] = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_CONNECTED, (uint8_t*)param, sizeof(void*));
}

static void _btsrv_hfp_ag_disconnected_cb(struct bt_conn *conn)
{
	/* TODO: Disconnected process order: btsrv_tws(if need)->btsrv_hfp_ag->btsrv_connect */
	uint32_t* param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
	if (!param) {
		BT_LOG_ERR("OOM");
		return;
	}

	param[0] = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_DISCONNECTED, (uint8_t*)param, sizeof(void*));
}

static int _btsrv_hfp_ag_cmd_cb(struct bt_conn *conn, uint8_t at_type, void *param)
{
	struct at_cmd_param *in_param = param;

	switch (at_type) {
	case AT_CMD_CHLD:
		BT_LOG_INF("CHLD %d", in_param->val_u32t);
		break;
	case AT_CMD_CCWA:
		break;
	case AT_CMD_BCC:
		if(conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_NONE) ||
			conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER)){
			if (hostif_bt_conn_create_sco(conn)) {
				BT_LOG_INF("Sco connection failed");
			} else {
				BT_LOG_INF("Sco connection pending");
			}
		}
		break;
	case AT_CMD_VGS:
		BT_LOG_INF("VGS %d", in_param->val_u32t);
		break;
	case AT_CMD_VGM:
		BT_LOG_INF("VGM %d", in_param->val_u32t);
		break;
	case AT_CMD_ATA:
		BT_LOG_INF("ATA");
		break;
	case AT_CMD_CHUP:
		BT_LOG_INF("CHUP");
		break;
	case AT_CMD_ATD:
		BT_LOG_INF("ATD %c, len %d, is_index %d", in_param->s_val_char[0],
					in_param->s_len_u16t, in_param->is_index);
		break;
	case AT_CMD_BLDN:
		BT_LOG_INF("AT+BLDN");
		break;
	case AT_CMD_NREC:
		BT_LOG_INF("NREC %d", in_param->val_u32t);
		break;
	case AT_CMD_BVRA:
		BT_LOG_INF("BVRA %d", in_param->val_u32t);
		break;
	case AT_CMD_BINP:
		//last call
		BT_LOG_INF("BINP %d", in_param->val_u32t);
		break;
	case AT_CMD_VTS:
		BT_LOG_INF("VTS %c", in_param->val_char);
		break;
	case AT_CMD_CNUM:
		BT_LOG_INF("CNUM");
		hostif_bt_hfp_ag_send_event(conn, "+CNUM: ,\"1234567\",129,,4", strlen("+CNUM: ,\"1234567\",129,,4"));
		break;
	case AT_CMD_CLCC:
		BT_LOG_INF("CLCC");
		hostif_bt_hfp_ag_send_event(conn, "+CLCC: 1,1,0,0,0", strlen("+CLCC: 1,1,0,0,0"));
		break;
	case AT_CMD_BCS:
		BT_LOG_INF("BCS %d", in_param->val_u32t);
		if(conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_NONE) ||
			conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER)){
			if (hostif_bt_conn_create_sco(conn)) {
				BT_LOG_INF("Sco connection failed");
			} else {
				BT_LOG_INF("Sco connection pending");
			}
		}
		break;
	case AT_CMD_BTRH:
		BT_LOG_INF("BTRH %d", in_param->val_u32t);
		break;
	default:
		BT_LOG_INF("at_type %d\n", at_type);
		break;
	}

	return 0;
}

static const struct bt_hfp_ag_cb btsrv_ag_cb = {
	.connect_failed = _btsrv_hfp_ag_connect_failed_cb,
	.connected = _btsrv_hfp_ag_connected_cb,
	.disconnected = _btsrv_hfp_ag_disconnected_cb,
	.ag_at_cmd = _btsrv_hfp_ag_cmd_cb
};

#if 0
int _btsrv_hfp_ag_update_codec_info(struct bt_conn *conn)
{
	uint8_t codec_info[2] = {BT_CODEC_ID_CVSD, 8};

	//btsrv_rdm_hfp_get_codec_info(conn, codec_info, &codec_info[1]);

	if(!conn)
		return -EINVAL;
	
	if (codec_info[0] == BT_CODEC_ID_CVSD) {
		//codec_info[0] = BTSRV_SCO_CVSD;
	} else if (codec_info[0] == BT_CODEC_ID_MSBC) {
		//codec_info[0] = BTSRV_SCO_MSBC;
	}

	//hfp_ag_context.hfp_user_callback(hostif_bt_conn_get_handle(conn), BTSRV_HFP_CODEC_INFO, codec_info, sizeof(codec_info));

	return 0;
}
#endif

int btsrv_hfp_ag_proc_event(struct bt_conn *conn, uint8_t event)
{
	int old_state = 0;//btsrv_rdm_hfp_get_state(conn);
	int new_state = -1;
#if 0
	// ag only care sco status
	switch (event) {
	case BTSRV_HFP_EVENT_SCO_ESTABLISHED:
		if (old_state == BTSRV_HFP_STATE_INIT ||
			old_state == BTSRV_HFP_STATE_LINKED){
			new_state = BTSRV_HFP_STATE_SCO_ESTABLISHED;
			_btsrv_hfp_ag_update_codec_info(conn);
			hfp_ag_context.hfp_user_callback(hostif_bt_conn_get_handle(conn), BTSRV_SCO_CONNECTED, NULL, 0);
		}
		btsrv_rdm_hfp_set_sco_state(conn, BTSRV_SCO_STATE_HFP);
		break;
	case BTSRV_HFP_EVENT_SCO_RELEASED:
		if (old_state == BTSRV_HFP_STATE_SCO_ESTABLISHED) {
			new_state = BTSRV_HFP_STATE_LINKED;
			btsrv_rdm_hfp_set_sco_state(conn, BTSRV_SCO_STATE_INIT);
				hfp_ag_context.hfp_user_callback(hostif_bt_conn_get_handle(conn), BTSRV_SCO_DISCONNECTED, NULL, 0);
		}
		break;
	}
#endif
	BT_LOG_INF("event %d old state %d new state %d\n", event, old_state,
				((new_state >= 0) ? new_state : old_state));

	if (new_state >= 0) {
		//btsrv_rdm_hfp_set_state(conn, new_state);
	}
	return 0;
}

int btsrv_hfp_ag_connect(struct bt_conn *conn)
{
	if (!hostif_bt_hfp_ag_connect(conn)) {
		BT_LOG_INF("Connect ag hfp_conn:%p\n", conn);
	} else {
		BT_LOG_ERR("cmd_bredr_hfp_connect failed\n");
	}

	return 0;
}

int btsrv_hfp_ag_init(btsrv_hfp_ag_callback cb)
{
	BT_LOG_INF("cb %p", cb);
	bt_mem_set(&hfp_ag_context, 0, sizeof(struct btsrv_hfp_ag_context_info));
	hostif_bt_hfp_ag_register_cb((struct bt_hfp_ag_cb *)&btsrv_ag_cb);
	hfp_ag_context.hfp_user_callback = cb;
	btsrv_message_handler_register(BTSRV_MSG_MODULE_HFG, btsrv_hfp_ag_message_handler);
	btsrv_message_handler_register(BTSRV_MSG_MODULE_SCO, btsrv_sco_message_handler);
	return 0;
}

static int btsrv_hfp_ag_deinit(void)
{
	hostif_bt_hfp_ag_register_cb(NULL);
	return 0;
}

static int _btsrv_hfp_ag_connected(struct bt_conn *conn)
{
	bt_addr_t *addr = NULL;

	addr = GET_CONN_BT_ADDR(conn);
	BT_LOG_INF("hfp ag connected:%p addr %p\n", conn, addr);

	//hfp_ag_context.hfp_user_callback(hostif_bt_conn_get_handle(conn), BTSRV_HFP_CONNECTED, NULL, 0);
	return 0;
}

static int _btsrv_hfp_ag_disconnected(struct bt_conn *conn)
{
	bt_addr_t *addr = NULL;

	addr = GET_CONN_BT_ADDR(conn);
	BT_LOG_INF("hfp disconnected:%p addr %p\n", conn, addr);

	//hfp_ag_context.hfp_user_callback(hostif_bt_conn_get_handle(conn), BTSRV_HFP_DISCONNECTED, NULL, 0);

	return 0;
}

static int _btsrv_hfp_ag_update_indicator(int index, uint8_t value)
{
	return hostif_bt_hfp_ag_update_indicator(index,value);
}

static int _btsrv_hfp_ag_send_event(uint16_t hdl, char *event, uint16_t len)
{
	struct bt_conn* conn = btsrv_rdm_find_conn_by_hdl(hdl);
	if(conn){
		return hostif_bt_hfp_ag_send_event(conn,event,len);
	}
	return 0;
}

bt_status_t btsrv_hfp_ag_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_HFG_STOP:
		{
			BT_LOG_INF("BHFAG stop\n");
			btsrv_hfp_ag_deinit();
			break;
		}
		case BTSRV_MSG_ID_HFG_CONNECTED:
		{
			BT_LOG_INF("BHFAG connected\n");
			uint32_t* p_conn = (uint32_t*)data;
			_btsrv_hfp_ag_connected((struct bt_conn*)p_conn[0]);
			break;
		}
		case BTSRV_MSG_ID_HFG_DISCONNECTED:
		{
			BT_LOG_INF("BHFAG disconnected\n");
			uint32_t* p_conn = (uint32_t*)data;
			_btsrv_hfp_ag_disconnected((struct bt_conn*)p_conn[0]);

			uint32_t* param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
			if (!param) {
				BT_LOG_ERR("OOM");
				return BT_STATUS_OOM;
			}

			param[0] = p_conn[0];
			btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_HFG_DISCONNECTED, (uint8_t*)param, sizeof(void*));
			break;
		}
		case BTSRV_MSG_ID_HFG_UPDATE_INDICATOR:
		{
			BT_LOG_INF("BHFAG update indicator\n");
			_btsrv_hfp_ag_update_indicator(data[0], data[1]);
			break;
		}
		case BTSRV_MSG_ID_HFG_SEND_EVENT:
		{
			BT_LOG_INF("BHFAG send event\n");
			uint16_t* hdl = (uint16_t*)data;
			_btsrv_hfp_ag_send_event(hdl[0], data + 2,strlen(data + 2) + 1);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

