/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Adjust link time.
 *   this is manager adjust link time.
 */
#include "bt_manager_internal.h"
#include "bt_manager_timer.h"

#define LINK_ADJUST_INTERVALE		50
#define SINK_BLOCK_MAX				60

enum {
	LINK_ADJUST_IDLE,
	LINK_ADJUST_RUNNING,
	LINK_ADJUST_STOP,
	LINK_ADJUST_SINK_BLOCK,
	LINK_ADJUST_SINK_CLEAR_BLOCK,
};


struct bt_manager_link_adjust_priv {
	bt_manager_timer_id_t auto_adjust_timer;
	uint8_t adjust_runing:1;
	uint8_t two_device_link:1;
	uint8_t tws_bt_play:1;
	uint8_t tws_adjust_state:3;

	uint8_t block_send_cnt;
	uint16_t cache_buff_size;
	uint16_t source_cache_len;
	uint16_t cache_sink_len;
};

static struct bt_manager_link_adjust_priv bt_mgr_link_adjust;
static struct bt_manager_link_adjust_priv *p_link_ajdust;

static void bt_manager_adjust_link_time(bt_manager_dev_info_t *base_conn, uint16_t link_time)
{
	if (base_conn->link_time != link_time) {
		base_conn->link_time = link_time;
		btif_br_conn_adjust_link_time(base_conn->hdl, link_time);
	}
}


static bool bt_manager_tws_in_reconnecting(void)
{
	bool reconnect_phone;
	bool pair_mode = bt_manager_is_pair_mode();
	reconnect_phone = auto_reconnect_is_phone_connecting();

	if (pair_mode && reconnect_phone) {
		return true;
	} else {
		return false;
	}
}

static void bt_manager_snoop_adjust_link_time(void)
{
	uint16_t active_req_link_time = 0;
	uint16_t second_req_link_time = 0;
	bt_manager_dev_info_t *a2dp_active_conn;
	bt_manager_dev_info_t *second_conn;
	bt_manager_dev_info_t *hfp_active_conn;

	a2dp_active_conn = bt_manager_get_a2dp_active_dev();
	second_conn = bt_manager_get_a2dp_second_dev();
	if (!a2dp_active_conn) {
		return;
	}

	hfp_active_conn = bt_manager_get_hfp_active_dev();

	if (hfp_active_conn && bt_manager_hfp_in_call_state(hfp_active_conn)) {
		active_req_link_time = 0;
		second_req_link_time = 0;
	} else if (second_conn) {
#if 0
		bool second_is_sniff = btsrv_sniff_in_sniff_mode(second_conn);

		if (btsrv_rdm_is_a2dp_stream_open(a2dp_active_conn) && btsrv_rdm_is_a2dp_stream_open(second_conn)) {
			active_req_link_time = 20;
			second_req_link_time = 0;
		} else if (btsrv_rdm_is_a2dp_stream_open(a2dp_active_conn) && (!second_is_sniff)) {
			active_req_link_time = 20;
			second_req_link_time = 0;
		} else if (btsrv_rdm_is_a2dp_stream_open(a2dp_active_conn) && btsrv_tws_in_reconnecting()) {
			active_req_link_time = 20;
			second_req_link_time = 0;
		} else {
			active_req_link_time = 0;
			second_req_link_time = 0;
		}
#else
		/* Confirm with controler, keep high prioroty for active phone. */
		active_req_link_time = 20;
		second_req_link_time = 0;
#endif
	} else {
		if (a2dp_active_conn->a2dp_status_playing && bt_manager_tws_in_reconnecting()) {
			active_req_link_time = 20;
			second_req_link_time = 0;
		} else {
			active_req_link_time = 0;
			second_req_link_time = 0;
		}
	}

	bt_manager_adjust_link_time(a2dp_active_conn, active_req_link_time);
	if (second_conn) {
		bt_manager_adjust_link_time(second_conn, second_req_link_time);
	}
}



static void bt_manager_link_adjust_timer_handler(void* user_data, bt_manager_timer_id_t handle)
{
	int dev_count;

	p_link_ajdust->adjust_runing = 1;
	dev_count = bt_manager_get_connected_dev_num();
	if (dev_count == 0) {
		goto adjust_exit;
	}

	bt_manager_snoop_adjust_link_time();


adjust_exit:
	p_link_ajdust->adjust_runing = 0;
}

int bt_manager_link_adjust_set_tws_state(uint8_t adjust_state, uint16_t buff_size, uint16_t source_cache, uint16_t cache_sink)
{
	if (!p_link_ajdust) {
		return -EIO;
	}

	if (adjust_state == LINK_ADJUST_SINK_BLOCK) {
		if (p_link_ajdust->block_send_cnt < SINK_BLOCK_MAX) {
			p_link_ajdust->block_send_cnt++;
		}
		goto exit_set;
	} else if (adjust_state == LINK_ADJUST_SINK_CLEAR_BLOCK) {
		p_link_ajdust->block_send_cnt = 0;
		goto exit_set;
	}

	p_link_ajdust->tws_adjust_state = adjust_state;
	p_link_ajdust->cache_buff_size = buff_size;
	p_link_ajdust->source_cache_len = source_cache;
	p_link_ajdust->cache_sink_len = cache_sink;

exit_set:
	return 0;
}

int bt_manager_link_adjust_tws_set_bt_play(bool bt_play)
{
	p_link_ajdust->tws_bt_play = bt_play ? 1 : 0;
	return 0;
}

void bt_manager_link_adjust_quickly(void)
{
	if (p_link_ajdust) {
		bt_manager_link_adjust_timer_handler(NULL, 0);
	}
}

int bt_manager_link_adjust_init(void)
{
	p_link_ajdust = &bt_mgr_link_adjust;

	bt_mem_set(p_link_ajdust, 0, sizeof(struct bt_manager_link_adjust_priv));
	p_link_ajdust->tws_bt_play = 1;
	p_link_ajdust->auto_adjust_timer = bt_manager_timer_create(bt_manager_link_adjust_timer_handler, NULL);
	bt_manager_timer_start(p_link_ajdust->auto_adjust_timer, LINK_ADJUST_INTERVALE, LINK_ADJUST_INTERVALE);
	return 0;
}

void bt_manager_link_adjust_deinit(void)
{
	if (p_link_ajdust == NULL) {
		return;
	}

	while (p_link_ajdust->adjust_runing) {
		os_sleep(10);
	}

	if (bt_manager_timer_is_running(p_link_ajdust->auto_adjust_timer)) {
		bt_manager_timer_stop(p_link_ajdust->auto_adjust_timer);
	}
	bt_manager_timer_delete(p_link_ajdust->auto_adjust_timer);

	p_link_ajdust = NULL;
}
