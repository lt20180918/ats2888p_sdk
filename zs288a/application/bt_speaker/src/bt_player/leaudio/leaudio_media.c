/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief le audio app media
 */

#include "leaudio.h"
#include "media_mem.h"
#include <ringbuff_stream.h>
#include <acts_ringbuf.h>
#include <dsp_hal.h>
#include <drivers/dvfs.h>

#include <property_manager.h>

enum CFG_TYPE_LC3_INTERVAL
{
    LC3_INTERVAL_10000US = 0,   // 10ms
    LC3_INTERVAL_7500US,     	// 7.5ms
};

enum CFG_TYPE_LC3_BIT_WIDTH
{
    LC3_BIT_WIDTH_16 = 0,   // 16位
    LC3_BIT_WIDTH_24,     	// 24位
};

#if 0
#ifndef CONFIG_LE_AUDIO_PHONE
static const uint8_t s_c_framesize_up[2][LC3_BITRATE_CALL_1CH_COUNT] =
{
	/*10ms*/
	{ 100, 98, 80, 60, 40 },
	/*7.5ms*/
	{ 76, 74, 60, 46, 30 },
};
#endif
#endif

static uint8_t _get_samplerate_index(uint16_t sample_khz)
{
	if (sample_khz == 48)
		return 0;
	else if (sample_khz == 32)
		return 1;
	else if (sample_khz == 24)
		return 2;
	else if (sample_khz == 16)
		return 3;
	else
		return 0;
}

#ifdef CONFIG_DVFS_DYNAMIC_LEVEL
static uint16_t _get_dsp_freq_by_dvfs_level(uint8_t dvfs_level)
{
	return LEAUDIO_MEDIA_HIGH_FREQ_MHZ;
}
#endif

static io_stream_t leaudio_create_playback_stream(struct bt_audio_chan_info *info)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	int ret = 0;
	io_stream_t input_stream = NULL;

#ifndef ENABLE_BT_DSP_XFER_BYPASS
	int buff_size = media_mem_get_cache_pool_size_ext(INPUT_PLAYBACK, AUDIO_STREAM_LE_AUDIO_MUSIC,
		audio_codec_type_2_media_type(info->format), info->sdu, 4);
	if (buff_size <= 0) {
		goto exit;
	}
#else
    int buff_size = media_mem_get_cache_pool_size(INPUT_PLAYBACK, AUDIO_STREAM_LE_AUDIO_MUSIC);
#endif
	input_stream = ringbuff_stream_create_ext(
			media_mem_get_cache_pool(INPUT_PLAYBACK, AUDIO_STREAM_LE_AUDIO_MUSIC),
			buff_size);

	if (!input_stream) {
		goto exit;
	}

#ifdef ENABLE_ANCHOR_POINT_INTR
	if (!leaudio->iso_trigger_info_buf) {
		leaudio->iso_trigger_info_buf = media_mem_get_cache_pool(ISO_TRIGGER_INFO, AUDIO_STREAM_LE_AUDIO_MUSIC);
		if (!leaudio->iso_trigger_info_buf) {
			goto error_exit;
		}
	}
#endif

#ifndef ENABLE_ANCHOR_POINT_INTR
	if (!leaudio->recv_report_stream) {
		leaudio->recv_report_stream = ringbuff_stream_create_ext(
				media_mem_get_cache_pool(ISO_RECV_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC),
				media_mem_get_cache_pool_size(ISO_RECV_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC));

		if (!leaudio->recv_report_stream) {
			goto error_exit;
		}

		ret = stream_open(leaudio->recv_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(leaudio->recv_report_stream);
			leaudio->recv_report_stream = NULL;
			goto error_exit;
		}

		leaudio->cis_share_info.recv_report_buf = (struct acts_ringbuf *) stream_get_ringbuffer(leaudio->recv_report_stream);
		if (leaudio->cis_share_info.recv_report_buf) {
			leaudio->cis_share_info.recv_report_buf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.recv_report_buf->cpu_ptr, 0);
		}
	}

	if (!leaudio->send_report_stream) {
		leaudio->send_report_stream = ringbuff_stream_create_ext(
				media_mem_get_cache_pool(ISO_SEND_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC),
				media_mem_get_cache_pool_size(ISO_SEND_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC));

		if (!leaudio->send_report_stream) {
			goto error_exit;
		}

		ret = stream_open(leaudio->send_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(leaudio->send_report_stream);
			leaudio->send_report_stream = NULL;
			goto error_exit;
		}

		leaudio->cis_share_info.send_report_buf = (struct acts_ringbuf *) stream_get_ringbuffer(leaudio->send_report_stream);
		if (leaudio->cis_share_info.send_report_buf) {
			leaudio->cis_share_info.send_report_buf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.send_report_buf->cpu_ptr, 0);
		}
	}
#endif

	leaudio->cis_share_info.recvbuf = (struct acts_ringbuf *) stream_get_ringbuffer(input_stream);
	if (leaudio->cis_share_info.recvbuf) {
		leaudio->cis_share_info.recvbuf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.recvbuf->cpu_ptr, 0);
	}
	SYS_LOG_INF("leaudio_cis_share_info recvbuf %p, recv_report_buf %p, send_report_buf %p", 
			leaudio->cis_share_info.recvbuf, leaudio->cis_share_info.recv_report_buf, 
			leaudio->cis_share_info.send_report_buf);

	ret = stream_open(input_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
	if (ret) {
		stream_destroy(input_stream);
		input_stream = NULL;
	}

exit:
	SYS_LOG_INF("%p, sdu %d", input_stream, info->sdu);
	return input_stream;

error_exit:
	SYS_LOG_ERR("");
	if (input_stream) {
		stream_destroy(input_stream);
	}
	return NULL;
}

static io_stream_t leaudio_create_source_stream(struct bt_audio_chan_info *info)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	io_stream_t stream = NULL;
	int ret;

#ifndef ENABLE_BT_DSP_XFER_BYPASS
	int buff_size = media_mem_get_cache_pool_size_ext(OUTPUT_CAPTURE, AUDIO_STREAM_LE_AUDIO_MUSIC,
		audio_codec_type_2_media_type(info->format), info->sdu, 2);
	if (buff_size <= 0) {
		goto exit;
	}
#else
    int buff_size = media_mem_get_cache_pool_size(OUTPUT_CAPTURE, AUDIO_STREAM_LE_AUDIO_MUSIC);
#endif
	stream = ringbuff_stream_create_ext(
			media_mem_get_cache_pool(OUTPUT_CAPTURE, AUDIO_STREAM_LE_AUDIO_MUSIC),
			buff_size);
	if (!stream) {
		goto exit;
	}

#ifdef ENABLE_ANCHOR_POINT_INTR
	if (!leaudio->iso_trigger_info_buf) {
		leaudio->iso_trigger_info_buf = media_mem_get_cache_pool(ISO_TRIGGER_INFO, AUDIO_STREAM_LE_AUDIO_MUSIC);
		if (!leaudio->iso_trigger_info_buf) {
			goto error_exit;
		}
	}
#endif

#ifndef ENABLE_ANCHOR_POINT_INTR
	if (!leaudio->recv_report_stream) {
		leaudio->recv_report_stream = ringbuff_stream_create_ext(
				media_mem_get_cache_pool(ISO_RECV_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC),
				media_mem_get_cache_pool_size(ISO_RECV_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC));

		if (!leaudio->recv_report_stream) {
			goto error_exit;
		}

		ret = stream_open(leaudio->recv_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(leaudio->recv_report_stream);
			leaudio->recv_report_stream = NULL;
			goto error_exit;
		}

		leaudio->cis_share_info.recv_report_buf = (struct acts_ringbuf *) stream_get_ringbuffer(leaudio->recv_report_stream);
		if (leaudio->cis_share_info.recv_report_buf) {
			leaudio->cis_share_info.recv_report_buf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.recv_report_buf->cpu_ptr, 0);
		}
	}

	if (!leaudio->send_report_stream) {
		leaudio->send_report_stream = ringbuff_stream_create_ext(
				media_mem_get_cache_pool(ISO_SEND_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC),
				media_mem_get_cache_pool_size(ISO_SEND_REPORT_DATA, AUDIO_STREAM_LE_AUDIO_MUSIC));

		if (!leaudio->send_report_stream) {
			goto error_exit;
		}

		ret = stream_open(leaudio->send_report_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
		if (ret) {
			stream_destroy(leaudio->send_report_stream);
			leaudio->send_report_stream = NULL;
			goto error_exit;
		}

		leaudio->cis_share_info.send_report_buf = (struct acts_ringbuf *) stream_get_ringbuffer(leaudio->send_report_stream);
		if (leaudio->cis_share_info.send_report_buf) {
			leaudio->cis_share_info.send_report_buf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.send_report_buf->cpu_ptr, 0);
		}
	}
#endif

	leaudio->cis_share_info.sendbuf = (struct acts_ringbuf *) stream_get_ringbuffer(stream);
	if (leaudio->cis_share_info.sendbuf) {
		leaudio->cis_share_info.sendbuf->cpu_ptr = mcu_to_btmcu_address(leaudio->cis_share_info.sendbuf->cpu_ptr, 0);
	}
	SYS_LOG_INF("leaudio_cis_share_info sendbuf %p, recv_report_buf %p, send_report_buf %p", 
			leaudio->cis_share_info.sendbuf, leaudio->cis_share_info.recv_report_buf, 
			leaudio->cis_share_info.send_report_buf);

	ret = stream_open(stream, MODE_OUT);
	if (ret) {
		stream_destroy(stream);
		stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF("%p, sdu %d", stream, info->sdu);
	return stream;

error_exit:
	SYS_LOG_ERR("");
	if (stream) {
		stream_destroy(stream);
	}
	return NULL;
}

int leaudio_init_capture(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *chan = &leaudio->source_chan;
	struct bt_audio_chan_info chan_info;
	io_stream_t source_stream = NULL;
	media_init_param_t init_param;
    media_capture_param_t capture;
    media_nav_param_t nav_param;
	int ret;
	//CFG_Struct_LE_AUDIO_Advertising_Mode cfg_le_audio_adv_mode;
	uint8_t LC3_Interval;
	uint8_t LC3_TX_Bit_Width;
	uint8_t LC3_Samplerate_idx;
	uint8_t LC3_Bitrate_idx;
	uint16_t encode_run_mhz, predae_run_mhz, preaec_run_mhz;
	uint16_t capture_run_mhz_total = 0;
	uint16_t dsp_freq = 0;
	//btmgr_feature_cfg_t *cfg_feature = bt_manager_get_feature_config();
	uint32_t codec_time_us = 0;

	//app_config_read(CFG_ID_LE_AUDIO_ADVERTISING_MODE, &cfg_le_audio_adv_mode, 0, sizeof(CFG_Struct_LE_AUDIO_Advertising_Mode));
	//LC3_Interval = cfg_le_audio_adv_mode.LE_AUDIO_LC3_Interval;
	//LC3_TX_Bit_Width = cfg_le_audio_adv_mode.LE_AUDIO_LC3_TX_Bit_Width;
	//LC3_Bitrate_idx = cfg_le_audio_adv_mode.LE_AUDIO_LC3_TX_Call_1CH_Bitrate;
	LC3_Interval = LC3_INTERVAL_10000US;
	LC3_TX_Bit_Width = LC3_BIT_WIDTH_24;
	LC3_Bitrate_idx = LC3_BITRATE_CALL_1CH_32KBPS;

	if (leaudio->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	if (!leaudio->playback_player) {
		SYS_LOG_INF("Clear leaudio ref");
		//media_player_set_session_ref(NULL);
	}

	ret = bt_manager_umr_stream_info(chan, &chan_info);
	if (ret) {
		return ret;
	}
	leaudio->source_audio_handle = chan_info.audio_handle;

	SYS_LOG_INF("leaudio->source_audio_handle :%d", leaudio->source_audio_handle );

	source_stream = leaudio_create_source_stream(&chan_info);
	if (!source_stream) {
		goto err_exit;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
    memset(&capture, 0, sizeof(capture));
    memset(&nav_param, 0, sizeof(nav_param));
    init_param.capture = &capture;
    init_param.nav_param = &nav_param;

	init_param.type = MEDIA_SRV_TYPE_CAPTURE;
	init_param.stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;
	init_param.dumpable = 1;

	LC3_Samplerate_idx = _get_samplerate_index(chan_info.sample);

	capture.format = audio_codec_type_2_media_type(chan_info.format);
	capture.sample_rate_input = chan_info.sample;
	capture.sample_rate_output = chan_info.sample;
	capture.sample_bits = (LC3_TX_Bit_Width == LC3_BIT_WIDTH_16)? (16): (32); /* 16 or 32 */

	//if (audio_policy_get_record_audio_mode(init_param.stream_type, init_param.efx_stream_type) == AUDIO_MODE_STEREO) {
		capture.channels_input = 2;
	//} else {
	//	init_param.capture_channels_input = 1;
	//}
#ifdef CONFIG_AUDIO_VOICE_HARDWARE_REFERENCE
	init_param.capture_channels_input += 1;
#endif
	capture.channels_output = chan_info.channels;
	capture.bit_rate = chan_info.kbps;
	if (LC3_Interval == LC3_INTERVAL_7500US) {
		if (chan_info.sample == 16) {
			capture.frame_size = 120;
		} else if (chan_info.sample == 32) {
			capture.frame_size = 240;
		} else if (chan_info.sample == 48) {
			capture.frame_size = 360;
		}
	} else {
		if (chan_info.sample == 16) {
			capture.frame_size = 160;
		} else if (chan_info.sample == 32) {
			capture.frame_size = 320;
		} else if (chan_info.sample == 48) {
			capture.frame_size = 480;
		}
	}
	capture.input_stream = NULL;
	capture.output_stream = source_stream;
	//init_param.audiopll_mode = LEAUDIO_AUDIOPLL_MODE;

#if 0
	init_param.ext_param.nav_param.cis_sdu = chan_info.sdu;
	init_param.ext_param.nav_param.cis_sdu_interval = chan_info.interval;
	init_param.ext_param.nav_param.cis_sync_delay_xfer = chan_info.rx_delay;
#ifndef CONFIG_LE_AUDIO_PHONE
	/* FIXME: need controller give me xfer_delay < rx_delay */
	init_param.ext_param.nav_param.cis_sync_delay_xfer -= s_c_framesize_up[LC3_Interval][LC3_Bitrate_idx] * 4 + 44;
#endif
#ifdef CONFIG_LE_AUDIO_PHONE
	init_param.ext_param.nav_param.codec_stream_type = 0;
#else
	init_param.ext_param.nav_param.codec_stream_type = 1;
#endif
	init_param.ext_param.nav_param.codec_bit_width = LC3_TX_Bit_Width;
	if (cfg_feature->sp_tws) {
		init_param.ext_param.nav_param.working_mode = NAV_DEC_48K_1CH_ENC_32K_1CH;
	} else {
		init_param.ext_param.nav_param.working_mode = NAV_DEC_48K_2CH_ENC_32K_1CH;
	}
	init_param.ext_param.nav_param.sync_delay_mode = 1;
	init_param.ext_param.nav_param.real_time_mode = 1;
	init_param.ext_param.nav_param.send_pkt_size = MAX_SEND_PKT_SIZE;
#endif

	codec_time_us = 1500;

	nav_param.sdu = 120; //cis_sdu
    nav_param.sdu_interval = 10000; //cis_sdu_interval
    nav_param.bitrate = 96; //cis_bitrate_kbps
    nav_param.sync_delay = leaudio->cig_sync_delay; //cig_sync_delay
    nav_param.send_pkt_size = MAX_SEND_PKT_SIZE; //send_pkt_pow_size
    nav_param.presentation_delay = leaudio->playback_delay; //fixme
    nav_param.stream_type = 1; //codec_stream_type
    nav_param.instance_num = 1;
    nav_param.frames_per_pkt = 1;
    nav_param.channels_per_instance = chan_info.channels;
    nav_param.audio_handle[0] = leaudio->source_audio_handle; //source_audio_handle
    nav_param.protocol_type = 0;
	nav_param.recv_report_rb = leaudio->cis_share_info.recv_report_buf;
	nav_param.send_report_rb = leaudio->cis_share_info.send_report_buf;
	nav_param.iso_trigger_info_buf = leaudio->iso_trigger_info_buf;

	encode_run_mhz = lc3_encode_run_mhz_dsp_call_1ch[LC3_Interval][LC3_TX_Bit_Width][LC3_Samplerate_idx][LC3_Bitrate_idx];;
	predae_run_mhz = predae_run_mhz_dsp_call_1ch[LC3_Samplerate_idx];
	if (capture.channels_input == 2) {
		preaec_run_mhz = preaec_dual_mic_run_mhz_dsp_call_1ch[LC3_Interval][LC3_Samplerate_idx];
	} else {
		preaec_run_mhz = preaec_single_mic_run_mhz_dsp_call_1ch[LC3_Interval][LC3_Samplerate_idx];
	}

	capture_run_mhz_total = encode_run_mhz + predae_run_mhz + preaec_run_mhz + capture_system_run_mhz;
	dsp_freq = 96; //_get_dsp_freq_by_dvfs_level(DVFS_LEVEL_HIGH_PERFORMANCE_2);
	if (LC3_Interval == LC3_INTERVAL_7500US) {
		//codec_time_us = 750 * capture_run_mhz_total / dsp_freq;
	} else {
		//codec_time_us = 1000 * capture_run_mhz_total / dsp_freq;
	}

	SYS_LOG_INF("profile: encode %d, predae %d, preaec %d, total %d, dsp_freq %d, total comsumed %d us",
		encode_run_mhz, predae_run_mhz, preaec_run_mhz, capture_run_mhz_total, dsp_freq, codec_time_us);

	SYS_LOG_INF("format: %d, sample_rate: %d, channels: %d, kbps: %d, interval: %d, cis_sync_delay_xfer %d, hdl 0x%x",
		chan_info.format, chan_info.sample, chan_info.channels,
		chan_info.kbps, chan_info.interval,
		leaudio->cig_sync_delay, leaudio->source_audio_handle);

#ifdef CONFIG_MUSIC_EFFECT
	//init_param.music_effect_enable = 1;
	//memcpy(init_param.music_effect_name, "music.bin", sizeof("music.bin"));
#endif

#ifdef CONFIG_VOICE_EFFECT
	init_param.voice_effect_upstream_enable = 1;
	memcpy(init_param.voice_effect_upstream_name, "dmiclea.bin", sizeof("dmiclea.bin"));
#endif

	leaudio->capture_player = media_player_open(&init_param);
	if (!leaudio->capture_player) {
		goto err_exit;
	}

#if 0
	/* 设置上行音效参数 */
	{
		void *pbuf = NULL;
		int size;
		const void *dae_param = NULL;
		const void *aec_param = NULL;

        uint32_t BS_Develop_Value1;
        app_config_read(
    		CFG_ID_BTSPEECH_PLAYER_PARAM, &BS_Develop_Value1,
    		offsetof(CFG_Struct_BTSpeech_Player_Param, BS_Develop_Value1),
    		sizeof(BS_Develop_Value1));
        if((BS_Develop_Value1 & BTCALL_ALSP_POST_AGC) == 0) {
            media_player_set_downstream_agc_enable(leaudio->capture_player, false);
        }
        if((BS_Develop_Value1 & BTCALL_ALSP_PRE_ENC) == 0) {
            media_player_set_upstream_enc_enable(leaudio->capture_player, false);
        }
        if((BS_Develop_Value1 & BTCALL_ALSP_PRE_AI_ENC) == 0) {
            media_player_set_upstream_ai_enc_enable(leaudio->capture_player, false);
        }
        if((BS_Develop_Value1 & BTCALL_ALSP_PRE_CNG) == 0) {
            media_player_set_upstream_cng_enable(leaudio->capture_player, false);
        }

		size = (CFG_SIZE_LEAUDIO_CALL_DAE_AL > CFG_SIZE_BT_CALL_QUALITY_AL ? \
				CFG_SIZE_LEAUDIO_CALL_DAE_AL : CFG_SIZE_BT_CALL_QUALITY_AL);
		pbuf = mem_malloc(size);
		if(pbuf != NULL)
		{
            media_effect_get_param(AUDIO_STREAM_LE_AUDIO_MUSIC, AUDIO_STREAM_VOICE, &dae_param, &aec_param);

            if(!dae_param) {
    			/* 音效参数 */
				if (leaudio->wl_mic_multidae_enable) {
					leaudio_wl_mic_multi_dae_adjust(leaudio->wl_mic_current_dae, pbuf);
				} else {
					/* 音效开关 */
					CFG_Struct_LEAUDIO_Call_MIC_DAE leaudio_call_dae;

					app_config_read(CFG_ID_LEAUDIO_CALL_MIC_DAE, &leaudio_call_dae, 0, sizeof(CFG_Struct_LEAUDIO_Call_MIC_DAE));
					media_player_set_upstream_dae_enable(leaudio->capture_player, leaudio_call_dae.Enable_DAE);

    				app_config_read(CFG_ID_LEAUDIO_CALL_DAE_AL, pbuf, 0, CFG_SIZE_LEAUDIO_CALL_DAE_AL);

    				media_player_update_effect_param(leaudio->capture_player, pbuf, CFG_SIZE_LEAUDIO_CALL_DAE_AL);
				}
            }

            if(!aec_param) {
    			/* 通话aec参数 */
    			app_config_read(CFG_ID_BT_CALL_QUALITY_AL, pbuf, 0, CFG_SIZE_BT_CALL_QUALITY_AL);
    			media_player_update_aec_param(leaudio->capture_player, pbuf, CFG_SIZE_BT_CALL_QUALITY_AL);
            }
			
			mem_free(pbuf);
		}
		else
		{
			SYS_LOG_ERR("malloc DAE buf failed!\n");
		}
	}
#endif

	leaudio->source_stream = source_stream;

	//media_player_pre_enable(leaudio->capture_player);

	SYS_LOG_INF("%p\n", leaudio->capture_player);

	return 0;

err_exit:
	if (source_stream) {
		stream_close(source_stream);
		stream_destroy(source_stream);
	}

	SYS_LOG_ERR("open failed\n");
	return -EINVAL;
}

int leaudio_start_capture(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->capture_player) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	if (leaudio->capture_player_run) {
		SYS_LOG_INF("already\n");
		return -EINVAL;
	}

	//media_player_set_record_fade(leaudio->capture_player, FADE_STA_IN, 100);

	if (!leaudio->capture_player_load) {
		media_player_play(leaudio->capture_player);
		leaudio->capture_player_load = 1;
	} else {
		media_player_resume(leaudio->capture_player);
	}


	leaudio->capture_player_run = 1;

	leaudio_set_share_info(true, true);

	if (!leaudio->playback_player_run) {
	//	media_player_set_record_aps_monitor_enable(leaudio->capture_player, true);
	}

	SYS_LOG_INF("%p\n", leaudio->capture_player);

	return 0;
}

int leaudio_stop_capture(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->capture_player || !leaudio->capture_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	//media_player_set_record_fade(leaudio->capture_player, FADE_STA_OUT, 25);

	/* reserve time to fade out */
	os_sleep(40);

	media_player_pause(leaudio->capture_player);
	
	//media_player_set_record_aps_monitor_enable(leaudio->capture_player, false);

	leaudio->adc_to_bt_started = 0;
	leaudio->capture_player_run = 0;

	leaudio_set_share_info(true, true);

	SYS_LOG_INF("%p\n", leaudio->capture_player);

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		leaudio_set_share_info(false, false);
		leaudio_exit_playback();
		leaudio_exit_capture();
	}

	return 0;
}

int leaudio_exit_capture(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->capture_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	if (leaudio->capture_player_load) {
		media_player_stop(leaudio->capture_player);
	}

	if (leaudio->source_stream) {
		stream_close(leaudio->source_stream);
	}

	media_player_close(leaudio->capture_player);

	if (leaudio->source_stream) {
		stream_destroy(leaudio->source_stream);
		leaudio->source_stream = NULL;
	}

	SYS_LOG_INF("%p\n", leaudio->capture_player);

	leaudio->capture_player = NULL;
	leaudio->capture_player_load = 0;
	leaudio->capture_player_run = 0;

	if (!leaudio->capture_player && !leaudio->playback_player) {
		if (leaudio->recv_report_stream) {
			stream_close(leaudio->recv_report_stream);
			stream_destroy(leaudio->recv_report_stream);
			leaudio->recv_report_stream = NULL;
		}
		if (leaudio->send_report_stream) {
			stream_close(leaudio->send_report_stream);
			stream_destroy(leaudio->send_report_stream);
			leaudio->send_report_stream = NULL;
		}
	}

	return 0;
}

int leaudio_init_playback(void)
{
	media_init_param_t init_param;
    media_playback_param_t playback;
    media_nav_param_t nav_param;
	io_stream_t input_stream = NULL;
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *chan = &leaudio->sink_chan;
	struct bt_audio_chan_info chan_info;
	int threshold_us, codec_time_us;
	int ret;
	//CFG_Struct_LE_AUDIO_Advertising_Mode cfg_le_audio_adv_mode;
	uint8_t LC3_Interval;
	uint8_t LC3_RX_Bit_Width;
	uint8_t LC3_Samplerate_idx;
	uint8_t LC3_Bitrate_idx;
	uint8_t LC3_TX_Bitrate_idx;
	uint16_t decode_run_mhz, postdae_run_mhz;
	uint16_t playback_run_mhz_total = 0;
	uint16_t dsp_freq = 0;
	//btmgr_feature_cfg_t *cfg_feature = bt_manager_get_feature_config();

	//app_config_read(CFG_ID_LE_AUDIO_ADVERTISING_MODE, &cfg_le_audio_adv_mode, 0, sizeof(CFG_Struct_LE_AUDIO_Advertising_Mode));
	//LC3_Interval = cfg_le_audio_adv_mode.LE_AUDIO_LC3_Interval;
	//LC3_RX_Bit_Width = cfg_le_audio_adv_mode.LE_AUDIO_LC3_RX_Bit_Width;
	//LC3_TX_Bitrate_idx = cfg_le_audio_adv_mode.LE_AUDIO_LC3_TX_Call_1CH_Bitrate;
	LC3_Interval = LC3_INTERVAL_10000US;
	LC3_RX_Bit_Width = LC3_BIT_WIDTH_24;
	LC3_TX_Bitrate_idx = LC3_BITRATE_MUSIC_2CH_160KBPS;

	if (leaudio->playback_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	if (!leaudio->capture_player) {
		SYS_LOG_INF("Clear leaudio ref");
		//media_player_set_session_ref(NULL);
	}

	ret = bt_manager_umr_stream_info(chan, &chan_info);
	if (ret) {
		return ret;
	}
	leaudio->sink_audio_handle = chan_info.audio_handle;
	SYS_LOG_INF("leaudio->sink_audio_handle :%d", leaudio->sink_audio_handle );

	input_stream = leaudio_create_playback_stream(&chan_info);

	leaudio->playback_delay = chan_info.delay;
	leaudio->cig_sync_delay = chan_info.cig_sync_delay;
	leaudio->cis_sync_delay = chan_info.cis_sync_delay;
	leaudio->cis_rx_delay = chan_info.rx_delay;
	leaudio->cis_m_bn = chan_info.m_bn;
	leaudio->cis_m_ft = chan_info.m_ft;

	SYS_LOG_INF("playback delay: %d_%d,%d,%d\n", leaudio->playback_delay, 
		leaudio->cig_sync_delay, leaudio->cis_sync_delay, leaudio->cis_rx_delay);

	LC3_Samplerate_idx = _get_samplerate_index(chan_info.sample);
	if (SCENE_LE_MUSIC == leaudio->cur_scene) {
		if (chan_info.channels == 2) {
			LC3_Bitrate_idx = LC3_BITRATE_MUSIC_2CH_160KBPS;//cfg_le_audio_adv_mode.LE_AUDIO_LC3_RX_Music_2CH_Bitrate;
			decode_run_mhz = lc3_decode_run_mhz_dsp_music_2ch[LC3_Interval][LC3_RX_Bit_Width][LC3_Samplerate_idx][LC3_Bitrate_idx];
			postdae_run_mhz = postdae_run_mhz_dsp_music_2ch[LC3_Samplerate_idx];
		} else {
			LC3_Bitrate_idx = LC3_BITRATE_MUSIC_1CH_96KBPS;//cfg_le_audio_adv_mode.LE_AUDIO_LC3_RX_Music_1CH_Bitrate;
			decode_run_mhz = lc3_decode_run_mhz_dsp_music_1ch[LC3_Interval][LC3_RX_Bit_Width][LC3_Samplerate_idx][LC3_Bitrate_idx];
			postdae_run_mhz = postdae_run_mhz_dsp_music_1ch[LC3_Samplerate_idx];
		}
	} else {
		LC3_Bitrate_idx = LC3_BITRATE_CALL_1CH_64KBPS;//cfg_le_audio_adv_mode.LE_AUDIO_LC3_TX_Call_1CH_Bitrate;
		decode_run_mhz = lc3_decode_run_mhz_dsp_call_1ch[LC3_Interval][LC3_RX_Bit_Width][LC3_Samplerate_idx][LC3_Bitrate_idx];
		postdae_run_mhz = postdae_run_mhz_dsp_call_1ch[LC3_Samplerate_idx];
	}

	playback_run_mhz_total = decode_run_mhz + postdae_run_mhz/10 + playback_system_run_mhz;
	dsp_freq = 96;//_get_dsp_freq_by_dvfs_level(DVFS_LEVEL_HIGH_PERFORMANCE_2);
	if (LC3_Interval == LC3_INTERVAL_7500US) {
		//codec_time_us = 750 * playback_run_mhz_total / dsp_freq;
	} else {
		//codec_time_us = 1000 * playback_run_mhz_total / dsp_freq;
	}

	codec_time_us = 2500; //FIXME? temporarily

	SYS_LOG_INF("profile: decode %d, postdae %d, total %d, dsp_freq %d, total comsumed %d us",
		decode_run_mhz, postdae_run_mhz, playback_run_mhz_total, dsp_freq, codec_time_us);

#if 0
	int threshold_us = audiolcy_get_latency_threshold(init_param.format);
#endif

	threshold_us = codec_time_us;

	if (chan_info.sample) {
		#if 0
		/* use IIR, Group Delay 6 samples */
		threshold_us += 6*1000/chan_info.sample;
		#else
		/* use FIR, Group Delay 35 samples */
		threshold_us += 35*1000/chan_info.sample;
		#endif
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
    memset(&playback, 0, sizeof(playback));
    memset(&nav_param, 0, sizeof(nav_param));

#if 0
	init_param.ext_param.nav_param.cis_sdu = chan_info.sdu;
	init_param.ext_param.nav_param.cis_bitrate_kbps = chan_info.kbps;
	init_param.ext_param.nav_param.cis_sdu_interval = chan_info.interval;

	init_param.ext_param.nav_param.cig_sync_delay = leaudio->cig_sync_delay;
	init_param.ext_param.nav_param.cis_sync_delay_play = leaudio->cis_sync_delay;
	init_param.ext_param.nav_param.cis_sync_delay_xfer = leaudio->cis_rx_delay;
#ifndef CONFIG_LE_AUDIO_PHONE
	/* FIXME: need controller give me xfer_delay < rx_delay */
	init_param.ext_param.nav_param.cig_sync_delay -= s_c_framesize_up[LC3_Interval][LC3_TX_Bitrate_idx] * 4 + 44;
	init_param.ext_param.nav_param.cis_sync_delay_play -= s_c_framesize_up[LC3_Interval][LC3_TX_Bitrate_idx] * 4 + 44;
	init_param.ext_param.nav_param.cis_sync_delay_xfer -= s_c_framesize_up[LC3_Interval][LC3_TX_Bitrate_idx] * 4 + 44;
#endif
	init_param.ext_param.nav_param.cis_m_bn = leaudio->cis_m_bn;
	init_param.ext_param.nav_param.cis_m_ft = leaudio->cis_m_ft;
#ifdef CONFIG_LE_AUDIO_PHONE
	init_param.ext_param.nav_param.codec_stream_type = 0;
#else
	init_param.ext_param.nav_param.codec_stream_type = 1;
#endif
	init_param.ext_param.nav_param.codec_bit_width = LC3_RX_Bit_Width;
	if (cfg_feature->sp_tws) {
		init_param.ext_param.nav_param.working_mode = NAV_DEC_48K_1CH_ENC_32K_1CH;
	} else {
		init_param.ext_param.nav_param.working_mode = NAV_DEC_48K_2CH_ENC_32K_1CH;
	}
	init_param.ext_param.nav_param.sync_delay_mode = 1;
	init_param.ext_param.nav_param.dump_crc_error_pkt = CONFIG_DUMP_CRC_ERROR_PKT;
	init_param.ext_param.nav_param.recv_pkt_size = MAX_RECV_PKT_SIZE;

	SYS_LOG_INF("cig_sync_delay %d, cis_sync_delay_play %d, cis_sync_delay_xfer %d, cis_m_bn %d, cis_m_ft %d, kbps %d, interval %d", 
		init_param.ext_param.nav_param.cig_sync_delay, 
		init_param.ext_param.nav_param.cis_sync_delay_play, 
		init_param.ext_param.nav_param.cis_sync_delay_xfer, 
		init_param.ext_param.nav_param.cis_m_bn, 
		init_param.ext_param.nav_param.cis_m_ft,
		init_param.ext_param.nav_param.cis_bitrate_kbps,
		chan_info.interval);
#endif

    nav_param.sdu = 200;
    nav_param.sdu_interval = 10000;
    nav_param.bitrate = 160;
    nav_param.sync_delay = leaudio->cig_sync_delay; //cig_sync_delay //FIXME? temporarily;
    nav_param.stream_type = 1;
    nav_param.codec_bit_width = 1;
    nav_param.instance_num = 1;
    nav_param.channels_per_instance = chan_info.channels;
    nav_param.presentation_delay = leaudio->playback_delay; //fixme
    nav_param.audio_handle[0] = chan_info.audio_handle;
    //nav_param.audio_handle[1] = chan_info.audio_handle;
    nav_param.protocol_type = 0;
	nav_param.recv_report_rb = leaudio->cis_share_info.recv_report_buf;
	nav_param.send_report_rb = leaudio->cis_share_info.send_report_buf;
	nav_param.iso_trigger_info_buf = leaudio->iso_trigger_info_buf;

	threshold_us += chan_info.interval * chan_info.m_bn;
	if (chan_info.m_ft > 1) {
		threshold_us += chan_info.interval * chan_info.m_bn * (chan_info.m_ft-1);
	}
	threshold_us += leaudio->cig_sync_delay;

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;
	init_param.event_notify_handle = NULL;
	init_param.support_tws = 1;
	init_param.dumpable = 1;
	playback.format = audio_codec_type_2_media_type(chan_info.format);
	playback.sample_rate = chan_info.sample;
	playback.sample_bits = 32;
	playback.input_stream = input_stream;
	playback.output_stream = NULL;
	playback.channels = chan_info.channels;

	//playback.latency_us = threshold_us;
	playback.auto_mute = 1;
	playback.auto_mute_threshold = 3;
	//init_param.audiopll_mode = LEAUDIO_AUDIOPLL_MODE;

	//init_param.waitto_start = 1; //FIXME
#ifdef CONFIG_MUSIC_EFFECT
	//init_param.music_effect_enable = 1;
	//memcpy(init_param.music_effect_name, "music.bin", sizeof("music.bin"));
#endif

#ifdef CONFIG_VOICE_EFFECT
	init_param.voice_effect_upstream_enable = 1;
	memcpy(init_param.voice_effect_upstream_name, "dmiclea.bin", sizeof("dmiclea.bin"));
#endif

	SYS_LOG_INF("format: %d, sample_rate: %d, channels: %d, latency: %d\n",
		chan_info.format, chan_info.sample, chan_info.channels, threshold_us);

	leaudio->sink_stream = input_stream;

	leaudio->playback_player = media_player_open(&init_param);
	if (!leaudio->playback_player) {
		goto err_exit;
	}

	media_player_set_audio_latency(leaudio->playback_player, threshold_us);

//	media_player_set_effect_enable(leaudio->playback_player, leaudio->dae_enalbe);

//	media_player_update_effect_param(leaudio->playback_player, leaudio->cfg_dae_data, CFG_SIZE_BT_MUSIC_DAE_AL);

	//media_player_pre_enable(leaudio->playback_player);

	SYS_LOG_INF(" %p\n", leaudio->playback_player);

	//media_tool_init(&leaudio->aadt_session_set, leaudio->playback_player, AUDIO_STREAM_LE_AUDIO_MUSIC);

	return 0;

err_exit:
	if (input_stream) {
		stream_close(input_stream);
		stream_destroy(input_stream);
	}

	SYS_LOG_ERR("open failed\n");
	return -EINVAL;
}

void leaudio_check_channel_output(bool speaker_update);

int leaudio_start_playback(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	if (leaudio->playback_player_run) {
		SYS_LOG_INF("already\n");
		return -EINVAL;
	}

	if (leaudio->capture_player_run) {
	//	media_player_set_record_aps_monitor_enable(leaudio->capture_player, false);
	}

	leaudio_check_channel_output(true);

	media_player_fade_in(leaudio->playback_player, 350);

	if (!leaudio->playback_player_load) {
	//	media_player_pre_play(leaudio->playback_player);
		media_player_play(leaudio->playback_player);
		leaudio->playback_player_load = 1;
	} else {
		media_player_resume(leaudio->playback_player);
	}

	leaudio->playback_player_run = 1;

	leaudio_set_share_info(true, true);

	SYS_LOG_INF("%p\n", leaudio->playback_player);

	return 0;
}

int leaudio_stop_playback(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	media_player_fade_out(leaudio->playback_player, 25);

	/* reserve time to fade out */
	os_sleep(25 + 10);

	media_player_pause(leaudio->playback_player);

	leaudio->bt_to_dac_started = 0;
	leaudio->playback_player_run = 0;

	leaudio_set_share_info(true, true);

	if (leaudio->capture_player_run) {
	//	media_player_set_record_aps_monitor_enable(leaudio->capture_player, true);
	}

	SYS_LOG_INF("%p\n", leaudio->playback_player);

	if (!leaudio->capture_player || !leaudio->capture_player_run) {
		leaudio_set_share_info(false, false);
		leaudio_exit_playback();
		leaudio_exit_capture();
	}

	return 0;
}

int leaudio_playback_is_working(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		return 0;
	}

	return 1;
}

int leaudio_pre_stop_playback(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	SYS_LOG_INF("fadeout");

	media_player_fade_out(leaudio->playback_player, 80);

	/* reserve time to fade out */
	os_sleep(80 + 90);

	SYS_LOG_INF("fadeout finish");

	return 0;
}

int leaudio_fadeout_playback(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		SYS_LOG_INF("not ready\n");
		return -EINVAL;
	}

	SYS_LOG_INF("start fadeout 10ms");

	media_player_fade_out(leaudio->playback_player, 10);

	return 0;
}

int leaudio_exit_playback(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio->playback_player) {
		SYS_LOG_INF("already\n");
		return -EALREADY;
	}

	if (leaudio->playback_player_load) {
		media_player_stop(leaudio->playback_player);
	}

	if (leaudio->sink_stream) {
		stream_close(leaudio->sink_stream);
	}

	media_player_close(leaudio->playback_player);

	if (leaudio->sink_stream) {
		stream_destroy(leaudio->sink_stream);
		leaudio->sink_stream = NULL;
	}

	SYS_LOG_INF("%p\n", leaudio->playback_player);

	leaudio->playback_player = NULL;
	leaudio->playback_player_load = 0;
	leaudio->playback_player_run = 0;

	if (!leaudio->capture_player && !leaudio->playback_player) {
		if (leaudio->recv_report_stream) {
			stream_close(leaudio->recv_report_stream);
			stream_destroy(leaudio->recv_report_stream);
			leaudio->recv_report_stream = NULL;
		}
		if (leaudio->send_report_stream) {
			stream_close(leaudio->send_report_stream);
			stream_destroy(leaudio->send_report_stream);
			leaudio->send_report_stream = NULL;
		}
	}

	//media_tool_exit(&leaudio->aadt_session_set);

	return 0;
}

void leaudio_check_channel_output(bool speaker_update)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (!leaudio || !leaudio->playback_player)
		return;

	//int L =0, R =0;
	
	//audio_speaker_out_select(&L, &R);

	if (speaker_update)
	{
		//audio_system_set_lr_channel_enable(L, R);
	}

	//media_player_set_effect_output_mode(leaudio->playback_player, audio_channel_sel_track());
}

void leaudio_volume_set(int vol, bool set_to_bt)
{
	int volume = vol;
	struct leaudio_app_t* leaudio = leaudio_get_app();

	u8_t max = audio_policy_get_max_volume(AUDIO_STREAM_LE_AUDIO_MUSIC);

	if (volume >= max) {
		volume = max;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	} else if(volume <= 0) {
		volume = 0;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
	}

	int stream_type = AUDIO_STREAM_LE_AUDIO;

	if (leaudio->cur_scene == SCENE_LE_MUSIC){
		stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;
	}
	
	SYS_LOG_INF("vol=%d/%d, sync=%d\n", volume, max, volume);
	volume = system_volume_set(stream_type, vol, false);

	if(set_to_bt)
		bt_manager_umr_volume_set(vol);

	return;
}



static void leaudio_volume_adjust(int adjust)
{
	if(0 == adjust)
		return;
	
	struct leaudio_app_t* leaudio = leaudio_get_app();
	int stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;

	if (leaudio->current_scene == SCENE_LE_CALL)
		stream_type = AUDIO_STREAM_LE_AUDIO;

	int old_volume = system_volume_get(stream_type);
	int new_volume = old_volume + adjust;
	if(new_volume < 0){
		new_volume = 0;
		system_volume_set(stream_type, new_volume, false);
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);	
	}
	else if(old_volume == system_volume_set(stream_type, new_volume, false))
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	
	bt_manager_umr_volume_set(new_volume);
#if 0
	volume = system_volume_get(stream_type);
	if(volume >= CFG_MAX_BT_MUSIC_VOLUME)
	{
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	}
	else if(volume <= 0)
	{
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
	}
#endif	
}

#include <sdfs.h>

void leaudio_media_event_proc(struct app_msg *msg)
{	
	switch (msg->cmd) 
	{
		case BTPLAYER_CMD_MEDIA_PAUSE:
		{
			SYS_LOG_INF("pause\n");
			bt_manager_umr_media_pause();
			/*FIXME filter media stream*/
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
			break;
		}
		
		case BTPLAYER_CMD_MEDIA_PLAY:
		{
			SYS_LOG_INF("play\n");
			bt_manager_umr_media_play();
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
			/*FIXME filter/unfilter media stream*/
			break;
		}

		case BTPLAYER_CMD_MEDIA_RESTART:
			SYS_LOG_INF("media restart\n");
			leaudio_stop_playback();
			leaudio_start_playback();
			break;

		case BTPLAYER_CMD_MEDIA_PLAY_PREV: 
		{
			SYS_LOG_INF("prev");
			bt_manager_umr_media_play_previous();
			/*FIXME filter media stream*/
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);
			break;
		}

		case BTPLAYER_CMD_MEDIA_PLAY_NEXT:
		{
			SYS_LOG_INF("next");
			bt_manager_umr_media_play_next();
			/*FIXME filter media stream*/
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NEXT, NULL, 0);
			break;
		}

		case BTPLAYER_CMD_VOLUME_UP:	
		{
			SYS_LOG_INF("up");
			leaudio_volume_adjust(1);
			break;
		}

		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			SYS_LOG_INF("down");
			leaudio_volume_adjust(-1);
			break;
		}

		case BTPLAYER_CMD_VOLUME_SET:
		{
			int volume = 0;
			memcpy(&volume, msg->ptr, sizeof(volume));
			leaudio_volume_set(volume, false);
			break;
		}

		case BTPLAYER_CMD_VOLUME_SET_SYNC_BT:
		{
			int volume = 0;
			memcpy(&volume, msg->ptr, sizeof(volume));
			leaudio_volume_set(volume, true);
			break;
		}

		/* CALL VIEW */
		case BTPLAYER_CMD_ACCEPT_CALL:
		{
			SYS_LOG_INF("accept call");
			bt_manager_umr_call_accept();
			break;
		}

		case BTPLAYER_CMD_REJECT_CALL:
		{
			SYS_LOG_INF("reject call");
			bt_manager_umr_call_terminate();
			break;
		}

		case BTPLAYER_CMD_HANG_UP_CALL:
		{
			SYS_LOG_INF("hangup call");
			bt_manager_umr_call_terminate();
			break;
		}

		case BTPLAYER_CMD_KEEP_CALL_RELEASE_3WAY:
		{
			SYS_LOG_INF("keep call release 3way");
			break;
		}

		case BTPLAYER_CMD_HOLD_CALL_ACTIVE_3WAY:
		{
			SYS_LOG_INF("hold call active 3way");
			break;
		}

    	case BTPLAYER_CMD_HANGUP_CALL_ACTIVE_3WAY:
		{
			SYS_LOG_INF("hangup call active 3way");
			break;
		}

		case BTPLAYER_CMD_SWITCH_CALL_OUT:
		{
			SYS_LOG_INF("switch call out");
			break;
		}

		case BTPLAYER_CMD_PRE_STOP:
		{
			SYS_LOG_INF("pre stop");
			leaudio_pre_stop_playback();
			break;
		}
		case BTPLAYER_CMD_MEDIA_MIC_ON:
		case BTPLAYER_CMD_MEDIA_MIC_OFF:
		{
			SYS_LOG_INF("mic mute switch");
			leaudio_switch_mic_mute();
			break;
		}
#if 0
		case BTPLAYER_CMD_EQ_SWITCH:
		{
			struct leaudio_app_t* leaudio = leaudio_get_app();
			static int test_option = 0;
			
			if(0 == test_option)		/*VGeq2*/
			{
				media_voice_us_effect_set_geq("smiclea.adt", "LEA_VGEQ", "VGeq2", leaudio->capture_player);
			}
			else if(1 == test_option)	/*usreq*/
			{
				struct eq_band_setting bands[1];
				bands[0].cutoff = 1000;
				bands[0].q = 700;
				bands[0].gain = 1;
				bands[0].type = LOWPASS;
				media_voice_us_effect_set_usereq("smiclea.adt", "LEA_VGEQ", bands, 1, leaudio->capture_player);
			}
			else if(2 == test_option)  /*Normal*/
			{
				media_voice_us_effect_set_geq("smiclea.adt", "LEA_VGEQ", "Normal", leaudio->capture_player);
			}
			test_option = (test_option+1)%3;
		}
		break;
#if 0
		case BTPLAYER_CMD_AUDIO_INPUT_SWITCH:
		#if 0
		audio_system_set_nrf_enable(!audio_system_get_nrf_enable());
		SYS_LOG_INF("switch nrf:%d", audio_system_get_nrf_enable());
		#endif
		#if 0
		{
			int level = audio_system_get_nrf_level();
			level ++;
			if (level > 5) {
				level = 0;
			}
			audio_system_set_nrf_level(level);
			SYS_LOG_INF("set nrf level:%d", audio_system_get_nrf_level());
		}
		#endif
		break;
#endif

#endif

		default:
		{
			SYS_LOG_ERR("unknow msg cmd %d\n", msg->cmd);
			break;
		}
	}
}
