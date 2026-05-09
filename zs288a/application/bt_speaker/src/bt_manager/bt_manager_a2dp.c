/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager a2dp profile.
 */
//#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"
#include "bt_manager_internal.h"

#define A2DP_ENDPOINT_MAX		CONFIG_BT_MAX_BR_CONN

#define A2DP_CHECK_STATE_INTERVAL		50		/* 50ms */
#define A2DP_BREAK_BY_CALL_INTERVAL		500		/* 500ms */


enum {
	A2DP_PRIOROTY_FIRST_USED = (0x1 << 0),		/* For first open first used a2dp or preempt a2dp */
	A2DP_PRIOROTY_USER_START = (0x1 << 1), 		/* For user suspend play and switch to second phone */
	A2DP_PRIOROTY_AVRCP_PLAY = (0x1 << 2),		/* avrcp playing state */
	A2DP_PRIOROTY_STREAM_OPEN = (0x1 << 3),		/* A2dp stream open or close */
	A2DP_PRIOROTY_STOP_WAIT = (0x1 << 4),		/* For stop a2dp_status_stopped_delay_ms */
	A2DP_PRIOROTY_CALL_WAIT = (0x1 << 5),		/* For call break a2dp */
};

#define A2DP_PRIOROTY_ALL	(A2DP_PRIOROTY_FIRST_USED | A2DP_PRIOROTY_USER_START | A2DP_PRIOROTY_AVRCP_PLAY |  \
								A2DP_PRIOROTY_STREAM_OPEN | A2DP_PRIOROTY_STOP_WAIT | A2DP_PRIOROTY_CALL_WAIT)

/*This Event is only adapt the device switch, it will be removed on future version*/
#define BTSRV_A2DP_EVT_REQ_DELAY_CHECK_START (BTSRV_A2DP_EVT_SET_CODEC_AVAILABLE_CFM + 1)

static bt_manager_timer_id_t s_a2dp_check_state_timer = 0;
static int _bt_manager_a2dp_callback(uint16_t hdl, btsrv_a2dp_evt_t event, void *data);
static int _bt_manager_a2dp_adapter_callback(uint16_t hdl, btsrv_a2dp_evt_t event, void *data);


uint32_t bt_manager_a2dp_status_stopped_delay_ms()
{
	return bt_manager_get_sync_ctrl_config()->a2dp_status_stopped_delay_ms;
}

static void bt_manager_a2dp_set_clear_priority(bt_manager_dev_info_t* dev, uint8_t prio, uint8_t set)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return;
	}

	if (set) {
		dev->a2dp_priority |= prio;
		if (prio & A2DP_PRIOROTY_STREAM_OPEN) {
			dev->a2dp_start_time = k_uptime_get_32();
			dev->a2dp_stop_time = 0;
		}
	} else {
		dev->a2dp_priority &= (~prio);
		if (prio & A2DP_PRIOROTY_STREAM_OPEN) {
			dev->a2dp_start_time = 0;
			dev->a2dp_stop_time = k_uptime_get_32();
		}
	}
}

static void bt_manager_a2dp_set_active(bt_manager_dev_info_t *dev, uint8_t set)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return;
	}

	SYS_LOG_INF("Active Dev: %x, set: %d", dev->hdl, set);
	dev->a2dp_active = set ? 1 : 0;
}

static uint8_t bt_manager_a2dp_get_priority(bt_manager_dev_info_t *dev)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return 0;
	}

	return dev->a2dp_priority;
}

uint32_t bt_manager_a2dp_get_start_stop_time(bt_manager_dev_info_t *dev, uint8_t start)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return 0;
	}


	if (start) {
		return dev->a2dp_start_time;
	} else {
		return dev->a2dp_stop_time;
	}
}

void bt_manager_a2dp_set_start_stop_time(bt_manager_dev_info_t *dev, uint32_t time, uint8_t start)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return;
	}

	if (start) {
		dev->a2dp_start_time = time;
		dev->a2dp_stop_time = 0;
	} else {
		dev->a2dp_start_time = 0;
		dev->a2dp_stop_time = time;
	}
}

static bool bt_manager_a2dp_stream_open_used_start(bt_manager_dev_info_t *dev)
{
	uint8_t prio, cmp_prio;
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return false;
	}

	prio = bt_manager_a2dp_get_priority(dev);
	cmp_prio = A2DP_PRIOROTY_STREAM_OPEN | A2DP_PRIOROTY_USER_START | A2DP_PRIOROTY_AVRCP_PLAY;

	if ((prio & cmp_prio) == cmp_prio) {
		return true;
	} else {
		return false;
	}
}

int bt_manager_a2dp_is_stream_open(bt_manager_dev_info_t *dev)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return 0;
	}

	return (dev->a2dp_priority & A2DP_PRIOROTY_STREAM_OPEN) ? 1 : 0;
}

bt_manager_dev_info_t * bt_manager_a2dp_find_dev(uint16_t hdl)
{
	struct bt_manager_context_t* manager_ctx = bt_manager_get_context();
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		if (manager_ctx->dev[i].hdl == hdl) {
			return &manager_ctx->dev[i];
		}
	}
	return NULL;
}

int bt_manager_a2dp_set_pending_ahead_start(bt_manager_dev_info_t * dev, uint8_t start)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return 0;
	}


	dev->a2dp_pending_ahead_start = start ? 1 : 0;
	return 0;
}

uint8_t bt_manager_a2dp_get_pending_ahead_start(bt_manager_dev_info_t * dev)
{
	if (!dev) {
		SYS_LOG_ERR("dev null");
		return 0;
	}

	return dev->a2dp_pending_ahead_start;
}


void bt_manager_a2dp_start_stop_check_prio_timer(uint8_t start)
{
	if (start) {
		if (!bt_manager_timer_is_running(s_a2dp_check_state_timer)) {
			bt_manager_timer_start(s_a2dp_check_state_timer, A2DP_CHECK_STATE_INTERVAL, A2DP_CHECK_STATE_INTERVAL);
		}
	} else {
		if (bt_manager_timer_is_running(s_a2dp_check_state_timer)) {
			bt_manager_timer_stop(s_a2dp_check_state_timer);
		}
	}
}

static void bt_manager_a2dp_state_ev_update_prio(bt_manager_dev_info_t *conn, uint8_t event)
{
	uint8_t sync_active = 0, sync_second = 0;
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_a2dp_second_dev();

	if (event == BTSRV_A2DP_EVT_STREAM_START_IND) {
		bt_manager_a2dp_set_clear_priority(conn, (A2DP_PRIOROTY_STREAM_OPEN | A2DP_PRIOROTY_USER_START | A2DP_PRIOROTY_AVRCP_PLAY), 1);
	} else if (event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
		bt_manager_a2dp_set_clear_priority(conn, (A2DP_PRIOROTY_STREAM_OPEN | A2DP_PRIOROTY_USER_START | A2DP_PRIOROTY_AVRCP_PLAY), 0);
	}

	if (second_conn) {
		if (conn == active_conn) {
			/* Conn is active device */
			if (event == BTSRV_A2DP_EVT_STREAM_START_IND) {
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 1);
				bt_manager_a2dp_set_clear_priority(active_conn, (A2DP_PRIOROTY_STOP_WAIT | A2DP_PRIOROTY_CALL_WAIT), 0);
				bt_manager_a2dp_set_clear_priority(second_conn, A2DP_PRIOROTY_FIRST_USED, 0);
				sync_active = 1;
				sync_second = 1;
			} else if (event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
				if (!(bt_manager_a2dp_get_priority(active_conn) & A2DP_PRIOROTY_STOP_WAIT)){
					bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 1);
				}
				sync_active = 1;
			}
		} else {
			/* Conn is second device */
			if (event == BTSRV_A2DP_EVT_STREAM_START_IND) {
				if (bt_manager_get_sync_ctrl_config()->double_phone_preempt_playing || !bt_manager_a2dp_stream_open_used_start(active_conn)) {
					bt_manager_a2dp_set_clear_priority(second_conn, A2DP_PRIOROTY_FIRST_USED, 1);
					if (active_conn){
						bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 0);
					}
					sync_active = 1;
					sync_second = 1;
				}
			}
		}
	} else {
		if (event == BTSRV_A2DP_EVT_STREAM_START_IND) {
			if (active_conn){
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 1);
				bt_manager_a2dp_set_clear_priority(active_conn, (A2DP_PRIOROTY_STOP_WAIT | A2DP_PRIOROTY_CALL_WAIT), 0);
			}
			sync_active = 1;
		} else if (event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
			if (active_conn){
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 1);
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 0);
			}
			sync_active = 1;
		}
	}

	SYS_LOG_INF("ev_update_prio conn 0x%x event %d", conn->hdl, event);
	if (active_conn) {
		SYS_LOG_INF("active 0x%x active %d prio 0x%x", active_conn->hdl,
					bt_manager_a2dp_get_active(active_conn), bt_manager_a2dp_get_priority(active_conn));
	}
	if (second_conn) {
		SYS_LOG_INF("second 0x%x active %d prio 0x%x", second_conn->hdl,
					bt_manager_a2dp_get_active(second_conn), bt_manager_a2dp_get_priority(second_conn));
	}
}

static void bt_manager_a2dp_state_ev_update_play(bt_manager_dev_info_t *conn, uint8_t event)
{
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_a2dp_second_dev();
	uint8_t active_prio, second_prio;

	if (!second_conn) {
		bt_manager_a2dp_set_active(conn, 1);
		if (event == BTSRV_A2DP_EVT_STREAM_START_IND || event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
			_bt_manager_a2dp_callback(conn->hdl, event, NULL);
		}
	} else {
		if (!active_conn){
			SYS_LOG_ERR("active_conn null");
			return;
		}
		active_prio = bt_manager_a2dp_get_priority(active_conn);
		second_prio = bt_manager_a2dp_get_priority(second_conn);

		if (active_prio >= second_prio) {
			bt_manager_a2dp_set_active(active_conn, 1);
			bt_manager_a2dp_set_active(second_conn, 0);
			if (conn == active_conn) {
				if (event == BTSRV_A2DP_EVT_STREAM_START_IND || event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
					_bt_manager_a2dp_callback(active_conn->hdl, event, NULL);
				}
			} else {
				/*
				 The inactive device pause status is also recalled to the upper level
				*/
				if (event == BTSRV_A2DP_EVT_STREAM_SUSPEND_IND) {
	                SYS_LOG_INF("conn 0x%x event %d", conn->hdl, event);
					_bt_manager_a2dp_callback(conn->hdl, event, NULL);
				}
			}
		} else {
			/* Active device change
			 *  Run to here, active_conn must in suspend state, just need start second conn
			 */
			SYS_LOG_INF("ev_update_play active change");
			bt_manager_a2dp_set_active(active_conn, 0);
			bt_manager_a2dp_set_active(second_conn, 1);

			if (event == BTSRV_A2DP_EVT_STREAM_START_IND) {
				_bt_manager_a2dp_callback(second_conn->hdl, BTSRV_A2DP_EVT_STREAM_START_IND, NULL);
			}
		}
	}

	SYS_LOG_INF("ev_update_play conn 0x%x event %d", conn->hdl, event);
	if (active_conn) {
		SYS_LOG_INF("active 0x%x active %d prio 0x%x", active_conn->hdl,
					bt_manager_a2dp_get_active(active_conn), bt_manager_a2dp_get_priority(active_conn));
	}
	if (second_conn) {
		SYS_LOG_INF("second 0x%x active %d prio 0x%x", second_conn->hdl,
					bt_manager_a2dp_get_active(second_conn), bt_manager_a2dp_get_priority(second_conn));
	}
}

static void bt_manager_a2dp_timer_check_update_play(void)
{
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_a2dp_second_dev();
	uint8_t active_prio = 0, second_prio = 0;
	uint8_t active_act_flag, second_act_flag;

	active_prio = bt_manager_a2dp_get_priority(active_conn);
	second_prio = bt_manager_a2dp_get_priority(second_conn);

	if (second_prio > active_prio) {

		active_act_flag = bt_manager_a2dp_get_active(active_conn);
		second_act_flag = bt_manager_a2dp_get_active(second_conn);

		bt_manager_a2dp_set_active(active_conn, 0);
		bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 0);
		if (bt_manager_a2dp_is_stream_open(active_conn)) {
			if (bt_manager_a2dp_stream_open_used_start(active_conn)) {
				_bt_manager_a2dp_callback(active_conn->hdl, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, NULL);
			} else {
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_USER_START, 1);
			}
		}

		bt_manager_a2dp_set_active(second_conn, 1);
		bt_manager_a2dp_set_clear_priority(second_conn, A2DP_PRIOROTY_FIRST_USED, 1);
		if (bt_manager_a2dp_is_stream_open(second_conn)) {
			bt_manager_a2dp_set_clear_priority(second_conn, A2DP_PRIOROTY_USER_START, 1);
			_bt_manager_a2dp_callback(second_conn->hdl, BTSRV_A2DP_EVT_STREAM_START_IND, NULL);
		}

		SYS_LOG_INF("active 0x%x active %d->%d prio 0x%x->0x%x", active_conn->hdl,
					active_act_flag, bt_manager_a2dp_get_active(active_conn),
					active_prio, bt_manager_a2dp_get_priority(active_conn));
		SYS_LOG_INF("second 0x%x active %d->%d prio 0x%x->0x%x", second_conn->hdl,
					second_act_flag, bt_manager_a2dp_get_active(second_conn),
					second_prio, bt_manager_a2dp_get_priority(second_conn));
	}
}

static void bt_manager_a2dp_check_prio_timer_handler(void* user_data, bt_manager_timer_id_t handle)
{
	uint8_t need_timer = 0, need_check_play = 0;
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_a2dp_second_dev();

	uint32_t curr_time, stop_time;

	if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) {
		goto check_exit;
	}

	if (active_conn){
		SYS_LOG_INF("active 0x%x active %d prio 0x%x ", active_conn->hdl,
			bt_manager_a2dp_get_active(active_conn), bt_manager_a2dp_get_priority(active_conn));
	}

	if (second_conn){
		SYS_LOG_INF("second 0x%x active %d prio 0x%x ", second_conn->hdl,
			bt_manager_a2dp_get_active(second_conn), bt_manager_a2dp_get_priority(second_conn));
	}

	curr_time = os_uptime_get_32();

	if (active_conn) {
		if (bt_manager_a2dp_get_priority(active_conn) & A2DP_PRIOROTY_STOP_WAIT) {
			need_timer = 1;
			stop_time = bt_manager_a2dp_get_start_stop_time(active_conn, 0);

			if ((curr_time - stop_time) <= A2DP_BREAK_BY_CALL_INTERVAL) {
				if (bt_manager_hfp_in_call_state(active_conn)) {
					bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 0);
					bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_CALL_WAIT, 1);
				}
			} else if ((curr_time - stop_time) > bt_manager_a2dp_status_stopped_delay_ms()) {
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 0);
				need_check_play = 1;
			}
		} else if (bt_manager_a2dp_get_priority(active_conn) & A2DP_PRIOROTY_CALL_WAIT) {
			need_timer = 1;
			if (!bt_manager_hfp_in_call_state(active_conn)) {
				bt_manager_a2dp_set_start_stop_time(active_conn, os_uptime_get_32(), 0);
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 1);
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_CALL_WAIT, 0);
			}
		}
	}

	if (second_conn) {
		if (bt_manager_a2dp_get_priority(second_conn) & (A2DP_PRIOROTY_STOP_WAIT | A2DP_PRIOROTY_CALL_WAIT)) {
			SYS_LOG_INF("Need check why 0x%x 0x%x %d %d 0x%x 0x%x",
						active_conn->hdl, second_conn->hdl,
						bt_manager_a2dp_get_active(active_conn), bt_manager_a2dp_get_active(second_conn),
						bt_manager_a2dp_get_priority(active_conn), bt_manager_a2dp_get_priority(second_conn));
			need_timer = 1;
			stop_time = bt_manager_a2dp_get_start_stop_time(second_conn, 0);
			if ((curr_time - stop_time) > bt_manager_a2dp_status_stopped_delay_ms()) {
				bt_manager_a2dp_set_clear_priority(second_conn, A2DP_PRIOROTY_STOP_WAIT, 0);
				need_check_play = 1;
			}
		}
	}

	if (second_conn && (need_check_play || !need_timer)) {
		if ((bt_manager_a2dp_get_priority(second_conn) & A2DP_PRIOROTY_AVRCP_PLAY) ||
			!(bt_manager_a2dp_get_priority(active_conn) & A2DP_PRIOROTY_STREAM_OPEN)){
			bt_manager_a2dp_timer_check_update_play();
		}else{
			SYS_LOG_INF("second 0x%x active %d prio 0x%x avrcp unplay ", second_conn->hdl,
			bt_manager_a2dp_get_active(second_conn), bt_manager_a2dp_get_priority(second_conn));
		}
	}else if (need_check_play || !need_timer){
		if (active_conn && !active_conn->a2dp_active){
			SYS_LOG_INF("%d",bt_manager_a2dp_is_stream_open(active_conn));
			bt_manager_a2dp_set_active(active_conn, 1);
			bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_FIRST_USED, 1);
			if (bt_manager_a2dp_is_stream_open(active_conn)) {
				bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_USER_START, 1);
				_bt_manager_a2dp_callback(active_conn->hdl, BTSRV_A2DP_EVT_STREAM_START_IND, NULL);
			}
		}
	}

check_exit:
	if (!need_timer) {
		bt_manager_timer_stop(s_a2dp_check_state_timer);
	}
}

int bt_manager_a2dp_check_state(void)
{
	bt_manager_dev_info_t *active_conn;
	bt_manager_dev_info_t *second_conn;

	active_conn = bt_manager_get_a2dp_active_dev();
	second_conn = bt_manager_get_a2dp_second_dev();

	if (active_conn){
		SYS_LOG_INF("%d",bt_manager_a2dp_is_stream_open(active_conn));
	}

	if (active_conn && bt_manager_a2dp_is_stream_open(active_conn)) {
		if (second_conn && (bt_manager_a2dp_get_priority(active_conn) & A2DP_PRIOROTY_STOP_WAIT)){
			if (bt_manager_a2dp_get_priority(second_conn) & A2DP_PRIOROTY_AVRCP_PLAY){
				SYS_LOG_INF("ready switch to 0x%x", second_conn->hdl);
				return 0;
			}
		}

		bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 0);
		bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_USER_START, 1);
		btif_a2dp_user_stream_start(active_conn->hdl);
	}

	return 0;
}

void bt_manager_a2dp_user_pause(uint16_t hdl)
{
	bt_manager_dev_info_t *second_conn;
	bt_manager_dev_info_t *active_conn;
	uint16_t active_hdl;

	active_conn = bt_manager_get_a2dp_active_dev();
	active_hdl = active_conn?active_conn->hdl:0;

	if (hdl != active_hdl)
	{
		SYS_LOG_INF("active_conn 0x%x != 0x%x", active_hdl,hdl);
		return;
	}

	if (active_conn && bt_manager_a2dp_stream_open_used_start(active_conn)) {
		second_conn = bt_manager_get_a2dp_second_dev();
		/* If user call pause, simulate a suspend event to upper when the second phone in playing,
		 * for sigle phone, if phone not stop a2dp, upper need to call
		 * btsrv_a2dp_check_state tigger start again after upper pause timeout.
		 * for double phone , will start second phone when it is in playing state.
		 */
		SYS_LOG_INF("A2dp user pause 0x%x", active_conn->hdl);

		if (second_conn && (btif_avrcp_get_play_status(second_conn->hdl) == BTSRV_AVRCP_PLAY_STATUS_PLAYING)
			&& bt_manager_a2dp_stream_open_used_start(second_conn))
		{
			SYS_LOG_INF("second_conn 0x%x avrcp status:play\n",second_conn->hdl);
			bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_USER_START, 0);
		}

		bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_STOP_WAIT, 1);
		bt_manager_a2dp_set_start_stop_time(active_conn, os_uptime_get_32(), 0);
		if (second_conn && bt_manager_a2dp_stream_open_used_start(second_conn)) {
			btif_a2dp_user_stream_suspend(active_conn->hdl);
		}
		bt_manager_a2dp_start_stop_check_prio_timer(1);
	}

}

void bt_manager_a2dp_update_avrcp_playstate(uint16_t hdl, uint8_t avrcp_playing)
{
	bt_manager_dev_info_t *conn = bt_manager_get_dev_info(hdl);
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	uint16_t active_hdl = active_conn?active_conn->hdl:0;
	uint16_t cur_hdl = conn?conn->hdl:0;

	if (!conn) {
		SYS_LOG_ERR("No this device");
		return;
	}

	if (avrcp_playing)
	{
		if ((bt_manager_a2dp_get_priority(conn) & A2DP_PRIOROTY_STREAM_OPEN) &&
			!(bt_manager_a2dp_get_priority(conn) & A2DP_PRIOROTY_AVRCP_PLAY))
		{
			bt_manager_a2dp_set_clear_priority(conn, A2DP_PRIOROTY_AVRCP_PLAY, 1);
			bt_manager_a2dp_set_clear_priority(conn, A2DP_PRIOROTY_STOP_WAIT, 0);
		}
	}
	else
	{
		if (bt_manager_a2dp_get_priority(conn) & A2DP_PRIOROTY_AVRCP_PLAY)
		{
			bt_manager_a2dp_set_clear_priority(conn, A2DP_PRIOROTY_AVRCP_PLAY, 0);
			if (active_hdl == cur_hdl){
				if (!(bt_manager_a2dp_get_priority(conn) & A2DP_PRIOROTY_STOP_WAIT)){
					bt_manager_a2dp_set_clear_priority(conn, A2DP_PRIOROTY_STOP_WAIT, 1);
					bt_manager_a2dp_set_start_stop_time(active_conn, os_uptime_get_32(), 0);
				}
			}
		}
	}

	SYS_LOG_INF("avrcp_playing %d hdl 0x%x active %d prio 0x%x", avrcp_playing, conn->hdl,
					bt_manager_a2dp_get_active(conn), bt_manager_a2dp_get_priority(conn));

	bt_manager_a2dp_start_stop_check_prio_timer(1);
}

static void bt_manager_a2dp_disconnected_update_play(uint16_t hdl)
{

	bt_manager_dev_info_t * conn = bt_manager_get_dev_info(hdl);
	bt_manager_dev_info_t *active_conn = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_a2dp_second_dev();

	if (active_conn && second_conn) {
		SYS_LOG_INF("hdl: %x, act_hdl: %x, sec_hdl: %x", hdl, active_conn->hdl, second_conn->hdl);
	}
	
	if (conn != active_conn) {
		SYS_LOG_INF("is not active dev\n");
		return;
	}

	if (!active_conn) {
		SYS_LOG_ERR("No active_conn");
		return;
	}

	/* conn is active_conn */
	if (bt_manager_a2dp_stream_open_used_start(active_conn)) {
		bt_manager_a2dp_set_clear_priority(active_conn, A2DP_PRIOROTY_ALL, 0);
		btsrv_a2dp_evt_stream_suspend_ind_t suspend_ind;
		suspend_ind.status = BT_STATUS_CONN_NOT_EXIST;
		_bt_manager_a2dp_callback(active_conn->hdl, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, &suspend_ind);
	}
	bt_manager_a2dp_set_active(active_conn, 0);

	if (!second_conn) {
		return;
	}

	if (bt_manager_a2dp_stream_open_used_start(second_conn)) {
		bt_manager_a2dp_set_active(second_conn, 1);
		_bt_manager_a2dp_callback(second_conn->hdl, BTSRV_A2DP_EVT_REQ_DELAY_CHECK_START, NULL);
	}
}


static void bt_manager_a2dp_codec_config(bt_manager_dev_info_t* dev_info)
{
	struct bt_audio_codec codec;

	codec.handle = dev_info->hdl;
	codec.sample_rate = dev_info->a2dp_sample_rate;
	codec.format = dev_info->a2dp_codec_format;
	codec.dir = BT_AUDIO_DIR_SINK;
	codec.id = BT_AUDIO_ENDPOINT_MUSIC;
	SYS_LOG_INF("stream %x config %d %d\n",dev_info->hdl,codec.format,codec.sample_rate);
	bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_CODEC, (void*)&codec, sizeof(struct bt_audio_codec));
}

int _bt_manager_a2dp_adapter_callback(uint16_t hdl, btsrv_a2dp_evt_t event, void *data)
{
	bt_manager_dev_info_t * conn = bt_manager_a2dp_find_dev(hdl);
	int ev_cb = -1;

	if (conn == NULL)
		return -1;

	if(event != BTSRV_A2DP_EVT_MEDIA_DATA_IND){
		SYS_LOG_INF("0x%x %s", conn->hdl, bt_manager_a2dp_evt2str(event));
	}

	switch (event) {
		case BTSRV_A2DP_EVT_CONNECT_IND:
		case BTSRV_A2DP_EVT_CONNECT_CFM:
		case BTSRV_A2DP_EVT_SEND_DELAY_REPORT_CFM:
		case BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND:
		case BTSRV_A2DP_EVT_SET_CODEC_AVAILABLE_CFM:
			_bt_manager_a2dp_callback(hdl, event, data);
			break;
		case BTSRV_A2DP_EVT_DISCONNECT_IND:
			bt_manager_a2dp_disconnected_update_play(hdl);
			_bt_manager_a2dp_callback(hdl, event, data);
			break;
		case BTSRV_A2DP_EVT_STREAM_START_IND:
		{
			btsrv_a2dp_evt_stream_start_ind_t* start_ind = (btsrv_a2dp_evt_stream_start_ind_t*)data;

			if (start_ind && BT_STATUS_LOCAL_HOST_PLAY == start_ind->status){
				_bt_manager_a2dp_callback(hdl, BTSRV_A2DP_EVT_STREAM_START_IND, data);
			}else if (!bt_manager_a2dp_is_stream_open(conn)) {
				ev_cb = BTSRV_A2DP_EVT_STREAM_START_IND;
			} else if (bt_manager_a2dp_get_pending_ahead_start(conn)) {
				ev_cb = BTSRV_A2DP_EVT_STREAM_START_IND;
			}
			bt_manager_a2dp_set_pending_ahead_start(conn, 0);
			break;
		}
		case BTSRV_A2DP_EVT_STREAM_SUSPEND_IND:
		{
			btsrv_a2dp_evt_stream_suspend_ind_t* suspend_ind = (btsrv_a2dp_evt_stream_suspend_ind_t*)data;

			if (suspend_ind && BT_STATUS_LOCAL_HOST_TERM == suspend_ind->status){
				_bt_manager_a2dp_callback(hdl, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, data);
			}else if (bt_manager_a2dp_is_stream_open(conn)) {
				ev_cb = BTSRV_A2DP_EVT_STREAM_SUSPEND_IND;
			}
			bt_manager_a2dp_set_pending_ahead_start(conn, 0);
			break;
		}
		case BTSRV_A2DP_EVT_MEDIA_DATA_IND:
		{
			if (bt_manager_a2dp_get_pending_ahead_start(conn)) {
				btsrv_a2dp_evt_stream_start_ind_t start_ind;
				start_ind.status = BT_STATUS_SUCCESS;
				_bt_manager_a2dp_callback(hdl, BTSRV_A2DP_EVT_STREAM_START_IND, &start_ind);
			}

			if (bt_manager_get_a2dp_active_dev() != conn)
			{
				static uint16_t deactive_cnt;
				if (deactive_cnt++ > 500) {
					deactive_cnt = 0;
					SYS_LOG_INF("Nonactive 0x%x a2dp data", hdl);
				}
				break;
			}
			_bt_manager_a2dp_callback(hdl, event, data);
			break;
		}
		default:
			break;
	}

	if (ev_cb > 0) {
		bt_manager_a2dp_state_ev_update_prio(conn, ev_cb);
		bt_manager_a2dp_state_ev_update_play(conn, ev_cb);
		bt_manager_a2dp_start_stop_check_prio_timer(1);
	}
	return 0;
}

static int _bt_manager_a2dp_callback(uint16_t hdl, btsrv_a2dp_evt_t event, void *data)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
	struct bt_audio_report rep;
	if (dev_info == NULL)
		return -1;

    if(event != BTSRV_A2DP_EVT_MEDIA_DATA_IND){
	    SYS_LOG_INF("0x%x %s", dev_info->hdl, bt_manager_a2dp_evt2str(event));
    }

	switch ((uint8_t)event) {

	case BTSRV_A2DP_EVT_STREAM_START_IND:
	{
		bt_manager_link_adjust_quickly();
		btsrv_a2dp_evt_stream_start_ind_t* start_ind = (btsrv_a2dp_evt_stream_start_ind_t*)data;
		dev_info->a2dp_stream_is_check_started = 0;
		if (start_ind && BT_STATUS_LOCAL_HOST_PLAY == start_ind->status)
		{
			dev_info->a2dp_stream_is_check_started = 1;
		}
		bt_manager_a2dp_codec_config(dev_info);
		dev_info->a2dp_stream_started = 1;
		dev_info->a2dp_status_playing = 1;
        dev_info->avrcp_ext_status &= ~BT_MANAGER_AVRCP_EXT_STATUS_SUSPEND;

		rep.id = BT_AUDIO_ENDPOINT_MUSIC;
		rep.audio_contexts = BT_AUDIO_CONTEXT_MEDIA;
	
		if (bt_manager->cur_a2dp_hdl && bt_manager->cur_a2dp_hdl != hdl)
		{
			rep.handle = bt_manager->cur_a2dp_hdl;
	#if 1
			bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP, (void*)&rep, sizeof(struct bt_audio_report));
			bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_RELEASE, (void*)&rep, sizeof(struct bt_audio_report));
	#endif
			if (sync_ctrl_config->stop_another_when_one_playing) {
				btif_avrcp_send_command(bt_manager->cur_a2dp_hdl,BTSRV_AVRCP_CMD_PAUSE);
			}	
		}
		bt_manager->cur_a2dp_hdl = hdl;
		bt_manager_a2dp_cancel_hfp_status(hdl);
		rep.handle = hdl;		
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_ENABLE, (void*)&rep, sizeof(struct bt_audio_report));
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_START, (void*)&rep, sizeof(struct bt_audio_report));
		bt_manager_check_visual_mode();
		bt_manager_update_phone_volume(hdl, 1);
		bt_manager_avrcp_sync_playing_vol(hdl);	
		bt_manager_actived_device_paired_info_update();
	}
	break;
	case BTSRV_A2DP_EVT_STREAM_SUSPEND_IND:
	{
		btsrv_a2dp_evt_stream_suspend_ind_t* suspend_ind = (btsrv_a2dp_evt_stream_suspend_ind_t*)data;
		if (suspend_ind && BT_STATUS_CONN_NOT_EXIST == suspend_ind->status)
		{
			//fix bluetooth timeout disconnect, reconnect to resume play.
			dev_info->need_resume_play = dev_info->a2dp_status_playing;
		}
		if (bt_manager->cur_a2dp_hdl && bt_manager->cur_a2dp_hdl != hdl) {
			rep.handle = hdl;
		    rep.id = BT_AUDIO_ENDPOINT_MUSIC;
		    rep.audio_contexts = BT_AUDIO_CONTEXT_MEDIA;
		    bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP, (void*)&rep, sizeof(struct bt_audio_report));
			break;
		}
	
		dev_info->a2dp_stream_is_check_started = 0;	
		dev_info->a2dp_stream_started = 0;
		dev_info->a2dp_status_playing = 0;
		bt_manager->cur_a2dp_hdl = 0;

        if (dev_info->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_PLAYING) {
            dev_info->avrcp_ext_status |= BT_MANAGER_AVRCP_EXT_STATUS_SUSPEND;
        }
        else if (dev_info->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_PAUSED) {
            dev_info->avrcp_ext_status = BT_MANAGER_AVRCP_EXT_STATUS_NONE;
        }
		rep.handle = hdl;
		rep.id = BT_AUDIO_ENDPOINT_MUSIC;
		rep.audio_contexts = BT_AUDIO_CONTEXT_MEDIA;
		bt_manager_set_stream(STREAM_TYPE_A2DP, NULL);
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP, (void*)&rep, sizeof(struct bt_audio_report));
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_RELEASE, (void*)&rep, sizeof(struct bt_audio_report));
		bt_manager_a2dp_status_stopped(hdl);
		bt_manager_check_visual_mode();
	}
	break;
	case BTSRV_A2DP_EVT_MEDIA_DATA_IND:
	{
#ifdef CONFIG_STREAM
		btsrv_a2dp_evt_media_data_ind_t* media = (btsrv_a2dp_evt_media_data_ind_t*)data;
		static uint8_t print_cnt;
		int ret = 0;

		bt_manager_stream_pool_lock();
		io_stream_t bt_stream = bt_manager_get_stream(STREAM_TYPE_A2DP);

		if (!bt_stream) {
			bt_manager_stream_pool_unlock();
			if (!bt_manager_audio_check_filter_for_leaudio(hdl)){
				print_cnt = 0;
				break;
			}

			if (print_cnt == 0) {
				SYS_LOG_INF("stream is null\n");
			}
			print_cnt++;
			break;
		}

		ret = stream_write(bt_stream, media->data, media->len);
		if (ret != media->len) {
			if (print_cnt == 0) {
				SYS_LOG_WRN("write %d error %d\n", media->len, ret);
			}
			print_cnt++;
			bt_manager_stream_pool_unlock();
			break;
		}
		bt_manager_stream_pool_unlock();
		print_cnt = 0;
#endif		
		break;
	}
	case BTSRV_A2DP_EVT_CONNECT_CFM:
	case BTSRV_A2DP_EVT_CONNECT_IND: 
	{
		struct bt_audio_codec codec = {0};
		btsrv_a2dp_evt_connect_cfm_t* conn_cfm = (btsrv_a2dp_evt_connect_cfm_t*)data;

		if (conn_cfm->status != BT_STATUS_SUCCESS){
			SYS_LOG_WRN("0x%x\n",conn_cfm->status);
			break;
		}

		dev_info->a2dp_connected = 1;
		dev_info->a2dp_sample_rate = conn_cfm->codec.sample_rate;
		switch (conn_cfm->codec.type) {
			case BTSRV_A2DP_CODEC_TYPE_SBC:
				dev_info->a2dp_codec_format = BT_AUDIO_CODEC_SBC;
				break;
			case BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC:
				dev_info->a2dp_codec_format = BT_AUDIO_CODEC_AAC;
				break;
			case BTSRV_A2DP_CODEC_TYPE_VENDOR:
				if (conn_cfm->codec.vendor.vendor_codec_id == BTSRV_A2DP_CODEC_TYPE_LDAC) {
					dev_info->a2dp_codec_format = BT_AUDIO_CODEC_LDAC;
				}
				break;
			default:
				SYS_LOG_INF("stream unknow codec %d\n",conn_cfm->codec.type);
		}
		codec.handle = hdl;
		codec.sample_rate = dev_info->a2dp_sample_rate;
		codec.dir = BT_AUDIO_DIR_SINK;
		codec.id = BT_AUDIO_ENDPOINT_MUSIC;
		codec.format = dev_info->a2dp_codec_format;
		SYS_LOG_INF("stream %x config %d %d\n",hdl,codec.format,codec.sample_rate);
		bt_manager_paired_info_update();
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_CODEC, (void*)&codec, sizeof(struct bt_audio_codec));

		bt_manager_aal_request_high_preformance();
		bt_manager_notify_connected(dev_info);
		bt_manager_auto_reconnect_resume_play(hdl);
		auto_reconnect_proc_link_event(BT_LINK_EV_A2DP_CONNECTED, &dev_info->addr, 0);
		bt_manager_dev_connected_paired_info_update(&dev_info->addr);
		break;
	}

	case BTSRV_A2DP_EVT_DISCONNECT_IND:
	{
#if 0
		if (!dev_info->a2dp_connected)
		{
			SYS_LOG_INF("a2dp is not connected");
			break;
		}
#endif
        bt_manager_timer_restart(dev_info->profile_disconnected_delay_timer, 2000, 0);

		if (!dev_info->need_resume_play)
		{
			dev_info->need_resume_play = dev_info->a2dp_status_playing;
		}

		if (bt_manager->cur_a2dp_hdl && bt_manager->cur_a2dp_hdl == hdl) {
			rep.handle = hdl;
		    rep.id = BT_AUDIO_ENDPOINT_MUSIC;
		    rep.audio_contexts = BT_AUDIO_CONTEXT_MEDIA;
			bt_manager_set_stream(STREAM_TYPE_A2DP, NULL);
		    bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP, (void*)&rep, sizeof(struct bt_audio_report));
			bt_manager->cur_a2dp_hdl = 0;
		}
	
		dev_info->a2dp_connected = 0;
		dev_info->a2dp_stream_started = 0;
		dev_info->a2dp_status_playing = 0;
		dev_info->a2dp_stream_is_check_started = 0;
		bt_manager_paired_info_update();
		if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) 
		{
			break;
		}

		bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
		if (a2dp_dev && a2dp_dev->hdl == hdl)
		{
			 bt_manager_a2dp_user_pause(hdl);
		}
		auto_reconnect_proc_link_event(BT_LINK_EV_A2DP_DISCONNECTED, &dev_info->addr, 0);
		bt_manager_dev_disconnected_paired_info_update(&dev_info->addr);
	}
		break;
	case BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND:
		{
			btsrv_a2dp_evt_reconfig_codec_ind_t* recfg = (btsrv_a2dp_evt_reconfig_codec_ind_t*)data;
			struct bt_audio_codec codec = {0};
			switch (recfg->codec.type) {
				case BTSRV_A2DP_CODEC_TYPE_SBC:
					dev_info->a2dp_codec_format = BT_AUDIO_CODEC_SBC;
					break;
				case BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC:
					dev_info->a2dp_codec_format = BT_AUDIO_CODEC_AAC;
					break;
				case BTSRV_A2DP_CODEC_TYPE_VENDOR:
					if (recfg->codec.vendor.vendor_codec_id == BTSRV_A2DP_CODEC_TYPE_LDAC) {
						dev_info->a2dp_codec_format = BT_AUDIO_CODEC_LDAC;
					}
					break;
				default:
					SYS_LOG_INF("stream unknow codec %d\n",recfg->codec.type);
			}
			codec.handle = hdl;
			codec.sample_rate = dev_info->a2dp_sample_rate;
			codec.dir = BT_AUDIO_DIR_SINK;
			codec.id = BT_AUDIO_ENDPOINT_MUSIC;
			codec.format = dev_info->a2dp_codec_format;

			SYS_LOG_INF("stream %x config %d %d\n",hdl,codec.format,codec.sample_rate);
			bt_manager_paired_info_update();
			bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_CODEC, (void*)&codec, sizeof(struct bt_audio_codec));
		}
		break;

	case BTSRV_A2DP_EVT_REQ_DELAY_CHECK_START:
		SYS_LOG_INF("check start....%x", hdl);
		//bt_manager_a2dp_status_stopped(hdl);
		bt_manager_a2dp_check_state();
		break;

#if 0
	case BTSRV_A2DP_EVT_STREAM_STARTED_AVRCP_PAUSED:
	{
		struct bt_media_report rep;
		rep.handle = hdl;
		//bt_manager_media_event(BTEV_MEDIA_PAUSE, &rep, sizeof(rep));
	}
		break;
#endif

	default:
		break;
	}
	return 0;
}

int bt_manager_a2dp_profile_start(uint8_t max_bitpool)
{
	s_a2dp_check_state_timer = bt_manager_timer_create(bt_manager_a2dp_check_prio_timer_handler, NULL);

	btsrv_a2dp_init_t init_param;
	btsrv_a2dp_codec_sbc_t codec_sbc[A2DP_ENDPOINT_MAX] = {0};
	btsrv_a2dp_sbc_info_t sbc_info = {0};
	sbc_info.count = A2DP_ENDPOINT_MAX;
	sbc_info.sbc = codec_sbc;

	memset(&init_param, 0, sizeof(btsrv_a2dp_init_t));

	for (uint8_t i = 0; i < A2DP_ENDPOINT_MAX; i++) {
		codec_sbc[i].header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
		codec_sbc[i].header.codec_type = BTSRV_A2DP_CODEC_TYPE_SBC;
		codec_sbc[i].chl_mode_mask = (BTSRV_A2DP_SBC_CHANNEL_MODE_MONO| BTSRV_A2DP_SBC_CHANNEL_MODE_DUAL_CHANNEL| \
			                          BTSRV_A2DP_SBC_CHANNEL_MODE_STEREO | BTSRV_A2DP_SBC_CHANNEL_MODE_JOINT_STEREO);
		codec_sbc[i].freq_mask = BTSRV_A2DP_SBC_FREQ_16000 | BTSRV_A2DP_SBC_FREQ_32000| BTSRV_A2DP_SBC_FREQ_44100 | BTSRV_A2DP_SBC_FREQ_48000;
		codec_sbc[i].alloc_method_mask = BTSRV_A2DP_SBC_ALLOC_METHOD_SNR|BTSRV_A2DP_SBC_ALLOC_METHOD_LOUDNESS;
		codec_sbc[i].subbands_mask = BTSRV_A2DP_SBC_SUBBANDS_4|BTSRV_A2DP_SBC_SUBBANDS_8;
		codec_sbc[i].block_len_mask = BTSRV_A2DP_SBC_BLOCK_LEN_4 | BTSRV_A2DP_SBC_BLOCK_LEN_8| BTSRV_A2DP_SBC_BLOCK_LEN_12|BTSRV_A2DP_SBC_BLOCK_LEN_16;
		codec_sbc[i].min_bitpool = 2;
		codec_sbc[i].max_bitpool = max_bitpool;
	}
	btsrv_a2dp_codec_aac_t codec_aac[A2DP_ENDPOINT_MAX];
	btsrv_a2dp_aac_info_t aac_info = {0};
	if (bt_manager_config_support_a2dp_aac()) {
		for (uint8_t i = 0; i < A2DP_ENDPOINT_MAX; i++) {
			codec_aac[i].header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
			codec_aac[i].header.codec_type = BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC;
			codec_aac[i].object_type_mask = BTSRV_A2DP_AAC_OBJECT_MPEG2_AAC_LC | BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LC | \
									        BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LTP | BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_SCALABLE;
			codec_aac[i].channels_mask = BTSRV_A2DP_ACC_CHANNELS_1 | BTSRV_A2DP_ACC_CHANNELS_2;
			codec_aac[i].freq_mask = BTSRV_A2DP_AAC_FREQ_48000 | BTSRV_A2DP_AAC_FREQ_44100;
			codec_aac[i].bit_rate = 0xFFFFFF;
		}
		aac_info.count = A2DP_ENDPOINT_MAX;
		aac_info.aac = codec_aac;
		init_param.aac = &aac_info;
	}

	btsrv_a2dp_codec_vendor_t codec_vendor[A2DP_ENDPOINT_MAX];
	btsrv_a2dp_vendor_info_t vendor_info = {0};
	if (bt_manager_config_support_a2dp_ldac()) {
		for (uint8_t i = 0; i < A2DP_ENDPOINT_MAX; i++)  {
			codec_vendor[i].header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
			codec_vendor[i].header.codec_type = BTSRV_A2DP_CODEC_TYPE_VENDOR;
			codec_vendor[i].verdor_id = 0x01;
			codec_vendor[i].vendor_codec_id = 0xAA;
			codec_vendor[i].spec_data[0] = 0x3C;
			codec_vendor[i].spec_data[1] = 0x07;
		}
		vendor_info.count = A2DP_ENDPOINT_MAX;
		vendor_info.vendor = codec_vendor;

		init_param.vendor = &vendor_info;
	}

	init_param.sbc = &sbc_info;
	init_param.content_protect_support = bt_manager_config_support_cp_scms_t();
	init_param.delayreport_support = 1;
	init_param.default_delay = bt_manager_is_low_latency_mode() ? 700 : 2000;

	return btif_a2dp_start(&init_param, _bt_manager_a2dp_adapter_callback);
}

int bt_manager_a2dp_profile_stop(void)
{
	bt_manager_a2dp_start_stop_check_prio_timer(0);
	bt_manager_timer_delete(s_a2dp_check_state_timer);
	return btif_a2dp_stop();
}

int bt_manager_a2dp_send_delay_report(uint16_t delay_time)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (!a2dp_dev){
		SYS_LOG_ERR("dev null");
		return 0;
	}
	return btif_a2dp_send_delayreport(a2dp_dev->hdl, delay_time);
}

int bt_manager_a2dp_halt_aac(bool halt)
{
	SYS_LOG_INF(" %d\n", halt);
	return btif_a2dp_set_codec_avaialbe(BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC, halt);
}

int bt_manager_a2dp_halt_ldac(bool halt)
{
	SYS_LOG_INF(" %d\n", halt);
	return btif_a2dp_set_codec_avaialbe(BTSRV_A2DP_CODEC_TYPE_VENDOR,halt);
}

int bt_manager_a2dp_get_format(void)
{
	uint8_t codec_id = 0;
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (a2dp_dev){
		codec_id = a2dp_dev->a2dp_codec_format;
	}
	SYS_LOG_INF("codec_id %d\n", codec_id);
	
	return codec_id;
}

int bt_manager_a2dp_get_sample_rate(void)
{
	uint8_t sample_rate = 0;
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (a2dp_dev){
		sample_rate = a2dp_dev->a2dp_sample_rate;
	}
	SYS_LOG_INF("sample_rate %d\n", sample_rate);
	return sample_rate ? sample_rate : 44;	/* Avoid return 0, default value 44 */
}


int bt_manager_a2dp_get_status(void)
{
	if (!bt_manager_is_ready()){
        return 0;
	}

	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (a2dp_dev)
	{
		if ((a2dp_dev->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_PAUSED)
			&& a2dp_dev->a2dp_stream_is_check_started)
		{
			SYS_LOG_DBG("phone has been paused");
			return BT_MEDIA_STATUS_PAUSED;
		}
	
		return (a2dp_dev->a2dp_status_playing?BT_MEDIA_STATUS_PLAYING:BT_MEDIA_STATUS_PAUSED);
	}
	
	return BT_MEDIA_STATUS_PAUSED;
}



/* A2DP 停止播放状态
 */
void bt_manager_a2dp_status_stopped(uint16_t handle)
{
	bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(handle);

	if (!dev_info) 
	{
		SYS_LOG_ERR("No dev info");
		return;
	}

	if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) 
	{
		SYS_LOG_ERR("role error");
		return;
	}

	bt_manager_timer_restart(dev_info->a2dp_stop_delay_timer, sync_ctrl_config->a2dp_status_stopped_delay_ms + 50, 0);
}


/* A2DP 停止播放延迟处理
 */
void bt_manager_a2dp_stop_delay_proc(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_dev_info_t *dev_info = (bt_manager_dev_info_t*)param;

	if (!dev_info)
		SYS_LOG_ERR("no dev....");
		return;

	bt_manager_timer_stop(dev_info->a2dp_stop_delay_timer);

    /* 短时间内又开始播放?
     * 一些手机在切换上下曲时可能会先收到暂停状态而后再收到播放状态?
     */
    bt_manager_dev_info_t* a2dp_dev_info = bt_manager_get_a2dp_active_dev();
    if (!a2dp_dev_info)
    {
        return;
    }

    if (a2dp_dev_info->a2dp_status_playing)
    {
        SYS_LOG_INF("0x%x a2dp_status_playing", a2dp_dev_info->hdl);    
        return;
    }

    SYS_LOG_DBG("0x%x", dev_info->hdl);
    bt_manager_a2dp_check_state();
}

void bt_manager_auto_reconnect_resume_play(uint16_t hdl)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	if (!dev_info)
	{
		return;
	}

	if (!dev_info->timeout_disconnected && !dev_info->halt_phone) 
	{
		dev_info->need_resume_play = 0;
		return;
	}

	dev_info->timeout_disconnected = 0;
	dev_info->halt_phone = 0;

	if (!dev_info->need_resume_play)
		return;
	
	dev_info->need_resume_play = 0;

	SYS_LOG_WRN("ready resume play");
	
	bt_manager_timer_restart(dev_info->resume_play_delay_timer, 1000,0);
}


void bt_manager_resume_play_proc(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_dev_info_t *dev_info = (bt_manager_dev_info_t*)param;

	if (!dev_info)
		return;

	SYS_LOG_WRN("hdl:0x%x,%d,%d",dev_info->hdl,dev_info->a2dp_connected,dev_info->avrcp_connected);
	if (!dev_info->a2dp_connected || !dev_info->avrcp_connected)
	{
		return;
	}

	if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) 
	{
		return;
	}

	if (dev_info->a2dp_status_playing) 
	{
		return;
	}

	bt_manager_dev_info_t *active_dev = bt_manager_get_a2dp_active_dev();	
	if (!active_dev){
		SYS_LOG_ERR("active_dev null");
		return;
	}

	uint16_t hdl = active_dev->hdl;
	if (dev_info->hdl != hdl)
	{
		bt_manager_dev_info_t *active_dev_info;	
		active_dev_info = bt_manager_get_dev_info(hdl);

		if (active_dev_info)
		{
			SYS_LOG_WRN("a2dp active:0x%x ,%d",hdl,active_dev_info->a2dp_status_playing);		
			if (active_dev_info->a2dp_status_playing)
			{
				return;
			}
		}
	}
	btif_avrcp_send_command(dev_info->hdl,BTSRV_AVRCP_CMD_PLAY);
}



void bt_manager_a2dp_cancel_hfp_status(uint16_t hdl)
{
#ifdef CONFIG_BT_HFP_HF
    struct bt_call_report rep;
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);

    if (!dev_info) 
    {
        return;
    }
    
    if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) 
    {
        return;
    }
	
    bool need_switch = false;

    if (dev_info->sco_connected)
    {
        if (dev_info->hfp_status <= BT_CALL_STATUS_NONE)
        {
            SYS_LOG_WRN("CANCEL_SCO");
            bt_manager_hfp_disconnect_sco(dev_info->hdl);
            need_switch = true;
        }
    }
    if (dev_info->hfp_status >= BT_CALL_STATUS_OUTGOING && dev_info->hfp_status != BT_CALL_STATUS_SIRI)
    {
        bt_manager_dev_info_t* hfp_dev = bt_manager_get_hfp_active_dev();
	
        if ((hfp_dev) && (hfp_dev->hdl == dev_info->hdl) && (!dev_info->sco_connected))
        {
            SYS_LOG_WRN("CANCEL_HFP");
            bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);
            need_switch = true;			
        }
        else if((!hfp_dev) && (!dev_info->sco_connected)) 
        {
            SYS_LOG_WRN("CANCEL_HFP 2");
            bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);
            need_switch = true;		
        }
    }

    if (dev_info->hfp_status == BT_CALL_STATUS_SIRI)
    {
        if (dev_info->sco_connected)
        {
            SYS_LOG_WRN("CANCEL_VASSIST");
            bt_manager_hfp_stop_siri();     
            bt_manager_hfp_disconnect_sco(dev_info->hdl);
            need_switch = true;	
        }
        else
        {
            bt_manager_dev_info_t* hfp_dev = bt_manager_get_hfp_active_dev();			
            if ((!hfp_dev) || ((hfp_dev) && (!hfp_dev->sco_connected)))
            {
                SYS_LOG_WRN("CANCEL_VASSIST 2");
				bt_manager_hfp_stop_siri();
                bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);;
                need_switch = true; 
            }
        }
    }

	if (need_switch) {
		rep.handle = dev_info->hdl;
		rep.index = BT_AUDIO_ENDPOINT_CALL;
		bt_manager_call_event(BTEV_CALL_ENDED,(void*)&rep,sizeof(rep));
	}
#endif	
}
