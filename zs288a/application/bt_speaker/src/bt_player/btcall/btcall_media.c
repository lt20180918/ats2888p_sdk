/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt call media
 */
#include <msg_manager.h>
#include <thread_timer.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ringbuff_stream.h>
#include "media_mem.h"
#include "btcall.h"
#include <dsp_hal.h>

#include <property_manager.h>

uint8_t btcall_efx_stream_type = AUDIO_STREAM_VOICE;


static void _bt_call_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	SYS_LOG_INF("event %d\n", event);
	switch (event) {
	case PLAYBACK_EVENT_STOP_ERROR:
        send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);
		break;
	default:
		break;
	}
}

static void _bt_call_check_speaker_update(void)
{
	struct btcall_app_t *btcall = btcall_get_app();

	if (!btcall )
		return;

	//int L =0, R =0;
	
	//audio_speaker_out_select(&L, &R);

	//audio_system_set_lr_channel_enable(L, R);
}


static io_stream_t _bt_call_sco_create_inputstream(void)
{
	int ret = 0;
	io_stream_t input_stream = NULL;

	input_stream = ringbuff_stream_create_ext(
			media_mem_get_cache_pool(INPUT_PLAYBACK, AUDIO_STREAM_VOICE),
			media_mem_get_cache_pool_size(INPUT_PLAYBACK, AUDIO_STREAM_VOICE));

	if(!input_stream) {
		goto exit; 
	}

	ret = stream_open(input_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
	if (ret) {
		stream_destroy(input_stream);
		input_stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF(" %p ",input_stream);
	return 	input_stream;
}

void btcall_start_play(void)
{
	media_init_param_t init_param;
    media_playback_param_t playback;
    media_capture_param_t capture;
	u8_t codec_id = 0;
	u8_t sample_rate = 0;
	//void *pbuf = NULL;
	//int size;
	struct btcall_app_t *btcall = btcall_get_app();
	struct bt_audio_chan *bt_chan = &btcall->bt_chan;
   // const void *dae_param = NULL;
   // const void *aec_param = NULL;

	if(!btcall)
		return;
	
	SYS_LOG_INF("### btcall play start.\n");

	SYS_LOG_INF("Clear leaudio ref");
	//media_player_set_session_ref(NULL);


	codec_id = audio_codec_type_2_media_type(bt_manager_hfp_get_format());
	sample_rate = bt_manager_hfp_get_sample_rate();

	if (btcall->player) {
		btcall_stop_play();
		SYS_LOG_INF("already open\n");
	}

	memset(&init_param, 0, sizeof(init_param));
    memset(&playback, 0, sizeof(playback));
    memset(&capture, 0, sizeof(capture));
    init_param.playback = &playback;
    init_param.capture = &capture;

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK_AND_CAPTURE;
	init_param.stream_type = AUDIO_STREAM_VOICE;
	init_param.event_notify_handle = _bt_call_play_event_callback;
    init_param.support_tws = 0;
	init_param.dumpable = 1;

	if (!btcall->upload_stream_outer) {
		btcall->upload_stream = bt_manager_br_source_stream_create(bt_chan);
		if (!btcall->upload_stream) {
			SYS_LOG_INF("stream create failed");
			goto err_exit;
		}

		if (stream_open(btcall->upload_stream, MODE_OUT)) {
			stream_destroy(btcall->upload_stream);
			btcall->upload_stream = NULL;
			SYS_LOG_INF("stream open failed ");
			goto err_exit;
		}
	}

    //SYS_LOG_INF("codec_id: %d sample_rate %d, data witdh: %u, fade in: %u, fade out: %u\n",
    //    codec_id, sample_rate,
    //    btcall->user_settings.BS_DataWidth,
    //    btcall->user_settings.BS_Fadein_Continue_Time,
    //    btcall->user_settings.BS_Fadeout_Continue_Time);

	btcall->bt_stream = _bt_call_sco_create_inputstream();
	playback.format = codec_id;
	playback.sample_rate = sample_rate;
	playback.input_stream = btcall->bt_stream;
	playback.output_stream = NULL;
    playback.sample_bits = 4 * 8;
	if (audio_policy_get_out_audio_mode(init_param.stream_type) == AUDIO_MODE_STEREO) {
		playback.channels = 2;
	} else {
		playback.channels = 1;
	}

	capture.format = codec_id;
#ifdef CONFIG_BT_CALL_CVSD_RESAMPLE_TO_16KHZ
	capture.sample_rate_input = 16;
	capture.sample_rate_output = 16;
#else
    capture.sample_rate_input = sample_rate;
	capture.sample_rate_output = sample_rate;
#endif
	capture.input_stream = NULL;
	capture.output_stream = btcall->upload_stream;
	if (codec_id == MSBC_TYPE) {
		capture.bit_rate = 26;
	}

	//if (audio_policy_get_record_audio_mode(init_param.stream_type, init_param.efx_stream_type) == AUDIO_MODE_STEREO) {
	//if (audio_policy_get_record_audio_mode(init_param.stream_type) == AUDIO_MODE_STEREO) {
		capture.channels_input = 2;
	//} else {
	//	init_param.capture_channels_input = 1;
	//}
	capture.channels_output = 1;
	capture.sample_bits = 32;

#if 0 /*dump decode raw stream data*/
	init_param.asqt_dump_dec_raw_to_plc = 1;
#endif

#if 0 /*dump encode out data*/
	init_param.asqt_dump_enc_out_to_mic_dae = 1;
#endif

#ifdef CONFIG_VOICE_EFFECT
	init_param.voice_effect_upstream_enable = 1;
	memcpy(init_param.voice_effect_upstream_name, "dmiclea.bin", sizeof("dmiclea.bin"));
#endif

	btcall->player = media_player_open(&init_param);
	if (!btcall->player) {
		goto err_exit;
	}

	audio_system_mute_microphone(btcall->mic_mute);
	_bt_call_check_speaker_update();

	media_player_fade_in(btcall->player, 350);

	//media_player_set_record_fade(btcall->player, FADE_STA_IN, 100);

	//media_tool_init(&btcall->aadt_session_set, btcall->player, AUDIO_STREAM_VOICE);

	media_player_play(btcall->player);

	if(bt_manager_hfp_get_status() == BT_CALL_STATUS_ONGOING)
	{
		media_player_set_hfp_connected(btcall->player, true);
	}

    //sleep to drop noise from phone at startup, BUG02920271
    os_sleep(200);
	bt_manager_br_sink_stream_set(bt_chan, btcall->bt_stream);
	SYS_LOG_INF("open sucessed %p ",btcall->player);

	return;

err_exit:
	if (btcall->upload_stream && !btcall->upload_stream_outer) {
		stream_close(btcall->upload_stream);
		stream_destroy(btcall->upload_stream);
		btcall->upload_stream = NULL;
	}

	SYS_LOG_ERR("open failed \n");
	return;
}

void btcall_stop_play(void)
{
	struct btcall_app_t *btcall = btcall_get_app();
	
	SYS_LOG_INF("### btcall play stop.\n");
	if (!btcall)
		return;
	
	if (!btcall->player) {
		return;
	}

    int fade_time = 10;
	media_player_fade_out(btcall->player, fade_time);

	/** reserve time to fade out*/
	os_sleep(fade_time + 20);

	bt_manager_br_sink_stream_set(&btcall->bt_chan, NULL);

	if (btcall->bt_stream) {
		stream_close(btcall->bt_stream);
	}

	media_player_stop(btcall->player);

	media_player_close(btcall->player);

	if (btcall->upload_stream && !btcall->upload_stream_outer) {
		stream_close(btcall->upload_stream);
		stream_destroy(btcall->upload_stream);
		btcall->upload_stream = NULL;
	}

	if (btcall->bt_stream) {
		stream_destroy(btcall->bt_stream);
		btcall->bt_stream = NULL;
	}

	//media_tool_exit(&btcall->aadt_session_set);


	SYS_LOG_INF(" %p ok \n",btcall->player);

	btcall->player = NULL;

}

int btcall_handle_enable(struct bt_audio_report *rep)
{
	struct bt_audio_chan *bt_chan = &btcall_get_app()->bt_chan;

	bt_chan->handle = rep->handle;
	bt_chan->id = rep->id;

	return 0;
}

void btcall_media_mutex_stop(void)
{
	struct btcall_app_t *btcall = btcall_get_app();

	SYS_LOG_INF("### mutex stop.\n");
	if (btcall->player) 
	{
		if(btcall->sco_established)
		{
			btcall->need_resume_play = 1;
			btcall_stop_play();
		}
	}
}

void btcall_media_mutex_resume(void)
{
	struct btcall_app_t *btcall = btcall_get_app();

	SYS_LOG_INF("### mutex resume, need_resume_play=%d, sco_established=%d.\n", btcall->need_resume_play, btcall->sco_established);
	if (btcall->need_resume_play) 
	{
		btcall->need_resume_play = 0;
		if(btcall->sco_established)
		{
			btcall_start_play();
		}
	}
}

