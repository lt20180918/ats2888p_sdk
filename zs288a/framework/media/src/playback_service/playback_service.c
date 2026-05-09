/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief system service playback.
*/

#include <ringbuff_stream.h>
#include <audio_system.h>
#include <audio_track.h>
#include <audio_processor.h>
#include "playback_service_inner.h"
#include <dsp_hal.h>

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "playback"
#endif

//#define PLAYBACK_OUTPUT_AUDIO_TRACK

playback_srv_context_t playback_srv_ctx;

static const media_srv_control_func_t playback_service_ops = {
	.play = playback_service_play,
	.data_process = playback_service_data_process,
	.pause = playback_service_pause,
	.resume = playback_service_resume,
	.stop = playback_service_stop,
	.close = playback_service_close,
	.seek = playback_service_seek,
	.get_parameter = playback_service_get_parameter,
	.set_parameter = playback_service_set_parameter,
};

static int _playback_match_handle_unused(playback_srv_handle_t *handle, int pattern)
{
	return ((handle->flag & pattern) == 0);
}

static playback_srv_handle_t *_playback_service_handle_find(playback_srv_context_t *ctx,
															 match_func_t match_func,
															 int pattern)
{
	int i;
	playback_srv_handle_t *handle = NULL;

	if (match_func == NULL || pattern == 0) return handle;

	for (i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
		if (match_func((void *) (&ctx->handle[i]), pattern)) {
			handle = &ctx->handle[i];
		}
	}
	return handle;
}

#ifdef PLAYBACK_OUTPUT_AUDIO_TRACK
static void _playback_service_track_callback(uint8_t event, void *user_data)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)user_data;

	SYS_LOG_INF("event = %u", event);

	if (event == 1 && handle->aec_enable) {
		media_aec_realign(handle->media_srv_handle);
	}
}

static int _playback_get_audio_mode(playback_srv_handle_t *handle, media_init_param_t *param)
{
	int channels = 0;
	if (handle->tws_observer) {
	#if 0
		tws_runtime_observer_t *tws_observer = handle->tws_observer;

		handle->output_mode = (tws_observer->get_role() == BTSRV_TWS_MASTER) ?
					MEDIA_OUTPUT_MODE_LEFT : MEDIA_OUTPUT_MODE_RIGHT;
	#endif
		switch (handle->tws_mode) {
		case MEDIA_TWS_MODE_MONO:
			handle->channels = 1;
			break;
		case MEDIA_TWS_MODE_STEREO:
			handle->channels = 2;
			break;
		default:
			break;
		}

		/* sync back information */
		param->playback->channels = handle->channels;
	} else {
		channels = audio_policy_get_out_pcm_channel_num(param->stream_type);
	}

	if (channels == 0) {
		channels = handle->channels;
	} else if (channels == 2) {
		if (!handle->res_handle) {
			handle->channels = channels;
		}
	}

	return (channels < 2) ? AUDIO_MODE_MONO : AUDIO_MODE_STEREO;
}

static io_stream_t _playback_service_create_outstream(playback_srv_handle_t *handle, media_init_param_t *param)
{
    media_playback_param_t *playback = param->playback;
	int audio_mode = _playback_get_audio_mode(handle, param);
	struct audio_track_t *audio_track = NULL;
    void *outer_stream = NULL;
    uint8_t audio_format;

    if (handle->decode_by_dsp) {
        outer_stream = (void *)handle->dsp.session_outbuf;
    }

    if(playback->sample_bits == 32) {
        audio_format = AUDIO_FORMAT_PCM_32_BIT;
    } else {
        audio_format = AUDIO_FORMAT_PCM_16_BIT;
    }
    
    audio_system_mutex_lock();

    if ((param->stream_type == AUDIO_STREAM_TTS) || (param->stream_type == AUDIO_STREAM_TIP)) {
        audio_track = audio_system_get_track_by_streamtype(AUDIO_STREAM_TTS);
        if (audio_track == NULL) {
           audio_track = audio_system_get_track_by_streamtype(AUDIO_STREAM_TIP); 
        }
    }

    if (audio_track == NULL) {
		audio_track = audio_track_create(param->stream_type,
									handle->sample_rate_output_hz/1000, audio_format,
									audio_mode, outer_stream,
									_playback_service_track_callback, handle);
		if (!audio_track) {
			SYS_LOG_ERR("audio_track_create failed");
			goto exit;
		}

		handle->audio_track = audio_track;
		playback->output_stream = audio_track_get_stream(audio_track);

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
		if (handle->decode_by_dsp) {
			audio_track_set_pcmbuf_threshold(audio_track);
			audio_track_set_fifo_src(handle->audio_track, true, NULL);
		} else {
			audio_track_set_pcmbuf_threshold(audio_track);
		}
#endif
        
	} else {
        handle->audio_track = audio_track;
    	playback->output_stream = audio_track_get_stream(audio_track);
	}

    if ((param->stream_type == AUDIO_STREAM_TTS) || (param->stream_type == AUDIO_STREAM_TIP)) {
        audio_system_update_share_track_num(audio_track, 1);
    }

exit:
    audio_system_mutex_unlock();
	return playback->output_stream;
}
#endif // PLAYBACK_OUTPUT_AUDIO_TRACK

static int _playback_service_handle_init(playback_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	uint8_t tws_mode = 0;
	media_init_param_t *param = srv_param->user_param;
    media_playback_param_t *playback = param->playback;

	memset(handle, 0, sizeof(playback_srv_handle_t));
    if(0 == playback->sample_bits) {
        playback->sample_bits = 32;
    }

	handle->format = playback->format;
	handle->sample_rate_hz = get_sample_rate_hz(playback->sample_rate);
    handle->sample_rate_output_hz = handle->sample_rate_hz;
	if (audio_policy_get_channel_resample(param->stream_type)) {
		handle->sample_rate_output_hz = get_sample_rate_hz(audio_system_get_output_sample_rate());
	}

    handle->sample_bits = playback->sample_bits;
	handle->channels = playback->channels;
    handle->stream_type = param->stream_type;
	//handle->latency_us = playback->latency_us;
	handle->ops = &playback_service_ops;
	handle->frame_size = handle->channels * handle->sample_bits / 8;

#if CONFIG_TWS
	handle->tws_observer = srv_param->tws_observer;
	handle->tws_mode = srv_param->tws_mode;
	tws_mode = srv_param->tws_observer ? 1:0;
#endif

	handle->play_started = 0;

	handle->input_stream = playback->input_stream;
	handle->output_stream = playback->output_stream;

	handle->refbuf = ((media_srv_handle_t *)srv_param->mediasrv_handle)->refbuf;
	handle->aec_enable = handle->refbuf ? true : false;
	handle->media_srv_handle = srv_param->mediasrv_handle;

	if (handle->input_stream == NULL) {
		SYS_LOG_ERR("input_stream NULL\n");
		return -EPIPE;
	}

	if (playback_decoder_init(handle, srv_param)) {
		SYS_LOG_ERR("failed");
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    if (!handle->decode_by_dsp && (param->stream_type != AUDIO_STREAM_TTS) && (param->stream_type != AUDIO_STREAM_TIP))
        handle->heavy_process = playback_service_heavy_data_process;
#endif

	if (handle->output_stream == NULL) {
#ifdef PLAYBACK_OUTPUT_AUDIO_TRACK
		if (param->stream_type != 0) {
			handle->output_stream = _playback_service_create_outstream(handle, param);
			handle->out_stream_owner = 1;
		}

		if (handle->output_stream == NULL) {
			SYS_LOG_ERR("output_stream create failed");
			playback_decoder_close(handle);
			return -EPIPE;
		}
#endif
	}

	MEDIA_SRV_SET_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);

	playback->output_stream = handle->output_stream;
	playback->input_stream = handle->input_stream;

    if(handle->heavy_process) {
    	_media_service_observe_stream(handle->media_srv_handle, handle->input_stream, STREAM_NOTIFY_WRITE);
    	if (handle->output_stream) {
    		_media_service_observe_stream(handle->media_srv_handle, handle->output_stream, STREAM_NOTIFY_READ);
    	}
    }

	handle->input_start_threshold = audio_policy_get_out_input_start_threshold(
										param->stream_type,
										playback->sample_rate,
										playback->channels, tws_mode,
										playback->format);

	SYS_LOG_INF("input_start_threshold: %u", handle->input_start_threshold);

    if(audio_policy_get_out_channel_support_resample_aps(handle->stream_type)) {
        handle->need_aps = 1;
		audio_aps_monitor_init(handle->format, handle->stream_type, handle->tws_observer, handle->audio_track,
            playback_decoder_set_aps_level, handle);
    }
	return 0;
}

static int _playback_set_status(playback_srv_handle_t *handle, unsigned int status)
{
	handle->status.status = status;
	return 0;
}

void playback_do_event(playback_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len)
{
	_media_service_notify_event(handle->media_srv_handle, event, param, param_len);
}

static void _playback_service_postprocessor_open(playback_srv_handle_t *handle, media_init_param_t *param)
{
    if(param->playback->output_stream) {
        return;
    }

	audio_postprocessor_init_param_t processor_param = {
		.stream_type = handle->stream_type,
		//.stream_effect = audio_policy_get_out_effect_type (
		//		param->stream_type, param->efx_stream_type,
		//		handle->tws_observer != NULL),
	    .stream_effect = param->effect_type, //fixme?
		.sample_rate = handle->sample_rate_output_hz/1000,
		.sample_bits = handle->sample_bits,
		.frac_bits = 0,
		.channels = handle->channels,
		.format = handle->format,
	};

	handle->post_processor = audio_postprocessor_open(&processor_param);
}

static void _playback_service_postprocessor_close(playback_srv_handle_t *handle)
{
	if (handle->post_processor) {
		audio_processor_close(handle->post_processor);
        handle->post_processor = NULL;
	}
}

void *playback_service_open(media_srv_init_param_t *srv_param)
{
	playback_srv_context_t *ctx = playback_srv_get_ctx();
	playback_srv_handle_t *handle = _playback_service_handle_find(ctx,
						(match_func_t) _playback_match_handle_unused,
						MEDIA_SRV_DEVICE_USED_FLAG);

	if (!handle) {
		SYS_LOG_ERR("too many opened playback handles (> %d)", PLAYBACK_SRV_MAX_HANDLE);
		return NULL;
	}

	if (_playback_service_handle_init(handle, srv_param)) {
		SYS_LOG_ERR("_playback_service_handle_init failed");
		return NULL;
	}

	_playback_service_postprocessor_open(handle, srv_param->user_param);

	playback_do_event(handle, PLAYBACK_EVENT_OPEN, NULL, 0);

	SYS_LOG_INF("--handle %p-- format=%d, sample_rate=%d, channels=%d\n",
		    handle, handle->format, handle->sample_rate_hz, handle->channels);

	return (void *) handle;
}

int playback_service_play(void *handle)
{
	SYS_LOG_INF("play(%p)", handle);

	playback_decoder_play(handle);

	return _playback_set_status((playback_srv_handle_t *)handle, PLAYBACK_PLAYING);
}

int playback_service_data_process(void *handle)
{
	int ret = 0;
	playback_srv_handle_t *playback = (playback_srv_handle_t *)handle;

	ret = playback_decoder_loop(playback);

	if (playback->audio_track && playback->out_stream_owner) {
		if (playback->status.err_cnt) {
			audio_aps_notify_decode_err(playback->status.err_cnt);
		}
	}
    if (playback->post_processor) {
		audio_processor_process(playback->post_processor);
    }

	return ret;
}

int playback_service_heavy_data_process(void *handle)
{
	return playback_decoder_heavy_loop(handle);
}

int playback_service_pause(void *handle_param)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;
	SYS_LOG_INF("pause(%p)", handle);

	if (handle->audio_track && handle->out_stream_owner) {
		audio_track_pause(handle->audio_track);
	}

	playback_decoder_pause(handle);

	playback_do_event(handle, PLAYBACK_EVENT_PAUSE, NULL, 0);
	return _playback_set_status((playback_srv_handle_t *)handle, PLAYBACK_PAUSED);
}

int playback_service_resume(void *handle_param)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;
	SYS_LOG_INF("resume(%p)", handle);
	playback_decoder_resume(handle);

	if (handle->audio_track && handle->out_stream_owner) {
		audio_track_resume(handle->audio_track);
	}

	playback_do_event(handle, PLAYBACK_EVENT_RESUME, NULL, 0);
	return _playback_set_status((playback_srv_handle_t *)handle, PLAYBACK_PLAYING);
}

int playback_service_stop(void *handle_param)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;

	//playback_do_event(handle, PLAYBACK_EVENT_STOP_INTERUPT, NULL, 0);

    if((audio_policy_get_out_channel_support_resample_aps(handle->stream_type))) {
		audio_aps_monitor_deinit(handle->format, handle->tws_observer, handle->audio_track);
    }

	/** decoder stop */
	playback_decoder_stop(handle);

	if (handle->out_stream_owner) {
		/* in case that the fadeout pcm not flushed yet */
        if(handle->audio_track != NULL) {
            bool need_stop_track = true;
            
            if ((handle->audio_track->stream_type == AUDIO_STREAM_TTS) || (handle->audio_track->stream_type == AUDIO_STREAM_TIP)) {
                int8_t track_num;
                
                track_num = audio_system_update_share_track_num(handle->audio_track, 0);
                if (track_num > 1) {
                    need_stop_track = false;
                    printk("no need flush track:%d\n", handle->audio_track->stream_type);
                }  
    		}

    		if (need_stop_track == true) {
                audio_track_flush(handle->audio_track);
    		    audio_track_stop(handle->audio_track);
    		}
        }
	}

	return _playback_set_status(handle, PLAYBACK_STOPPED);
}

int playback_service_close(void *handle_param)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;

	SYS_LOG_INF("close(%p)", handle);

	_playback_service_postprocessor_close(handle);
	playback_decoder_close(handle);

    if(handle->heavy_process) {
    	_media_service_remove_observe_stream(handle->media_srv_handle, handle->input_stream, STREAM_NOTIFY_WRITE);
        if(handle->output_stream) {
        	_media_service_remove_observe_stream(handle->media_srv_handle, handle->output_stream, STREAM_NOTIFY_READ);
        }
    }

    if (handle->out_stream_owner) {
        if(handle->audio_track) {
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    		if (handle->decode_by_dsp) {
                audio_track_set_fifo_src(handle->audio_track, false, NULL);
    		}
#endif
            bool need_destory_track = true;
            if ((handle->audio_track->stream_type == AUDIO_STREAM_TTS) || (handle->audio_track->stream_type == AUDIO_STREAM_TIP)) {
                int8_t track_num;
                track_num = audio_system_update_share_track_num(handle->audio_track, -1);
                if (track_num > 0) {
                    need_destory_track = false;
                    printk("no need destroy track:%d\n", handle->audio_track->stream_type);
                }  
    		}

    		if (need_destory_track == true)
                audio_track_destory(handle->audio_track);
        } else if(handle->output_stream) {
            #if 0 //dual dac channel
            struct audio_track_t *audio_track;

            audio_system_mutex_lock();
            audio_track = audio_system_get_track();
            if(audio_track) {
                audio_track_set_mix_stream(audio_track, NULL, 0, 0, AUDIO_STREAM_TTS);
            }
            audio_system_mutex_unlock();
            #endif
           
            stream_destroy(handle->output_stream);
        }

		handle->audio_track = NULL;
		handle->output_stream = NULL;
	}

	MEDIA_SRV_CLEAR_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);

	return 0;
}

int playback_service_seek(void *handle, media_seek_info_t *info, seek_stage_e seek_stage)
{
	return playback_decoder_seek(handle, info, seek_stage);
}

int playback_service_get_parameter(void *handle, media_param_t *param)
{
	return playback_decoder_get_parameter(handle, param);
}

int playback_service_set_parameter(void *handle_param, media_param_t *param)
{
    playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;

    if (param->type == MEDIA_PARAM_AUDIO_LATENCY) {
		if(handle->audio_track && handle->out_stream_owner) {
        	audio_aps_set_latency((int)param->pbuf);
            //no in tws mode
            if(handle->input_start_threshold > 1)
                handle->input_start_threshold = (int)param->pbuf;
        }
		return 0;
	}

	if (param->type == MEDIA_EFFECT_EXT_FADEIN) {
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    	//if (handle->decode_by_dsp) {
			printk("fade in:%d\n", (int)param->pbuf);
			playback_decoder_set_parameter(handle, param);
		//} else {
		//	if (handle->audio_track && handle->out_stream_owner)
		//		audio_track_set_fade_in(handle->audio_track, (int)param->pbuf);
		//}
#else
		if (handle->audio_track && handle->out_stream_owner)
			audio_track_set_fade_in(handle->audio_track, (int)param->pbuf);
#endif
        return 0;
	}
    if (param->type == MEDIA_EFFECT_EXT_FADEOUT) {
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    	//if (handle->decode_by_dsp) {
			printk("fade out:%d\n", (int)param->pbuf);
			playback_decoder_set_parameter(handle, param);
		//} else {
		//	if (handle->audio_track && handle->out_stream_owner)
		//		audio_track_set_fade_out(handle->audio_track, (int)param->pbuf);
		//}
#else
		if (handle->audio_track && handle->out_stream_owner)
			audio_track_set_fade_out(handle->audio_track, (int)param->pbuf);
#endif
        return 0;
	}

	return playback_decoder_set_parameter(handle, param);
}

int playback_get_simple_decode_info(void *handle_param, uint8_t *sample_rate, uint8_t *channels)
{
	playback_srv_handle_t *handle = (playback_srv_handle_t *)handle_param;

	if (sample_rate)
		*sample_rate = handle->sample_rate_hz/1000;
	if (channels)
		*channels = handle->channels;

	return 0;
}

int playback_service_dump_data(void *handle, media_data_dump_info_t *info)
{
	return playback_decoder_dump_data(handle, info);
}

