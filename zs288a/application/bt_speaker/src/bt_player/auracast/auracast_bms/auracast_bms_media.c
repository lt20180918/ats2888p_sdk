/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bms.h"
#include "media_mem.h"
#include <ringbuff_stream.h>
#include <acts_ringbuf.h>
#include "soc_dsp.h"
#include <dsp_hal.h>

#define BMS_ANCHOR_OFFSET_US (800)


extern struct dsp_share_cfg_s cis_dsp_share_cfg;

static void bms_set_bt0_share_info(auracast_bms_t *auracast_bms, bool enable)
{
	int numbers = BROADCAST_NUM_OF_BROAD_CHAN;

	memset(&cis_dsp_share_cfg, 0x0, sizeof(cis_dsp_share_cfg));
	cis_dsp_share_cfg.enable = enable;
	cis_dsp_share_cfg.share_type = DSP_PASSTHROUGH_BIS_BROADCAST;
	cis_dsp_share_cfg.num_handles = numbers;

	SYS_LOG_INF("enable %d, num_handles %d", enable, numbers);

	if (enable) {
		SYS_LOG_INF("bis_share_info %p,%p,%p",
		    auracast_bms->bis_share_info.recv_report_buf,
		    auracast_bms->bis_share_info.sendbuf,
		    auracast_bms->bis_share_info.send_report_buf);

		cis_dsp_share_cfg.iso_share_inf.recv_report_buf = (void *)mcu_to_btmcu_address((uint32_t)auracast_bms->bis_share_info.recv_report_buf, 0);
		cis_dsp_share_cfg.iso_share_inf.sendbuf = (void *)mcu_to_btmcu_address((uint32_t)auracast_bms->bis_share_info.sendbuf, 0);
		cis_dsp_share_cfg.iso_share_inf.send_report_buf = (void *)mcu_to_btmcu_address((uint32_t)auracast_bms->bis_share_info.send_report_buf, 0);

		for (int i = 0; i < numbers; i++) {
			cis_dsp_share_cfg.iso_link_cfg[i].iso_handle = auracast_bms->audio_handle[i];
			SYS_LOG_INF("audio_handle[%d] %x", i, auracast_bms->audio_handle[i]);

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



static void bms_set_share_info(auracast_bms_t *auracast_bms, bool enable, bool update)
{
	SYS_LOG_INF("set_share_info_flag:%d, enable %d update%d", auracast_bms->set_share_info_flag, enable, update);

	if (update) {
		if (auracast_bms->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("update\n");
		} else {
			return;
		}
	} else {
		if (auracast_bms->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("already\n");
			return;
		}
	}

	SYS_LOG_INF("enable %d", enable);

	bms_set_bt0_share_info(auracast_bms, enable);

	if (enable)
		auracast_bms->set_share_info_flag = 1;
	else
		auracast_bms->set_share_info_flag = 0;
}

static int bms_create_stream(auracast_bms_t *auracast_bms, struct bt_broadcast_chan_info *info)
{
	int ret = 0;

	if (auracast_bms->stream) {
		return 0;
	}

    int buff_size = media_mem_get_cache_pool_size_ext(OUTPUT_CAPTURE, AURACAST_BMS_STREAM_TYPE,
		NAV_TYPE, info->sdu * info->bn, 4);
    if (buff_size <= 0) {
		goto exit;
	}

    SYS_LOG_INF("buff_size %d", buff_size);
	auracast_bms->stream = ringbuff_stream_create_ext(
		    (char *)media_mem_get_cache_pool(OUTPUT_CAPTURE, AURACAST_BMS_STREAM_TYPE), buff_size);
	if (!auracast_bms->stream) {
		goto exit;
	}

	ret = stream_open(auracast_bms->stream, MODE_OUT);
	if (ret) {
		stream_destroy(auracast_bms->stream);
		auracast_bms->stream = NULL;
		goto exit;
	}


	if (!auracast_bms->send_report_stream) {
		auracast_bms->send_report_stream = ringbuff_stream_create_ext(
		    media_mem_get_cache_pool(ISO_SEND_REPORT_DATA, AURACAST_BMS_STREAM_TYPE),
		    media_mem_get_cache_pool_size(ISO_SEND_REPORT_DATA, AURACAST_BMS_STREAM_TYPE));

		if (!auracast_bms->send_report_stream) {
			goto error_exit;
		}

		ret = stream_open(auracast_bms->send_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(auracast_bms->send_report_stream);
			auracast_bms->send_report_stream = NULL;
			goto error_exit;
		}

		auracast_bms->bis_share_info.send_report_buf = (struct acts_ringbuf *)stream_get_ringbuffer(auracast_bms->send_report_stream);
		auracast_bms->bis_share_info.send_report_buf->cpu_ptr = mcu_to_btmcu_address(auracast_bms->bis_share_info.send_report_buf->cpu_ptr, 0);
	}

	auracast_bms->bis_share_info.sendbuf = (struct acts_ringbuf *)stream_get_ringbuffer(auracast_bms->stream);
	SYS_LOG_INF("bis_share_info sendbuf %p, recv_report_buf %p, send_report_buf %p",
	    auracast_bms->bis_share_info.sendbuf, auracast_bms->bis_share_info.recv_report_buf,
	    auracast_bms->bis_share_info.send_report_buf);
	auracast_bms->bis_share_info.sendbuf->cpu_ptr = mcu_to_btmcu_address(auracast_bms->bis_share_info.sendbuf->cpu_ptr, 0);

exit:
	return 0;

error_exit:
	SYS_LOG_ERR("");
	return -1;
}

static void bms_clear_stream(auracast_bms_t *auracast_bms)
{
	if (auracast_bms->stream) {
		stream_close(auracast_bms->stream);
		stream_destroy(auracast_bms->stream);
		auracast_bms->stream = NULL;
	}

	if (auracast_bms->send_report_stream) {
		stream_close(auracast_bms->send_report_stream);
		stream_destroy(auracast_bms->send_report_stream);
		auracast_bms->send_report_stream = NULL;
	}
}

int auracast_bms_init_capture(void)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();
	media_init_param_t init_param;
	media_capture_param_t capture;
	media_nav_param_t nav_param;
	struct bt_broadcast_chan_info chan_info;
	int ret;
    int32_t hw_group_delay_us;

    //dac group delay 35 samples
    hw_group_delay_us = 35 * 1000 / 48;

	if (!auracast_bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (auracast_bms->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&capture, 0, sizeof(capture));

	init_param.capture = &capture;
	memset(&nav_param, 0, sizeof(nav_param));
	init_param.nav_param = &nav_param;


	for (int i = 0; i < BROADCAST_NUM_OF_BROAD_CHAN; i++) {
		ret = bt_manager_broadcast_stream_info(&auracast_bms->broad_chan[i], &chan_info);
		if (ret) {
			return ret;
		}

		auracast_bms->audio_handle[i] = chan_info.audio_handle;
		nav_param.audio_handle[i] = auracast_bms->audio_handle[i];
		SYS_LOG_INF("format: %d, sample: %d, channels: %d, kbps: %d, duration: %d, handle: %u, sync_delay: %u, delay: %u\n",
		    chan_info.format, chan_info.sample, chan_info.channels,
		    chan_info.kbps, chan_info.duration, chan_info.audio_handle,
		    chan_info.sync_delay, chan_info.presentation_delay);
	}

	ret = bms_create_stream(auracast_bms, &chan_info);
	if (ret < 0) {
		return ret;
	}

	init_param.type = MEDIA_SRV_TYPE_CAPTURE;
	init_param.stream_type = AURACAST_BMS_STREAM_TYPE;
	init_param.dumpable = 1;

	// TODO: broadcast_source no need to get chan_info???
	capture.format = NAV_TYPE;  // audio_codec_type_2_media_type(chan_info.format);
	capture.sample_rate_input = 48; // chan_info.sample;
	capture.sample_rate_output = 48;    // chan_info.sample;
	capture.sample_bits = 32; //32;
	capture.channels_input = 2; // chan_info.channels;
	capture.channels_output = 2;    // chan_info.channels;
	capture.bit_rate = BROADCAST_KBPS;  // chan_info.kbps;
	capture.frame_size = 48 * BROADCAST_SDU_INTERVAL / 1000;
	capture.input_stream = NULL; //auracast_bms->input_stream;
	capture.output_stream = auracast_bms->stream;


	nav_param.sdu = BROADCAST_SDU;
	nav_param.sdu_interval = BROADCAST_SDU_INTERVAL;
	nav_param.bitrate = BROADCAST_KBPS;
	nav_param.sync_delay = chan_info.sync_delay;
	nav_param.presentation_delay = chan_info.presentation_delay - hw_group_delay_us;
	nav_param.instance_num = BROADCAST_NUM_OF_BROAD_CHAN;
	nav_param.frames_per_pkt = BROADCAST_ISO_INTERVAL * 1250 / BROADCAST_SDU_INTERVAL;
	nav_param.channels_per_instance = BROADCAST_CH;
	nav_param.send_pkt_size = nav_param.sdu * nav_param.frames_per_pkt + 8;
	nav_param.protocol_type = 1;
	nav_param.recv_report_rb = auracast_bms->bis_share_info.recv_report_buf;
	nav_param.send_report_rb = auracast_bms->bis_share_info.send_report_buf;
    if(AURACAST_BMS_STREAM_TYPE == AUDIO_STREAM_AURACAST_MIC) {
    	nav_param.stream_type = 1;
    } else {
        nav_param.stream_type = 0;
    }

	auracast_bms->capture_player = media_player_open(&init_param);
	if (!auracast_bms->capture_player) {
		goto exit;
	}

	SYS_LOG_INF("%p\n", auracast_bms->capture_player);

	bt_manager_set_big_tws_timer(0, 1, 1, 0);
    if(AURACAST_BMS_STREAM_TYPE == AUDIO_STREAM_AURACAST_MIC) {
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
	bms_clear_stream(auracast_bms);
	SYS_LOG_ERR("open failed\n");
	return -EINVAL;
}

int auracast_bms_start_capture(void)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();

	if (!auracast_bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!auracast_bms->capture_player) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	if (auracast_bms->capture_player_run) {
		SYS_LOG_INF("already\n");
		return -EINVAL;
	}

	media_player_play(auracast_bms->capture_player);

//      media_player_t *karaoke = media_player_get_current_karaoke_player();
//      media_player_play(karaoke);

	/*
	 * NOTE: sleep for resample page miss, capture/playback are
	 * shared, so only need to sleep once.
	 */
	if (!auracast_bms->capture_player_load) {
		//os_sleep(10);
	}
	auracast_bms->capture_player_load = 1;

	bms_set_share_info(auracast_bms, true, false);

	auracast_bms->capture_player_run = 1;


	SYS_LOG_INF("%p\n", auracast_bms->capture_player);

	return 0;
}

int auracast_bms_stop_capture(void)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();

	if (!auracast_bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!auracast_bms->capture_player || !auracast_bms->capture_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	bms_set_share_info(auracast_bms, false, false);

	if (auracast_bms->capture_player_load) {
		media_player_stop(auracast_bms->capture_player);
	}

	if (auracast_bms->stream) {
		stream_close(auracast_bms->stream);
	}

	if (auracast_bms->input_stream) {
		stream_close(auracast_bms->input_stream);
	}

	auracast_bms->capture_player_run = 0;

	SYS_LOG_INF("%p\n", auracast_bms->capture_player);

	return 0;
}

int auracast_bms_exit_capture(void)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();

	if (!auracast_bms) {
		SYS_LOG_ERR("not init\n");
		return -EFAULT;
	}

	if (!auracast_bms->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	bms_set_share_info(auracast_bms, false, false);
	media_player_close(auracast_bms->capture_player);

	if (auracast_bms->stream) {
		stream_destroy(auracast_bms->stream);
		auracast_bms->stream = NULL;
	}

	if (auracast_bms->input_stream) {
		stream_destroy(auracast_bms->input_stream);
		auracast_bms->input_stream = NULL;
	}
	if (auracast_bms->recv_report_stream) {
		stream_destroy(auracast_bms->recv_report_stream);
		auracast_bms->recv_report_stream = NULL;
	}
	if (auracast_bms->send_report_stream) {
		stream_destroy(auracast_bms->send_report_stream);
		auracast_bms->send_report_stream = NULL;
	}

	SYS_LOG_INF("%p\n", auracast_bms->capture_player);

	auracast_bms->capture_player = NULL;
	auracast_bms->capture_player_load = 0;
	auracast_bms->capture_player_run = 0;

	return 0;
}

