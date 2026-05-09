/*
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice le periodic advertising
 */

#include "btsrv_le_pa.h"
#include "btsrv_le_adv.h"
#include "btsrv_message.h"

#include "bt_debug.h"
#include "bt_memory.h"
#include "btif_le_pa.h"
#include <acts_bluetooth/host_interface.h>
#include <acts_bluetooth/le_adv.h>

#define PAWR_SUBEVENT_INNER      0
#define PAWR_SUBEVENT_USER_START 1

//#define BTSRV_LE_PA_DEBUG

typedef struct {
	btsrv_le_adv_handle_t handle;
	struct bt_le_ext_adv *adv;
	btsrv_le_pa_event_callback user_cb;
	btsrv_le_pa_event_callback inner_cb;
	btsrv_le_pawr_param_t pawr_param;
	uint8_t *pawr_buf;
	uint8_t enable : 1;
	uint8_t used : 1;
	uint8_t pawr : 1;
} btsrv_le_pa_dev_t;

typedef struct {
	btsrv_le_pa_dev_t pa_devs[BTSRV_LE_ADV_MAX_ADV_SET];
	uint8_t per_adv_buf[BTSRV_LE_PA_BASE_BUF_LEN];
	uint8_t ad_data_count;
	uint8_t pa_processer_init : 1;
} btsrv_le_pa_context_t;

btsrv_le_pa_context_t s_pa_ctx = {0};

static bt_status_t btsrv_le_pa_process(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void btsrv_le_pa_evt_notify(btsrv_le_pa_dev_t *dev, btsrv_le_pa_event_t evt, void *param)
{
	BT_ASSERT(dev->user_cb);
	dev->user_cb(dev->handle, evt, param);
}

static btsrv_le_pa_dev_t *btsrv_le_pa_new_dev(btsrv_le_adv_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (!s_pa_ctx.pa_devs[idx].used) {
			s_pa_ctx.pa_devs[idx].used = 1;
			s_pa_ctx.pa_devs[idx].handle = handle;
			return &s_pa_ctx.pa_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_pa_dev_t *btsrv_le_pa_find_dev(btsrv_le_adv_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (s_pa_ctx.pa_devs[idx].used
			&& handle == s_pa_ctx.pa_devs[idx].handle) {
			return &s_pa_ctx.pa_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_pa_dev_t *btsrv_le_pa_get_dev_by_adv(struct bt_le_ext_adv *adv)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (s_pa_ctx.pa_devs[idx].used
			&& adv == s_pa_ctx.pa_devs[idx].adv) {
			return &s_pa_ctx.pa_devs[idx];
		}
	}
	return NULL;
}

static void btsrv_le_pa_delete_dev(btsrv_le_pa_dev_t *dev)
{
	bt_mem_set(dev, 0, sizeof(btsrv_le_pa_dev_t));
}

uint8_t btsrv_le_pa_is_start(btsrv_le_adv_handle_t handle)
{
	btsrv_le_pa_dev_t *dev = NULL;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		return 0;
	}

	return dev->enable;
}

uint8_t btsrv_le_pa_is_pawr(btsrv_le_adv_handle_t handle)
{
	btsrv_le_pa_dev_t *dev = NULL;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		return 0;
	}

	return dev->pawr;
}

void btsrv_le_pawr_data_req_cb(struct bt_le_ext_adv *adv,
						const struct bt_le_per_adv_data_request *request)
{
	struct net_buf_simple bufs[BTSRV_LE_PAWR_MAX_NUM_SUBEVENTS];
	struct bt_le_per_adv_subevent_data_params subevent_data_params[BTSRV_LE_PAWR_MAX_NUM_SUBEVENTS];

	uint8_t to_send = 0;
	uint8_t ad_idx = 0;
	uint8_t subevt_idx = 0;
	uint8_t num_subevents = 0;
	uint8_t num_rsp_slots = 0;
	uint8_t subevent_number = 0;
	uint8_t send_cnt = 0;
	struct net_buf_simple *buf = NULL;
	btsrv_le_pa_dev_t *dev = NULL;
	btsrv_le_pa_evt_pawr_data_req_t req = {0};
	btsrv_le_pa_evt_pawr_data_req_t req_inner = {0};
	int err = 0;

	dev = btsrv_le_pa_get_dev_by_adv(adv);
	if (!dev || !dev->pawr) {
		BT_LOG_ERR("[BTSRV_LE][PA] req err adv:%p\n", adv);
		return;
	}

	num_subevents = dev->pawr_param.num_subevents;
	num_rsp_slots = dev->pawr_param.num_response_slots;
#ifdef BTSRV_LE_PA_DEBUG
	BT_LOG_INF("[BTSRV_LE][PA] num_subevents:%d,num_rsp_slots:%d", num_subevents, num_rsp_slots);
#endif
	/* bt service data for broadcast BASE & user data */
	req_inner.subevent = request->start;
	req_inner.data_out = NULL;
	req.subevent = request->start;
	req.data_out = NULL;

	if (dev->inner_cb) {
		dev->inner_cb(dev->handle, BTSRV_LE_PA_EVT_PAWR_DATA_REQ, &req_inner);
	}
	if (dev->user_cb) {
		dev->user_cb(dev->handle, BTSRV_LE_PA_EVT_PAWR_DATA_REQ, &req);
	}

	if ((req_inner.data_out && req_inner.data_out->count)
		|| (req.data_out && req.data_out->count)) {
		buf = &bufs[PAWR_SUBEVENT_INNER];
		net_buf_simple_init_with_data(buf, s_pa_ctx.per_adv_buf, BTSRV_LE_PA_BASE_BUF_LEN);
		net_buf_simple_reset(buf);

		if (req_inner.data_out) {
			for (ad_idx = 0; ad_idx < req_inner.data_out->count; ad_idx++) {
				net_buf_simple_add_u8(buf, req_inner.data_out->data[ad_idx].data_len + 1);
				net_buf_simple_add_u8(buf, req_inner.data_out->data[ad_idx].type);
				net_buf_simple_add_mem(buf, req_inner.data_out->data[ad_idx].data, req_inner.data_out->data[ad_idx].data_len);
			}
		}

		if (req.data_out) {
			for (ad_idx = 0; ad_idx < req.data_out->count; ad_idx++) {
				net_buf_simple_add_u8(buf, req.data_out->data[ad_idx].data_len + 1);
				net_buf_simple_add_u8(buf, req.data_out->data[ad_idx].type);
				net_buf_simple_add_mem(buf, req.data_out->data[ad_idx].data, req.data_out->data[ad_idx].data_len);
			}
		}

		subevent_data_params[send_cnt].subevent = subevent_number;
		subevent_data_params[send_cnt].response_slot_start = BTSRV_LE_PAWR_RSP_SLOT_START;
		subevent_data_params[send_cnt].response_slot_count = num_rsp_slots - BTSRV_LE_PAWR_RSP_SLOT_START;
		subevent_data_params[send_cnt].data = buf;
		send_cnt++;
	}

	/* user data */
	to_send = BT_MIN(request->count, num_subevents);
	for (subevt_idx = PAWR_SUBEVENT_USER_START; subevt_idx < to_send; subevt_idx++) {

		if (!dev->user_cb) {
			BT_LOG_ERR("[BTSRV_LE][PA] no cb,hdl:%d\n",dev->handle);
			break;
		}
		subevent_number = (request->start + subevt_idx) % num_subevents;
		req.subevent = subevent_number;
		req.data_out = NULL;
		dev->user_cb(dev->handle, BTSRV_LE_PA_EVT_PAWR_DATA_REQ, &req);
		if (!req.data_out || !req.data_out->count || !req.data_out->data) {
			continue;
		}
		buf = &bufs[send_cnt];
		net_buf_simple_init_with_data(buf,
			&dev->pawr_buf[(subevt_idx - PAWR_SUBEVENT_USER_START) * BTSRV_LE_PAWR_SUBEVENT_BUF_LEN],
			BTSRV_LE_PAWR_SUBEVENT_BUF_LEN);
		net_buf_simple_reset(buf);

		for (ad_idx = 0; ad_idx < req.data_out->count; ad_idx++) {
			net_buf_simple_add_u8(buf, req.data_out->data[ad_idx].data_len + 1);
			net_buf_simple_add_u8(buf, req.data_out->data[ad_idx].type);
			net_buf_simple_add_mem(buf, req.data_out->data[ad_idx].data, req.data_out->data[ad_idx].data_len);
		}

		subevent_data_params[send_cnt].subevent = subevent_number;
		subevent_data_params[send_cnt].response_slot_start = BTSRV_LE_PAWR_RSP_SLOT_START;
		subevent_data_params[send_cnt].response_slot_count = num_rsp_slots - BTSRV_LE_PAWR_RSP_SLOT_START;
		subevent_data_params[send_cnt].data = buf;
		send_cnt++;
	}

	if (!send_cnt) {
		return;
	}
	err = hostif_bt_le_per_adv_set_subevent_data(adv, send_cnt, subevent_data_params);
	if (err) {
		BT_LOG_ERR("[BTSRV_LE][PA] set err:%d,hdl:%d\n", err, dev->handle);
	}
}

static bool get_rsp_ad_data_count(struct bt_data *data, void *user_data)
{
	s_pa_ctx.ad_data_count++;
	return true;
}

static void btsrv_le_pa_save_rsp_ad_data(struct net_buf_simple *ad, struct bt_data *ad_data)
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
			BT_LOG_WRN("[BTSRV_LE][PA] invalid ad_len");
			return;
		}

		ad_data[count].type = net_buf_simple_pull_u8(ad);
		ad_data[count].data_len = len - 1;
		ad_data[count].data = ad->data;
		count++;

		if (count == s_pa_ctx.ad_data_count) {
			return;
		}

		net_buf_simple_pull(ad, len - 1);
	}
}

void btsrv_le_pawr_data_response_recv_cb(struct bt_le_ext_adv *adv,
						struct bt_le_per_adv_response_info *info, struct net_buf_simple *buf)
{
	btsrv_le_pa_evt_pawr_rsp_data_report_ind_t ind = {0};
	btsrv_le_pa_dev_t *dev = NULL;
	bt_le_ad_data_t data_rep = {0};
	struct bt_data *ad_data = NULL;
	struct net_buf_simple_state state = {0};
	uint16_t total_len = 0;

	dev = btsrv_le_pa_get_dev_by_adv(adv);
	if (!dev || !dev->pawr) {
		BT_LOG_ERR("[BTSRV_LE][PA] rsp err adv:%p\n", adv);
		return;
	}

	net_buf_simple_save(buf, &state);
	bt_data_parse(buf, get_rsp_ad_data_count, NULL);
	net_buf_simple_restore(buf, &state);
	total_len = sizeof(struct bt_data) * s_pa_ctx.ad_data_count;
#ifdef BTSRV_LE_PA_DEBUG
	BT_LOG_INF("[BTSRV_LE][PA] rsp ad cnt:%d,total:%d\n", s_pa_ctx.ad_data_count, total_len);
#endif

	if (total_len){
		ad_data = bt_mem_malloc(total_len);
		if (!ad_data) {
			BT_LOG_ERR("[BTSRV_LE][PA] no mem:%d\n", total_len);
			return;
		}

		btsrv_le_pa_save_rsp_ad_data(buf, ad_data);
	}

	data_rep.count = s_pa_ctx.ad_data_count;
	data_rep.data = ad_data;
	ind.subevent = info->subevent;
	ind.data = &data_rep;
	btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_PAWR_RSP_DATA_REPORT_IND, &ind);

	s_pa_ctx.ad_data_count = 0;
	if (ad_data) {
		bt_mem_free(ad_data);
	}
}

bt_status_t btsrv_le_pa_set_param(btsrv_le_adv_handle_t handle, btsrv_le_pa_param_t *pa_param,
						btsrv_le_pawr_param_t *ext_pawr_param, btsrv_le_pa_event_callback cb)
{
	int ret = 0;
	btsrv_le_pa_dev_t *pa_dev = NULL;
	struct bt_le_per_adv_param param = {0};
	struct bt_le_ext_adv *adv = (struct bt_le_ext_adv *)btsrv_le_adv_lookup(handle);

	if (!adv) {
		BT_LOG_ERR("[BTSRV_LE][PA] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!s_pa_ctx.pa_processer_init) {
		btsrv_message_handler_register(BTSRV_MSG_MODULE_LE_PA, &btsrv_le_pa_process);
		s_pa_ctx.pa_processer_init = 1;
	}

	pa_dev = btsrv_le_pa_find_dev(handle);
	if (!pa_dev) {
		pa_dev = btsrv_le_pa_new_dev(handle);
	} else if (pa_dev->enable) {
		BT_LOG_ERR("[BTSRV_LE][PA] start\n");
		return BT_STATUS_INVALID_STATE;
	}

	if (!pa_dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] no new dev\n");
		return BT_STATUS_OOM;
	}

	pa_dev->user_cb = cb;
	pa_dev->adv = adv;
	param.interval_max = pa_param->interval_max;
	param.interval_min = pa_param->interval_min;
	param.options = pa_param->options;
	if (ext_pawr_param) {
#if defined(CONFIG_BT_PER_ADV_RSP)
		param.num_subevents = ext_pawr_param->num_subevents;
		param.subevent_interval = ext_pawr_param->subevent_interval;
		param.response_slot_delay = ext_pawr_param->response_slot_delay;
		param.response_slot_spacing = ext_pawr_param->response_slot_spacing;
		param.num_response_slots = ext_pawr_param->num_response_slots;
		pa_dev->pawr = 1;
		bt_mem_cpy(&pa_dev->pawr_param, ext_pawr_param, sizeof(btsrv_le_pawr_param_t));
#else
		return BT_STATUS_UNSUPPORT;
#endif /*CONFIG_BT_PER_ADV_RSP*/
	}

	ret = hostif_bt_le_per_adv_set_param(adv, &param);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA] err:%d\n", ret);
		btsrv_le_pa_delete_dev(pa_dev);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA] new hdl:%d,opt:0x%08x\n", handle, param.options);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_start(btsrv_le_adv_handle_t handle)
{
	int ret = 0;
	btsrv_le_pa_dev_t *dev = NULL;
	btsrv_le_pa_evt_start_ind_t status = 0;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (dev->enable) {
		BT_LOG_ERR("[BTSRV_LE][PA] already\n");
		/* notify */
		status = BT_STATUS_INVALID_STATE;
		btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_START_IND, &status);
		return status;
	}

	if (dev->pawr) {
		dev->pawr_buf = bt_mem_malloc(BTSRV_LE_PAWR_SUBEVENT_BUF_LEN * (BTSRV_LE_PAWR_MAX_NUM_SUBEVENTS - 1));
		if (!dev->pawr_buf) {
			BT_LOG_ERR("[BTSRV_LE][PA] no mem\n");
			/* notify */
			status = BT_STATUS_OOM;
			btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_START_IND, &status);
			return status;
		}
	}

	ret = hostif_bt_le_per_adv_start(dev->adv);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA] err:%d\n", ret);
		/* notify */
		status = BT_STATUS_FAIL;
		btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_START_IND, &status);
		bt_mem_free(dev->pawr_buf);
		dev->pawr_buf = NULL;
		return status;
	}

	dev->enable = 1;
	BT_LOG_INF("[BTSRV_LE][PA] start hdl:%d\n", handle);

	/* notify */
	status = BT_STATUS_SUCCESS;
	btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_START_IND, &status);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_stop(btsrv_le_adv_handle_t handle)
{
	int ret = 0;
	btsrv_le_pa_dev_t *dev = NULL;
	btsrv_le_pa_evt_stop_ind_t status = 0;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!dev->enable) {
		BT_LOG_ERR("[BTSRV_LE][PA] already\n");
		/* notify */
		status = BT_STATUS_INVALID_STATE;
		btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_STOP_IND, &status);
		return status;
	}

	ret = hostif_bt_le_per_adv_stop(dev->adv);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA] err:%d\n", ret);
		/* notify */
		status = BT_STATUS_FAIL;
		btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_STOP_IND, &status);
		return status;
	}

	dev->enable = 0;
	BT_LOG_INF("[BTSRV_LE][PA] stop hdl:%d\n", handle);

	/* notify */
	status = BT_STATUS_SUCCESS;
	btsrv_le_pa_evt_notify(dev, BTSRV_LE_PA_EVT_STOP_IND, &status);

	if (dev->pawr_buf) {
		bt_mem_free(dev->pawr_buf);
		dev->pawr_buf = NULL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_delete(btsrv_le_adv_handle_t handle)
{
	btsrv_le_pa_dev_t *dev = NULL;
	bt_status_t ret = BT_STATUS_SUCCESS;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		return BT_STATUS_SUCCESS;
	}

	if (dev->enable) {
		ret = btsrv_le_pa_stop(handle);
		if (ret != BT_STATUS_SUCCESS) {
			return ret;
		}
	}

	btsrv_le_pa_delete_dev(dev);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_set_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	int ret = 0;
	btsrv_le_pa_dev_t *dev = NULL;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (dev->pawr) {
		BT_LOG_ERR("[BTSRV_LE][PA] pawr set data in data req event\n");
		return BT_STATUS_UNSUPPORT;
	}

	ret = hostif_bt_le_per_adv_set_data(dev->adv, data->data, data->count);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA] set adv data,hdl:%d\n", handle);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_send_past_info(btsrv_le_adv_handle_t handle, uint16_t acl_handle, uint16_t service_data)
{
	int ret = 0;
	btsrv_le_pa_dev_t *dev = NULL;
	struct bt_conn *conn = hostif_bt_conn_lookup_by_handle(acl_handle);

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev || !conn) {
		BT_LOG_ERR("[BTSRV_LE][PA] err hdl:%d,acl_hdl:0x%04x\n", handle, acl_handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	ret = hostif_bt_le_per_adv_set_info_transfer(dev->adv, conn, service_data);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][PA] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][PA] past info,hdl:%d\n", handle);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_inner_cb_register(btsrv_le_adv_handle_t handle, btsrv_le_pa_event_callback cb)
{
	btsrv_le_pa_dev_t *dev = NULL;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] inner_cb err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	dev->inner_cb = cb;
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_pa_inner_cb_unregister(btsrv_le_adv_handle_t handle)
{
	btsrv_le_pa_dev_t *dev = NULL;

	dev = btsrv_le_pa_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][PA] un inner_cb err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	dev->inner_cb = NULL;
	return BT_STATUS_SUCCESS;
}

static bt_status_t btsrv_le_pa_process(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	btsrv_le_adv_handle_t handle = 0;
	bt_status_t ret = BT_STATUS_SUCCESS;

	switch (id) {

		case BTSRV_MSG_ID_LE_PA_START:
		{
			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[0], sizeof(btsrv_le_adv_handle_t));

			ret = btsrv_le_pa_start(handle);
			break;
		}

		case BTSRV_MSG_ID_LE_PA_STOP:
		{
			BT_ASSERT(data);
			bt_mem_cpy((uint8_t *)&handle, &data[0], sizeof(btsrv_le_adv_handle_t));

			ret = btsrv_le_pa_stop(handle);
			break;
		}

		default:
			BT_LOG_ERR("[BTSRV_LE][PA] cmd err:%d\n", id);
			break;
	}
	return ret;
}


