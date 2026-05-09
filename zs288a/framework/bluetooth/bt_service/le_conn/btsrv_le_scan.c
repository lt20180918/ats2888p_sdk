/*
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice le scan
 */

#include "btsrv_le_scan.h"
#include "bt_debug.h"
#include "bt_memory.h"

#include "btif_le_scan.h"
#include <acts_bluetooth/le_scan.h>
#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/gap.h>
#include <acts_bluetooth/host_interface.h>


typedef struct {
	btsrv_le_scan_event_callback user_cb[BTSRV_LE_SCAN_MAX_USER_NUM];
	struct bt_le_scan_cb scan_cb;
	uint8_t ad_data_count;
	uint8_t registered : 1;
	uint8_t scan_start : 1;
} btsrv_le_scan_context_t;

btsrv_le_scan_context_t s_scan_ctx = {0};

static void bt_srv_le_scan_evt_notify(btsrv_le_scan_event_t evt, void *param)
{
	uint8_t idx;
	for (idx = 0; idx < BTSRV_LE_SCAN_MAX_USER_NUM; idx++) {
		if (s_scan_ctx.user_cb[idx]) {
			s_scan_ctx.user_cb[idx](evt, param);
		}
	}
}

static bool get_ad_data_count(struct bt_data *data, void *user_data)
{
	s_scan_ctx.ad_data_count++;
	return true;
}

static void btsrv_le_scan_save_ad_data(struct net_buf_simple *ad, struct bt_data *ad_data)
{
	uint8_t count = 0;

	while (ad->len > 1) {
		uint8_t len;

		len = net_buf_simple_pull_u8(ad);
		if (len == 0U) {
			/* Early termination */
			return;
		}

		if (len > ad->len) {
			BT_LOG_WRN("[BTSRV_LE][SCAN] invalid ad_len");
			return;
		}

		ad_data[count].type = net_buf_simple_pull_u8(ad);
		ad_data[count].data_len = len - 1;
		ad_data[count].data = ad->data;
		count++;

		if (count == s_scan_ctx.ad_data_count) {
			return;
		}

		net_buf_simple_pull(ad, len - 1);
	}

}


static void bt_srv_le_scan_recv(const struct bt_le_scan_recv_info *info, struct net_buf_simple *buf)
{
	btsrv_le_scan_evt_adv_report_ind_t adv_rep = {0};
	btsrv_le_scan_evt_ext_adv_report_ind_t ext_adv_rep = {0};

	bt_le_ad_data_t data_rep = {0};
	struct bt_data *ad_data = NULL;
	struct net_buf_simple_state state = {0};
	uint16_t total_len = 0;

	net_buf_simple_save(buf, &state);
	bt_data_parse(buf, get_ad_data_count, NULL);
	net_buf_simple_restore(buf, &state);
	total_len = sizeof(struct bt_data) * s_scan_ctx.ad_data_count;
	//BT_LOG_INF("[BTSRV_LE][SCAN] ad cnt:%d,total:%d\n", s_scan_ctx.ad_data_count, total_len);

	if (total_len) {
		ad_data = bt_mem_malloc(total_len);
		if (!ad_data) {
			BT_LOG_ERR("[BTSRV_LE][SCAN] no mem:%d\n", total_len);
			return;
		}

		btsrv_le_scan_save_ad_data(buf, ad_data);
	}

	if (info->adv_type == BT_GAP_ADV_TYPE_EXT_ADV) {
		ext_adv_rep.addr = info->addr;
		ext_adv_rep.adv_props = info->adv_props;
		ext_adv_rep.interval = info->interval;
		ext_adv_rep.rssi = info->rssi;
		ext_adv_rep.sid = info->sid;
		ext_adv_rep.tx_power = info->tx_power;

		data_rep.count = s_scan_ctx.ad_data_count;
		data_rep.data = ad_data;
		ext_adv_rep.data = &data_rep;
		bt_srv_le_scan_evt_notify(BTSRV_LE_SCAN_EVT_EXT_ADV_REPORT_IND, &ext_adv_rep);
	} else {
		adv_rep.addr = info->addr;
		adv_rep.adv_type = info->adv_type;
		adv_rep.rssi = info->rssi;

		data_rep.count = s_scan_ctx.ad_data_count;
		data_rep.data = ad_data;
		adv_rep.data = &data_rep;
		bt_srv_le_scan_evt_notify(BTSRV_LE_SCAN_EVT_ADV_REPORT_IND, &adv_rep);
	}

	s_scan_ctx.ad_data_count = 0;
	if (ad_data) {
		bt_mem_free(ad_data);
	}
}

static void bt_srv_le_scan_timeout(void)
{
	btsrv_le_scan_evt_terminate_ind_t ind = {0};

	ind.reason = BT_STATUS_TIMEOUT;
	bt_srv_le_scan_evt_notify(BTSRV_LE_SCAN_EVT_TERMINATE_IND, &ind);

	hostif_bt_le_scan_cb_unregister(&s_scan_ctx.scan_cb);
	BT_LOG_DBG("[BTSRV_LE][SCAN] timeout,cb:%p\n", s_scan_ctx.user_cb);
	bt_mem_set(&s_scan_ctx, 0, sizeof(btsrv_le_scan_context_t));
}

btsrv_le_scan_handle_t btsrv_le_scan_start(const struct bt_le_scan_param *param, btsrv_le_scan_event_callback cb)
{
	int ret = 0;
	uint8_t idx;

	if (!param || !cb) {
		return BTSRV_LE_SCAN_INVALID_HANDLE;
	}

	for (idx = 0; idx < BTSRV_LE_SCAN_MAX_USER_NUM; idx++) {
		if (s_scan_ctx.user_cb[idx] == cb) {
			break;
		}
	}

	if (idx == BTSRV_LE_SCAN_MAX_USER_NUM) {
		for (idx = 0; idx < BTSRV_LE_SCAN_MAX_USER_NUM; idx++) {
			if (!s_scan_ctx.user_cb[idx]) {
				s_scan_ctx.user_cb[idx] = cb;
				break;
			}
		}
	}

	if (idx == BTSRV_LE_SCAN_MAX_USER_NUM) {
		BT_LOG_ERR("[BTSRV_LE][SCAN] max num\n");
		return BTSRV_LE_SCAN_INVALID_HANDLE;
	}

	if (!s_scan_ctx.registered) {
		s_scan_ctx.scan_cb.recv = bt_srv_le_scan_recv;
		s_scan_ctx.scan_cb.timeout = bt_srv_le_scan_timeout;
		hostif_bt_le_scan_cb_register(&s_scan_ctx.scan_cb);
		s_scan_ctx.registered = 1;
	}

	if (!s_scan_ctx.scan_start) {
		ret = hostif_bt_le_scan_start(param, NULL);
		if (ret && ret != -EALREADY) {
			s_scan_ctx.user_cb[idx] = NULL;
			BT_LOG_ERR("[BTSRV_LE][SCAN] start err:%d\n", ret);
			return BTSRV_LE_SCAN_INVALID_HANDLE;
		}
		s_scan_ctx.scan_start = 1;
	}

	idx++;

	BT_LOG_INF("[BTSRV_LE][SCAN] start,hdl:%d,cb:%p\n", idx, cb);
	return idx;
}

bt_status_t btsrv_le_scan_stop(btsrv_le_scan_handle_t handle)
{
	int ret = 0;
	uint8_t idx = handle - 1;

	if (handle == BTSRV_LE_SCAN_INVALID_HANDLE
		|| handle > BTSRV_LE_SCAN_MAX_USER_NUM
		|| !s_scan_ctx.user_cb[idx]) {
		BT_LOG_ERR("[BTSRV_LE][SCAN] hdl err:%d\n", handle);
		return BT_STATUS_INVALID_PARAM;
	}

	BT_LOG_INF("[BTSRV_LE][SCAN] stop,hdl:%d,cb:%p\n", handle, s_scan_ctx.user_cb[idx]);

	s_scan_ctx.user_cb[idx] = NULL;

	for (idx = 0; idx < BTSRV_LE_SCAN_MAX_USER_NUM; idx++) {
		if (s_scan_ctx.user_cb[idx]) {
			break;
		}
	}

	if ((idx == BTSRV_LE_SCAN_MAX_USER_NUM) && s_scan_ctx.scan_start) {
		ret = hostif_bt_le_scan_stop();
		if (ret && ret != -EALREADY) {
			BT_LOG_ERR("[BTSRV_LE][SCAN] stop err:%d\n", ret);
			return BT_STATUS_FAIL;
		}
		s_scan_ctx.scan_start = 0;
	}

	return BT_STATUS_SUCCESS;
}

