/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture dsp.
*/

#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include <string.h>
#include <audio_system.h>
#include <media_mem.h>
#include "audio_processor.h"
#include "capture_service.h"
#include "capture_service_inner.h"
#include <audio_policy.h>
#include <audio_record.h>

enum {
    DSP_CMD_CAPTURE_OPEN,
    DSP_CMD_CAPTURE_PREPARE,
    DSP_CMD_CAPTURE_START,
    DSP_CMD_CAPTURE_STOP,
    DSP_CMD_CAPTURE_CLOSE,
    DSP_CMD_CAPTURE_SET_ENCODE_PARAM, //struct encoder_dspfunc_params
    DSP_CMD_CAPTURE_SET_NAV_PARAM, //struct encoder_dspfunc_nav_params
    DSP_CMD_CAPTURE_SET_MIC_MUTE, //sub_cmd
    DSP_CMD_CAPTURE_SET_DEBUG_DUMP, //struct recorder_dspfunc_debug
    DSP_CMD_CAPTURE_SET_VOLUME, // dsp_vol_t
    DSP_CMD_CAPTURE_FADE_IN, // command->sub_cmd
    DSP_CMD_CAPTURE_FADE_OUT, // command->sub_cmd
};

extern int playback_init_aec_ref_buf_param(RINGBUF_TYPE *refbuf, \
    media_init_param_t *param, void *media_handle);
extern uint16_t get_dsp_stream_type(uint8_t stream_type);

static void _capture_stream_observer_notify(
    void *observer, int readoff, int writeoff, int total_size,
    unsigned char *buf, int num, stream_notify_type type)
{
    capture_srv_handle_t *handle = (capture_srv_handle_t *)observer;
    capture_dsp_handle_t *dsp_handle = &handle->dsp;

    if(dsp_handle->dsp_player) {
        uint32_t cur_time = os_cycle_get_32();
        //uint32_t diff = (cur_time - dsp_handle->dsp_player->mcu_read_time)/32;

        //printk("u: %u, %u\n", cur_time, diff);
        //if((diff < 900) || (diff > 1100)) {
        //    printk("++++++++++++++++++++++++++++++++++++++++++++++++++++++++++++\n");
        //}
        dsp_handle->dsp_player->mcu_read_time = cur_time;
    }
}

static int _set_dsp_capture_config(capture_dsp_handle_t *dsp_handle, uint16_t cmd, uint16_t sub_cmd, void *data, int len, struct k_sem *sem)
{
    switch(cmd) {
    case DSP_CMD_CAPTURE_OPEN:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_OPEN;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_OPEN;
        } else {
            cmd = DSP_CMD_RECORDER_OPEN;
        }
        break;
	case DSP_CMD_CAPTURE_PREPARE:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_PREPARE;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_PREPARE;
        } else {
            cmd = DSP_CMD_RECORDER_PREPARE;
        }
        break;
	case DSP_CMD_CAPTURE_START:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_START;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_START;
        } else {
            cmd = DSP_CMD_RECORDER_START;
        }
        break;
	case DSP_CMD_CAPTURE_STOP:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_STOP;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_STOP;
        } else {
            cmd = DSP_CMD_RECORDER_STOP;
        }
        break;
	case DSP_CMD_CAPTURE_CLOSE:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_CLOSE;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_CLOSE;
        } else {
            cmd = DSP_CMD_RECORDER_CLOSE;
        }
        break;
    case DSP_CMD_CAPTURE_SET_ENCODE_PARAM:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_SET_ENCODE_PARAM;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_SET_ENCODE_PARAM;
        } else {
            cmd = DSP_CMD_RECORDER_SET_ENCODE_PARAM;
        }
        break;
    case DSP_CMD_CAPTURE_SET_NAV_PARAM:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            return -1;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_SET_NAV_PARAM;
        } else {
            cmd = DSP_CMD_RECORDER_SET_NAV_PARAM;
        }
        break;
    
    case DSP_CMD_CAPTURE_SET_DEBUG_DUMP:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_SET_DEBUG_DUMP;
        } else if(dsp_handle->dsp_func == DSP_CMD_TWS) {
            cmd = DSP_CMD_TWS_SET_DEBUG_DUMP;
        } else {
            cmd = DSP_CMD_RECORDER_SET_DEBUG_DUMP;
        }
        break;
    case DSP_CMD_CAPTURE_SET_VOLUME:
        if(dsp_handle->dsp_func == DSP_CMD_LIVE_CAPTURE) {
            cmd = DSP_CMD_LIVE_CAPTURE_SET_VOLUME;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_CAPTURE_FADE_IN:
        if(dsp_handle->dsp_func == DSP_CMD_RECORDER) {
            cmd = DSP_CMD_RECORDER_FADE_IN;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_CAPTURE_FADE_OUT:
        if(dsp_handle->dsp_func == DSP_CMD_RECORDER) {
            cmd = DSP_CMD_RECORDER_FADE_OUT;
        } else {
            return -1;
        }
        break;
    default:
        return -1;
    }

    return dsp_session_submit_command(dsp_handle->dsp_session_handle, cmd, sub_cmd, data, len, sem);
}

static void capture_output_update_soft_volume(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    dsp_vol_t dsp_vol;
    int volume_level;

    if (!dsp_handle->dsp_session_handle)
		return;

    volume_level = audio_system_get_stream_volume(handle->stream_type);
    dsp_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(handle->stream_type, volume_level));
    if(volume_level == 0) {
        dsp_vol.vol = 0;
    }

    _set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_SET_VOLUME, 0,
            &dsp_vol, sizeof(dsp_vol), NULL);
    SYS_LOG_INF("volume_level:%d vol:%d/0x%x",
        volume_level,
        audio_policy_get_da_volume(handle->stream_type, volume_level), dsp_vol.vol);
}

static int capture_encoder_repair_filhdr(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    int32_t header_len;
    
	if (handle->format != WAV_TYPE)
		return 0;

    header_len = dsp_handle->session_headbuf ? dsp_session_buf_length(dsp_handle->session_headbuf) : -1;
    printk("wav header len: %d\n", header_len);
    if(header_len <= 0) {
        SYS_LOG_ERR("wav header invalid, %d", header_len);
        return -1;
    }

    if (stream_seek(handle->output_stream, 0,  SEEK_DIR_BEG))
		return -EIO;

    dsp_session_buf_read_to_stream(dsp_handle->session_headbuf,
					handle->output_stream, header_len,
					(dsp_session_buf_write_fn)stream_write);
    return 0;
}

static int _capture_get_data_from_dsp(capture_srv_handle_t *handle, bool force)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
	int len = 0;
    int size;

	if (handle->input_stream && 
        (dsp_handle->session_inbuf != stream_get_ringbuffer(handle->input_stream))) {
		len = stream_get_length(handle->input_stream);
        size = dsp_session_buf_space(dsp_handle->session_inbuf);
		if (len > size)
			len = size;
        len = ROUND_DOWN(len, 2);

		if (len > 0) {
			dsp_session_buf_write_from_stream(dsp_handle->session_inbuf,
					handle->input_stream, len,
					(dsp_session_buf_read_fn)stream_read);
		}
	}

	if (dsp_handle->session_outbuf != stream_get_ringbuffer(handle->output_stream)) {
        if (handle->format == MSBC_TYPE || handle->format == CVSD_TYPE) {
            while(dsp_session_buf_length(dsp_handle->session_outbuf) >= dsp_handle->pkt_size) {
                if(dsp_handle->drop_pkt_countdown > 0) {
                    dsp_handle->drop_pkt_countdown--;
                    if(((dsp_handle->drop_pkt_countdown % 400) == 0)
                        && (stream_get_length(handle->output_stream)/dsp_handle->pkt_size > dsp_handle->pkt_cnt_limit)){
                        SYS_LOG_INF("drop mic\n");
                        dsp_session_buf_read(dsp_handle->session_outbuf, NULL, dsp_handle->pkt_size);
                        continue;
                    }
                }

                dsp_session_buf_read_to_stream(dsp_handle->session_outbuf,
                    handle->output_stream, dsp_handle->pkt_size,
                    (dsp_session_buf_write_fn)stream_write);
            }
        } else {
            size = dsp_session_buf_length(dsp_handle->session_outbuf);

            //Improve card writing speed, direct write card when >= 2k
            if((dsp_session_buf_size(dsp_handle->session_outbuf) == 0x1000) && !force) {
                if(size < 2048) {
                    return 0;
                }
                size = 2048;
            }
            
    		len = stream_get_space(handle->output_stream);
    		if (len > size)
    			len = size;

    		if (len > 0) {
    			dsp_session_buf_read_to_stream(dsp_handle->session_outbuf,
    					handle->output_stream, ROUND_DOWN(len, 2),
    					(dsp_session_buf_write_fn)stream_write);
    		} else {
    			//if(dsp_session_buf_length(handle->session_outbuf) > 0) {
    			//	SYS_LOG_INF("Capture output stream full! dsp out len: %d\n\n", dsp_session_buf_length(handle->session_outbuf));
    			//}
    		}
        }
	}

	return len;
}

static int _capture_stop_dsp(capture_srv_handle_t *handle)
{
	int wait_count = 1000;
	int ret = 0;
	os_sem sem;

	/* 1. stop dsp */
	os_sem_init(&sem, 0, 1);
	_set_dsp_capture_config(&handle->dsp, DSP_CMD_CAPTURE_STOP, 0, NULL, 0, &sem);

	do {
		_capture_get_data_from_dsp(handle, true);
		if (!os_sem_take(&sem, 1))
			break;
	} while (--wait_count > 0);

    _capture_get_data_from_dsp(handle, true);
	if (wait_count <= 0)
		SYS_LOG_ERR("wait dsp decoder stop timeout\n");

	/* 2. close dsp */
	os_sem_reset(&sem);
	_set_dsp_capture_config(&handle->dsp, DSP_CMD_CAPTURE_CLOSE, 0, NULL, 0, &sem);

	if (os_sem_take(&sem, 100)) {
		SYS_LOG_ERR("stop session timeout\n");
		ret = -ETIME;
	}

    capture_encoder_repair_filhdr(handle);
	return ret;
}

static int _capture_start_dsp(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;

	_set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_START, 0, NULL, 0, NULL);
	return 0;
}

/* config dae param */
static void _capture_init_dsp_aec_param(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    media_capture_param_t *capture = param->capture;

    if(audio_policy_get_record_channel_support_aec(param->stream_type)){
		struct aec_dspfunc_params aec_param;

		memset(&aec_param, 0, sizeof(struct aec_dspfunc_params));

        aec_param.enable = (audio_policy_get_aec_reference_type() == 2) ? AEC_REF_TYPE_HW : AEC_REF_TYPE_SF;
        SYS_LOG_INF("aec referance type:%d", aec_param.enable);
		aec_param.block_size = 0;
        aec_param.inbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_inbuf));
        //aec_param.outbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_encbuf));
		aec_param.mic_channels = capture->channels_input;
		aec_param.sample_bits = capture->sample_bits;
		aec_param.sample_rate = get_sample_rate_hz(capture->sample_rate_input);

		if (aec_param.enable == AEC_REF_TYPE_HW) {
			RINGBUF_TYPE refbuf[CONFIG_DSP_AEC_REFBUF_NUM];
			aec_param.ref_channels = playback_init_aec_ref_buf_param(refbuf, param, handle->media_srv_handle);
			// for fix build wanning: may result in an unaligned pointer value
			for(int i=0; i<CONFIG_DSP_AEC_REFBUF_NUM; i++) {
				aec_param.refbuf[i] = refbuf[i];
			}
		}

		//if(handle->dsp_func == DSP_FUNCTION_RECORDER) {
        //	dsp_session_config_func(handle->dsp_session_handle, handle->dsp_func, DSP_RECORDER_CONFIG_AEC, sizeof(aec_param), &aec_param);
		//} else {
		//	dsp_session_config_func(handle->dsp_session_handle, handle->dsp_func, DSP_LIVE_CAPTURE_ENCODER_CONFIG_AEC, sizeof(aec_param), &aec_param);
		//}
    }
}

/* config encoder param */
static void _capture_init_dsp_encoder_param(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    media_capture_param_t *capture = param->capture;

    dsp_handle->encode_time = media_mem_get_cache_pool(ENCODE_TIME, param->stream_type);
    if(dsp_handle->encode_time) {
        *dsp_handle->encode_time = 0;
    }

    if(media_mem_get_cache_pool(ENCODE_HEADER, param->stream_type)) {
        dsp_handle->session_headbuf = dsp_session_buf_init(dsp_handle->dsp_session_handle,
							media_mem_get_cache_pool(ENCODE_HEADER, param->stream_type),
							media_mem_get_cache_pool_size(ENCODE_HEADER, param->stream_type));
    }

    struct encoder_dspfunc_params encoder_params = {
        .format = handle->format,
        .sub_format = capture_encoder_decide_audio_format(capture->format, capture->channels_input,
    		16, handle->sample_rate, capture->bit_rate),
		.sample_rate = get_sample_rate_hz(handle->sample_rate),
        .sample_rate_out = get_sample_rate_hz(handle->sample_rate_out),
        .bit_rate = capture->bit_rate * 1000,
        .complexity = 53,
		.sample_bits = capture->sample_bits,
        .channels = (!capture->channels_output)? 1: capture->channels_output,
        .channels_out = (!capture->channels_output)? 1: capture->channels_output,
        .stream_type = get_dsp_stream_type(param->stream_type),
        .frame_size = capture->frame_size,
        .inbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_inbuf)),
        .outbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_outbuf)),
        .outbuf2 = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_outbuf2)),
        .encode_time = (uint32_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->encode_time)),
        .header_buf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_headbuf)),
    };

    if(0 == encoder_params.outbuf2) {
        encoder_params.outbuf2 = encoder_params.outbuf;
    }

	if (handle->format == OPUS_TYPE) {
		encoder_params.frame_size = 320;
		encoder_params.complexity = 5;
	}

	if (encoder_params.frame_size == 0) {
		encoder_params.frame_size = 480;
	}

    _set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_SET_ENCODE_PARAM, 0, &encoder_params, sizeof(encoder_params), NULL);

    if (capture->format == NAV_TYPE) {
        media_nav_param_t *navparam = param->nav_param;

        struct encoder_dspfunc_nav_params nav_param = {
			.send_report_buf = (RINGBUF_TYPE)mcu_to_dsp_data_address((uint32_t)navparam->send_report_rb),
			.iso_trigger_info_buf = (uint32_t)navparam->iso_trigger_info_buf,
            .sdu = navparam->sdu,
            .sdu_interval = navparam->sdu_interval,
            .bitrate = navparam->bitrate,
            .sync_delay = navparam->sync_delay,
            .send_pkt_size = navparam->send_pkt_size,
            .presentation_delay = navparam->presentation_delay,
            .stream_type = navparam->stream_type,
            .instance_num = navparam->instance_num,
            .frames_per_pkt = navparam->frames_per_pkt,
            .channels_per_instance = navparam->channels_per_instance,
            .audio_handle[0] = navparam->audio_handle[0],
            .audio_handle[1] = navparam->audio_handle[1],
            .protocol_type = navparam->protocol_type,
        };

        _set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_SET_NAV_PARAM, 0,
    		&nav_param, sizeof(nav_param), NULL);
	}

    SYS_LOG_INF("format = %u, %u, sample_rate = %u, bit_rate = %u", 
        handle->format, encoder_params.sub_format,
        encoder_params.sample_rate_out, encoder_params.bit_rate);
}

static int _capture_init_encoder_library_dsp(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    media_capture_param_t *capture = param->capture;
	struct dsp_session *session = NULL;
	struct dsp_session_buf *session_inbuf = NULL;
	struct dsp_session_buf *session_outbuf = NULL;
    app_main_t *app_info;
	int ret = 0;

	SYS_LOG_INF("---enter--");
    session = dsp_open_global_session("MAIN.dsp");
    if (!session) {
        SYS_LOG_ERR("dsp_open_global_session failed");
        return -ENODEV;
    }

    switch(param->stream_type) {
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_UP:
        dsp_handle->dsp_func = DSP_CMD_LIVE_CAPTURE;
        app_info = (app_main_t*)dsp_session_get_app_info(session);
        dsp_handle->dsp_player = &app_info->live_capture;
        if (capture->output_stream) {
            stream_set_observer(capture->output_stream, handle,
                    _capture_stream_observer_notify, STREAM_NOTIFY_READ);
    	}

        media_asrc_request();
        dsp_handle->asrc_requested = 1;
        break;
    case AUDIO_STREAM_TWS:
    case AUDIO_STREAM_TWS_MIC:
    case AUDIO_STREAM_AURACAST:
    case AUDIO_STREAM_AURACAST_MIC:
        dsp_handle->dsp_func = DSP_CMD_TWS;
        break;
    default:
        dsp_handle->dsp_func = DSP_CMD_RECORDER;
        break;
    }

    if(param->stream_type == AUDIO_STREAM_VOICE) {
        dsp_handle->pkt_cnt_limit = 3;
        if(handle->format == CVSD_TYPE) {
            dsp_handle->pkt_size = 60;
        } else {
            dsp_handle->pkt_size = 58;
        }
    }

	if (capture->input_stream) {
		session_inbuf = stream_get_ringbuffer(capture->input_stream);
	}
	if (capture->output_stream) {
		session_outbuf = stream_get_ringbuffer(capture->output_stream);
	}
    if (capture->output_stream2) {
		dsp_handle->session_outbuf2 = stream_get_ringbuffer(capture->output_stream2);
	}

	if (!session_outbuf) {
	    session_outbuf = dsp_session_buf_init(session,
	                        media_mem_get_cache_pool(OUTPUT_CAPTURE, param->stream_type),
	                        media_mem_get_cache_pool_size(OUTPUT_CAPTURE, param->stream_type));
		dsp_handle->session_outbuf_owner = 1;
	}

	if (!session_outbuf) {
    	SYS_LOG_ERR("dsp_session_buf_alloc failed");
		ret = -ENOMEM;
    	goto err_out;
	}

    SYS_LOG_INF("session_inbuf = 0x%p, session_outbuf = 0x%p, session = %p", session_inbuf, session_outbuf, session);
    dsp_handle->dsp_session_handle = session;
	_set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_OPEN, 0, NULL, 0, NULL);

    dsp_handle->session_inbuf = session_inbuf;
    dsp_handle->session_outbuf = session_outbuf;
    dsp_handle->drop_pkt_countdown = 6000;

    _capture_init_dsp_aec_param(handle, param);
    _capture_init_dsp_encoder_param(handle, param);
    capture_output_update_soft_volume(handle);

	_set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_PREPARE, 0, NULL, 0, NULL);
	return 0;

err_out:
	if (session_outbuf && dsp_handle->session_outbuf_owner)
		dsp_session_buf_destroy(session_outbuf);

	dsp_close_global_session(session);
	return ret;
}

int capture_encoder_stop_dsp(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	SYS_LOG_INF("--handle %p--", handle);

	if (!dsp_handle->dsp_session_handle) {
		ret = -ENOTCONN;
		goto exit;
	}

	_capture_stop_dsp(handle);

	dsp_handle->capture_started--;

exit:
	return ret;
}

int capture_encoder_start_dsp(capture_srv_handle_t *handle)
{
	return 0;
}

int capture_encoder_pause_dsp(capture_srv_handle_t *handle)
{
	return 0;
}

int capture_encoder_resume_dsp(capture_srv_handle_t *handle)
{
	return 0;
}

int capture_encoder_close_dsp(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	SYS_LOG_INF("---enter--");

	if (dsp_handle->dsp_session_handle) {
		dsp_close_global_session(dsp_handle->dsp_session_handle);
		dsp_handle->dsp_session_handle = NULL;
	}

	if (dsp_handle->session_outbuf && dsp_handle->session_outbuf_owner) {
		dsp_session_buf_destroy(dsp_handle->session_outbuf);
		dsp_handle->session_outbuf = NULL;
	}

    if (dsp_handle->session_headbuf) {
		dsp_session_buf_destroy(dsp_handle->session_headbuf);
		dsp_handle->session_headbuf = NULL;
	}

    if(dsp_handle->asrc_requested) {
        media_asrc_release();
        dsp_handle->asrc_requested = 0;
    }

	return ret;
}

int capture_encoder_init_dsp(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	SYS_LOG_INF("---enter--");
	ret = _capture_init_encoder_library_dsp(handle, param);
	if (ret) {
		SYS_LOG_ERR("encoder library load failed \n");
	}

	if (!dsp_handle->dsp_session_handle) {
		SYS_LOG_ERR("dsp session handle NULL\n");
		ret = -ENOTCONN;
		goto err_exit;
	}

err_exit:
	return ret;
}

int capture_encoder_loop_dsp(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;
	int record_muted = 0;

	if (!handle || !handle->output_stream || !dsp_handle->dsp_session_handle) {
		return -EINVAL;
	}

	if (!dsp_handle->capture_started) {
		_capture_start_dsp(handle);
		dsp_handle->capture_started++;
	}

	record_muted = audio_system_get_microphone_muted();
	if (record_muted >= 0 && dsp_handle->capture_muted != record_muted) {
		SYS_LOG_INF("capture mute:%d", record_muted);
        _set_dsp_capture_config(dsp_handle, DSP_CMD_CAPTURE_SET_MIC_MUTE, (uint16_t)record_muted, NULL, 0, NULL);
		dsp_handle->capture_muted = record_muted;
	}

	ret = _capture_get_data_from_dsp(handle, false);
	return 0;
}

int capture_encoder_get_parameter_dsp(capture_srv_handle_t *handle, media_param_t *param)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;

    if(param->type == MEDIA_PARAM_GET_RECORD_TIME) {
        if(param->pbuf && dsp_handle->encode_time) {
            *(uint32_t*)param->pbuf = *dsp_handle->encode_time;
        }
        return 0;
    }
    if (param->type >= MEDIA_EFFECT_EXT_START) {
		if (handle->pre_processor)
			return audio_processor_get_parameter(handle->pre_processor, param->type, param->pbuf, param->plen);

		return -EINVAL;
	}

	return -EINVAL;
}

int capture_encoder_set_parameter_dsp(capture_srv_handle_t *handle, media_param_t *param)
{
    if (param->type == MEDIA_PARAM_UPDATE_VOLUME) {
		capture_output_update_soft_volume(handle);
		return 0;
	}
    if(param->type == MEDIA_EFFECT_EXT_FADEIN) {
        _set_dsp_capture_config(&handle->dsp, DSP_CMD_CAPTURE_FADE_IN, (uint32_t)param->pbuf, NULL, 0, NULL);
        return 0;
    }
    if(param->type == MEDIA_EFFECT_EXT_FADEOUT) {
        _set_dsp_capture_config(&handle->dsp, DSP_CMD_CAPTURE_FADE_OUT, (uint32_t)param->pbuf, NULL, 0, NULL);
        return 0;
    }
    if (param->type >= MEDIA_EFFECT_EXT_START) {
		if (handle->pre_processor)
			return audio_processor_set_parameter(handle->pre_processor, param->type, param->pbuf, param->plen);

		return -EINVAL;
	}
	return -EINVAL;
}

void capture_encoder_aec_realign_dsp(capture_srv_handle_t *handle)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;

	if (!handle->aec_enable || dsp_handle->aec_aligned)
		return;

	if (handle->audio_record)
		audio_record_start(handle->audio_record);

	dsp_handle->aec_aligned = 1;
}

int capture_encoder_dump_data_dsp(capture_srv_handle_t *handle,
						media_data_dump_info_t *info)
{
    capture_dsp_handle_t *dsp_handle = &handle->dsp;
    struct dsp_session_buf **debug_ringbuf = NULL;
	struct encoder_dspfunc_debug debug;
	int i;

	memset(&debug, 0, sizeof(debug));

	for (i = 0; i < info->num; i++) {
		switch (info->tags[i]) {
		case MEDIA_DATA_TAG_ENCODE_IN1:
			debug_ringbuf = &dsp_handle->debug_encode_in_data;
			break;
		case MEDIA_DATA_TAG_ENCODE_OUT:
			debug_ringbuf = &dsp_handle->debug_encoded_data;
			break;
		case MEDIA_DATA_TAG_RESAMPLE_OUT:
			debug_ringbuf = &dsp_handle->debug_res_out_data;
			break;
		default:
			debug_ringbuf = NULL;
			break;
		}

		if (!debug_ringbuf)
			continue;

        *debug_ringbuf = info->bufs ? (struct dsp_session_buf *)info->bufs[i] : NULL;
	}

	if (dsp_handle->debug_encode_in_data)
		debug.pcmbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_encode_in_data));

	if (dsp_handle->debug_encoded_data)
		debug.stream = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_encoded_data));

	if (dsp_handle->debug_res_out_data)
		debug.res_out_stream = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_res_out_data));

    _set_dsp_capture_config(&handle->dsp, DSP_CMD_CAPTURE_SET_DEBUG_DUMP, 0, &debug, sizeof(debug), NULL);
	return 0;
}

