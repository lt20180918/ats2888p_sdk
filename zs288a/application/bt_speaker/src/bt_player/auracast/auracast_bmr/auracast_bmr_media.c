/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bmr.h"
#include "media_mem.h"
#include <ringbuff_stream.h>
#include <acts_ringbuf.h>
#include <dsp_hal.h>

#define BMR_ANCHOR_OFFSET_US (800)

extern struct dsp_share_cfg_s cis_dsp_share_cfg;


static void _bmr_call_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	SYS_LOG_INF("event %d\n", event);
	switch (event) {
	case PLAYBACK_EVENT_STOP_ERROR:
		//send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);
		break;
	default:
		break;
	}
}

static void bmr_set_bt0_share_info(bool enable)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan_info chan_info;

	int numbers = bmr->num_of_broad_chan; 

	memset(&cis_dsp_share_cfg, 0x0, sizeof(cis_dsp_share_cfg));
	cis_dsp_share_cfg.enable = enable;
	cis_dsp_share_cfg.share_type = DSP_PASSTHROUGH_BIS_SYNC;
	cis_dsp_share_cfg.num_handles = numbers;
	if (enable) {

		if (bt_manager_broadcast_stream_info(&bmr->broad_chan[0], &chan_info) != 0){
			SYS_LOG_ERR("bmr_set_bt0_share_info ERR ");
		}
	
		int recv_pkt_size = chan_info.bn * chan_info.sdu + 8;
	
		SYS_LOG_INF("bis_share_info %p,%p,%p,%p, recv_pkt_size %d", 
			bmr->bis_share_info.recvbuf, 
			bmr->bis_share_info.recv_report_buf,
			bmr->bis_share_info.sendbuf,
			bmr->bis_share_info.send_report_buf,
			recv_pkt_size);

		cis_dsp_share_cfg.iso_share_inf.recvbuf = (void *)mcu_to_btmcu_address((uint32_t)bmr->bis_share_info.recvbuf, 0);
		cis_dsp_share_cfg.iso_share_inf.recv_report_buf = (void *)mcu_to_btmcu_address((uint32_t)bmr->bis_share_info.recv_report_buf, 0);
		cis_dsp_share_cfg.iso_share_inf.sendbuf = (void *)mcu_to_btmcu_address((uint32_t)bmr->bis_share_info.sendbuf, 0);
		cis_dsp_share_cfg.iso_share_inf.send_report_buf = (void *)mcu_to_btmcu_address((uint32_t)bmr->bis_share_info.send_report_buf, 0);

		for (int i = 0; i < numbers; i++) {
			cis_dsp_share_cfg.iso_link_cfg[i].iso_handle = bmr->sink_audio_handle[i];
			cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_size = recv_pkt_size;

			cis_dsp_share_cfg.iso_link_cfg[i].recv_rpt_size = 32;
			cis_dsp_share_cfg.iso_link_cfg[i].send_rpt_size = 32;

			cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_intr_enable = 1;
			cis_dsp_share_cfg.iso_link_cfg[i].send_rpt_intr_enable = 0;

			cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_bypass = 0;
			cis_dsp_share_cfg.iso_link_cfg[i].send_pkt_bypass = 0;

			cis_dsp_share_cfg.iso_link_cfg[i].recv_pkt_rpt_enable = 1;
			cis_dsp_share_cfg.iso_link_cfg[i].send_pkt_rpt_enable = 0;

		}

		//cis_dsp_share_cfg.iso_link_cfg[1].recv_pkt_intr_enable = 0;
		//cis_dsp_share_cfg.iso_link_cfg[1].recv_pkt_rpt_enable = 0;

		SYS_LOG_INF("flag:%d,%d,%d,%d\n",
		    cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable,
		    cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_intr_enable,
		    cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_rpt_enable,
		    cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_rpt_enable);

		SYS_LOG_INF("recv_pkt_size:%d\n", 
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_size);

			

	}

	bt_manager_set_media_share_info(0, (uint8_t *)&cis_dsp_share_cfg, sizeof(cis_dsp_share_cfg));

}





static void bmr_set_share_info(bool enable, bool update)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();

	SYS_LOG_INF("set_share_info_flag:%d, enable %d update%d", bmr->set_share_info_flag, enable, update);

	if (update) {
		if (bmr->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("update\n");
		} else {
			return;
		}
	} else {
		if (bmr->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("already\n");
			return;
		}
	}

	SYS_LOG_INF("enable %d", enable);

	bmr_set_bt0_share_info(enable);

	if (enable)
		bmr->set_share_info_flag = 1;
	else
		bmr->set_share_info_flag = 0;
}

static io_stream_t bmr_create_playback_stream(struct auracast_bmr_app_t *bmr, struct bt_broadcast_chan_info *info)
{
	int ret = 0;

	int buff_size = media_mem_get_cache_pool_size_ext(INPUT_PLAYBACK, AURACAST_BMR_STREAM_TYPE,
		NAV_TYPE, info->sdu * info->bn, 4);
    if (buff_size <= 0) {
		goto exit;
	}

	SYS_LOG_INF("buff_size %d", buff_size);
	bmr->stream = ringbuff_stream_create_ext(
	    (char *)media_mem_get_cache_pool(INPUT_PLAYBACK, AURACAST_BMR_STREAM_TYPE),
	    buff_size);

	if (!bmr->stream) {
		goto exit;
	}

	ret = stream_open(bmr->stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
	if (ret) {
		stream_destroy(bmr->stream);
		bmr->stream = NULL;
	}

	if (!bmr->recv_report_stream) {
		bmr->recv_report_stream = ringbuff_stream_create_ext(
		    media_mem_get_cache_pool(ISO_RECV_REPORT_DATA, AURACAST_BMR_STREAM_TYPE),
		    media_mem_get_cache_pool_size(ISO_RECV_REPORT_DATA, AURACAST_BMR_STREAM_TYPE));

		if (!bmr->recv_report_stream) {
			goto error_exit;
		}

		ret = stream_open(bmr->recv_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(bmr->recv_report_stream);
			bmr->recv_report_stream = NULL;
			goto error_exit;
		}

		bmr->bis_share_info.recv_report_buf = (struct acts_ringbuf *)stream_get_ringbuffer(bmr->recv_report_stream);
		bmr->bis_share_info.recv_report_buf->cpu_ptr = mcu_to_btmcu_address(bmr->bis_share_info.recv_report_buf->cpu_ptr, 0);
	}

	if (!bmr->send_report_stream) {
		bmr->send_report_stream = ringbuff_stream_create_ext(
		    media_mem_get_cache_pool(ISO_SEND_REPORT_DATA, AURACAST_BMR_STREAM_TYPE),
		    media_mem_get_cache_pool_size(ISO_SEND_REPORT_DATA, AURACAST_BMR_STREAM_TYPE));

		if (!bmr->send_report_stream) {
			goto error_exit;
		}

		ret = stream_open(bmr->send_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(bmr->send_report_stream);
			bmr->send_report_stream = NULL;
			goto error_exit;
		}

		bmr->bis_share_info.send_report_buf = (struct acts_ringbuf *)stream_get_ringbuffer(bmr->send_report_stream);
		bmr->bis_share_info.send_report_buf->cpu_ptr = mcu_to_btmcu_address(bmr->bis_share_info.send_report_buf->cpu_ptr, 0);
	}

	bmr->bis_share_info.recvbuf = (struct acts_ringbuf *) stream_get_ringbuffer(bmr->stream);
	SYS_LOG_INF("bis_share_info recvbuf %p, recv_report_buf %p, send_report_buf %p", 
			bmr->bis_share_info.recvbuf, bmr->bis_share_info.recv_report_buf, 
			bmr->bis_share_info.send_report_buf);

			SYS_LOG_INF("bmr->bis_share_info.recvbuf->size %d", 
					bmr->bis_share_info.recvbuf->size);

			
	bmr->bis_share_info.recvbuf->cpu_ptr = mcu_to_btmcu_address(bmr->bis_share_info.recvbuf->cpu_ptr, 0);

exit:
	SYS_LOG_INF("%p, sdu %d", bmr->stream, info->sdu);
	return bmr->stream;

error_exit:
	SYS_LOG_ERR("");
	return NULL;
}

//
static void bmr_clear_playback_stream(struct auracast_bmr_app_t *bmr)
{
	if (bmr->stream) {
		stream_close(bmr->stream);
		stream_destroy(bmr->stream);
		bmr->stream = NULL;
	}

	if (bmr->recv_report_stream) {
		stream_close(bmr->recv_report_stream);
		stream_destroy(bmr->recv_report_stream);
		bmr->recv_report_stream = NULL;
	}

	if (bmr->send_report_stream) {
		stream_close(bmr->send_report_stream);
		stream_destroy(bmr->send_report_stream);
		bmr->send_report_stream = NULL;
	}
}

int auracast_bmr_init_playback(void)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan_info chan_info;
	io_stream_t input_stream = NULL;
	media_init_param_t init_param;
	media_nav_param_t nav_param;
	media_playback_param_t playback;
	int ret;
	int threshold_us, codec_time_us;
    int32_t hw_group_delay_us;

    //dac group delay 35 samples
    hw_group_delay_us = 35 * 1000 / 48;

	if (!bmr) {
		SYS_LOG_INF("exit\n");
		return -EALREADY;
	}
	if (bmr->player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&playback, 0, sizeof(playback));
	init_param.playback = &playback;
	memset(&nav_param, 0, sizeof(nav_param));
	init_param.nav_param = &nav_param;


	for (int i = 0; i < bmr->num_of_broad_chan; i++) {
		ret = bt_manager_broadcast_stream_info(&bmr->broad_chan[i], &chan_info);
		if (ret) {
			return ret;
		}

		bmr->sink_audio_handle[i] = chan_info.audio_handle;
		nav_param.audio_handle[i] = bmr->sink_audio_handle[i];
    	printk("bis chan_info:%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u\n", 
    		chan_info.format,chan_info.channels,
    		chan_info.sample,chan_info.interval,
    		chan_info.kbps,chan_info.sdu,chan_info.locations,chan_info.audio_handle,
    		chan_info.bn, chan_info.presentation_delay, chan_info.sync_delay);
    }

	input_stream = bmr_create_playback_stream(bmr, &chan_info);
	if (!input_stream) {
		goto err_exit;
	}

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AURACAST_BMR_STREAM_TYPE;
	init_param.effect_type = bmr->effect_type;
	init_param.event_notify_handle = _bmr_call_play_event_callback;
	init_param.support_tws = 1;
	init_param.dumpable = 1;

	codec_time_us = 20000; //FIXME? temporarily
	threshold_us = codec_time_us;

	nav_param.sdu = chan_info.sdu;
	nav_param.sdu_interval = chan_info.interval;
	nav_param.bitrate = chan_info.kbps;
	nav_param.sync_delay = chan_info.sync_delay;
	nav_param.codec_bit_width = 1;
	nav_param.instance_num = bmr->num_of_broad_chan;
    nav_param.frames_per_pkt = chan_info.bn;
    //nav_param.frames_per_pkt = BROADCAST_ISO_INTERVAL * 1250 / nav_param.sdu_interval;
    nav_param.channels_per_instance = chan_info.channels;
    nav_param.presentation_delay = chan_info.presentation_delay - hw_group_delay_us;
    nav_param.protocol_type = 1;
	nav_param.recv_report_rb = bmr->bis_share_info.recv_report_buf;
	nav_param.send_report_rb = bmr->bis_share_info.send_report_buf;
    if(AURACAST_BMR_STREAM_TYPE == AUDIO_STREAM_AURACAST_MIC) {
    	nav_param.stream_type = 1;
    } else {
        nav_param.stream_type = 0;
    }

	playback.format = audio_codec_type_2_media_type(chan_info.format);
	playback.sample_rate = chan_info.sample;
	playback.sample_bits = 32;
	playback.input_stream = bmr->stream;
	playback.output_stream = NULL;

    playback.channels = 2;
	
	//playback.latency_us = threshold_us;
	playback.auto_mute = 1;
	playback.auto_mute_threshold = 3;

	SYS_LOG_INF("format: %d, sample_rate: %d, channels: %d, latency: %d\n",
	    chan_info.format, chan_info.sample, playback.channels, threshold_us);

//      media_player_t *karaoke = media_player_get_current_karaoke_player();
//      media_player_stop(karaoke);
//      media_player_set_tws_mode(karaoke, TWS_MODE_SECONDARY, BMR_ANCHOR_OFFSET_US);

	bmr->player = media_player_open(&init_param);
	if (!bmr->player) {
		goto err_exit;
	}

	media_player_fade_in(bmr->player, 60);
	SYS_LOG_INF("%p,%d\n", bmr->player, bmr->num_of_broad_chan);

	bt_manager_set_big_tws_timer(0, 1, 1, 0);
    if(AURACAST_BMR_STREAM_TYPE == AUDIO_STREAM_AURACAST_MIC) {
    	bt_manager_set_big_tws_timer(0, 1, 0, BMR_ANCHOR_OFFSET_US);
    } else {
        int32_t anchor_offset_us = chan_info.sync_delay + chan_info.presentation_delay - hw_group_delay_us;
    	bt_manager_set_big_tws_timer(0, 1, 0, anchor_offset_us);

        anchor_offset_us -= nav_param.sdu_interval * nav_param.frames_per_pkt;
        if(anchor_offset_us < 200) {
            SYS_LOG_ERR("pd maybe no support, %d\n", anchor_offset_us);
        }
    }

	return 0;

err_exit:
	bmr_clear_playback_stream(bmr);
	SYS_LOG_ERR("open failed\n");
	return -EINVAL;
}

int auracast_bmr_start_playback(void)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();

	if (!bmr) {
		SYS_LOG_INF("exit\n");
		return -EALREADY;
	}

	if (!bmr->player) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	if (bmr->player_run) {
		SYS_LOG_INF("already\n");
		return -EINVAL;
	}

	media_player_play(bmr->player);

	media_player_t *karaoke = media_player_get_current_karaoke_player();
	media_player_play(karaoke);

	/*
	 * NOTE: sleep for resample page miss, capture/playback are
	 * shared, so only need to sleep once.
	 */
	if (!bmr->player_load) {
		os_sleep(10);
	}
	bmr->player_load = 1;

	bmr_set_share_info(true, false);

	bmr->player_run = 1;
	sys_wakelock_lock(STANDBY_NORMAL);

	SYS_LOG_INF("%p\n", bmr->player);

	return 0;
}

int auracast_bmr_stop_playback(void)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();

	if (!bmr) {
		SYS_LOG_INF("exit\n");
		return -EALREADY;
	}

	if (!bmr->player || !bmr->player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	media_player_fade_out(bmr->player, 60);

	/* reserve time to fade out */
	os_sleep(60 + 10);

	bmr_set_share_info(false, false);

	if (bmr->player_load) {
		media_player_stop(bmr->player);
	}

	if (bmr->stream) {
		stream_close(bmr->stream);
	}

	bmr->player_run = 0;
	sys_wakelock_unlock(STANDBY_NORMAL);

	SYS_LOG_INF("%p\n", bmr->player);

	return 0;
}

int auracast_bmr_exit_playback(void)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();

	if (!bmr) {
		SYS_LOG_INF("exit\n");
		return -EALREADY;
	}

	if (!bmr->player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	bmr_set_share_info(false, false);

	media_player_close(bmr->player);

	if (bmr->stream) {
		stream_destroy(bmr->stream);
		bmr->stream = NULL;
	}

	if (bmr->recv_report_stream) {
		stream_close(bmr->recv_report_stream);
		stream_destroy(bmr->recv_report_stream);
		bmr->recv_report_stream = NULL;
	}

	if (bmr->send_report_stream) {
		stream_close(bmr->send_report_stream);
		stream_destroy(bmr->send_report_stream);
		bmr->send_report_stream = NULL;
	}

	SYS_LOG_INF("%p\n", bmr->player);

	bmr->player = NULL;
	bmr->player_load = 0;
	bmr->player_run = 0;

	return 0;
}
