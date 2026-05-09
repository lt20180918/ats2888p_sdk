/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief live media
 */

#include "live.h"
#include "buffer_stream.h"
#include "ringbuff_stream.h"
#include "audio_record.h"
#include "media_mem.h"


static void _live_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	SYS_LOG_INF("event %d\n", event);
	switch (event) {
	case PLAYBACK_EVENT_STOP_ERROR:
		send_msg_to_btplayer(MSG_LIVE_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);
		break;
	default:
		break;
	}
}

static io_stream_t _live_create_download_stream(void)
{
	int ret = 0;
	io_stream_t input_stream = NULL;

	input_stream = ringbuff_stream_create_ext(
			media_mem_get_cache_pool(INPUT_PLAYBACK, AUDIO_STREAM_USOUND_LIVE_DOWN),
			media_mem_get_cache_pool_size(INPUT_PLAYBACK, AUDIO_STREAM_USOUND_LIVE_DOWN));
	if (!input_stream) {
		goto exit;
	}

	ret = stream_open(input_stream, MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
	if (ret) {
		stream_destroy(input_stream);
		input_stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF(" %p\n", input_stream);
	return	input_stream;
}

int live_download_start_play(void)
{
	live_context_t *live = live_get_context();
	media_init_param_t init_param;
	media_playback_param_t playback;
	int threshold_us = 6000 + audio_policy_get_urgent_fadeout_time(AUDIO_STREAM_USOUND_LIVE_DOWN) * 1000;
	io_stream_t download_stream = NULL;

	if (!live)
		return -1;

	if (live->player) {
		SYS_LOG_INF(" already open\n");
		return 0;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&playback, 0, sizeof(playback));
	init_param.playback = &playback;

	download_stream = _live_create_download_stream();
	if (!download_stream) {
		SYS_LOG_ERR("download stream creation failed\n");
		goto err_exit;
	}

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_USOUND_LIVE_DOWN;	
	init_param.dumpable = 0;
	init_param.event_notify_handle = _live_play_event_callback;
	playback.format = PCM_TYPE;
	playback.input_stream = download_stream;
	playback.output_stream = NULL;
	playback.channels = 2;
	playback.sample_rate = 48;
	playback.sample_bits = 24;

#ifdef CONFIG_MUSIC_EFFECT
//	init_param.music_effect_enable = 1;
//	memcpy(init_param.music_effect_name, "music.adt", sizeof("music.adt"));
#endif

	live->player = media_player_open(&init_param);
	if (!live->player) {
		SYS_LOG_ERR("media open failed\n");
		goto err_exit;
	}

	live->download_stream = download_stream;
	SYS_LOG_INF("sucessed %p %u", live->player, os_uptime_get_32());

	media_player_fade_in(live->player, 60);

	//media_player_set_effect_enable(live->player, live->dae_enalbe);

	media_player_set_audio_latency(live->player, threshold_us);

	media_player_play(live->player);

    //wait player ready
    os_sleep(20);
	uac_set_download_stream(live->download_stream);
	live->playing = 1;

	return 0;

err_exit:
	if (download_stream) {
		stream_close(download_stream);
		stream_destroy(download_stream);
	}
	SYS_LOG_INF("failed\n");
	return -1;
}

void live_download_stop_play(void)
{
	live_context_t *live = live_get_context();

	if (!live)
		return;

	if (!live->player)
		return;
	media_player_fade_out(live->player, 60);

	/** reserve time to fade out*/
	os_sleep(60 + 30);
	uac_set_download_stream(NULL);

	media_player_stop(live->player);

	media_player_close(live->player);

	SYS_LOG_INF(" %p ok\n", live->player);

	live->player = NULL;

	if (live->download_stream) {
		stream_close(live->download_stream);
		stream_destroy(live->download_stream);
		live->download_stream = NULL;
	}

	live->playing = 0;
}

static io_stream_t _live_create_upload_stream(int mem_type, int stream_type)
{
	int ret = 0;
	io_stream_t stream = ringbuff_stream_create_ext(
	    media_mem_get_cache_pool(mem_type, stream_type),
	    media_mem_get_cache_pool_size(mem_type, stream_type));

	if (!stream) {
		goto exit;
	}

	ret = stream_open(stream, MODE_IN_OUT);
	if (ret) {
		stream_destroy(stream);
		stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF(" %p\n", stream);
	return stream;
}

int live_upload_start_play(void)
{
	live_context_t *live = live_get_context();
	media_capture_param_t capture;
	media_init_param_t init_param;

	if (!live || live->upload_stream)
		return -1;

	live->upload_stream = _live_create_upload_stream(OUTPUT_CAPTURE, AUDIO_STREAM_USOUND_LIVE_UP);
	if (!live->upload_stream) {
		SYS_LOG_ERR("upload stream creation failed\n");
		goto err_exit;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&capture, 0, sizeof(capture));
	init_param.capture = &capture;

	init_param.type = MEDIA_SRV_TYPE_CAPTURE;
	init_param.stream_type = AUDIO_STREAM_USOUND_LIVE_UP;
	init_param.event_notify_handle = NULL;
	init_param.dumpable = 0;
	capture.format = PCM_TYPE;
	capture.sample_rate_input = 48;
	capture.sample_rate_output = 48;
	capture.sample_bits = 24;
	capture.channels_input = 2;
	capture.channels_output = 2;
	//capture.bit_rate = 384;
	capture.output_stream = live->upload_stream;

	live->player_up = media_player_open(&init_param);
	if (!live->player_up) {
		SYS_LOG_ERR("player open failed\n");
		goto err_exit;
	}

	uac_set_upload_stream(live->upload_stream);

	media_player_play(live->player_up);

	return 0;

err_exit:
	if (live->upload_stream) {
		stream_close(live->upload_stream);
		stream_destroy(live->upload_stream);
		live->upload_stream = NULL;
	}

	SYS_LOG_INF("failed\n");
	return -1;
}

void live_upload_stop_play(void)
{
	live_context_t *live = live_get_context();

	if (!live)
		return;

	uac_set_upload_stream(NULL);

	if (live->player_up) {
		media_player_stop(live->player_up);
		media_player_close(live->player_up);
		live->player_up = NULL;
	}

	if (live->upload_stream) {
		stream_close(live->upload_stream);
		stream_destroy(live->upload_stream);
		live->upload_stream = NULL;
	}

	live->upload_stream = NULL;
}
