/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager a2dp profile.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"
#include "btif_hfp.h"
#include <assert.h>


void bt_manager_sco_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param)
{
	switch (event) {
	case BTSRV_HFP_EVT_AUDIO_DATA_IND:
	{
		btsrv_hfp_evt_audio_data_ind_t* data_ind = (btsrv_hfp_evt_audio_data_ind_t*)param;
		int ret = 0;
		static uint8_t print_cnt = 0;

		bt_manager_stream_pool_lock();
		io_stream_t bt_stream = bt_manager_get_stream(STREAM_TYPE_SCO);

		if (!bt_stream) {
			bt_manager_stream_pool_unlock();
			if (print_cnt == 0) {
				SYS_LOG_WRN("stream is null\n");
			}
			print_cnt++;
			break;
		}
#if 0
		if (stream_get_space(bt_stream) < param_size) {
			bt_manager_stream_pool_unlock();
			if (print_cnt == 0) {
				SYS_LOG_WRN("stream is full\n");
			}
			print_cnt++;
			break;
		}
#endif
		ret = stream_write(bt_stream, data_ind->data, data_ind->len);
		if (ret != data_ind->len) {
			SYS_LOG_WRN("stream is full, write %d error %d\n", data_ind->len, ret);
		}
		bt_manager_stream_pool_unlock();
		print_cnt = 0;
		break;
	}
	default:
	break;
	}
}

int bt_manager_hfp_sco_stop(void)
{
	return 0;
}

int bt_manager_hfp_disconnect_sco(uint16_t acl_hdl)
{
	return btif_hfp_audio_disconnect(acl_hdl);
}

int bt_manager_hfp_get_format(void)
{
	uint8_t codec_id = 0;
	bt_manager_dev_info_t* hfp_dev = bt_manager_get_hfp_active_dev();
	if (hfp_dev){
		if (hfp_dev->hfp_codec_id == BTSRV_HFP_CODEC_MASK_CVSD) {
			codec_id = BT_AUDIO_CODEC_CVSD;
		} else if (hfp_dev->hfp_codec_id == BTSRV_HFP_CODEC_MASK_MSBC) {
			codec_id = BT_AUDIO_CODEC_MSBC;
		}else{
			codec_id = BT_AUDIO_CODEC_CVSD;
		}
	}

	if (!codec_id) {
		codec_id = BT_AUDIO_CODEC_CVSD;
	}

	SYS_LOG_INF("codec_id %d\n", codec_id);

	return codec_id;
}

int bt_manager_hfp_get_sample_rate(void)
{
	uint8_t hfp_sample_rate = 0;
	bt_manager_dev_info_t* hfp_dev = bt_manager_get_hfp_active_dev();
	if (hfp_dev){
		hfp_sample_rate = hfp_dev->hfp_sample_rate;
	}

	if (!hfp_sample_rate) {
		hfp_sample_rate = 8;
	}

	SYS_LOG_INF("sample rate %d\n", hfp_sample_rate);
	return hfp_sample_rate;
}

/**add for asqt btcall simulator*/
void bt_manager_sco_set_codec_info(uint16_t handle,uint8_t codec_id, uint8_t sample_rate)
{
	if((!(codec_id == BTSRV_HFP_CODEC_MASK_CVSD && sample_rate == 8))
		&& (!(codec_id == BTSRV_HFP_CODEC_MASK_MSBC && sample_rate == 16))){
		SYS_LOG_INF("codec_id %d sample rate %d\n", codec_id, sample_rate);
		return ;
	}


	struct bt_audio_codec codec;
	codec.handle = handle;
	if (codec_id == BTSRV_HFP_CODEC_MASK_CVSD) {
		codec.format = BT_AUDIO_CODEC_CVSD;
	} else if (codec_id == BTSRV_HFP_CODEC_MASK_MSBC) {
		codec.format = BT_AUDIO_CODEC_MSBC;
	}
	codec.sample_rate = sample_rate;
	codec.dir = BT_AUDIO_DIR_SINK;
	codec.id = BT_AUDIO_ENDPOINT_CALL;

	bt_manager_dev_info_t* hfp_dev = bt_manager_get_hfp_active_dev();
	if (hfp_dev)
	{
		hfp_dev->hfp_codec_id = codec_id;
		hfp_dev->hfp_sample_rate = sample_rate;
	}	
	SYS_LOG_INF("codec_id %d sample rate %d\n", codec_id,codec.sample_rate);

	bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_CODEC, (void*)&codec, sizeof(struct bt_audio_codec));
}



int bt_manager_hfp_sco_init(void)
{
	return 0;
}

