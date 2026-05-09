
/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tws_bms.h"


/* find the existed broad chan */
static struct bt_broadcast_chan *find_broad_chan(uint32_t handle, uint8_t id)
{
	bms_t *bms = bms_get_info();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < TWS_NUM_OF_BROAD_CHAN; i++) {
		chan = &bms->broad_chan[i];
		if (chan->handle == handle && chan->id == id) {
			return chan;
		}
	}
	return NULL;
}

/* find a new broad chan */
static struct bt_broadcast_chan *new_broad_chan(uint32_t handle, uint8_t id)
{
	bms_t *bms = bms_get_info();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < TWS_NUM_OF_BROAD_CHAN; i++) {
		chan = &bms->broad_chan[i];
		if (chan->handle == 0 && chan->id == 0) {
			return chan;
		}
	}
	return NULL;
}


int bms_handle_source_config(struct bt_braodcast_configured *rep)
{
	bms_t *bms = bms_get_info();
	struct bt_broadcast_chan *chan;
	uint8_t vnd_buf[20] = {0};
	uint8_t type = 0;

	SYS_LOG_INF("h:0x%x id:%d\n", rep->handle, rep->id);

	chan = find_broad_chan(rep->handle, rep->id);
	if (!chan) {
		chan = new_broad_chan(rep->handle, rep->id);
		if (!chan) {
			SYS_LOG_ERR("no broad chan handle: %d, id: %d\n",
				    rep->handle, rep->id);
			return -EINVAL;
		}
		bms->num_of_broad_chan++;
	}


	chan->handle = rep->handle;
	chan->id = rep->id;

	vnd_buf[0] = VS_ID & 0xFF;
	vnd_buf[1] = VS_ID >> 8;
	memcpy(&vnd_buf[2], bms->broadcast_code, 16);
	vnd_buf[18] = SERIVCE_UUID & 0xFF;
	vnd_buf[19] = SERIVCE_UUID >> 8;

#if !VS_COMPANY_ID
	type = BT_DATA_SVC_DATA16;
#endif

	SYS_LOG_INF("type: %d\n", type);

	if (bms->num_of_broad_chan == 1) {
		bt_manager_bms_vnd_ext_adv_send(chan->handle, vnd_buf,
						sizeof(vnd_buf), type);
		bms->chan = chan;
	}


	SYS_LOG_INF("num_of_broad_chan:%d, %d", bms->num_of_broad_chan, TWS_NUM_OF_BROAD_CHAN);
	if (TWS_NUM_OF_BROAD_CHAN == bms->num_of_broad_chan){
		bt_manager_bms_enable(bms->broad_chan[0].handle);
	}
	return 0;
}

int bms_handle_source_enable(struct bt_broadcast_report *rep)
{
	bms_t *bms = bms_get_info();
	struct bt_broadcast_chan *chan;

	if (NULL == bms) {
		return -1;
	}

	SYS_LOG_INF("handle 0x%x, id %d\n", rep->handle, rep->id);

	if (NULL == bms->chan) {
		SYS_LOG_INF("no chan.");
		return -2;
	}

	chan = find_broad_chan(rep->handle, rep->id);
	if (!chan) {
		SYS_LOG_INF("unfound this chan.");
		return -3;
	}

	if (TWS_NUM_OF_BROAD_CHAN != bms->num_of_broad_chan){
		SYS_LOG_INF("Skip this chan,still all chan enable.");
		return -4;
	}

	bms_init_capture();
	bms_start_capture();

	bms->broadcast_source_enabled = 1;

	return 0;
}

int bms_handle_source_disable(struct bt_broadcast_report *rep)
{
	bms_t *bms = bms_get_info();

	if (!bms) {
		return -1;
	}

	bms_stop_capture();
	bms_exit_capture();

	bms->broadcast_source_enabled = 0;
	bms->tx_start = 0;
	bms->tx_sync_start = 0;

	return 0;
}

int bms_handle_source_release(struct bt_broadcast_report *rep)
{
	bms_t *bms = bms_get_info();

	if (NULL == bms) {
		return -1;
	}

	bms->chan = NULL;

	return 0;
}


int bms_handle_volume_value(struct bt_volume_report *rep)
{
	SYS_LOG_INF("%d\n", rep->value);

	return 0;
}

