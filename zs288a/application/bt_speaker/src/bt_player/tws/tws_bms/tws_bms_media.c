/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt music media.
 */

#include "tws_bms.h"
#include "media_mem.h"
#include "live.h"
#include <ringbuff_stream.h>
#include <dsp_hal.h>

static bms_t *p_bms = NULL;

#define BMS_ANCHOR_OFFSET_US (800)

#define DEFAULT_CONTEXTS	(BT_AUDIO_CONTEXT_UNSPECIFIED | \
				BT_AUDIO_CONTEXT_MEDIA)


extern struct dsp_share_cfg_s cis_dsp_share_cfg;

static struct bt_broadcast_qos source_qos = {
	.packing = TWS_BROADCAST_PACKING,
	.framing = BT_AUDIO_UNFRAMED,
	.phy = BT_AUDIO_PHY_2M,
	.rtn = 2,
	.max_sdu = TWS_BROADCAST_SDU,
	/* max_transport_latency, unit: ms */
	.latency = TWS_BROADCAST_LAT,
	/* sdu_interval, unit: us */
	.interval = TWS_BROADCAST_SDU_INTERVAL,
	/* presentation_delay, unit: us */
	.delay = BCST_QOS_DELAY,
	/* processing_time, unit: us */
	.processing = 7000,
};


bms_t *bms_get_info(void)
{
	return p_bms;
}

int tws_bms_source_inited(void)
{
	return p_bms == NULL ? 0 : 1;
}

int bms_source_init(void)
{
	struct bt_manager_bms_create_param param = {0};
	struct bt_broadcast_source_big_param big_param;
	struct bt_broadcast_subgroup_2 subgroup = { 0 };
	int ret;

	if (p_bms) {
		return 0;
	}

	p_bms = app_mem_malloc(sizeof(bms_t));
	if (!p_bms) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}

	memset(p_bms, 0, sizeof(bms_t));

	p_bms->qos = &source_qos;
#if (TWS_BROADCAST_NUM_BIS == 2)
	subgroup.num_bis = 2;
#else
	subgroup.num_bis = 1;
#endif
	subgroup.format = BT_AUDIO_CODEC_LC3;
	subgroup.frame_duration = TWS_BROADCAST_DURATION;
	subgroup.blocks = 1;
	subgroup.sample_rate = 48;
	subgroup.octets = TWS_BROADCAST_OCTETS;
#if (TWS_BROADCAST_NUM_BIS != 2)
#if (TWS_BROADCAST_CH == 2)
	subgroup.locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
#else
	subgroup.locations = BT_AUDIO_LOCATIONS_FL;
#endif
#endif
	subgroup.language = BT_LANGUAGE_UNKNOWN;
	subgroup.contexts = DEFAULT_CONTEXTS;
	
#if (TWS_BROADCAST_NUM_BIS == 2)
	subgroup.bis[0].locations = BT_AUDIO_LOCATIONS_FL;
	subgroup.bis[1].locations = BT_AUDIO_LOCATIONS_FR;
#endif

	big_param.iso_interval = TWS_BROADCAST_ISO_INTERVAL;
	big_param.max_pdu = TWS_BROADCAST_PDU;
	big_param.nse = TWS_BROADCAST_NSE;
	big_param.bn = TWS_BROADCAST_BN;
	big_param.irc = TWS_BROADCAST_IRC;
	big_param.pto = TWS_BROADCAST_PTO;


#if ENABLE_ENCRYPTION
	param.encryption = true;
	param.broadcast_code[0] = 0x55;
	param.broadcast_code[1] = 0xaa;
	memcpy(p_bms->broadcast_code, param.broadcast_code, 16);
#endif

	param.broadcast_id = broadcast_get_broadcast_id();
	if (param.broadcast_id == INVALID_BROADCAST_ID) {
		SYS_LOG_ERR("get broadcast failed\n");
		return -EINVAL;
	}
	param.local_name = broadcast_get_local_name();
	param.broadcast_name = broadcast_get_tws_broadcast_name();
	param.qos = p_bms->qos;
	param.num_subgroups = 1;
	param.subgroup = &subgroup;
	param.big_param = &big_param;
	param.periodic_adv_interval = TWS_PA_INTERVAL;

	ret = bt_manager_bms_create(&param);
	if (ret < 0) {
		SYS_LOG_ERR("failed");
		return ret;
	}

	p_bms->broadcast_retransmit_number = TWS_BROADCAST_TRANSMIT_NUMBER;

	SYS_LOG_INF("bms_source_init OK");

	live_enter_tws_mode();

	return 0;
}

int bms_source_exit(void)
{
	if (!p_bms) {
		return -1;
	}
		
	bms_stop_capture();
	bms_exit_capture();
		
	bt_manager_bms_disable(p_bms->broad_chan[0].handle);
	bt_manager_bms_release(p_bms->broad_chan[0].handle);

	app_mem_free(p_bms);
	p_bms = NULL;
	SYS_LOG_INF("bms_source_exit OK");

	live_exit_tws_mode();

	return 0;
}

static void bms_set_bt0_share_info(bms_t *bms, bool enable)
{
	int numbers = TWS_NUM_OF_BROAD_CHAN;

	memset(&cis_dsp_share_cfg, 0x0, sizeof(cis_dsp_share_cfg));
	cis_dsp_share_cfg.enable = enable;
	cis_dsp_share_cfg.share_type = DSP_PASSTHROUGH_BIS_BROADCAST;
	cis_dsp_share_cfg.num_handles = numbers;

	SYS_LOG_INF("enable %d, num_handles %d", enable,numbers);
	
	if (enable) {
		SYS_LOG_INF("bis_share_info %p,%p,%p", 
            bms->bis_share_info.recv_report_buf,
            bms->bis_share_info.sendbuf,
			bms->bis_share_info.send_report_buf);
	
		cis_dsp_share_cfg.iso_share_inf.recv_report_buf = (void *)mcu_to_btmcu_address((uint32_t)bms->bis_share_info.recv_report_buf, 0);
		cis_dsp_share_cfg.iso_share_inf.sendbuf = (void *)mcu_to_btmcu_address((uint32_t)bms->bis_share_info.sendbuf, 0);
		cis_dsp_share_cfg.iso_share_inf.send_report_buf = (void *)mcu_to_btmcu_address((uint32_t)bms->bis_share_info.send_report_buf, 0);

        for(int i=0; i< numbers; i++) {
            cis_dsp_share_cfg.iso_link_cfg[i].iso_handle = bms->audio_handle[i];
			SYS_LOG_INF("audio_handle[%d] %x", i, bms->audio_handle[i]);
			
    		cis_dsp_share_cfg.iso_link_cfg[i].recv_rpt_size = 32;
    		cis_dsp_share_cfg.iso_link_cfg[i].send_rpt_size = 32;

    		cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_intr_enable = 0;
    		cis_dsp_share_cfg.iso_link_cfg[i].send_rpt_intr_enable = 0;
    		
    		cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_bypass = 0;
    		cis_dsp_share_cfg.iso_link_cfg[i].send_pkt_bypass = 0;

    		cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_rpt_enable = 0;
    		cis_dsp_share_cfg.iso_link_cfg[i].send_pkt_rpt_enable = 0;

        }

        cis_dsp_share_cfg.iso_link_cfg[1].send_rpt_intr_enable = 0;
        cis_dsp_share_cfg.iso_link_cfg[1].send_pkt_rpt_enable = 0;

		SYS_LOG_INF("flag:%d,%d,%d,%d\n", 
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_intr_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_rpt_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_rpt_enable);
	}

	bt_manager_set_media_share_info(0, (uint8_t *)&cis_dsp_share_cfg, sizeof(cis_dsp_share_cfg));

}


static void bms_set_share_info(bms_t *bms, bool enable, bool update)
{
	SYS_LOG_INF("set_share_info_flag:%d, enable %d update%d", bms->set_share_info_flag, enable,update);

	if (update) {
		if (bms->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("update\n");
		} else {		
			return;
		}
	} else {
		if (bms->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("already\n");
			return;
		}
	}

	SYS_LOG_INF("enable %d", enable);

	bms_set_bt0_share_info(bms, enable);

	if (enable)
		bms->set_share_info_flag = 1;
	else
		bms->set_share_info_flag = 0;
}

static int bms_create_stream(struct bt_broadcast_chan_info *info)
{
	int ret = 0;
	bms_t *bms = bms_get_info();

	if (bms->stream) {
		return 0;
	}

    int buff_size = media_mem_get_cache_pool_size_ext(OUTPUT_CAPTURE, BMS_STREAM_TYPE,
		NAV_TYPE, info->sdu * info->bn, 4);
    if (buff_size <= 0) {
		goto exit;
	}

    SYS_LOG_INF("buff_size %d", buff_size);
	bms->stream = ringbuff_stream_create_ext((char *)media_mem_get_cache_pool(OUTPUT_CAPTURE, BMS_STREAM_TYPE), buff_size);
	if (!bms->stream) {
		goto exit;
	}

	ret = stream_open(bms->stream, MODE_OUT);
	if (ret) {
		stream_destroy(bms->stream);
		bms->stream = NULL;
		goto exit;
	}

	if (!bms->send_report_stream) {
		bms->send_report_stream = ringbuff_stream_create_ext(
		    media_mem_get_cache_pool(ISO_SEND_REPORT_DATA, BMS_STREAM_TYPE),
		    media_mem_get_cache_pool_size(ISO_SEND_REPORT_DATA, BMS_STREAM_TYPE));

		if (!bms->send_report_stream) {
			goto error_exit;
		}

		ret = stream_open(bms->send_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(bms->send_report_stream);
			bms->send_report_stream = NULL;
			goto error_exit;
		}

		bms->bis_share_info.send_report_buf = (struct acts_ringbuf *)stream_get_ringbuffer(bms->send_report_stream);
		bms->bis_share_info.send_report_buf->cpu_ptr = mcu_to_btmcu_address(bms->bis_share_info.send_report_buf->cpu_ptr, 0);
	}

	bms->bis_share_info.sendbuf = (struct acts_ringbuf *)stream_get_ringbuffer(bms->stream);
	SYS_LOG_INF("bis_share_info sendbuf %p, recv_report_buf %p, send_report_buf %p",
	    bms->bis_share_info.sendbuf, bms->bis_share_info.recv_report_buf,
	    bms->bis_share_info.send_report_buf);
	bms->bis_share_info.sendbuf->cpu_ptr = mcu_to_btmcu_address(bms->bis_share_info.sendbuf->cpu_ptr, 0);

exit:
	return 0;

error_exit:
	SYS_LOG_ERR("");
	return -1;
}

static void bms_clear_stream(void)
{
	bms_t *bms = bms_get_info();
	if (bms->stream) {
		stream_close(bms->stream);
		stream_destroy(bms->stream);
		bms->stream = NULL;
	}

	if (bms->send_report_stream) {
		stream_close(bms->send_report_stream);
		stream_destroy(bms->send_report_stream);
		bms->send_report_stream = NULL;
	}
}

int bms_init_capture(void)
{
	bms_t *bms = bms_get_info();
	media_init_param_t init_param;
	media_capture_param_t capture;
	media_nav_param_t nav_param;
	struct bt_broadcast_chan_info chan_info;
	int ret;
    int32_t hw_group_delay_us;

    //dac group delay 35 samples
    hw_group_delay_us = 35 * 1000 / 48;

	if (!bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (bms->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&capture, 0, sizeof(capture));
	init_param.capture = &capture;
	memset(&nav_param, 0, sizeof(nav_param));
	init_param.nav_param = &nav_param;


	for (int i = 0; i < TWS_NUM_OF_BROAD_CHAN; i++) {
		ret = bt_manager_broadcast_stream_info(&bms->broad_chan[i], &chan_info);
		if (ret) {
			return ret;
		}

		bms->audio_handle[i] = chan_info.audio_handle;
		nav_param.audio_handle[i] = bms->audio_handle[i];
        SYS_LOG_INF("format: %d, sample: %d, channels: %d, kbps: %d, duration: %d, handle: %u, sync delay: %u, delay: %u\n",
		    chan_info.format, chan_info.sample, chan_info.channels,
		    chan_info.kbps, chan_info.duration, chan_info.audio_handle,
		    chan_info.sync_delay, chan_info.presentation_delay);
	}

	ret = bms_create_stream(&chan_info);
	if (ret < 0) {
		return ret;
	}

	init_param.type = MEDIA_SRV_TYPE_CAPTURE;
	init_param.stream_type = BMS_STREAM_TYPE;
	init_param.dumpable = 1;

	// TODO: broadcast_source no need to get chan_info???
	capture.format = NAV_TYPE;  // audio_codec_type_2_media_type(chan_info.format);
	capture.sample_rate_input = 48; // chan_info.sample;
	capture.sample_rate_output = 48;    // chan_info.sample;
	capture.sample_bits = 32; //32;
	capture.bit_rate = TWS_BROADCAST_KBPS;  // chan_info.kbps;
	capture.frame_size = 48 * TWS_BROADCAST_SDU_INTERVAL / 1000;
	capture.input_stream = NULL; //soundbar->input_stream;
	capture.output_stream = bms->stream;

	nav_param.sdu = TWS_BROADCAST_SDU;
	nav_param.sdu_interval = TWS_BROADCAST_SDU_INTERVAL;
	nav_param.bitrate = TWS_BROADCAST_KBPS;
	nav_param.sync_delay = chan_info.sync_delay;
	nav_param.presentation_delay = chan_info.presentation_delay - hw_group_delay_us;
	nav_param.instance_num = TWS_NUM_OF_BROAD_CHAN;
	nav_param.frames_per_pkt = TWS_BROADCAST_ISO_INTERVAL * 1250 / TWS_BROADCAST_SDU_INTERVAL;
	nav_param.channels_per_instance = TWS_BROADCAST_CH;
	nav_param.send_pkt_size = nav_param.sdu * nav_param.frames_per_pkt + 8;
	nav_param.protocol_type = 1;
	nav_param.recv_report_rb = bms->bis_share_info.recv_report_buf;
	nav_param.send_report_rb = bms->bis_share_info.send_report_buf;
    if(BMS_STREAM_TYPE == AUDIO_STREAM_TWS_MIC) {
    	nav_param.stream_type = 1;
    } else {
        nav_param.stream_type = 0;
    }

    capture.channels_input = nav_param.channels_per_instance * nav_param.instance_num; // chan_info.channels;
	capture.channels_output = capture.channels_input;    // chan_info.channels;

	bms->capture_player = media_player_open(&init_param);
	if (!bms->capture_player) {
		goto exit;
	}

	SYS_LOG_INF("%p\n", bms->capture_player);

    bt_manager_set_big_tws_timer(0, 1, 1, 0);
    if(BMS_STREAM_TYPE == AUDIO_STREAM_TWS_MIC) {
    	bt_manager_set_big_tws_timer(0, 1, 0, BMS_ANCHOR_OFFSET_US);
    } else {
        int32_t anchor_offset_us = chan_info.sync_delay + chan_info.presentation_delay - hw_group_delay_us;
    	bt_manager_set_big_tws_timer(0, 1, 0, anchor_offset_us);

        anchor_offset_us -= nav_param.sdu_interval * nav_param.frames_per_pkt;
        if(anchor_offset_us < 200) {
            SYS_LOG_ERR("pd maybe no support, %d\n", anchor_offset_us);
        }
    }

	return 0;

exit:
	bms_clear_stream();
	SYS_LOG_ERR("open failed\n");
	return -EINVAL;
}


int bms_start_capture(void)
{
	bms_t *bms = bms_get_info();

	if (!bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!bms->capture_player) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	if (bms->capture_player_run) {
		SYS_LOG_INF("already\n");
		return -EINVAL;
	}

	media_player_play(bms->capture_player);
	/*
	 * NOTE: sleep for resample page miss, capture/playback are
	 * shared, so only need to sleep once.
	 */
	if (!bms->capture_player_load) {
		//os_sleep(10);
	}
	bms->capture_player_load = 1;

	bms_set_share_info(bms, true, false);

	bms->capture_player_run = 1;

	SYS_LOG_INF("%p\n", bms->capture_player_run);

	return 0;
}

int bms_stop_capture(void)
{
	bms_t *bms = bms_get_info();

	if (!bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!bms->capture_player || !bms->capture_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	bms_set_share_info(bms, false, false);

	if (bms->capture_player_load) {
		media_player_stop(bms->capture_player);
	}

	if (bms->stream) {
		stream_close(bms->stream);
	}

	if (bms->input_stream) {
		stream_close(bms->input_stream);
	}

	bms->capture_player_run = 0;

	SYS_LOG_INF("%p\n", bms->capture_player);

	return 0;
}

int bms_exit_capture(void)
{
	bms_t *bms = bms_get_info();

	if (!bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!bms->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	bms_set_share_info(bms, false, false);
	media_player_close(bms->capture_player);

	if (bms->stream) {
		stream_destroy(bms->stream);
		bms->stream = NULL;
	}

	if (bms->input_stream) {
		stream_destroy(bms->input_stream);
		bms->input_stream = NULL;
	}
	if (bms->recv_report_stream) {
		stream_destroy(bms->recv_report_stream);
		bms->recv_report_stream = NULL;
	}
	if (bms->send_report_stream) {
		stream_destroy(bms->send_report_stream);
		bms->send_report_stream = NULL;
	}

	SYS_LOG_INF("%p\n", bms->capture_player);

	bms->capture_player = NULL;
	bms->capture_player_load = 0;
	bms->capture_player_run = 0;

	return 0;
}

