/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture service.
*/

#include <ringbuff_stream.h>
#include <audio_system.h>
#include <audio_record.h>
#include <audio_processor.h>
#include "capture_service_inner.h"
#include <dsp_hal.h>

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "capture"
#endif

//#define CAPTURE_AUTO_CREATE_RECORDER

capture_srv_context_t capture_srv_ctx;

static const media_srv_control_func_t capture_service_ops = {
	.play = capture_service_play,
	.data_process = capture_service_data_process,
	.pause = capture_service_pause,
	.resume = capture_service_resume,
	.stop = capture_service_stop,
	.close = capture_service_close,
	.seek = NULL,
	.get_parameter = capture_service_get_parameter,
	.set_parameter = capture_service_set_parameter,
};

static int _capture_match_handle_unused(capture_srv_handle_t *handle, int pattern)
{
	return ((handle->flag & pattern) == 0);
}

static capture_srv_handle_t *_capture_service_handle_find(capture_srv_context_t *ctx,
															 match_func_t match_func,
															 int pattern)
{
	int i;
	capture_srv_handle_t *handle = NULL;

	if (match_func == NULL || pattern == 0) return handle;

	for (i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
		if (match_func((void *) (&ctx->handle[i]), pattern)) {
			handle = &ctx->handle[i];
		}
	}
	return handle;
}

#ifdef CAPTURE_AUTO_CREATE_RECORDER
static int _capture_get_audio_mode(capture_srv_handle_t *handle)
{
	switch (handle->channels) {
	case 1:
		return AUDIO_MODE_MONO;
	case 2:
		return AUDIO_MODE_STEREO;
	default:
		return AUDIO_MODE_DEFAULT;
	}
}

static io_stream_t _capture_service_create_instream(capture_srv_handle_t *handle, media_init_param_t *param)
{
    media_capture_param_t *capture = param->capture;
	uint8_t audio_mode = _capture_get_audio_mode(handle);
	uint8_t audio_format;
	struct audio_record_t *audio_record;
    void *outer_stream = NULL;

    if (handle->encode_by_dsp) {
        outer_stream = (void *)handle->dsp.session_inbuf;
    }

	if (capture->sample_bits == 24) {
		audio_format = AUDIO_FORMAT_PCM_24_BIT;
	} else {
		audio_format = AUDIO_FORMAT_PCM_16_BIT;
	}

	audio_format |= AUDIO_RECORD_OUTPUT_TO_DSP;
	audio_record = audio_record_create(param->stream_type,
					   capture->sample_rate_input,
					   capture->sample_rate_output,
					   audio_format, audio_mode, outer_stream);
	if (!audio_record) {
		SYS_LOG_ERR("audio_record_create failed");
		goto exit;
	}

	handle->audio_record = audio_record;
	capture->input_stream = audio_record_get_stream(audio_record);

exit:
	return capture->input_stream;
}
#endif //CAPTURE_AUTO_CREATE_RECORDER

static int _capture_service_handle_init(capture_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	media_init_param_t *param = srv_param->user_param;
    media_capture_param_t *capture = param->capture;

	memset(handle, 0, sizeof(capture_srv_handle_t));

    handle->stream_type = param->stream_type;
	handle->format = capture->format;
	handle->sample_rate = capture->sample_rate_input;
	handle->sample_rate_out = capture->sample_rate_output;
	handle->channels = capture->channels_input;
    handle->channels_out = (!capture->channels_output)? 1: capture->channels_output;
	handle->bit_rate = capture->bit_rate;
	handle->ops = &capture_service_ops;

	handle->input_stream = capture->input_stream;
	handle->output_stream = capture->output_stream;

	handle->refbuf = ((media_srv_handle_t *)srv_param->mediasrv_handle)->refbuf;
	handle->aec_enable = handle->refbuf ? true : false;
	handle->media_srv_handle = srv_param->mediasrv_handle;

	if (handle->output_stream == NULL) {
		SYS_LOG_ERR("output_stream create failed");
		return -EPIPE;
	}

	if (capture_encoder_init(handle, param)) {
		SYS_LOG_ERR("capture_encoder_init failed");
		return -EINVAL;
	}
    
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    if (!handle->encode_by_dsp)
        handle->heavy_process = capture_service_heavy_data_process;
#endif

#ifdef CAPTURE_AUTO_CREATE_RECORDER
	if (handle->input_stream == NULL) {
		if (param->stream_type != 0) {
			handle->input_stream = _capture_service_create_instream(handle, param);
			handle->in_stream_owner = 1;
		}

		if (handle->input_stream == NULL) {
			SYS_LOG_ERR("input_stream create failed");
			capture_encoder_close(handle);
			return -EPIPE;
		}
	}
#endif //CAPTURE_AUTO_CREATE_RECORDER

	if (handle->encode_by_dsp) {
		audio_preprocessor_init_param_t processor_param = {
			.stream_type = param->stream_type,
			//.stream_effect = audio_policy_get_record_effect_type(
			//			param->stream_type, param->efx_stream_type),
		    .stream_effect = param->stream_type, //fixme
			.sample_rate = handle->sample_rate,
			.sample_bits = 16,
			.frac_bits = 0,
			.channels = handle->channels,
			.format = handle->format,
		};
		handle->pre_processor = audio_preprocessor_open(&processor_param);
	}

    if(handle->heavy_process) {
    	_media_service_observe_stream(handle->media_srv_handle, handle->input_stream, STREAM_NOTIFY_WRITE);
    	_media_service_observe_stream(handle->media_srv_handle, handle->output_stream, STREAM_NOTIFY_READ);
    }

	MEDIA_SRV_SET_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);
	return 0;
}

static int _capture_set_status(capture_srv_handle_t *handle, unsigned int status)
{
	handle->status = status;
	return 0;
}

int capture_get_status(capture_srv_handle_t *handle)
{
	return handle ? handle->status : CAPTURE_STOPPED;
}

void capture_do_event(capture_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len)
{
	_media_service_notify_event(handle->media_srv_handle, event, param, param_len);
}

void *capture_service_open(media_srv_init_param_t *srv_param)
{
	capture_srv_context_t *ctx = capture_srv_get_ctx();
	capture_srv_handle_t *handle = _capture_service_handle_find(ctx,
						(match_func_t) _capture_match_handle_unused,
						MEDIA_SRV_DEVICE_USED_FLAG);

	if (!handle) {
		SYS_LOG_ERR("too many opened handles (> %d)", CAPTURE_SRV_MAX_HANDLE);
		return NULL;
	}

	if (_capture_service_handle_init(handle, srv_param)) {
		SYS_LOG_ERR("_capture_service_handle_init failed");
		return NULL;
	}

	capture_do_event(handle, CAPTURE_EVENT_OPEN, NULL, 0);

	SYS_LOG_INF("--handle %p-- format=%d, sample_rate=%d, channels=%d, bit_rate=%d",
		    handle, handle->format, handle->sample_rate_out, handle->channels, handle->bit_rate);

	return handle;
}

int capture_service_play(void *handle_param)
{
	capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;

	SYS_LOG_INF("play(%p)", handle);

	capture_encoder_play(handle);

	if (handle->audio_record && (!handle->aec_enable))
		audio_record_start(handle->audio_record);

	return _capture_set_status(handle, CAPTURE_PLAYING);
}

int capture_service_data_process(void *handle_param)
{
    capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;

    if (handle->pre_processor) {
		audio_processor_process(handle->pre_processor);
    }
	return capture_encoder_loop(handle);
}

int capture_service_heavy_data_process(void *handle)
{
	return capture_encoder_heavy_loop(handle);
}

int capture_service_pause(void *handle_param)
{
	capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;

	SYS_LOG_INF("pause(%p)", handle);

	if (handle->audio_record)
		audio_record_pause(handle->audio_record);

	capture_encoder_pause(handle);

	capture_do_event(handle, CAPTURE_EVENT_PAUSE, NULL, 0);
	return _capture_set_status((capture_srv_handle_t *)handle, CAPTURE_PAUSED);
}

int capture_service_resume(void *handle_param)
{
	capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;

	SYS_LOG_INF("resume(%p)", handle);

	capture_encoder_resume(handle);

	if (handle->audio_record)
		audio_record_resume(handle->audio_record);

	capture_do_event(handle, CAPTURE_EVENT_RESUME, NULL, 0);
	return _capture_set_status((capture_srv_handle_t *)handle, CAPTURE_PLAYING);
}

int capture_service_stop(void *handle_param)
{
	capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;
	SYS_LOG_INF("stop(%p)", handle);

	if (handle->in_stream_owner && handle->audio_record != NULL) {
		audio_record_stop(handle->audio_record);
	}

	/** encoder close */
	capture_encoder_stop(handle);
	return _capture_set_status(handle, CAPTURE_STOPPED);
}

int capture_service_close(void *handle_param)
{
	capture_srv_handle_t *handle = (capture_srv_handle_t *)handle_param;
	SYS_LOG_INF("close(%p)", handle);

	if (handle->pre_processor)
		audio_processor_close(handle->pre_processor);

	capture_encoder_close(handle);

    if(handle->heavy_process) {
    	_media_service_remove_observe_stream(handle->media_srv_handle, handle->input_stream, STREAM_NOTIFY_WRITE);
    	_media_service_remove_observe_stream(handle->media_srv_handle, handle->output_stream, STREAM_NOTIFY_READ);
    }

	if (handle->in_stream_owner && handle->audio_record) {
		audio_record_destory(handle->audio_record);
		handle->audio_record = NULL;
		handle->input_stream = NULL;
	}

	//capture_do_event(handle, capture_EVENT_CLOSE, NULL, 0);

	MEDIA_SRV_CLEAR_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);


    return 0;
}

int capture_service_get_parameter(void *handle, media_param_t *param)
{
	return capture_encoder_get_parameter(handle, param);
}

int capture_service_set_parameter(void *handle, media_param_t *param)
{
	return capture_encoder_set_parameter(handle, param);
}

void capture_aec_realign(void *handle)
{
	return capture_encoder_aec_realign(handle);
}

int capture_get_simple_encode_info(void *handle_param, uint8_t *sample_rate, uint8_t *channels)
{
	capture_srv_handle_t *handle = handle_param;

	if (sample_rate)
		*sample_rate = handle->sample_rate_out;
	if (channels)
		*channels = handle->channels;

	return 0;
}

int capture_service_dump_data(void *handle, media_data_dump_info_t *info)
{
	return capture_encoder_dump_data(handle, info);
}

