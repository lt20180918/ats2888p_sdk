/*
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice le advertising
 */

#include "btsrv_le_adv.h"
#include "btsrv_le_pa.h"
#include "btsrv_message.h"

#include "bt_debug.h"
#include "bt_memory.h"
#include "btif_le_adv.h"
#include <acts_bluetooth/host_interface.h>
#include <acts_bluetooth/le_adv.h>

typedef struct {
	struct bt_le_ext_adv *adv;
	btsrv_le_adv_event_callback user_cb;
	btsrv_le_adv_handle_t handle;
	uint8_t enable : 1;
	uint8_t used : 1;
} btsrv_le_adv_dev_t;

typedef struct {
	btsrv_le_adv_dev_t adv_devs[BTSRV_LE_ADV_MAX_ADV_SET];
	struct bt_le_ext_adv_cb cbs;
	uint8_t adv_processer_init : 1;
} btsrv_le_adv_context_t;

btsrv_le_adv_context_t s_adv_ctx = {0};

static bt_status_t btsrv_le_adv_process(btsrv_message_id_t id, uint8_t* data, uint8_t len);

static void btsrv_le_adv_evt_notify(btsrv_le_adv_dev_t *dev, btsrv_le_adv_event_t evt, void *param)
{
	BT_ASSERT(dev->user_cb);
	dev->user_cb(dev->handle, evt, param);
}

static btsrv_le_adv_dev_t *btsrv_le_adv_new_dev(void)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (!s_adv_ctx.adv_devs[idx].used) {
			s_adv_ctx.adv_devs[idx].used = 1;
			return &s_adv_ctx.adv_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_adv_dev_t *btsrv_le_adv_find_dev(btsrv_le_adv_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (s_adv_ctx.adv_devs[idx].used
			&& handle == s_adv_ctx.adv_devs[idx].handle) {
			return &s_adv_ctx.adv_devs[idx];
		}
	}
	return NULL;
}

static btsrv_le_adv_dev_t *btsrv_le_adv_get_dev_by_adv(struct bt_le_ext_adv *adv)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (s_adv_ctx.adv_devs[idx].used
			&& adv == s_adv_ctx.adv_devs[idx].adv) {
			return &s_adv_ctx.adv_devs[idx];
		}
	}
	return NULL;
}

static void btsrv_le_adv_delete_dev(btsrv_le_adv_dev_t *dev)
{
	bt_mem_set(dev, 0, sizeof(btsrv_le_adv_dev_t));
}

void *btsrv_le_adv_lookup(btsrv_le_adv_handle_t handle)
{
	uint8_t idx = 0;

	for (idx = 0; idx < BTSRV_LE_ADV_MAX_ADV_SET; idx++) {
		if (s_adv_ctx.adv_devs[idx].used
			&& handle == s_adv_ctx.adv_devs[idx].handle) {
			return (void *)s_adv_ctx.adv_devs[idx].adv;
		}
	}
	return NULL;
}

static void btsrv_le_adv_sent(struct bt_le_ext_adv *adv, struct bt_le_ext_adv_sent_info *info)
{
	btsrv_le_adv_evt_stop_ind_t ind = {0};
	btsrv_le_adv_dev_t *dev = btsrv_le_adv_get_dev_by_adv(adv);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err adv:%p\n", adv);
		return;
	}

	dev->enable = 0;
	BT_LOG_INF("[BTSRV_LE][ADV] term,hdl:%d,sent:%d\n", dev->handle, info->num_sent);

	ind.acl_handle = 0xffff;
	ind.status = BT_STATUS_SUCCESS;
	ind.reason = BT_STATUS_TIMEOUT;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_STOP_IND, &ind);
}

static void btsrv_le_adv_connected(struct bt_le_ext_adv *adv, struct bt_le_ext_adv_connected_info *info)
{
	btsrv_le_adv_evt_stop_ind_t ind = {0};
	uint16_t acl_handle = bt_conn_get_acl_handle(info->conn);
	btsrv_le_adv_dev_t *dev = btsrv_le_adv_get_dev_by_adv(adv);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err adv:%p\n", adv);
		return;
	}

	dev->enable = 0;
	BT_LOG_INF("[BTSRV_LE][ADV] conn,hdl:%d,acl:%d\n", dev->handle, acl_handle);

	ind.acl_handle = acl_handle;
	ind.status = BT_STATUS_SUCCESS;
	ind.reason = BT_STATUS_CONN_EXIST;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_STOP_IND, &ind);
}

static void btsrv_le_adv_scanned(struct bt_le_ext_adv *adv, struct bt_le_ext_adv_scanned_info *info)
{
	btsrv_le_adv_evt_remote_scanned_ind_t ind = {0};
	btsrv_le_adv_dev_t *dev = btsrv_le_adv_get_dev_by_adv(adv);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err adv:%p\n", adv);
		return;
	}

	BT_LOG_INF("[BTSRV_LE][ADV] scan,hdl:%d\n", dev->handle);

	ind.remote_addr = info->addr;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_REMOTE_SCANNED_IND, &ind);
}

btsrv_le_adv_handle_t btsrv_le_adv_create(struct bt_le_adv_param *param, btsrv_le_adv_event_callback cb)
{
	btsrv_le_adv_dev_t *adv_dev = NULL;
	int ret = 0;

	if (!s_adv_ctx.adv_processer_init) {
		btsrv_message_handler_register(BTSRV_MSG_MODULE_LE_ADV, &btsrv_le_adv_process);

		s_adv_ctx.cbs.sent = btsrv_le_adv_sent;
		s_adv_ctx.cbs.connected = btsrv_le_adv_connected;
		s_adv_ctx.cbs.scanned = btsrv_le_adv_scanned;
#ifdef CONFIG_BT_PER_ADV_RSP
		s_adv_ctx.cbs.pawr_data_request = btsrv_le_pawr_data_req_cb;
		s_adv_ctx.cbs.pawr_response = btsrv_le_pawr_data_response_recv_cb;
#endif

		s_adv_ctx.adv_processer_init = 1;
	}

	adv_dev = btsrv_le_adv_new_dev();
	if (!adv_dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] no new dev\n");
		return BTSRV_LE_ADV_INVALID_HANDLE;
	}

	adv_dev->user_cb = cb;

	ret = hostif_bt_le_ext_adv_create(param, &s_adv_ctx.cbs, &adv_dev->adv);
	if (ret || !adv_dev->adv) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err:%d,adv:%p\n", ret, adv_dev->adv);
		btsrv_le_adv_delete_dev(adv_dev);
		return BTSRV_LE_ADV_INVALID_HANDLE;
	}

	adv_dev->handle = bt_le_ext_adv_get_index(adv_dev->adv) + 1;
	BT_LOG_INF("[BTSRV_LE][ADV] new adv:%p,hdl:%d,opt:0x%08x\n", adv_dev->adv, adv_dev->handle, param->options);
	return adv_dev->handle;
}

bt_status_t btsrv_le_adv_set_adv_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = btsrv_le_adv_find_dev(handle);
	bt_le_ext_adv_set_data_info_t info = {0};

	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	info.ad = data->data;
	info.ad_len = data->count;
	info.type = BT_LE_EXT_ADV_SET_DATA_ONLY;

	ret = hostif_bt_le_ext_adv_set_data(dev->adv, &info);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][ADV] set adv data,hdl:%d\n", handle);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_adv_set_scan_rsp_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = btsrv_le_adv_find_dev(handle);
	bt_le_ext_adv_set_data_info_t info = {0};

	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] set rsp data err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	info.sd = data->data;
	info.sd_len = data->count;
	info.type = BT_LE_EXT_ADV_SET_RSP_ONLY;

	ret = hostif_bt_le_ext_adv_set_data(dev->adv, &info);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err:%d\n", ret);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][ADV] set scan rsp data,hdl:%d\n", handle);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_adv_start(btsrv_le_adv_handle_t handle, btsrv_le_adv_start_pararm_t *param)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = NULL;
	btsrv_le_adv_evt_start_ind_t ind = {0};

	dev = btsrv_le_adv_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (dev->enable) {
		BT_LOG_ERR("[BTSRV_LE][ADV] already\n");
		/* notify */
		ind.status = BT_STATUS_INVALID_STATE;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_START_IND, &ind);
		return BT_STATUS_INVALID_STATE;
	}

	ret = hostif_bt_le_ext_adv_start(dev->adv, param);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err:%d\n", ret);
		/* notify */
		ind.status = BT_STATUS_FAIL;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_START_IND, &ind);
		return BT_STATUS_FAIL;
	}

	dev->enable = 1;
	BT_LOG_INF("[BTSRV_LE][ADV] start hdl:%d\n", handle);

	/* notify */
	ind.status = BT_STATUS_SUCCESS;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_START_IND, &ind);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_adv_update_param(btsrv_le_adv_handle_t handle, struct bt_le_adv_param *param)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = NULL;
	btsrv_le_adv_evt_update_param_ind_t ind = {0};
	uint8_t enable_state = 0;

	dev = btsrv_le_adv_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	enable_state = dev->enable;

	if (dev->enable) {
		ret = hostif_bt_le_ext_adv_stop(dev->adv);
		if (ret) {
			BT_LOG_ERR("[BTSRV_LE][ADV] stop err:%d\n", ret);
			/* notify */
			ind.status = BT_STATUS_FAIL;
			btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_UPDATE_PARAM_IND, &ind);
			return BT_STATUS_FAIL;
		}
		dev->enable = 0;
	}

	ret = bt_le_ext_adv_update_param(dev->adv, param);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] update err:%d\n", ret);
		/* notify */
		ind.status = BT_STATUS_FAIL;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_UPDATE_PARAM_IND, &ind);
		return BT_STATUS_FAIL;
	}

	if (enable_state) {
		btsrv_le_adv_start_pararm_t start_pararm = {0};
		ret = hostif_bt_le_ext_adv_start(dev->adv, &start_pararm);
		if (ret) {
			BT_LOG_ERR("[BTSRV_LE][ADV] start err:%d\n", ret);
			/* notify */
			ind.status = BT_STATUS_FAIL;
			btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_UPDATE_PARAM_IND, &ind);
			return BT_STATUS_FAIL;
		}
		dev->enable = 1;
	}

	BT_LOG_INF("[BTSRV_LE][ADV] update hdl:%d\n", handle);

	/* notify */
	ind.status = BT_STATUS_SUCCESS;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_UPDATE_PARAM_IND, &ind);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_adv_stop(btsrv_le_adv_handle_t handle)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = NULL;
	btsrv_le_adv_evt_stop_ind_t ind = {0};

	ind.acl_handle = 0xffff;

	dev = btsrv_le_adv_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (!dev->enable) {
		BT_LOG_ERR("[BTSRV_LE][ADV] already\n");
		/* notify */
		ind.status = BT_STATUS_INVALID_STATE;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_STOP_IND, &ind);
		return BT_STATUS_INVALID_STATE;
	}

	ret = hostif_bt_le_ext_adv_stop(dev->adv);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err:%d\n", ret);
		/* notify */
		ind.status = BT_STATUS_FAIL;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_STOP_IND, &ind);
		return BT_STATUS_FAIL;
	}

	dev->enable = 0;
	BT_LOG_INF("[BTSRV_LE][ADV] stop hdl:%d\n", handle);

	/* notify */
	ind.status = BT_STATUS_SUCCESS;
	ind.reason = BT_STATUS_LOCAL_HOST_TERM;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_STOP_IND, &ind);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_le_adv_delete(btsrv_le_adv_handle_t handle)
{
	int ret = 0;
	btsrv_le_adv_dev_t *dev = NULL;
	btsrv_le_adv_evt_delete_ind_t ind = {0};

	dev = btsrv_le_adv_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return BT_STATUS_DEVICE_NOT_EXIST;
	}

	if (dev->enable) {
		ret = hostif_bt_le_ext_adv_stop(dev->adv);
		if (ret) {
			BT_LOG_ERR("[BTSRV_LE][ADV] stop err:%d\n", ret);
			/* notify */
			ind.status = BT_STATUS_FAIL;
			btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_DELETE_IND, &ind);
			return BT_STATUS_FAIL;
		}
		dev->enable = 0;
	}

	btsrv_le_pa_delete(handle);

	ret = hostif_bt_le_ext_adv_delete(dev->adv);
	if (ret) {
		BT_LOG_ERR("[BTSRV_LE][ADV] delete err:%d\n", ret);
		/* notify */
		ind.status = BT_STATUS_FAIL;
		btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_DELETE_IND, &ind);
		return BT_STATUS_FAIL;
	}

	BT_LOG_INF("[BTSRV_LE][ADV] delete hdl:%d\n", handle);

	/* notify */
	ind.status = BT_STATUS_SUCCESS;
	btsrv_le_adv_evt_notify(dev, BTSRV_LE_ADV_EVT_DELETE_IND, &ind);

	btsrv_le_adv_delete_dev(dev);
	return BT_STATUS_SUCCESS;
}

uint8_t btsrv_le_adv_is_start(btsrv_le_adv_handle_t handle)
{
	btsrv_le_adv_dev_t *dev = NULL;

	dev = btsrv_le_adv_find_dev(handle);
	if (!dev) {
		BT_LOG_ERR("[BTSRV_LE][ADV] err hdl:%d\n", handle);
		return 0;
	}

	return dev->enable;
}

static bt_status_t btsrv_le_adv_process(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	btsrv_le_adv_handle_t handle = 0;
	uint8_t *buf = (uint8_t *)data;
	bt_status_t ret = BT_STATUS_SUCCESS;

	switch (id) {

		case BTSRV_MSG_ID_LE_ADV_START:
		{
			btsrv_le_adv_start_pararm_t param = {0};
			uint8_t offset = 0;

			BT_ASSERT(buf);
			bt_mem_cpy((uint8_t *)&handle, &buf[offset], sizeof(btsrv_le_adv_handle_t));
			offset += sizeof(btsrv_le_adv_handle_t);
			bt_mem_cpy((uint8_t *)&param, &buf[offset], sizeof(btsrv_le_adv_start_pararm_t));

			ret = btsrv_le_adv_start(handle, &param);
			break;
		}

		case BTSRV_MSG_ID_LE_ADV_STOP:
		{
			BT_ASSERT(buf);
			bt_mem_cpy((uint8_t *)&handle, &buf[0], sizeof(btsrv_le_adv_handle_t));

			ret = btsrv_le_adv_stop(handle);
			break;
		}

		case BTSRV_MSG_ID_LE_ADV_UPDATE_PARAM:
		{
			struct bt_le_adv_param param = {0};
			uint8_t offset = 0;

			BT_ASSERT(buf);
			bt_mem_cpy((uint8_t *)&handle, &buf[offset], sizeof(btsrv_le_adv_handle_t));
			offset += sizeof(btsrv_le_adv_handle_t);
			bt_mem_cpy((uint8_t *)&param, &buf[offset], sizeof(struct bt_le_adv_param));

			ret = btsrv_le_adv_update_param(handle, &param);
			break;
		}

		case BTSRV_MSG_ID_LE_ADV_DELETE:
		{
			BT_ASSERT(buf);
			bt_mem_cpy((uint8_t *)&handle, &buf[0], sizeof(btsrv_le_adv_handle_t));

			ret = btsrv_le_adv_delete(handle);
			break;
		}

		default:
			BT_LOG_ERR("[BTSRV_LE][ADV] cmd err:%d\n", id);
			break;
	}
	return ret;
}

