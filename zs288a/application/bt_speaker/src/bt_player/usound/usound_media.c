/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief usound media
 */

#include "usound.h"
#include "buffer_stream.h"
#include "ringbuff_stream.h"
#include "audio_record.h"
#include "media_mem.h"

#define CONFIG_USOUND_MIC


static void _usound_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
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

static io_stream_t _usound_create_download_stream(void)
{
	int ret = 0;
	io_stream_t input_stream = NULL;

	input_stream = ringbuff_stream_create_ext(
			media_mem_get_cache_pool(INPUT_PLAYBACK, AUDIO_STREAM_USOUND),
			media_mem_get_cache_pool_size(INPUT_PLAYBACK, AUDIO_STREAM_USOUND));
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

static io_stream_t _usound_create_upload_stream(u8_t sample_bits)
{
	usound_context_t *usound = usound_get_context();

	struct audio_record_t *audio_record = NULL;
	io_stream_t upload_stream = NULL;
	uint8_t sample_rate_khz, channels;

	usound->sample_bits = sample_bits;
	if(usound->sample_bits == 16) {
		sample_bits = AUDIO_FORMAT_PCM_16_BIT;
	}
	else if(usound->sample_bits == 24) {
		sample_bits = AUDIO_FORMAT_PCM_24_BIT;
	}
	else {
		sample_bits = AUDIO_FORMAT_PCM_32_BIT;
	}
	channels = AUDIO_MODE_MONO;

	//sample_rate_khz = CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01/1000;
	sample_rate_khz = 48;
	SYS_LOG_INF("sample_rate %d, sample_bits %d, channels %d", sample_rate_khz, sample_bits, channels);
	audio_record = audio_record_create(AUDIO_STREAM_USOUND, sample_rate_khz, sample_rate_khz,
        sample_bits, channels, NULL);
	if (!audio_record) {
		goto exit;
	}

	usound->audio_record = audio_record;
	upload_stream = audio_record_get_stream(audio_record);

exit:
	SYS_LOG_INF(" %p\n", upload_stream);
	return	upload_stream;
}

int usound_download_start_play(void)
{
	usound_context_t *usound = usound_get_context();
	//btplayer_context_t *ctx = btplayer_get_context();
	media_init_param_t init_param;
	media_playback_param_t playback;
	int threshold_us = 6000 + audio_policy_get_urgent_fadeout_time(AUDIO_STREAM_USOUND) * 1000;
	io_stream_t download_stream = NULL;

	if (!usound)
		return -1;

	if (auracast_bmr_sink_inited())
		thread_timer_stop(&usound->broadcast_switch_timer);

	if (auracast_bmr_sink_inited()) {
		//notify music start
		SYS_LOG_INF("notify music start\n");
		btplayer_auracast_bmr_to_bms();
		return 0;
	}

	if (usound->player) {
		SYS_LOG_INF(" already open\n");
		return 0;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&playback, 0, sizeof(playback));
	init_param.playback = &playback;

	download_stream = _usound_create_download_stream();
	if (!download_stream) {
		SYS_LOG_ERR("download stream creation failed\n");
		goto err_exit;
	}

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_USOUND;	
	init_param.dumpable = 1;
	init_param.event_notify_handle = _usound_play_event_callback;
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

	usound->player = media_player_open(&init_param);
	if (!usound->player) {
		SYS_LOG_ERR("media open failed\n");
		goto err_exit;
	}

	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	broadcast_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));

	usound->download_stream = download_stream;
	SYS_LOG_INF("sucessed %p %u", usound->player, os_uptime_get_32());

	media_player_fade_in(usound->player, 60);

	//media_player_set_effect_enable(usound->player, usound->dae_enalbe);

	media_player_set_audio_latency(usound->player, threshold_us);

	media_player_play(usound->player);

    //wait player ready
    os_sleep(20);
	uac_set_download_stream(usound->download_stream);
	usound->playing = 1;

	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);

	return 0;

err_exit:
	if (download_stream) {
		stream_close(download_stream);
		stream_destroy(download_stream);
	}
	SYS_LOG_INF("failed\n");
	return -1;
}

void usound_download_stop_play(void)
{
	usound_context_t *usound = usound_get_context();
	//btplayer_context_t *ctx = btplayer_get_context();

	if (!usound)
		return;

	if (!usound->player)
		return;
	media_player_fade_out(usound->player, 60);

	/** reserve time to fade out*/
	os_sleep(60 + 30);
	uac_set_download_stream(NULL);

	media_player_stop(usound->player);

	media_player_close(usound->player);

	SYS_LOG_INF(" %p ok\n", usound->player);

	usound->player = NULL;

	if (usound->download_stream) {
		stream_close(usound->download_stream);
		stream_destroy(usound->download_stream);
		usound->download_stream = NULL;
	}

	usound->playing = 0;

	if (auracast_bms_source_inited()) {
		thread_timer_start(&usound->broadcast_switch_timer, 3000, 0);
	}
	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
}

int usound_upload_start_play(u8_t sample_bits)
{
	usound_context_t *usound = usound_get_context();

	if (!usound || usound->upload_stream)
		return -1;

	usound->upload_stream = _usound_create_upload_stream(sample_bits);
	if (!usound->upload_stream) {
		SYS_LOG_ERR("upload stream creation failed\n");
		goto err_exit;
	}

	uac_set_upload_stream(usound->upload_stream);

	audio_record_start(usound->audio_record);

	return 0;

err_exit:
	if (usound->upload_stream) {
		stream_close(usound->upload_stream);
		stream_destroy(usound->upload_stream);
		usound->upload_stream = NULL;
	}

	SYS_LOG_INF("failed\n");
	return -1;
}

void usound_upload_stop_play(void)
{
	usound_context_t *usound = usound_get_context();

	if (!usound || !usound->audio_record)
		return;
	
	uac_set_upload_stream(NULL);
	audio_record_stop(usound->audio_record);

	audio_record_destory(usound->audio_record);

	usound->audio_record = NULL;
	usound->upload_stream = NULL;
}
