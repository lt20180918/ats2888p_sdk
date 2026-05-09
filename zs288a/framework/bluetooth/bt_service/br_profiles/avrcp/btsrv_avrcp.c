/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice avrcp
 */
#include "btsrv_avrcp_internal.h"
#include "btif_avrcp.h"
#include "bt_timer.h"
#include "btsrv_base.h"
#include "btsrv_br_conn.h"
#include "btsrv_message.h"
#include "btsrv_timer.h"

#define AVRCP_SYNC_TIMER_INTERVAL				50		/* 50ms */
#define AVRCP_CTRL_PASS_CHECK_INTERVAL			5		/* 5ms */
#define AVRCP_WAIT_ACCEPT_PUSH_TIMEOUT			500		/* 500ms */
#define AVRCP_CTRL_PASS_DELAY_RELEASE_TIME		5		/* 5ms */
#define AVRCP_CHECK_REG_EVT_INTERVAL            1000    /* 1000ms */

#define BTSRV_AVRCP_CONN_MAX  2

#define btsrv_volume_sync_delay_ms()              0

typedef enum {
	BTSRV_AVRCP_STATE_IDLE,
	BTSRV_AVRCP_STATE_CONNECTING,
	BTSRV_AVRCP_STATE_GET_CAPS,
	BTSRV_AVRCP_STATE_REG_NOTIFICATIONS,
	BTSRV_AVRCP_STATE_CONNECTED,
	BTSRV_AVRCP_STATE_DISCONNECTING,
}btsrv_avrcp_state_t;

enum {
	AVRCP_PASS_STATE_IDLE,
	AVRCP_PASS_STATE_WAIT_ACCEPT_PUSH,
	AVRCP_PASS_STATE_WAIT_DELAY_RELEASE,
	AVRCP_PASS_STATE_CONTINUE_START,
};

typedef enum {
	BTSRV_NOTIFICATION_STATE_ERROR = 0,
	BTSRV_NOTIFICATION_STATE_REGISTERED = 1,
	BTSRV_NOTIFICATION_STATE_INTERIM,
	BTSRV_NOTIFICATION_STATE_CHANGED,
} btsrv_avrcp_notify_state_t;

static bt_timer_handle_t sync_volume_timer;
static bt_timer_handle_t ctrl_pass_timer;

struct btsrv_avrcp_stack_cb {
	struct bt_conn *conn;
	union {
		uint8_t event_id;
		uint8_t op_id;
		bt_avrcp_get_caps_cfm_t caps;
		bt_avrcp_get_play_status_cfm_t play_status;
	};
	uint8_t status;
	uint32_t data[2];
};

typedef struct {
	uint8_t pass_state;
	uint8_t op_id;
	uint32_t op_time;
} btsrv_avrcp_pass_info_t;


typedef struct {
	btsrv_avrcp_state_t state;
	bool init_conn;
	uint8_t sync_volume_wait:1;
	uint8_t playing:1; /*0:pause, 1:play*/
	uint8_t local_volume;
	uint16_t acl_handle;
	uint32_t reged_evt_mask;
	uint32_t tg_reged_evt_mask;
	uint32_t tg_supp_evt_mask;
	uint32_t pending_notify_evt;
	bt_timer_handle_t check_reg_evt_timer;
	btsrv_timer_param_t check_reg_evt_timer_data;
	uint32_t sync_volume_start_time;		/* Just for avrcp sync volume */
	btsrv_avrcp_pass_info_t pass_info;
	btsrv_avrcp_event_id_playback_status_change_t play_status;
	btsrv_avrcp_event_id_playback_pos_change_t play_back_pos;
	btsrv_avrcp_event_id_track_change_t track;
	btsrv_avrcp_event_id_batt_status_change_t batt;
	btsrv_avrcp_event_id_vol_change_t volume;
	btsrv_avrcp_notify_state_t notify_status[BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED + 1];
	struct bt_conn* conn;
} btsrv_avrcp_conn_t;

typedef struct {
	btsrv_avrcp_event_id_vol_change_t volume;
	uint32_t reg_evt_mask;
	btsrv_avrcp_evt_callback cb;
	btsrv_avrcp_conn_t conns[BTSRV_AVRCP_CONN_MAX];
} btsrv_avrcp_context_t;

static btsrv_avrcp_context_t s_btsrv_avrcp_ctx = {0};

static int btsrv_avrcp_register_notification(btsrv_avrcp_conn_t* avrcp_conn, uint32_t evt_mask);
static int btsrv_avrcp_handle_evt_connected(btsrv_avrcp_conn_t* avrcp_conn);
static bt_status_t btsrv_avrcp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);
static void btsrv_avrcp_dump(void);

static btsrv_avrcp_conn_t* btsrv_avrcp_conn_malloc(uint16_t acl_handle)
{
	for (uint8_t i = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		if (s_btsrv_avrcp_ctx.conns[i].acl_handle == 0) {
			s_btsrv_avrcp_ctx.conns[i].acl_handle = acl_handle;
			s_btsrv_avrcp_ctx.conns[i].play_status.status = BTSRV_AVRCP_PLAY_STATUS_ERROR;
			return &s_btsrv_avrcp_ctx.conns[i];
		}
	}
	return NULL;
}

static btsrv_avrcp_conn_t* btsrv_avrcp_conn_find_by_acl_handle(uint16_t acl_handle)
{
	for (uint8_t i = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		if (s_btsrv_avrcp_ctx.conns[i].acl_handle == acl_handle) {
			return &s_btsrv_avrcp_ctx.conns[i];
		}
	}
	return NULL;
}

static btsrv_avrcp_conn_t* btsrv_avrcp_conn_find(struct bt_conn* conn)
{
	for (uint8_t i = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		if (conn && s_btsrv_avrcp_ctx.conns[i].conn == conn) {
			return &s_btsrv_avrcp_ctx.conns[i];
		}
	}
	return NULL;
}


static void btsrv_avrcp_conn_free(btsrv_avrcp_conn_t* conn)
{
	bt_mem_set(conn,0, sizeof(btsrv_avrcp_conn_t));
	conn->play_status.status = BTSRV_AVRCP_PLAY_STATUS_ERROR;
	return;
}

static void _btsrv_avrcp_ctrl_connected_cb(struct bt_conn *conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;
	btsrv_base_set_system_performance(true);
	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("Avrcp connected %s", addr_str);

	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		uint16_t acl_handle = hostif_bt_conn_get_handle(conn);
		avrcp_conn = btsrv_avrcp_conn_malloc(acl_handle);
		if (!avrcp_conn) {
			BT_LOG_ERR("OOM");
			hostif_bt_avrcp_cttg_disconnect(conn);
			return;
		}
	}
	avrcp_conn->conn = conn;
	avrcp_conn->local_volume = s_btsrv_avrcp_ctx.volume.volume;

	struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_data->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_CONNECTED, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
}

static void _btsrv_avrcp_ctrl_disconnected_cb(struct bt_conn *conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("Avrcp disconnected %s", addr_str);
	btsrv_base_set_system_performance(true);

	struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_data->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_DISCONNECTED, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
}

static void _btsrv_avrcp_ctrl_event_notify_cb(struct bt_conn *conn, uint8_t event_id, void* data)
{
	struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}

	p_data->conn = conn;
	p_data->event_id = event_id;
	if (event_id == BT_AVRCP_EVENT_TRACK_CHANGED) {
		bt_avrcp_event_track_id_t* id = data;
		p_data->data[0] = id->id_high;
		p_data->data[1] = id->id_low;
	} else {
		if (data) {
			p_data->data[0] = *((uint32_t*)data);
		} else {
			p_data->data[0] = 0;
		}
	}
	BT_LOG_DBG("evt_id: %d ", event_id);
	btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_NOTIFY_CB, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
}

static void btsrv_avrcp_ctrl_event_notify_proc(void *in_param)
{
	struct btsrv_avrcp_stack_cb *param = in_param;
	struct bt_conn *conn = param->conn;
	uint8_t event_id = param->event_id;
	uint64_t evt_data = param->data[0];

	if (!(s_btsrv_avrcp_ctx.reg_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(event_id))) {
		BT_LOG_WRN("avrcp is NULL or event_id 0x%x not care", event_id);
		return;
	}

	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this conn 0x%x", (uint32_t)conn);
		btsrv_avrcp_dump();
		return;
	}
	btsrv_avrcp_evt_notify_change_ind_t notify = {0};
	notify.evt = event_id;
	notify.track.id = evt_data;

	if (BT_AVRCP_EVENT_TRACK_CHANGED != event_id){
		BT_LOG_INF("evt_id: %d, tg_evt: %d, reg_evt: %d, state: %d", event_id, avrcp_conn->tg_supp_evt_mask, avrcp_conn->reged_evt_mask, avrcp_conn->state);
	}

	if (event_id == BT_AVRCP_EVENT_VOLUME_CHANGED) {
		BT_LOG_DBG("BT_AVRCP_EVENT_VOLUME_CHANGED");
		btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_AVRCP, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND);
	} else if (event_id == BT_AVRCP_EVENT_TRACK_CHANGED){
		avrcp_conn->track.id = (uint64_t)param->data[0] << 32 | param->data[1];
	} else if(event_id == BT_AVRCP_EVENT_PLAYBACK_STATUS_CHANGED) {
		avrcp_conn->play_status.status = evt_data;
		switch (evt_data) {
		case BT_AVRCP_PLAYBACK_STATUS_STOPPED:
			avrcp_conn->playing = 0;
			//btif_a2dp_update_avrcp_state(avrcp_conn->conn, 0);
			break;
		case BT_AVRCP_PLAYBACK_STATUS_PLAYING:
			avrcp_conn->playing = 1;
			//btif_a2dp_update_avrcp_state(avrcp_conn->conn, 1);
			break;
		case BT_AVRCP_PLAYBACK_STATUS_PAUSED:
			avrcp_conn->playing = 0;
			//btif_a2dp_update_avrcp_state(avrcp_conn->conn, 0);
			break;
		case BT_AVRCP_PLAYBACK_STATUS_FWD_SEEK:
		case BT_AVRCP_PLAYBACK_STATUS_REV_SEEK:
		case BT_AVRCP_PLAYBACK_STATUS_ERROR:
			break;
		}
		
		btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_AVRCP, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND);
	}else if (event_id == BT_AVRCP_EVENT_PLAYBACK_POS_CHANGED) {
		avrcp_conn->play_back_pos.pos_ms = evt_data;
	}

	if ((BTSRV_AVRCP_STATE_CONNECTED != avrcp_conn->state) && 
		!(avrcp_conn->tg_supp_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(event_id))) {
		BT_LOG_INF("Pending evt : %d", event_id);
		avrcp_conn->pending_notify_evt |= BTSRV_AVRCP_EVT_ID_2_MASK(event_id);
		if (BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED == event_id) {
			avrcp_conn->volume.volume = evt_data;
		}
		return;
	}

	if (BTSRV_AVRCP_STATE_REG_NOTIFICATIONS == avrcp_conn->state) {
		avrcp_conn->reged_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(event_id);
		if (avrcp_conn->reged_evt_mask == avrcp_conn->tg_supp_evt_mask) {
			btsrv_avrcp_handle_evt_connected(avrcp_conn);
		}
	} 

	if (notify.evt > 0 && s_btsrv_avrcp_ctx.cb) {
		if (BTSRV_NOTIFICATION_STATE_INTERIM == avrcp_conn->notify_status[event_id]) {
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
			avrcp_conn->notify_status[event_id] = BTSRV_NOTIFICATION_STATE_CHANGED;
			btsrv_avrcp_register_notification(avrcp_conn, BTSRV_AVRCP_EVT_ID_2_MASK(event_id));
		} else if (BTSRV_NOTIFICATION_STATE_REGISTERED == avrcp_conn->notify_status[event_id]) {
			avrcp_conn->notify_status[event_id] = BTSRV_NOTIFICATION_STATE_INTERIM;
		}
	}
}

static void _btsrv_avrcp_ctrl_get_volume_cb(struct bt_conn *conn, uint8_t *volume)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No This Conn: %x", (uint32_t)conn);
		return;
	}
	*volume = avrcp_conn->local_volume;
	BT_LOG_INF("TG Reg Evt: %d, volume %d", avrcp_conn->tg_reged_evt_mask, *volume);
	avrcp_conn->tg_reged_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED);
}

static void _btsrv_avrcp_ctrl_pass_ctrl_cb(struct bt_conn *conn, uint8_t op_id, uint8_t state)
{
	struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}

	p_data->conn = conn;
	p_data->event_id = op_id;
	p_data->status = state;
	btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_CTRL_CB, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
}

static btsrv_avrcp_pass_info_t* btsrv_avrcp_get_pass_info(struct bt_conn *conn)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this conn %p", conn);
		return NULL;
	}
	return &avrcp_conn->pass_info;
}

static void btsrv_avrcp_ctrl_rsp_pass_proc(struct bt_conn *conn, uint8_t op_id, uint8_t state)
{
	btsrv_avrcp_pass_info_t *info;

	if (state != BT_AVRCP_RSP_STATE_PASS_THROUGH_PUSHED) {
		return;
	}

	info = btsrv_avrcp_get_pass_info(conn);
	if (!info) {
		return;
	}

	if (info->op_id == op_id && info->pass_state == AVRCP_PASS_STATE_WAIT_ACCEPT_PUSH) {
		info->pass_state = AVRCP_PASS_STATE_WAIT_DELAY_RELEASE;
		info->op_time = bt_os_get_system_uptime();
	}
}

static void btsrv_avrcp_ctrl_pass_ctrl_proc(void *in_param)
{
	struct btsrv_avrcp_stack_cb *param = in_param;
	struct bt_conn *conn = param->conn;
	uint8_t op_id = param->op_id;
	uint8_t state = param->status;
	uint16_t hdl = hostif_bt_conn_get_handle(conn);
	uint8_t cmd;

	BT_LOG_INF("op_id 0x%x state 0x%x", op_id,state);

	if (state == BT_AVRCP_RSP_STATE_PASS_THROUGH_PUSHED ||
		state == BT_AVRCP_RSP_STATE_PASS_THROUGH_RELEASED) {
		btsrv_avrcp_ctrl_rsp_pass_proc(conn, op_id, state);

		if ((state == BT_AVRCP_RSP_STATE_PASS_THROUGH_RELEASED )
			&& ((op_id == AVRCP_OPERATION_ID_PLAY) || (op_id == AVRCP_OPERATION_ID_PAUSE))) {

			if(op_id == AVRCP_OPERATION_ID_PLAY){
				cmd = BTSRV_AVRCP_CMD_PLAY;
			}
			else{
				cmd = BTSRV_AVRCP_CMD_PAUSE;
			}

			state &= 0x7F;

			if (s_btsrv_avrcp_ctx.cb) {
				btsrv_avrcp_evt_cmd_ind_t cmd_ind;
				cmd_ind.status = BT_STATUS_SUCCESS;
				cmd_ind.cmd = cmd;
				cmd_ind.button_status = state;
				s_btsrv_avrcp_ctx.cb(hdl, BTSRV_AVRCP_EVT_CMD_IND, &cmd_ind);
			}
		}
	} else {
		uint8_t cmd = 0xFF;
		switch(op_id){
		case AVRCP_OPERATION_ID_PLAY:
			cmd = BTSRV_AVRCP_CMD_PLAY;
			break;
		case AVRCP_OPERATION_ID_PAUSE:
			cmd = BTSRV_AVRCP_CMD_PAUSE;
			break;
		case AVRCP_OPERATION_ID_VOLUME_UP:
			cmd = BTSRV_AVRCP_CMD_VOLUMEUP;
			break;
		case AVRCP_OPERATION_ID_VOLUME_DOWN:
			cmd = BTSRV_AVRCP_CMD_VOLUMEDOWN;
			break;
		case AVRCP_OPERATION_ID_MUTE:
			cmd = BTSRV_AVRCP_CMD_MUTE;
			break;
		case AVRCP_OPERATION_ID_STOP:
			cmd = BTSRV_AVRCP_CMD_STOP;
			break;
		default:
			BT_LOG_ERR("op_id 0x%x not support", op_id);
			return;
		}
		if (s_btsrv_avrcp_ctx.cb) {
			btsrv_avrcp_evt_cmd_ind_t cmd_ind;
			cmd_ind.status = BT_STATUS_SUCCESS;
			cmd_ind.cmd = cmd;
			cmd_ind.button_status = state;
			s_btsrv_avrcp_ctx.cb(hdl, BTSRV_AVRCP_EVT_CMD_IND, &cmd_ind);
		}
	}
}

static void _btsrv_avrcp_evt_callback(struct bt_conn* conn, bt_avrcp_evt_t evt, void* data)
{
	BT_LOG_INF("evt: %d ", evt);
	switch (evt) {
		case BT_AVRCP_EVT_GET_CAPS_CFM:
			{
				struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
				if (!p_data) {
					BT_LOG_ERR("OOM");
					return;
				}

				p_data->conn = conn;
				bt_mem_cpy(&p_data->caps, data, sizeof(bt_avrcp_get_caps_cfm_t));
				BT_LOG_INF("cap mask: %d", &p_data->caps.evt_mask);
				btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_GET_CAPBILITIES_CFM, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
			}
			break;
		case BT_AVRCP_EVT_GET_ELEMENT_ATTRIBUTES_CFM:
			{
				btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
				if (s_btsrv_avrcp_ctx.cb) {
					s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM, data);
				}
			}
			break;
		case BT_AVRCP_EVT_SET_ABS_VOLUME_IND:
			{
				bt_avrcp_set_abs_volume_ind_t* abs_volume = (bt_avrcp_set_abs_volume_ind_t*)data;
				if (!abs_volume) {
					return;
				}
				struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
				if (!p_data) {
					BT_LOG_ERR("OOM");
					return;
				}
				p_data->conn = conn;
				p_data->status = abs_volume->volume;
				BT_LOG_INF("cap mask: 0x%x", &p_data->caps.evt_mask);
				btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_CT_SET_ABSOLUTE_VOLUE, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
				break;
			}
		case BT_AVRCP_EVT_GET_PLAY_STATUS_CFM:
			{
				bt_avrcp_get_play_status_cfm_t* play_status = data;
				struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)btsrv_message_alloc(sizeof(struct btsrv_avrcp_stack_cb));
				if (!p_data) {
					BT_LOG_ERR("OOM");
					return;
				}
				bt_mem_set(p_data, 0,  sizeof(struct btsrv_avrcp_stack_cb));
				p_data->conn = conn;
				bt_mem_cpy(&p_data->play_status, play_status, sizeof(bt_avrcp_get_play_status_cfm_t));
				btsrv_message_send(BTSRV_MSG_MODULE_AVRCP, BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS_CFM, (uint8_t*)p_data, sizeof(struct btsrv_avrcp_stack_cb));
				break;
			}
		default:
			break;
	}

}

static const struct bt_avrcp_app_cb btsrv_avrcp_ctrl_cb = {
	.connected = _btsrv_avrcp_ctrl_connected_cb,
	.disconnected = _btsrv_avrcp_ctrl_disconnected_cb,
	.notify = _btsrv_avrcp_ctrl_event_notify_cb,
	.pass_ctrl = _btsrv_avrcp_ctrl_pass_ctrl_cb,
	.get_volume = _btsrv_avrcp_ctrl_get_volume_cb,
	.bt_avrcp_evt_callback = _btsrv_avrcp_evt_callback,
};

static void btsrv_avrcp_ctrl_pass_timer_start_stop(bool start)
{
	if (start) {
		if (!bt_timer_is_exist(ctrl_pass_timer)) {
			bt_timer_start(ctrl_pass_timer, AVRCP_CTRL_PASS_CHECK_INTERVAL, AVRCP_CTRL_PASS_CHECK_INTERVAL);
		}
	} else {
		if (bt_timer_is_exist(ctrl_pass_timer)) {
			bt_timer_stop(ctrl_pass_timer);
		}
	}
}

static void connected_dev_cb_check_ctrl_pass(btsrv_avrcp_conn_t* avrcp_conn, uint8_t tws_dev, void *cb_param)
{
	int *need_timer = cb_param;
	btsrv_avrcp_pass_info_t *info;
	uint32_t time, check_timeout = 0;

	if (tws_dev) {
		return;
	}

	info = &avrcp_conn->pass_info;
	if (!info){
		return;
	}
	
	if (info->op_id == 0 ||
		info->pass_state == AVRCP_PASS_STATE_IDLE ||
		info->pass_state == AVRCP_PASS_STATE_CONTINUE_START) {
		return;
	}

	*need_timer = 1;
	time = bt_os_get_system_uptime();

	if (info->pass_state == AVRCP_PASS_STATE_WAIT_ACCEPT_PUSH) {
		check_timeout = AVRCP_WAIT_ACCEPT_PUSH_TIMEOUT;
	} else if (info->pass_state == AVRCP_PASS_STATE_WAIT_DELAY_RELEASE) {
		check_timeout = AVRCP_CTRL_PASS_DELAY_RELEASE_TIME;
	}

	if ((time - info->op_time) > check_timeout) {
		hostif_bt_avrcp_ct_pass_through_cmd(avrcp_conn->conn, info->op_id, false);
		info->pass_state = AVRCP_PASS_STATE_IDLE;
		info->op_id = 0;
	}
}

static void btsrv_avrcp_ctrl_pass_timer_handler(void* user_data)
{
	int need_timer = 0;
	uint8_t timer_count = 0;

	for (int i  = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		btsrv_avrcp_conn_t* avrcp_conn = &s_btsrv_avrcp_ctx.conns[i];
		if (avrcp_conn->state == BTSRV_AVRCP_STATE_CONNECTED) {
			connected_dev_cb_check_ctrl_pass(avrcp_conn, 0, &need_timer);
		}
		if (need_timer) {
			timer_count++;
		}
	}
	if (!timer_count) {
		btsrv_avrcp_ctrl_pass_timer_start_stop(false);
	}
}

static void btsrv_avrcp_sync_volume_timer_handler(void* user_data)
{
	uint32_t wait_sync = 0;
	uint32_t start_time, curr_time;

	for (int i  = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		btsrv_avrcp_conn_t* avrcp_conn = &s_btsrv_avrcp_ctx.conns[i];
		if (!avrcp_conn->sync_volume_wait) {
			continue;
		}
		if (btsrv_rdm_get_tws_role(avrcp_conn->conn) || btsrv_rdm_get_dev_role() == BTSRV_TWS_SLAVE) {
			continue;
		}

		curr_time = bt_os_get_system_uptime();
		start_time = avrcp_conn->sync_volume_start_time;
		if (start_time == 0) {
			start_time = curr_time;
			avrcp_conn->sync_volume_start_time = start_time;
		}

		if ((curr_time - start_time) > btsrv_volume_sync_delay_ms()) {
			avrcp_conn->sync_volume_wait = 0;
			BT_LOG_DBG("hdl 0x%x, volume %d", avrcp_conn->acl_handle, avrcp_conn->local_volume);
			hostif_bt_avrcp_tg_notify_change(avrcp_conn->conn, avrcp_conn->local_volume);
		}
	}
	if (!wait_sync) {
		bt_timer_stop(sync_volume_timer);
	}
}

bt_status_t btsrv_avrcp_init(btsrv_avrcp_init_t* param, btsrv_avrcp_evt_callback cb)
{
	s_btsrv_avrcp_ctx.cb = cb;
	s_btsrv_avrcp_ctx.reg_evt_mask = param->reg_evt_mask;
	btsrv_message_handler_register(BTSRV_MSG_MODULE_AVRCP, btsrv_avrcp_message_handler);

	bt_avrcp_config_t config;
	config.sync_volume = param->sync_volume;
	if (param->sync_volume) {
		s_btsrv_avrcp_ctx.volume.volume = param->volume.volume;
	}
	hostif_bt_avrcp_config(&config);
	hostif_bt_avrcp_cttg_register_cb((struct bt_avrcp_app_cb *)&btsrv_avrcp_ctrl_cb);

	BT_LOG_INF("delay_time %d", btsrv_volume_sync_delay_ms());
	static btsrv_timer_param_t s_sync_volume_timer_data = {.handler = btsrv_avrcp_sync_volume_timer_handler, .user_data = NULL};
	sync_volume_timer = btsrv_timer_create(&s_sync_volume_timer_data);

	static btsrv_timer_param_t s_ctrl_pass_timer_data = {.handler = btsrv_avrcp_ctrl_pass_timer_handler, .user_data = NULL};
	ctrl_pass_timer = btsrv_timer_create(&s_ctrl_pass_timer_data);
	return BT_STATUS_SUCCESS;
}

int btsrv_avrcp_deinit(void)
{
	btsrv_avrcp_ctrl_pass_timer_start_stop(false);
	if (bt_timer_is_exist(sync_volume_timer)) {
		bt_timer_stop(sync_volume_timer);
	}
	bt_timer_destroy(sync_volume_timer);

	if (bt_timer_is_exist(ctrl_pass_timer)) {
		bt_timer_stop(ctrl_pass_timer);
	}
	bt_timer_destroy(ctrl_pass_timer);

	return 0;
}

static int btsrv_avrcp_disconnect_by_handle(uint16_t acl_handle)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(acl_handle);
	if (avrcp_conn && (BTSRV_AVRCP_STATE_CONNECTED == avrcp_conn->state)) {
		BT_LOG_INF("avrcp_disconnect");
		hostif_bt_avrcp_cttg_disconnect(avrcp_conn->conn);
	}
	return 0;
}

int btsrv_avrcp_disconnect(struct bt_conn* conn)
{
	return btsrv_avrcp_disconnect_by_handle(hostif_bt_conn_get_handle(conn));
}


static int btsrv_avrcp_connect_by_handle(uint16_t acl_handle)
{
	int ret = 0;
	btsrv_avrcp_evt_connect_cfm_t evt_data = {0};

	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(acl_handle);
	if (avrcp_conn) {
		BT_LOG_WRN("handle %d avrcp connection exist\n", acl_handle);
		return -1;
	}

	struct bt_conn* conn = btsrv_rdm_find_conn_by_hdl(acl_handle);
	if (!conn) {
		if (s_btsrv_avrcp_ctx.cb) {
			evt_data.status = BT_STATUS_INVALID_PARAM;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_CONNECT_CFM, &evt_data);
		}
		return -1;
	}

	avrcp_conn = btsrv_avrcp_conn_malloc(acl_handle);
	if (!avrcp_conn) {
		if (s_btsrv_avrcp_ctx.cb) {
			evt_data.status = BT_STATUS_OOM;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_CONNECT_CFM, &evt_data);
		}
		btsrv_avrcp_dump();
		BT_LOG_ERR("OOM");
		return -1;
	}
	avrcp_conn->conn = conn;
	avrcp_conn->init_conn = true;
	avrcp_conn->state = BTSRV_AVRCP_STATE_CONNECTING;
	if (!hostif_bt_avrcp_cttg_connect(conn)) {
		BT_LOG_INF("Connect avrcp");
		ret = 0;
	} else {
		BT_LOG_ERR("Connect avrcp failed");
		ret = -1;
		if (s_btsrv_avrcp_ctx.cb) {
			evt_data.status = BT_STATUS_FAIL;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_CONNECT_CFM, &evt_data);
		}
		btsrv_avrcp_conn_free(avrcp_conn);
	}

	return ret;
}

int btsrv_avrcp_connect(struct bt_conn* conn)
{
	return btsrv_avrcp_connect_by_handle(hostif_bt_conn_get_handle(conn));
}

bool btsrv_avrcp_is_playing(struct bt_conn *conn)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		return false;
	}
	return avrcp_conn->playing ? true: false;
}

bool btsrv_avrcp_is_connected(struct bt_conn *conn)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		return false;
	}
	return avrcp_conn->state == BTSRV_AVRCP_STATE_CONNECTED ? true: false;
}

static int btsrv_avrcp_handle_evt_connected(btsrv_avrcp_conn_t* avrcp_conn)
{
	if (bt_timer_is_exist(avrcp_conn->check_reg_evt_timer)) {
		bt_timer_stop(avrcp_conn->check_reg_evt_timer);
	}
	avrcp_conn->state = BTSRV_AVRCP_STATE_CONNECTED;
	btsrv_avrcp_evt_connect_cfm_t connected_evt;
	connected_evt.reged_evt_id_mask = avrcp_conn->reged_evt_mask;
	connected_evt.status = BT_STATUS_SUCCESS;

	btsrv_avrcp_evt_t evt = avrcp_conn->init_conn ? BTSRV_AVRCP_EVT_CONNECT_CFM : BTSRV_AVRCP_EVT_CONNECT_IND;

	if (s_btsrv_avrcp_ctx.cb) {
		s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, evt, &connected_evt);

		btsrv_avrcp_evt_notify_changed_ind_t notify;
		notify.status = BT_STATUS_SUCCESS;
		if (avrcp_conn->reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED)) {
			notify.evt_info.evt = BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED;
			notify.evt_info.playback_status.status = avrcp_conn->play_status.status;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
		}

		if (avrcp_conn->reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED)) {
			notify.evt_info.evt = BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED;
			notify.evt_info.track.id = avrcp_conn->track.id;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
		}

		if (avrcp_conn->reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_PLAYBACK_POS_CHANGED)) {
			notify.evt_info.evt = BTSRV_AVRCP_EVENT_ID_PLAYBACK_POS_CHANGED;
			notify.evt_info.pos.pos_ms = avrcp_conn->play_back_pos.pos_ms;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
		}

		if (avrcp_conn->reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_BATT_STATUS_CHANGED)) {
			notify.evt_info.evt = BTSRV_AVRCP_EVENT_ID_BATT_STATUS_CHANGED;
			notify.evt_info.batt_status.status = avrcp_conn->batt.status;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
		}

		if ((avrcp_conn->reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED)) ||
			(avrcp_conn->pending_notify_evt & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED))) {
			notify.evt_info.evt = BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED;
			notify.evt_info.volume.volume = avrcp_conn->volume.volume;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND, &notify);
		}
	}
	return 0;
}

static void  btsrv_avrcp_check_reg_evt_timer_handler(void* user_data)
{
	BT_LOG_INF("reg_evt timeout");
	btsrv_avrcp_conn_t* avrcp_conn = (btsrv_avrcp_conn_t*)user_data;
	if ((avrcp_conn->state > BTSRV_AVRCP_STATE_IDLE) && (avrcp_conn->state < BTSRV_AVRCP_STATE_CONNECTED)) {
		btsrv_avrcp_handle_evt_connected(avrcp_conn);
	}
}

static int btsrv_avrcp_handle_evt_connect(struct bt_conn* conn, bt_status_t status)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No This Conn: 0x%x", (uint32_t)conn);
		return -1;
	}
	if(BT_STATUS_SUCCESS != status) {
		if (s_btsrv_avrcp_ctx.cb) {
			btsrv_avrcp_evt_connect_cfm_t evt_data = {0};
			evt_data.status = BT_STATUS_FAIL;
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_CONNECT_CFM, &evt_data);
		}
		btsrv_avrcp_conn_free(avrcp_conn);
		return -1;
	}

	avrcp_conn->state = BTSRV_AVRCP_STATE_GET_CAPS;
	hostif_bt_avrcp_ct_get_capabilities(conn);
	avrcp_conn->check_reg_evt_timer_data.handler = btsrv_avrcp_check_reg_evt_timer_handler;
	avrcp_conn->check_reg_evt_timer_data.user_data = avrcp_conn;
	avrcp_conn->check_reg_evt_timer = btsrv_timer_create(&avrcp_conn->check_reg_evt_timer_data);
	bt_timer_start(avrcp_conn->check_reg_evt_timer, AVRCP_CHECK_REG_EVT_INTERVAL, false);

	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_AVRCP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	return 0;
}

static int btsrv_avrcp_register_notification(btsrv_avrcp_conn_t* avrcp_conn, uint32_t evt_mask)
{
	BT_LOG_INF("evt: %d, tg: %d", evt_mask, avrcp_conn->tg_supp_evt_mask);
	for (uint8_t i = 1; i <= BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED; i++) {
		uint32_t evt = BTSRV_AVRCP_EVT_ID_2_MASK(i);
		if ((evt_mask & evt) && (avrcp_conn->tg_supp_evt_mask & evt)) {
			if (!hostif_bt_avrcp_ct_register_notification(avrcp_conn->conn, i)) {
				avrcp_conn->notify_status[i] = BTSRV_NOTIFICATION_STATE_REGISTERED;
			}
		}
	}
	return 0;
}

static int btsrv_avrcp_handle_evt_capbilities(struct bt_conn* conn, bt_avrcp_get_caps_cfm_t* caps)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn\n");
		return -1;
	}

	avrcp_conn->tg_supp_evt_mask = (caps->evt_mask & s_btsrv_avrcp_ctx.reg_evt_mask);
	avrcp_conn->state = BTSRV_AVRCP_STATE_REG_NOTIFICATIONS;
	return btsrv_avrcp_register_notification(avrcp_conn, avrcp_conn->tg_supp_evt_mask);
}

static int btsrv_avrcp_handle_evt_disconnect(struct bt_conn* conn)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: 0x%x\n", (uint32_t)conn);
		btsrv_avrcp_dump();
		return -1;
	}
	if (bt_timer_is_exist(avrcp_conn->check_reg_evt_timer)) {
		bt_timer_stop(avrcp_conn->check_reg_evt_timer);
	}
	bt_timer_destroy(avrcp_conn->check_reg_evt_timer);
	btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_AVRCP, BTSRV_AVRCP_EVT_DISCONNECT_IND);
	uint16_t acl_handle = avrcp_conn->acl_handle;
	btsrv_avrcp_conn_free(avrcp_conn);
	if (s_btsrv_avrcp_ctx.cb) {
		btsrv_avrcp_evt_disconnect_ind_t disc_ind;
		disc_ind.status = BT_STATUS_SUCCESS;
		s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_DISCONNECT_IND, &disc_ind);
	}
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_AVRCP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static int btsrv_avrcp_handle_evt_set_abs_volume(struct bt_conn* conn, uint8_t volume)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: 0x%x\n", (uint32_t)conn);
		btsrv_avrcp_dump();
		return -1;
	}
	if (s_btsrv_avrcp_ctx.cb) {
		btsrv_avrcp_evt_set_abs_volume_cfm_t volume_cfm;
		volume_cfm.status = BT_STATUS_SUCCESS;
		volume_cfm.volume = volume;
		s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_SET_ABS_VOLUME_IND, &volume_cfm);
	}
	return 0;
}

static void btsrv_avrcp_handle_evt_get_play_status(struct bt_conn* conn, bt_avrcp_get_play_status_cfm_t* status)
{
	btsrv_avrcp_evt_get_play_status_cfm_t evt =  {0};
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find(conn);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: 0x%x\n", (uint32_t)conn);
		btsrv_avrcp_dump();
		return;
	}

	evt.play_status = status->status;
	evt.song_len = status->song_len;
	evt.song_pos = status->song_pos;
	if (s_btsrv_avrcp_ctx.cb) {
		s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM, &evt);
	}
}

btsrv_avrcp_play_status_t btsrv_avrcp_get_current_play_status(uint16_t acl_handle)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(acl_handle);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: %d\n", acl_handle);
		return BTSRV_AVRCP_PLAY_STATUS_ERROR;
	}

	return avrcp_conn->play_status.status;
}

static void btsrv_avrcp_get_play_status(uint16_t acl_handle)
{
	int ret = 0;
	btsrv_avrcp_evt_get_play_status_cfm_t evt = {0};
	evt.play_status = BTSRV_AVRCP_PLAY_STATUS_ERROR;
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(acl_handle);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: %d\n", acl_handle);
		if (s_btsrv_avrcp_ctx.cb) {
			evt.status = BT_STATUS_CONN_NOT_EXIST;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM, &evt);
		}
		return;
	}

	if (BTSRV_AVRCP_STATE_CONNECTED != avrcp_conn->state)  {
		BT_LOG_ERR("state err: %d\n", avrcp_conn->state);
		if (s_btsrv_avrcp_ctx.cb) {
			evt.status = BT_STATUS_DISALLOW;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM, &evt);
		}
		return;
	}
	ret = hostif_bt_avrcp_ct_get_play_status(avrcp_conn->conn);
	if (ret) {
		BT_LOG_ERR("get play status err %d", ret);
		if (s_btsrv_avrcp_ctx.cb) {
			evt.status = BT_STATUS_FAIL;
			s_btsrv_avrcp_ctx.cb(acl_handle, BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM, &evt);
		}
	}
	return;
}

static void btsrv_avrcp_sync_vol(uint16_t acl_handle, uint8_t volume)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(acl_handle);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: %d\n", acl_handle);
		btsrv_avrcp_dump();
		return;
	}
	if (!(avrcp_conn->tg_reged_evt_mask & BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED))) {
		BT_LOG_WRN("Remote Not Reg Volume Evt");
		return;
	}

	BT_LOG_INF("sync volume: %d", volume);
	if (avrcp_conn->local_volume == volume) {
		BT_LOG_WRN("Volume same, don't sync");
		return;
	} else {
		avrcp_conn->local_volume = volume;
	}

	avrcp_conn->sync_volume_wait = 1;
	avrcp_conn->sync_volume_start_time = bt_os_get_system_uptime();

	if (!bt_timer_is_exist(sync_volume_timer)) {
		bt_timer_start(sync_volume_timer, AVRCP_SYNC_TIMER_INTERVAL, AVRCP_SYNC_TIMER_INTERVAL);
	}
}

static int btsrv_avrcp_ct_pass_through_cmd(struct bt_conn *conn,
										uint8_t opid, bool continue_cmd, bool push)
{
	int ret = 0;
	btsrv_avrcp_pass_info_t *info;

	info = btsrv_avrcp_get_pass_info(conn);
	if (!info) {
		return -EIO;
	}

	if (continue_cmd) {
		if ((push && info->pass_state != AVRCP_PASS_STATE_IDLE) ||
			(!push && info->pass_state != AVRCP_PASS_STATE_CONTINUE_START)) {
			BT_LOG_INF("Pass busy %d op_id 0x%x", info->pass_state, info->op_id);
			ret = -EBUSY;
			goto pass_exit;
		}

		if (push) {
			info->pass_state = AVRCP_PASS_STATE_CONTINUE_START;
			info->op_id = opid;
		} else {
			info->pass_state = AVRCP_PASS_STATE_IDLE;
			info->op_id = 0;
		}

		ret = hostif_bt_avrcp_ct_pass_through_cmd(conn, opid, push);
	} else {
		if (info->pass_state != AVRCP_PASS_STATE_IDLE) {
			BT_LOG_INF("Pass busy %d op_id 0x%x", info->pass_state, info->op_id);
			ret = -EBUSY;
			goto pass_exit;
		}

		info->pass_state = AVRCP_PASS_STATE_WAIT_ACCEPT_PUSH;
		info->op_id = opid;
		info->op_time = bt_os_get_system_uptime();
		btsrv_avrcp_ctrl_pass_timer_start_stop(true);

		ret = hostif_bt_avrcp_ct_pass_through_cmd(conn, opid, push);
	}

pass_exit:
	return ret;
}

static int _btsrv_avrcp_controller_process(uint16_t hdl, btsrv_avrcp_cmd_t cmd)
{
	uint8_t op_id = 0;
	bool push = true, continue_cmd = false;
	int status = 0;

	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(hdl);
	if (!avrcp_conn) {
		BT_LOG_ERR("No this avrcp conn: %d\n", hdl);
		btsrv_avrcp_dump();
		return -EINVAL;
	}

	if (avrcp_conn->state != BTSRV_AVRCP_STATE_CONNECTED) {
		btsrv_avrcp_evt_cmd_cfm_t cmd_cfm;
		cmd_cfm.status = BT_STATUS_CONN_NOT_EXIST;
		if (s_btsrv_avrcp_ctx.cb) {
			s_btsrv_avrcp_ctx.cb(avrcp_conn->acl_handle, BTSRV_AVRCP_EVT_CMD_CFM, &cmd_cfm);
		}
		return -EINVAL;
	}

	switch (cmd) {
	case BTSRV_AVRCP_CMD_PLAY:
		op_id = AVRCP_OPERATION_ID_PLAY;
		break;
	case BTSRV_AVRCP_CMD_PAUSE:
		op_id = AVRCP_OPERATION_ID_PAUSE;
		break;
	case BTSRV_AVRCP_CMD_STOP:
		op_id = AVRCP_OPERATION_ID_STOP;
		break;
	case BTSRV_AVRCP_CMD_FORWARD:
		op_id = AVRCP_OPERATION_ID_FORWARD;
		break;
	case BTSRV_AVRCP_CMD_BACKWARD:
		op_id = AVRCP_OPERATION_ID_BACKWARD;
		break;
	case BTSRV_AVRCP_CMD_VOLUMEUP:
		op_id = AVRCP_OPERATION_ID_VOLUME_UP;
		break;
	case BTSRV_AVRCP_CMD_VOLUMEDOWN:
		op_id = AVRCP_OPERATION_ID_VOLUME_DOWN;
		break;
	case BTSRV_AVRCP_CMD_MUTE:
		op_id = AVRCP_OPERATION_ID_MUTE;
		break;
	case BTSRV_AVRCP_CMD_FAST_FORWARD_START:
		op_id = AVRCP_OPERATION_ID_FAST_FORWARD;
		continue_cmd = true;
		push = true;
		break;
	case BTSRV_AVRCP_CMD_FAST_FORWARD_STOP:
		op_id = AVRCP_OPERATION_ID_FAST_FORWARD;
		continue_cmd = true;
		push = false;
		break;
	case BTSRV_AVRCP_CMD_FAST_BACKWARD_START:
		op_id = AVRCP_OPERATION_ID_REWIND;
		continue_cmd = true;
		push = true;
		break;
	case BTSRV_AVRCP_CMD_FAST_BACKWARD_STOP:
		op_id = AVRCP_OPERATION_ID_REWIND;
		continue_cmd = true;
		push = false;
		break;
	case BTSRV_AVRCP_CMD_REPEAT_SINGLE:
	case BTSRV_AVRCP_CMD_REPEAT_ALL_TRACK:
	case BTSRV_AVRCP_CMD_REPEAT_OFF:
	case BTSRV_AVRCP_CMD_SHUFFLE_ON:
	case BTSRV_AVRCP_CMD_SHUFFLE_OFF:
	default:
		BT_LOG_ERR("cmd 0x%02x not support", cmd);
		return -EINVAL;
	}

	status = btsrv_avrcp_ct_pass_through_cmd(avrcp_conn->conn, op_id, continue_cmd, push);
	if (status < 0) {
		BT_LOG_ERR("0x%x failed status %d conn 0x%x", cmd, status, avrcp_conn->acl_handle);
	} else {
		BT_LOG_INF("0x%x ok conn 0x%x", cmd, avrcp_conn->acl_handle);
	}

	return status;
}

static int  _btsrv_avrcp_get_get_element_attr(uint16_t hdl, uint32_t media_attr_id_mask)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(hdl);
	if (!avrcp_conn) {
		BT_LOG_WRN("handle %d avrcp connection exist\n", hdl);
		return -1;
	}

	return hostif_bt_avrcp_ct_get_element_attributes(avrcp_conn->conn, media_attr_id_mask);
}

int btsrv_avrcp_set_absolute_volume(uint16_t hdl, uint8_t volume)
{
	btsrv_avrcp_conn_t* avrcp_conn = btsrv_avrcp_conn_find_by_acl_handle(hdl);
	if (avrcp_conn) {
		BT_LOG_WRN("handle %d avrcp connection exist\n", hdl);
		return -1;
	}
	uint32_t param = (1 << 24)|volume;

	return hostif_bt_avrcp_ct_set_absolute_volume(avrcp_conn->conn, param);
}

static bt_status_t btsrv_avrcp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_AVRCP_STOP:
		{
			BT_LOG_INF("BAVRCP stop");
			btsrv_avrcp_deinit();
			break;
		}
		case BTSRV_MSG_ID_AVRCP_CONNECT_TO:
		{
			BT_LOG_INF("BAVRCP connect");
			uint16_t* handle = (uint16_t*)data;
			btsrv_avrcp_connect_by_handle(*handle);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_DISCONNECT:
		{
			BT_LOG_INF("BAVRCP disconnect");
			uint16_t* handle = (uint16_t*)data;
			btsrv_avrcp_disconnect_by_handle(*handle);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_SEND_CMD:
		{
			uint16_t* p_data = (uint16_t*)data;
			uint16_t hdl = p_data[0];
			uint16_t cmd = p_data[1];
			BT_LOG_INF("BAVRCP send cmd hdl 0x%x, cmd %d", hdl,cmd);
			_btsrv_avrcp_controller_process(hdl, cmd);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_SYNC_VOLUME:
		{
			BT_LOG_DBG("BAVRCP sync vol");
			uint16_t* p_data = (uint16_t*)data;
			uint16_t hdl = p_data[0];
			uint16_t volume = p_data[1];

			if (btif_tws_get_dev_role() != BTSRV_TWS_SLAVE) {
				btsrv_avrcp_sync_vol(hdl, volume);
			}
			break;
		}
		case BTSRV_MSG_ID_AVRCP_SET_ABSOLUTE_VOLUME:
		{
			uint16_t* p_data = (uint16_t*)data;
			uint16_t hdl = p_data[0];
			uint16_t volume = p_data[1];
			BT_LOG_INF("BAVRCP set abs vol 0x%x, %d", hdl, volume);
			btsrv_avrcp_set_absolute_volume(hdl, volume);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_GET_ELEMENT_ATTR:
		{
			BT_LOG_INF("BAVRCP get element_attr");
			btsrv_avrcp_get_element_attr_param_t* param = (btsrv_avrcp_get_element_attr_param_t*)data;
			_btsrv_avrcp_get_get_element_attr(param->acl_handle, param->media_attr_id_mask);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_CONNECTED:
		{
			struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)data;
			btsrv_avrcp_handle_evt_connect(p_data->conn, BT_STATUS_SUCCESS);
			btsrv_base_set_system_performance(false);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_DISCONNECTED:
		{
			struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)data;
			btsrv_avrcp_handle_evt_disconnect(p_data->conn);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_NOTIFY_CB:
		{
			btsrv_avrcp_ctrl_event_notify_proc(data);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_CTRL_CB:
		{
			btsrv_avrcp_ctrl_pass_ctrl_proc(data);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_GET_CAPBILITIES_CFM:
		{
			struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)data;
			btsrv_avrcp_handle_evt_capbilities(p_data->conn, &p_data->caps);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_CT_SET_ABSOLUTE_VOLUE:
		{
			struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)data;
			btsrv_avrcp_handle_evt_set_abs_volume(p_data->conn, p_data->status);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS:
		{
			uint16_t* p_handle = (uint16_t*)data;
			btsrv_avrcp_get_play_status(*p_handle);
			break;
		}
		case BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS_CFM:
		{
			struct btsrv_avrcp_stack_cb* p_data = (struct btsrv_avrcp_stack_cb*)data;
			btsrv_avrcp_handle_evt_get_play_status(p_data->conn, &p_data->play_status);
			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

static void btsrv_avrcp_dump()
{
	BT_LOG_INF("vol: %d, evt: %d, cb: 0x%x", s_btsrv_avrcp_ctx.volume.volume, s_btsrv_avrcp_ctx.reg_evt_mask, (uint32_t)s_btsrv_avrcp_ctx.cb);
	for (uint8_t i = 0; i < BTSRV_AVRCP_CONN_MAX; i++) {
		btsrv_avrcp_conn_t* avrcp_conn = &s_btsrv_avrcp_ctx.conns[i];
		BT_LOG_INF("i: %d state: %d, acl_hdl: %d, conn 0x%x ",i, avrcp_conn->state, avrcp_conn->acl_handle, (uint32_t)avrcp_conn->conn);
	}
}
