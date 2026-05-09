/*
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice le periodic advertising sync
 */

#include "btsrv_le_pa_sync.h"
#include "btsrv_message.h"

#include "bt_debug.h"
#include "bt_memory.h"
#include "btif_le_pa_sync.h"
#include "bt_hci_err.h"
#include <acts_bluetooth/host_interface.h>
#include <acts_bluetooth/le_per_adv_sync.h>

//#define BTSRV_LE_PA_SYNC_DEBUG
#define PAWR_SYNC_SUBEVENT_INNER      0

typedef struct {
	struct bt_le_per_adv_sync *pa_sync;
	btsrv_le_pa_sync_handle_t handle;
	uint16_t acl_handle;
	uint8_t *pawr_rsp_data;
	uint8_t used : 1;
	uint8_t recv_enable : 1;
	uint8_t pawr : 1;
	uint8_t past : 1;
	uint8_t synced : 1;
} btsrv_le_pa_sync_dev_t;

typedef struct {
	btsrv_le_pa_sync_dev_t pa_sync_devs[BTSRV_LE_PA_SYNC_MAX];
	btsrv_le_pa_sync_event_callback user_cb[BTSRV_LE_PA_SYNC_CB_MAX];
	struct bt_le_per_adv_sync_cb cbs;
	uint8_t ad_data_count;
	uint8_t pa_sync_processer_init : 1;
} btsrv_le_pa_sync_context_t;

btsrv_le_pa_sync_context_t s_pa_sync_ctx = {0};

static bt_status_t btsrv_le_pa_sync_process(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void btsrv_le_pa_sync_evt_notify(btsrv_le_pa_sync_dev_t *dev, btsrv_le_pa_sync_event_t evt, void *param)
{
	for (uint8_t idx = 0; idx < BTSRV_LE_PA_SYNC_CB_MAX; idx++) {
		if (s_pa_sync_ctx.user_cb[idx]) {
			s_pa_sync_ctx.user_cb[idx](dev->handle, evt, param);
		}
	}
}

static btsrv_le_pa_sync_dev_t *pa_sync_new_dev(void)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_PA_SYNC_MAX; idx++) {
		if (!s_pa_sync_ctx.pa_sync_devs[idx].used) {
			s_pa_sync_ctx.pa_sync_devs[idx].used = 1;
			s_pa_sync_ctx.pa_sync_devs[idx].handle = idx + 1;
			return &s_pa_sync_ctx.pa_sync_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_pa_sync_dev_t *pa_sync_find_dev_by_handle(btsrv_le_pa_sync_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_PA_SYNC_MAX; idx++) {
		if (s_pa_sync_ctx.pa_sync_devs[idx].used
			&& handle == s_pa_sync_ctx.pa_sync_devs[idx].handle) {
			return &s_pa_sync_ctx.pa_sync_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_pa_sync_dev_t *pa_sync_get_dev(struct bt_le_per_adv_sync *pa_sync)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_PA_SYNC_MAX; idx++) {
		if (s_pa_sync_ctx.pa_sync_devs[idx].used
			&& pa_sync == s_pa_sync_ctx.pa_sync_devs[idx].pa_sync) {
			return &s_pa_sync_ctx.pa_sync_devs[idx];
		}
	}
	return NULL;
}

static void pa_sync_delete_dev(btsrv_le_pa_sync_dev_t *dev)
{
	if (dev->pawr_rsp_data) {
		bt_mem_free(dev->pawr_rsp_data);
	}
	bt_mem_set(dev, 0, sizeof(btsrv_le_pa_sync_dev_t));
}

static void pa_sync_established_cb(struct bt_le_per_adv_sync *sync, struct bt_le_per_adv_sync_synced_info *info)
{
	btsrv_le_pa_sync_evt_establish_info_t base_info = {0};
	btsrv_le_pa_sync_evt_pawr_establish_info_t pawr = {0};
	btsrv_le_pa_sync_evt_pawr_past_establish_info_t pawr_past = {0};
	btsrv_le_pa_sync_evt_past_establish_info_t past = {0};

	btsrv_le_pa_sync_evt_establish_ind_t ind = {0};
	btsrv_le_pa_sync_evt_past_establish_ind_t past_ind = {0};

	btsrv_le_pa_sync_dev_t *dev = pa_sync_get_dev(sync);
	uint8_t is_past = (info->conn)? 1 : 0;
	uint8_t is_pawr = 0;

	base_info.addr = info->addr;
	base_info.interval = info->interval;
	base_info.phy = info->phy;
	base_info.recv_enabled = info->recv_enabled;
	base_info.sid = info->sid;

	pawr.info = &base_info;
#if defined(CONFIG_BT_PER_ADV_SYNC_RSP)
	if (info->num_subevents) {
		is_pawr = 1;
		pawr.num_subevents = info->num_subevents;
		pawr.response_slot_delay = info->response_slot_delay;
		pawr.response_slot_spacing = info->response_slot_spacing;
		pawr.subevent_interval = info->subevent_interval;
	}
#endif

	if (is_past) {
		BT_ASSERT(dev == NULL);
		dev = pa_sync_new_dev();
		if (!dev) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] synced no new dev\n");
			return;
		}

		dev->pa_sync = sync;
		dev->acl_handle = bt_conn_get_acl_handle(info->conn);

		if (is_pawr) {
			pawr_past.info = &pawr;
			pawr_past.acl_handle = dev->acl_handle;
			pawr_past.service_data = info->service_data;

			past_ind.type = BTSRV_LE_PA_SYNC_TYPE_PAWR;
			past_ind.establish_info = (void *)&pawr_past;
		} else {
			past.info = &base_info;
			past.acl_handle = dev->acl_handle;
			past.service_data = info->service_data;

			past_ind.type = BTSRV_LE_PA_SYNC_TYPE_NORMAL;
			past_ind.establish_info = (void *)&past;
		}
	} else {
		if (!dev) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] synced no dev\n");
			return;
		}

		if (is_pawr) {
			ind.type = BTSRV_LE_PA_SYNC_TYPE_PAWR;
			ind.establish_info = (void *)&pawr;
		} else {
			ind.type = BTSRV_LE_PA_SYNC_TYPE_NORMAL;
			ind.establish_info = (void *)&base_info;
		}
	}

	dev->synced = 1;
	dev->past = is_past;
	dev->pawr = is_pawr;

	if (dev->pawr) {
		struct bt_le_per_adv_sync_subevent_params subevent_params;
		uint8_t subevent = PAWR_SYNC_SUBEVENT_INNER;
		subevent_params.properties = 0;
		subevent_params.num_subevents = 1;
		subevent_params.subevents = &subevent;
		int ret = hostif_bt_le_per_adv_sync_subevent(sync, &subevent_params);
		if (ret) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		}

		BT_ASSERT(dev->pawr_rsp_data == NULL);
		dev->pawr_rsp_data = bt_mem_malloc(BTSRV_LE_PAWR_MAX_RSP_DATA_LEN);
		if (!dev->pawr_rsp_data) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] rsp buf err\n");
			return;
		}
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] synced,hdl:%d,%p\n", dev->handle, sync);

	if (dev->past) {
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_PAST_ESTABLISH_IND, &past_ind);
	} else {
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_ESTABLISH_IND, &ind);
	}

	if (dev->recv_enable != info->recv_enabled) {
		dev->recv_enable = info->recv_enabled;
		if (dev->recv_enable) {
			btsrv_le_pa_sync_evt_data_recv_start_ind_t status = BT_STATUS_SUCCESS;
			btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_START_IND, &status);
		} else {
			btsrv_le_pa_sync_evt_data_recv_stop_ind_t status = BT_STATUS_SUCCESS;
			btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_STOP_IND, &status);
		}
	}
}

static void pa_sync_term_cb(struct bt_le_per_adv_sync *sync, const struct bt_le_per_adv_sync_term_info *info)
{
	btsrv_le_pa_sync_dev_t *dev = pa_sync_get_dev(sync);
	btsrv_le_pa_sync_handle_t handle = BTSRV_LE_INVALID_PA_SYNC_HANDLE;
	btsrv_le_pa_sync_evt_terminate_ind_t ind = {0};
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	bt_status_t err = BT_STATUS_SUCCESS;
	ind.acl_handle = 0xffff;

	if (dev) {
		handle = dev->handle;
		ind.acl_handle = dev->acl_handle;
	}

	if (info->conn) {
		ind.acl_handle = bt_conn_get_acl_handle(info->conn);
	}

	ind.status = BT_STATUS_SUCCESS;
	switch(info->reason) {
		case BT_HCI_ERR_CONN_TIMEOUT:
		case BT_HCI_ERR_CONN_FAIL_TO_ESTAB:
			ind.reason = BT_STATUS_TIMEOUT;
			break;
		case BT_HCI_ERR_LOCALHOST_TERM_CONN:
			ind.reason = BT_STATUS_LOCAL_HOST_TERM;
			break;

		default:
			ind.reason = BT_STATUS_FAIL;
			break;
	}

	buf = btsrv_message_alloc(sizeof(btsrv_le_pa_sync_handle_t) + sizeof(btsrv_le_pa_sync_evt_terminate_ind_t));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(btsrv_le_pa_sync_handle_t));
	offset += sizeof(btsrv_le_pa_sync_handle_t);
	bt_mem_cpy(&buf[offset], (uint8_t *)&ind, sizeof(btsrv_le_pa_sync_evt_terminate_ind_t));
	offset += sizeof(btsrv_le_pa_sync_evt_terminate_ind_t);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LE_PA_SYNC, BTSRV_MSG_ID_LE_PA_SYNC_EVT_TERMINATE_IND, buf, offset);
	if (err) {
		btsrv_message_free(buf);
	}
	BT_LOG_INF("[BTSRV_LE][PA_SYNC] term,hdl:%d,reason:0x%x,%p\n", dev->handle, info->reason, sync);
}

static bool pa_sync_get_ad_data_count(struct bt_data *data, void *user_data)
{
	s_pa_sync_ctx.ad_data_count++;
	return true;
}

static void pa_sync_save_ad_data(struct net_buf_simple *ad, struct bt_data *ad_data)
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
			BT_LOG_WRN("[BTSRV_LE][PA_SYNC] invalid ad_len\n");
			return;
		}

		ad_data[count].type = net_buf_simple_pull_u8(ad);
		ad_data[count].data_len = len - 1;
		ad_data[count].data = ad->data;
		count++;

		if (count == s_pa_sync_ctx.ad_data_count) {
			return;
		}

		net_buf_simple_pull(ad, len - 1);
	}

}

static void pa_sync_recv_cb(struct bt_le_per_adv_sync *sync, const struct bt_le_per_adv_sync_recv_info *info,
						struct net_buf_simple *buf)
{
	btsrv_le_pa_sync_evt_pa_report_info_t rep = {0};
	btsrv_le_pa_sync_evt_pawr_report_info_t pawr_rep = {0};
	btsrv_le_pa_sync_evt_pa_report_ind_t ind = {0};

	bt_le_ad_data_t data_rep = {0};
	struct bt_data *ad_data = NULL;
	struct net_buf_simple_state state = {0};
	uint16_t total_len = 0;

	btsrv_le_pa_sync_dev_t *dev = pa_sync_get_dev(sync);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] recv no dev\n");
		return;
	}

	rep.addr = info->addr;
	rep.cte_type = info->cte_type;
	rep.rssi = info->rssi;
	rep.sid = info->sid;
	rep.tx_power = info->tx_power;

	pawr_rep.info = &rep;
#if defined(CONFIG_BT_PER_ADV_SYNC_RSP)
	pawr_rep.periodic_event_counter = info->periodic_event_counter;
	pawr_rep.subevent = info->subevent;
#endif

	net_buf_simple_save(buf, &state);
	bt_data_parse(buf, pa_sync_get_ad_data_count, NULL);
	net_buf_simple_restore(buf, &state);
	total_len = sizeof(struct bt_data) * s_pa_sync_ctx.ad_data_count;

	if (total_len){
		ad_data = bt_mem_malloc(total_len);
		if (!ad_data) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] no mem:%d\n", total_len);
			return;
		}
		pa_sync_save_ad_data(buf, ad_data);
	}

#ifdef BTSRV_LE_PA_SYNC_DEBUG
	BT_LOG_INF("[BTSRV_LE][PA_SYNC] recv cnt:%d, total_len:%d\n", s_pa_sync_ctx.ad_data_count, total_len);
#endif

	data_rep.count = s_pa_sync_ctx.ad_data_count;
	data_rep.data = ad_data;
	ind.data = &data_rep;

	if (dev->pawr) {
		ind.type = BTSRV_LE_PA_SYNC_TYPE_PAWR;
		ind.info = &pawr_rep;
	} else {
		ind.type = BTSRV_LE_PA_SYNC_TYPE_NORMAL;
		ind.info = &rep;
	}
	btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_PA_REPORT_IND, &ind);

	s_pa_sync_ctx.ad_data_count = 0;
	if (ad_data){
		bt_mem_free(ad_data);
	}
}

static void pa_sync_state_changed_cb(struct bt_le_per_adv_sync *sync, const struct bt_le_per_adv_sync_state_info *info)
{
	btsrv_le_pa_sync_dev_t *dev = pa_sync_get_dev(sync);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] state change no dev\n");
		return;
	}

	if (dev->recv_enable != info->recv_enabled) {
		dev->recv_enable = info->recv_enabled;
		if (dev->recv_enable) {
			btsrv_le_pa_sync_evt_data_recv_start_ind_t status = BT_STATUS_SUCCESS;
			btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_START_IND, &status);
		} else {
			btsrv_le_pa_sync_evt_data_recv_stop_ind_t status = BT_STATUS_SUCCESS;
			btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_STOP_IND, &status);
		}
	}
}

static void pa_sync_biginfo_cb(struct bt_le_per_adv_sync *sync, const struct bt_iso_biginfo *biginfo)
{
	struct bt_iso_biginfo rep = {0};
	bt_mem_cpy(&rep, (void*)biginfo, sizeof(struct bt_iso_biginfo));

	btsrv_le_pa_sync_dev_t *dev = pa_sync_get_dev(sync);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] state change no dev\n");
		return;
	}
	btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_BIG_INFO_REPORT_IND, &rep);

}

static void pa_sync_context_init(void)
{
	btsrv_message_handler_register(BTSRV_MSG_MODULE_LE_PA_SYNC, &btsrv_le_pa_sync_process);
	s_pa_sync_ctx.cbs.synced = pa_sync_established_cb;
	s_pa_sync_ctx.cbs.term = pa_sync_term_cb;
	s_pa_sync_ctx.cbs.recv = pa_sync_recv_cb;
	s_pa_sync_ctx.cbs.state_changed = pa_sync_state_changed_cb;
	s_pa_sync_ctx.cbs.biginfo = pa_sync_biginfo_cb;
	bt_le_per_adv_sync_cb_register(&s_pa_sync_ctx.cbs);
	s_pa_sync_ctx.pa_sync_processer_init = 1;
}

bt_status_t btsrv_le_pa_sync_register_callback(btsrv_le_pa_sync_event_callback cb)
{
	uint8_t idx = 0;
	for (idx = 0; idx < BTSRV_LE_PA_SYNC_CB_MAX; idx++) {
		if (s_pa_sync_ctx.user_cb[idx] && s_pa_sync_ctx.user_cb[idx] == cb) {
			return BT_STATUS_SUCCESS;
		}
	}

	for (idx = 0; idx < BTSRV_LE_PA_SYNC_CB_MAX; idx++) {
		if (!s_pa_sync_ctx.user_cb[idx]) {
			s_pa_sync_ctx.user_cb[idx] = cb;
			return BT_STATUS_SUCCESS;
		}
	}
	BT_LOG_ERR("[BTSRV_LE][PA_SYNC] cb no mem:%d\n", idx);
	return BT_STATUS_OOM;
}

bt_status_t btsrv_le_pa_sync_unregister_callback(btsrv_le_pa_sync_event_callback cb)
{
	uint8_t idx = 0;
	for (idx = 0; idx < BTSRV_LE_PA_SYNC_CB_MAX; idx++) {
		if (s_pa_sync_ctx.user_cb[idx] && s_pa_sync_ctx.user_cb[idx] == cb) {
			s_pa_sync_ctx.user_cb[idx] = NULL;
			return BT_STATUS_SUCCESS;
		}
	}
	BT_LOG_ERR("[BTSRV_LE][PA_SYNC] cb not found:%d\n", idx);
	return BT_STATUS_INVALID_PARAM;
}

btsrv_le_pa_sync_handle_t btsrv_le_pa_sync_create(struct bt_le_per_adv_sync_param *param)
{
	btsrv_le_pa_sync_dev_t *dev = NULL;
	int ret = 0;

	if (!s_pa_sync_ctx.pa_sync_processer_init) {
		pa_sync_context_init();
	}

	dev = pa_sync_new_dev();
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] no new dev\n");
		return BTSRV_LE_INVALID_PA_SYNC_HANDLE;
	}

	ret = hostif_bt_le_per_adv_sync_create(param, &dev->pa_sync);
	if (ret || !dev->pa_sync) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d,pa_sync:%p\n", ret, dev->pa_sync);
		pa_sync_delete_dev(dev);
		return BTSRV_LE_INVALID_PA_SYNC_HANDLE;
	}

	if (!(param->options & BT_LE_PER_ADV_SYNC_OPT_REPORTING_INITIALLY_DISABLED)) {
		dev->recv_enable = 1;
	}
	dev->acl_handle = 0xFFFF;

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] new sync:%p,hdl:%d,sid:%d,opt:0x%08x\n", dev->pa_sync, dev->handle, param->sid, param->options);
	return dev->handle;
}

bt_status_t btsrv_le_pa_sync_data_recv_start(btsrv_le_pa_sync_handle_t handle)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
	btsrv_le_pa_sync_evt_data_recv_start_ind_t status = 0;

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (dev->recv_enable) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] already\n");
		/* notify */
		status = BT_STATUS_INVALID_STATE;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_START_IND, &status);
		return status;
	}

	ret = bt_le_per_adv_sync_recv_enable(dev->pa_sync);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		/* notify */
		status = BT_STATUS_FAIL;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_START_IND, &status);
		return status;
	}

	dev->recv_enable = 1;
	BT_LOG_INF("[BTSRV_LE][PA_SYNC] recv start hdl:%d\n", handle);

	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_sync_data_recv_stop(btsrv_le_pa_sync_handle_t handle)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
	btsrv_le_pa_sync_evt_data_recv_stop_ind_t status = 0;

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!dev->recv_enable) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] already\n");
		/* notify */
		status = BT_STATUS_INVALID_STATE;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_STOP_IND, &status);
		return status;
	}

	ret = bt_le_per_adv_sync_recv_disable(dev->pa_sync);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		/* notify */
		status = BT_STATUS_FAIL;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_DATA_RECV_STOP_IND, &status);
		return status;
	}

	dev->recv_enable = 0;
	BT_LOG_INF("[BTSRV_LE][PA_SYNC] recv stop hdl:%d\n", handle);

	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_sync_terminate(btsrv_le_pa_sync_handle_t handle)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
	btsrv_le_pa_sync_evt_terminate_ind_t ind = {0};

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	ret = hostif_bt_le_per_adv_sync_delete(dev->pa_sync);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		/* notify */
		ind.status = BT_STATUS_FAIL;
		ind.acl_handle = dev->acl_handle;
		ind.reason = BT_STATUS_SUCCESS;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_TERMINATE_IND, &ind);
		return ind.status;
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] sync term hdl:%d\n", handle);

	if (!dev->synced) {
		/* notify */
		ind.status = BT_STATUS_SUCCESS;
		ind.acl_handle = dev->acl_handle;
		ind.reason = BT_STATUS_LOCAL_HOST_TERM;
		btsrv_le_pa_sync_evt_notify(dev, BTSRV_LE_PA_SYNC_EVT_TERMINATE_IND, &ind);
		pa_sync_delete_dev(dev);
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pawr_sync_subevent(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_sync_subevent_params *param)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
	uint8_t idx = 0;
	struct bt_le_per_adv_sync_subevent_params *ext_param = param;
	struct bt_le_per_adv_sync_subevent_params inner_param = {0};
	uint8_t add_inner = 0;

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!dev->pawr) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err pawr:%d\n", dev->pawr);
		return BT_STATUS_UNSUPPORT;
	}

	for (idx = 0; idx < param->num_subevents; idx++) {
		if (param->subevents[idx] == PAWR_SYNC_SUBEVENT_INNER) {
			break;
		}
	}

	if (idx == param->num_subevents) {
		ext_param = &inner_param;
		ext_param->properties = param->properties;
		ext_param->num_subevents = param->num_subevents + 1;
		ext_param->subevents = bt_mem_malloc(ext_param->num_subevents);
		if (!ext_param->subevents) {
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] nomem err\n");
			return BT_STATUS_OOM;
		}
		add_inner = 1;
		ext_param->subevents[0] = PAWR_SYNC_SUBEVENT_INNER;
		for (idx = 1; idx < ext_param->num_subevents; idx++) {
			ext_param->subevents[idx] = param->subevents[idx - 1];
		}
	}

	ret = hostif_bt_le_per_adv_sync_subevent(dev->pa_sync, ext_param);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		if (add_inner) {
			bt_mem_free(ext_param->subevents);
		}
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] sync user:%d,total:%d\n", param->num_subevents, ext_param->num_subevents);
	if (add_inner) {
		bt_mem_free(ext_param->subevents);
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pawr_send_rsp_data(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_response_params *param, bt_le_ad_data_t *data)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
    struct net_buf_simple rsp_buf;
	uint8_t idx = 0;

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!dev->pawr || !dev->pawr_rsp_data) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err pawr:%d,buf:%p\n", dev->pawr, dev->pawr_rsp_data);
		return BT_STATUS_UNSUPPORT;
	}

	net_buf_simple_init_with_data(&rsp_buf, dev->pawr_rsp_data, BTSRV_LE_PAWR_MAX_RSP_DATA_LEN);
	net_buf_simple_reset(&rsp_buf);
	for (idx = 0; idx < data->count; idx++) {
		net_buf_simple_add_u8(&rsp_buf, data->data[idx].data_len + 1);
		net_buf_simple_add_u8(&rsp_buf, data->data[idx].type);
		net_buf_simple_add_mem(&rsp_buf, data->data[idx].data, data->data[idx].data_len);
	}

	ret = hostif_bt_le_per_adv_set_response_data(dev->pa_sync, param, &rsp_buf);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] set rsp err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

#ifdef BTSRV_LE_PA_SYNC_DEBUG
	BT_LOG_INF("[BTSRV_LE][PA_SYNC] send rsp data\n");
#endif
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_sync_send_past_info(btsrv_le_pa_sync_handle_t handle, uint16_t acl_handle, uint16_t service_data)
{
	int ret = 0;
	btsrv_le_pa_sync_dev_t *dev = NULL;
	struct bt_conn *conn = hostif_bt_conn_lookup_by_handle(acl_handle);

	dev = pa_sync_find_dev_by_handle(handle);
	if (!dev || !conn) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err hdl:%d,acl:0x%04x\n", handle, acl_handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	ret = hostif_bt_le_per_adv_sync_transfer(dev->pa_sync, conn, service_data);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] past err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] send past info\n");
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_sync_past_create(struct bt_le_per_adv_sync_transfer_param *param, uint16_t acl_handle)
{
	int ret = 0;
	struct bt_conn *conn = hostif_bt_conn_lookup_by_handle(acl_handle);

	if (!conn) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err acl:0x%04x\n", acl_handle);
		return BT_STATUS_CONN_NOT_EXIST;
	}

	if (!s_pa_sync_ctx.pa_sync_processer_init) {
		pa_sync_context_init();
	}

	ret = hostif_bt_le_per_adv_sync_transfer_subscribe(conn, param);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] past create,acl:0x%04x,opt:0x%08x\n", acl_handle, param->options);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_sync_past_create_cancel(uint16_t acl_handle)
{
	int ret = 0;
	struct bt_conn *conn = hostif_bt_conn_lookup_by_handle(acl_handle);

	if (!conn) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err acl:0x%04x\n", acl_handle);
		return BT_STATUS_CONN_NOT_EXIST;
	}

	ret = hostif_bt_le_per_adv_sync_transfer_unsubscribe(conn);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA_SYNC] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA_SYNC] past cancel,acl:0x%04x\n", acl_handle);
	return BT_STATUS_SUCCESS;
}

void *btsrv_le_pa_sync_lookup(btsrv_le_pa_sync_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_PA_SYNC_MAX; idx++) {
		if (s_pa_sync_ctx.pa_sync_devs[idx].used
			&& handle == s_pa_sync_ctx.pa_sync_devs[idx].handle) {
			return (void *)s_pa_sync_ctx.pa_sync_devs[idx].pa_sync;
		}
	}
	return NULL;
}

static bt_status_t btsrv_le_pa_sync_process(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	btsrv_le_pa_sync_handle_t handle = 0;
	bt_status_t ret = BT_STATUS_SUCCESS;

	switch (id) {

		case BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_START:
		{
			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[0], sizeof(btsrv_le_pa_sync_handle_t));

			ret = btsrv_le_pa_sync_data_recv_start(handle);
			break;
		}

		case BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_STOP:
		{
			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[0], sizeof(btsrv_le_pa_sync_handle_t));

			ret = btsrv_le_pa_sync_data_recv_stop(handle);
			break;
		}

		case BTSRV_MSG_ID_LE_PA_SYNC_TERMINATE:
		{
			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[0], sizeof(btsrv_le_pa_sync_handle_t));

			ret = btsrv_le_pa_sync_terminate(handle);
			break;
		}

		case BTSRV_MSG_ID_LE_PA_SYNC_EVT_TERMINATE_IND:
		{
			btsrv_le_pa_sync_evt_terminate_ind_t ind = {0};
			uint8_t offset = 0;

			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[offset], sizeof(btsrv_le_pa_sync_handle_t));
			offset += sizeof(btsrv_le_pa_sync_handle_t);
			bt_mem_cpy((uint8_t *)&ind, &data[offset], sizeof(btsrv_le_pa_sync_evt_terminate_ind_t));

			btsrv_le_pa_sync_dev_t *dev = pa_sync_find_dev_by_handle(handle);
			/* dev may be not exist*/
			for (uint8_t idx = 0; idx < BTSRV_LE_PA_SYNC_CB_MAX; idx++) {
				if (s_pa_sync_ctx.user_cb[idx]) {
					s_pa_sync_ctx.user_cb[idx](handle, BTSRV_LE_PA_SYNC_EVT_TERMINATE_IND, &ind);
				}
			}
			if (dev) {
				pa_sync_delete_dev(dev);
			}
			break;
		}

		default:
			BT_LOG_ERR("[BTSRV_LE][PA_SYNC] cmd err:%d\n", id);
			break;
	}
	return ret;
}



