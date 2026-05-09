/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio_input media
 */

#include "audio_input.h"
#include "buffer_stream.h"
#include "ringbuff_stream.h"
#include "media_mem.h"
#include <audio_record.h>
#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#endif

#include <dsp_hal.h>

#include <property_manager.h>

#define SAMPLE_BITS_DEF    32 /*16 or 32*/
#define INPUT_CHANNELS      2 /*1 or 2*/ /* see main\system_audio_policy.c */

/* Note:
 * AUDIO_INPUT_MODE_I2SRX mode, when I2SRx as slave mode, and Dac output, the noise will be large than 10uV at AP test.
 * (Because AP's bclk 3MHz (bclk most, mclk 12MHz less) will interference Dac output pins.)
 * So it is better to use master mode (so AP's bclk is IN Pin) at AP test, and AP's mclk set to Exteral.
 */

static io_stream_t _audio_input_create_inputstream(struct audio_input_app_t *audio_input, int stream_type)
{
	io_stream_t input_stream = NULL;
	int ret = 0;

    if(stream_type != AUDIO_STREAM_LINEIN) {
        audio_input->audio_input_record = audio_record_create(stream_type, audio_input->sample_rate_khz, audio_input->sample_rate_khz,
            AUDIO_FORMAT_PCM_24_BIT, AUDIO_MODE_STEREO, NULL);

        if(!audio_input->audio_input_record) {
    		goto exit;
        }

        input_stream = audio_record_get_stream(audio_input->audio_input_record);
    } else {
    	input_stream = ringbuff_stream_create_ext(
    		media_mem_get_cache_pool(INPUT_PLAYBACK, stream_type),
    		media_mem_get_cache_pool_size(INPUT_PLAYBACK, stream_type));

    	if (!input_stream) {
    		goto exit;
    	}
    	
    	ret = stream_open(input_stream, MODE_IN_OUT);
    	if (ret) {
    		stream_destroy(input_stream);
    		input_stream = NULL;
    		goto exit;
    	}
    }

exit:
	SYS_LOG_INF(" %p\n", input_stream);
	return	input_stream;
}

static void _audio_input_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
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

void audio_input_start_play(void)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();
	//btplayer_context_t *ctx = btplayer_get_context();
    int stream_type = audio_input_get_stream_type(audio_input->audio_input_mode);
	media_init_param_t init_param;  
	media_playback_param_t playback;
	io_stream_t input_stream = NULL;
	
	if (!audio_input)
		return;

	if (audio_input->player) {
		SYS_LOG_INF(" player already open ");
		return;
	}

	if (thread_timer_is_running(&audio_input->broadcast_switch_timer))
		thread_timer_stop(&audio_input->broadcast_switch_timer);

	if (auracast_bmr_sink_inited()) {
		//notify music start
		SYS_LOG_INF("notify music start\n");
		btplayer_auracast_bmr_to_bms();
		return;
	}

	memset(&init_param, 0, sizeof(media_init_param_t));
	memset(&playback, 0, sizeof(playback));
	init_param.playback = &playback;

	input_stream = _audio_input_create_inputstream(audio_input, stream_type);
	if(input_stream == NULL){
		SYS_LOG_INF(" _audio_input_create_inputstream failed! ");
		return;
	}

    audio_input->need_restart_play = 0;
	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = stream_type;
	init_param.effect_type = MEDIA_EFFECT_SUB_TYPE_LINEIN;
    init_param.dumpable = 1;
    init_param.event_notify_handle = _audio_input_play_event_callback;
	playback.format = PCM_TYPE;
	playback.input_stream = input_stream;
	playback.output_stream = NULL;
	playback.channels = 2;
	playback.sample_rate = audio_input->sample_rate_khz;
	playback.sample_bits = 32;

	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_LINEIN);
	broadcast_set_effect_type(MEDIA_EFFECT_SUB_TYPE_LINEIN);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_MUSIC), 1));

	audio_input->player = media_player_open(&init_param);
	if (!audio_input->player) {
		SYS_LOG_ERR("player open failed\n");
		goto err_exit;
	}

	audio_input->audio_input_stream = input_stream;
    media_player_fade_in(audio_input->player, 60);

	media_player_play(audio_input->player);

    if(audio_input->audio_input_record) {
        audio_record_start(audio_input->audio_input_record);
    }

	audio_input->playing = 1;
	
	SYS_LOG_INF("player open sucessed %p ", audio_input->player);
	SYS_LOG_INF("Audio Input Play Started");

	return;

err_exit:
	
	if (input_stream) {
		stream_close(input_stream);
		stream_destroy(input_stream);
	}

}

void audio_input_stop_play(void)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();
	//btplayer_context_t *ctx = btplayer_get_context();

	if (!audio_input)
		return;

	if (!audio_input->player)
		return;

	media_player_fade_out(audio_input->player, 60);

	/* reserve time to fade out */
	os_sleep(60 + 30);

    if(audio_input->audio_input_record) {
		audio_record_stop(audio_input->audio_input_record);
    }

	media_player_stop(audio_input->player);

	media_player_close(audio_input->player);

	audio_input->playing = 0;

	audio_input->player = NULL;

    if(audio_input->audio_input_record) {
        audio_record_destory(audio_input->audio_input_record);
        audio_input->audio_input_record = NULL;
        audio_input->audio_input_stream = NULL;
    } else {
    	if (audio_input->audio_input_stream) {
    		stream_close(audio_input->audio_input_stream);
    		stream_destroy(audio_input->audio_input_stream);
    		audio_input->audio_input_stream = NULL;
    	}
    }

	if (auracast_bms_source_inited()) {
		thread_timer_start(&audio_input->broadcast_switch_timer, 3000, 0);
	}

	SYS_LOG_INF("Audio Input Play Stopped");
}

