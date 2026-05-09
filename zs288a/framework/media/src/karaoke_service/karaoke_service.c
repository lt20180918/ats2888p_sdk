/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief system service karaoke.
*/

#include <ringbuff_stream.h>
#include <audio_system.h>
#include <audio_track.h>
#include <audio_record.h>
#include <audio_processor.h>
#include "karaoke_service_inner.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "karaoke"
#endif

typedef struct {
    karaoke_srv_handle_t handle[KARAOKE_SRV_MAX_HANDLE];
} karaoke_srv_context_t;

static karaoke_srv_context_t karaoke_srv_ctx;

static inline karaoke_srv_context_t *karaoke_srv_get_ctx(void)
{
    return &karaoke_srv_ctx;
}

static const media_srv_control_func_t karaoke_service_ops = {
	.play = karaoke_service_play,
	.data_process = karaoke_service_data_process,
	.pause = karaoke_service_pause,
	.resume = karaoke_service_resume,
	.stop = karaoke_service_stop,
	.close = karaoke_service_close,
	.seek = NULL,
	.get_parameter = karaoke_service_get_parameter,
	.set_parameter = karaoke_service_set_parameter,
};

static int _karaoke_match_handle_unused(karaoke_srv_handle_t *handle, int pattern)
{
	return ((handle->flag & pattern) == 0);
}

static karaoke_srv_handle_t *_karaoke_service_handle_find(karaoke_srv_context_t *ctx,
															 match_func_t match_func,
															 int pattern)
{
	int i;
	karaoke_srv_handle_t *handle = NULL;

	if (match_func == NULL || pattern == 0) return handle;

	for (i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
		if (match_func((void *) (&ctx->handle[i]), pattern)) {
			handle = &ctx->handle[i];
		}
	}
	return handle;
}

static int _karaoke_service_create_outstream(karaoke_srv_handle_t *handle)
{
    uint8_t lrm_align = 0;
    int aout_channel;
    int monitor_channel;

    aout_channel = audio_policy_get_out_channel_type(handle->stream_type);
    monitor_channel = audio_policy_get_out_channel_type(AUDIO_STREAM_MONITOR);
    if(audio_policy_get_output_support_multi_track(handle->stream_type) && (aout_channel != monitor_channel)) {
        lrm_align = 1;
    }

	handle->audio_track = audio_track_create(handle->stream_type,
								handle->sample_rate, AUDIO_FORMAT_PCM_32_BIT,
								AUDIO_MODE_STEREO | (lrm_align << 4),
								NULL, NULL, NULL);

	if (!handle->audio_track) {
		SYS_LOG_ERR("audio_track_create failed");
		return -1;
	}

    audio_track_set_pcmbuf_threshold(handle->audio_track);
    //audio_track_set_hw_trigger(handle->audio_track);
	audio_track_set_fifo_src(handle->audio_track, true, NULL);

    audio_track_start(handle->audio_track);

    if(monitor_channel && (aout_channel != monitor_channel)) {
        handle->audio_track_monitor = audio_track_create(AUDIO_STREAM_MONITOR,
    								handle->sample_rate, AUDIO_FORMAT_PCM_32_BIT,
    								AUDIO_MODE_STEREO,
    								NULL, NULL, NULL);

    	if (!handle->audio_track_monitor) {
    		SYS_LOG_ERR("audio_track_create failed");
    		return -1;
    	}

        audio_track_set_pcmbuf_threshold(handle->audio_track_monitor);
        //audio_track_set_hw_trigger(handle->audio_track_monitor);
    	audio_track_set_fifo_src(handle->audio_track_monitor, true, NULL);

        audio_track_start(handle->audio_track_monitor);
    }
	return 0;
}

static int _karaoke_service_create_instream(karaoke_srv_handle_t *handle, media_init_param_t *param)
{
	handle->audio_record = audio_record_create(handle->stream_type, handle->sample_rate, handle->sample_rate,
        AUDIO_FORMAT_PCM_24_BIT | AUDIO_RECORD_OUTPUT_TO_DSP, AUDIO_MODE_STEREO, NULL);

    if(handle->audio_record) {
        audio_record_start(handle->audio_record);
        return 0;
    }
    return  -1;
}

static int _karaoke_service_handle_init(karaoke_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	media_init_param_t *param = (media_init_param_t*)srv_param->user_param;
    int ret;

	memset(handle, 0, sizeof(karaoke_srv_handle_t));
	handle->sample_rate = 48;
    handle->stream_type = param->stream_type;
	handle->ops = &karaoke_service_ops;
	handle->media_srv_handle = srv_param->mediasrv_handle;

    ret = _karaoke_service_create_outstream(handle);
    if (ret < 0) {
		goto ERROUT;
	}

	ret = _karaoke_service_create_instream(handle, param);
    if (ret < 0) {
		goto ERROUT;
	}

    ret = karaoke_processor_init(handle, param);
	if (ret < 0) {
		goto ERROUT;
	}

	MEDIA_SRV_SET_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);
	return 0;

ERROUT:
    SYS_LOG_ERR("failed\n");
    karaoke_service_close(handle);
    return -EINVAL;
}

static int _karaoke_set_status(karaoke_srv_handle_t *handle, unsigned int status)
{
	handle->status.status = status;
	return 0;
}

void karaoke_do_event(karaoke_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len)
{
	_media_service_notify_event(handle->media_srv_handle, event, param, param_len);
}

static void _karaoke_service_postprocessor_open(karaoke_srv_handle_t *handle, media_init_param_t *param)
{
	audio_postprocessor_init_param_t processor_param = {
		.stream_type = handle->stream_type,
		//.stream_effect = audio_policy_get_out_effect_type (
		//		param->stream_type, param->efx_stream_type,
		//		handle->tws_observer != NULL),
	    .stream_effect = param->effect_type, //fixme?
		.sample_rate = 48,
		.sample_bits = 32,
		.frac_bits = 0,
		.channels = 2,
		.format = 0,
	};

	handle->post_processor = audio_karaoke_processor_open(&processor_param);
}

static void _karaoke_service_postprocessor_close(karaoke_srv_handle_t *handle)
{
	if (handle->post_processor)
		audio_processor_close(handle->post_processor);
}

void *karaoke_service_open(media_srv_init_param_t *srv_param)
{
	karaoke_srv_context_t *ctx = karaoke_srv_get_ctx();
	karaoke_srv_handle_t *handle = _karaoke_service_handle_find(ctx,
						(match_func_t) _karaoke_match_handle_unused,
						MEDIA_SRV_DEVICE_USED_FLAG);

	if (!handle) {
		SYS_LOG_ERR("too many opened karaoke handles (> %d)", KARAOKE_SRV_MAX_HANDLE);
		return NULL;
	}

	if (_karaoke_service_handle_init(handle, srv_param)) {
		SYS_LOG_ERR("_karaoke_service_handle_init failed");
		return NULL;
	}

    _karaoke_service_postprocessor_open(handle, srv_param->user_param);

	karaoke_do_event(handle, PLAYBACK_EVENT_OPEN, NULL, 0);

	SYS_LOG_INF("--handle %p, sample_rate=%d\n",  handle, handle->sample_rate);
	return (void *) handle;
}

int karaoke_service_play(void *handle)
{
    karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

	SYS_LOG_INF("play(%p)", handle);
	karaoke_processor_play(karaoke);
	return _karaoke_set_status(karaoke, KARAOKE_PLAYING);
}

int karaoke_service_data_process(void *handle)
{
	karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

    if (karaoke->post_processor) {
		audio_processor_process(karaoke->post_processor);
    }
	return karaoke_processor_loop(karaoke);
}

int karaoke_service_pause(void *handle)
{
	karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

	SYS_LOG_INF("pause(%p)", karaoke);
	karaoke_processor_pause(karaoke);

	karaoke_do_event(karaoke, PLAYBACK_EVENT_PAUSE, NULL, 0);
	return _karaoke_set_status(karaoke, KARAOKE_PAUSED);
}

int karaoke_service_resume(void *handle)
{
	karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

	SYS_LOG_INF("resume(%p)", karaoke);
	karaoke_processor_resume(karaoke);
	karaoke_do_event(karaoke, PLAYBACK_EVENT_RESUME, NULL, 0);
	return _karaoke_set_status(karaoke, KARAOKE_PLAYING);
}

int karaoke_service_stop(void *handle)
{
	karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

	/** decoder stop */
	karaoke_processor_stop(karaoke);
	return _karaoke_set_status(karaoke, KARAOKE_STOPPED);
}

int karaoke_service_close(void *handle)
{
	karaoke_srv_handle_t *karaoke = (karaoke_srv_handle_t *)handle;

	SYS_LOG_INF("close(%p)", karaoke);

    _karaoke_service_postprocessor_close(handle);
	karaoke_processor_close(karaoke);

    if (karaoke->audio_track) {
		audio_track_stop(karaoke->audio_track);
		audio_track_destory(karaoke->audio_track);
		karaoke->audio_track = NULL;
	}
    if (karaoke->audio_track_monitor) {
		audio_track_stop(karaoke->audio_track_monitor);
		audio_track_destory(karaoke->audio_track_monitor);
		karaoke->audio_track_monitor = NULL;
	}
    if (karaoke->audio_record) {
		audio_record_stop(karaoke->audio_record);
		audio_record_destory(karaoke->audio_record);
		karaoke->audio_record = NULL;
	}

	MEDIA_SRV_CLEAR_USED_FLAG(karaoke, MEDIA_SRV_DEVICE_USED_FLAG);
	return 0;
}

int karaoke_service_get_parameter(void *handle, media_param_t *param)
{
	return karaoke_processor_get_parameter(handle, param);
}

int karaoke_service_set_parameter(void *handle, media_param_t *param)
{
	return karaoke_processor_set_parameter(handle, param);
}

int karaoke_service_dump_data(void *handle, media_data_dump_info_t *info)
{
	return karaoke_processor_dump_data_dsp(handle, info);
}

