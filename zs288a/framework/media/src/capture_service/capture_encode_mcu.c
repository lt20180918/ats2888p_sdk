/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture encode by mcu.
*/

#include <assert.h>
#include <stream.h>
#include <audio_record.h>
#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include "capture_service_inner.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "capture"

#endif
#include <string.h>

#ifdef CONFIG_RESAMPLE
static int _capture_create_resample(capture_srv_handle_t *handle, media_init_param_t *param)
{
	uint16_t *mem_base = media_mem_get_cache_pool(RESAMPLE_FRAME_DATA, param->stream_type);
	int mem_size = media_mem_get_cache_pool_size(RESAMPLE_FRAME_DATA, param->stream_type);

	handle->res_handle = media_resample_open(
		handle->channels_out, handle->sample_rate, handle->sample_rate_out,
		&handle->res_in_samples, &handle->res_out_samples, param->stream_type);

	if (!handle->res_handle) {
		SYS_LOG_ERR("media_resample_open failed");
		return -1;
	}

	SYS_LOG_INF("samples: in %d, out %d block: in %d, out %d\n",
			 handle->sample_rate, handle->sample_rate_out,
			 handle->res_in_samples, handle->res_out_samples);

	int frame_size = handle->channels_out * (ROUND_UP(handle->res_in_samples, 4) + ROUND_UP(handle->res_out_samples, 4));

	if (mem_size / 2 < frame_size) {
		SYS_LOG_ERR("frame mem not enough");
		media_resample_close(handle->res_handle);
		handle->res_handle = NULL;
		return -1;
	}

	handle->res_in_buf[0] = mem_base;
	handle->res_in_buf[1] = (handle->channels_out > 1) ?
		handle->res_in_buf[0] + ROUND_UP(handle->res_in_samples, 4) : handle->res_in_buf[0];

	handle->res_out_buf[0] = handle->res_in_buf[1] + ROUND_UP(handle->res_in_samples, 4);
	handle->res_out_buf[1] = (handle->channels_out > 1) ?
		handle->res_out_buf[0] + ROUND_UP(handle->res_out_samples, 2) : handle->res_out_buf[0];

	return 0;
}

static int _capture_do_resample_pcm(capture_srv_handle_t *handle,
			asin_pcm_t *asout_pcm, int max_samples)
{
	uint8_t *pcm[2] = { NULL, NULL };
	int process_len = 0;
	int out_samples = 0;

	asin_pcm_t asin_pcm = {
		.pcm[0] = handle->res_in_buf[0] + handle->res_in_off,
		.pcm[1] = handle->res_in_buf[1] + handle->res_in_off,
		.channels = asout_pcm->channels,
		.samples = 0,
	};

	/* output resample */
	while (handle->res_out_sum > 0 && max_samples - asout_pcm->samples > 0) {
		if (handle->res_out_sum > max_samples - asout_pcm->samples) {
			out_samples = max_samples - asout_pcm->samples;
		} else {
			out_samples = handle->res_out_sum;
		}

		pcm[0] = (uint8_t *)asout_pcm->pcm[0] + asout_pcm->samples * CONFIG_ENC_SAMPLE_BYTES;
		pcm[1] = (uint8_t *)asout_pcm->pcm[1] + asout_pcm->samples * CONFIG_ENC_SAMPLE_BYTES;

		memcpy(pcm[0], (void *)(handle->res_out_buf[0] + handle->res_out_off),
				out_samples * CONFIG_ENC_SAMPLE_BYTES);
		if (asout_pcm->channels > 1)
			memcpy(pcm[1], (void *)(handle->res_out_buf[1] + handle->res_out_off),
						out_samples * CONFIG_ENC_SAMPLE_BYTES);

		asout_pcm->samples += out_samples;
		handle->res_out_sum -= out_samples;
		handle->res_out_off += out_samples;
		if (!handle->res_out_sum) {
			handle->res_out_off = 0;
		}
	}

	if (handle->res_out_sum > 0) {
		return 0;
	}

	/* de-interweave input pcm */
	process_len = _capture_input_deinterweave_pcm(
					handle, &asin_pcm, handle->res_in_samples - handle->res_in_sum);

	if (process_len > 0) {
		handle->res_in_sum += process_len;
		handle->res_in_off += process_len;
	}

	/* do resample */
	if (handle->res_in_sum == handle->res_in_samples) {
		out_samples = media_resample_process(handle->res_handle,
						handle->channels, (void **)handle->res_out_buf,
						(void **)handle->res_in_buf, handle->res_in_samples);

		if (out_samples > 0) {
			handle->res_out_sum += out_samples;
		}

		handle->res_in_sum = 0;
		handle->res_in_off = 0;
	}

	/* output resample */
	while (handle->res_out_sum > 0 && max_samples - asout_pcm->samples > 0) {

		if (handle->res_out_sum > max_samples - asout_pcm->samples) {
			out_samples = max_samples - asout_pcm->samples;
		} else {
			out_samples = handle->res_out_sum;
		}

		pcm[0] = (uint8_t *)asout_pcm->pcm[0] + asout_pcm->samples * CONFIG_ENC_SAMPLE_BYTES;
		pcm[1] = (uint8_t *)asout_pcm->pcm[1] + asout_pcm->samples * CONFIG_ENC_SAMPLE_BYTES;

		memcpy(pcm[0], (void *)(handle->res_out_buf[0] + handle->res_out_off),
					out_samples * CONFIG_ENC_SAMPLE_BYTES);
		if (asout_pcm->channels > 1) {
			memcpy(pcm[1], (void *)(handle->res_out_buf[1] + handle->res_out_off),
						 out_samples * CONFIG_ENC_SAMPLE_BYTES);
		}

		asout_pcm->samples += out_samples;
		handle->res_out_sum -= out_samples;
		handle->res_out_off += out_samples;
		if (!handle->res_out_sum) {
			handle->res_out_off = 0;
		}
	}

	return process_len;
}

#endif // CONFIG_RESAMPLE

static int _capture_init_media_encoder_library(enum media_type type)
{
#ifdef CONFIG_SECTION_OVERLAY
	int overlay_id = codec_get_overlay_id(type, CODEC_ENC);
	if (overlay_id > 0) {
		/** msbc and cvsd type decoder and encoder in same library ,
			overlay init when decoder init */
		if (type != MSBC_TYPE && type != CVSD_TYPE) {
			overlay_section_init(overlay_id);
		}
	}
#endif

	return 0;
}

static int _capture_create_media_encoder(capture_srv_handle_t *handle, media_init_param_t *param, ascodec_param_t *as_enc)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    media_capture_param_t *capture = param->capture;
	as_encoder_ops_t encoder_ops;

	encoder_ops = codec_get_ops(capture->format, CODEC_ENC);
	if (!encoder_ops)
		return -1;

	mcu_handle->encoder_ops = encoder_ops;
    mcu_handle->sample_bits = capture->sample_bits;

	as_enc->sample_bits = capture->sample_bits;
	as_enc->samplerate = get_sample_rate_hz(capture->sample_rate_output);
	as_enc->bitrate = capture->bit_rate * 1000; /* bps */
	as_enc->channels = capture->channels_input;
	as_enc->channels_out = capture->channels_output;
    as_enc->sub_format = capture_encoder_decide_audio_format(capture->format, capture->channels_output,
    		capture->sample_bits, capture->sample_rate_output, capture->bit_rate);

	switch (capture->format) {
	case WAV_TYPE:
        //MAX_SAMPLES;//ima-adpcm must 8*N+1(such as 249)//lpcm/alaw must 2*N(such as 256)
		switch(as_enc->sub_format) {
        case WAVENC_IMAADPCM_FORMAT:
            as_enc->samples = 249;
            break;
        default:
            as_enc->samples = 256;
            break;
		}
		break;
	default:
		break;
	}

	return 0;
}

static int capture_open_media_encoder(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    media_capture_param_t *capture = param->capture;
    ascodec_param_t enc_audio;
	//as_mem_info_t as_meminfo;
	int global_size, share_size;
    int enc_inbuf_size;
    int inbuf_size;
	int ret = 0;

	ret = _capture_create_media_encoder(handle, param, &enc_audio);
	if (ret < 0)
		return ret;

	_capture_init_media_encoder_library(capture->format);

	global_size = media_mem_get_cache_pool_size(ENCODER_GLOBAL_DATA, param->stream_type);
	share_size = media_mem_get_cache_pool_size(ENCODER_SHARE_DATA, param->stream_type);
#if 0
	memset(&as_meminfo, 0, sizeof(as_meminfo));
	as_meminfo.param = &encoder->as_enc;
	encoder->encoder_ops(NULL, AE_CMD_MEM_REQUIRE, (unsigned int)&as_meminfo);

	if ((as_meminfo.global_buf_len[0] > global_size) ||
		(as_meminfo.share_buf_len[0] > share_size)) {
		SYS_LOG_ERR("mem lack (g: %d < %d, s: %d < %d)\n",
				global_size, as_meminfo.global_buf_len[0],
				share_size, as_meminfo.share_buf_len[0]);
		media_mem_free(encoder);
		return NULL;
	}
#endif

	//encoder->as_enc.global_buf_len[0] = as_meminfo.global_buf_len[0];
    enc_audio.global_buf_len[0] = global_size;
	if (enc_audio.global_buf_len[0] > 0) {
		enc_audio.global_buf_addr[0] = media_mem_get_cache_pool(
				ENCODER_GLOBAL_DATA, param->stream_type);
		memset(enc_audio.global_buf_addr[0], 0, enc_audio.global_buf_len[0]);
	}

	//encoder->as_enc.share_buf_len[0] = as_meminfo.share_buf_len[0];
    enc_audio.share_buf_len[0] = share_size;
	if (enc_audio.share_buf_len[0] > 0) {
		enc_audio.share_buf_addr[0] = media_mem_get_cache_pool(
				ENCODER_SHARE_DATA, param->stream_type);
	}

	ret = mcu_handle->encoder_ops(NULL, AE_CMD_OPEN, (unsigned int)&enc_audio);
    mcu_handle->libenc_hnd = enc_audio.hnd;
	if (ret || !mcu_handle->libenc_hnd) {
		SYS_LOG_ERR("AE_CMD_OPEN failed (ret=%d)\n", ret);
		return -1;
	}

	mcu_handle->enc_block_samples = enc_audio.samples;
	enc_inbuf_size = enc_audio.samples * capture->channels_output * capture->sample_bits/8;
	SYS_LOG_INF("enc_block_samples: %d, enc_inbuf_size: %d\n", mcu_handle->enc_block_samples, enc_inbuf_size);

	mcu_handle->enc_inbuf = media_mem_get_cache_pool(INPUT_ENCBUF, param->stream_type);
	inbuf_size = media_mem_get_cache_pool_size(INPUT_ENCBUF, param->stream_type);

	if (inbuf_size < enc_inbuf_size) {
		SYS_LOG_ERR("INPUT_ENCBUF: %d < %d\n", inbuf_size, enc_inbuf_size);
		return -1;
	}

    mcu_handle->frame_info.asin_pcm.pcm[0] = mcu_handle->enc_inbuf;
    mcu_handle->frame_info.asin_pcm.channels = capture->channels_input;
    mcu_handle->frame_info.asin_pcm.sample_bits = capture->sample_bits;
	return 0;
}

static int capture_close_media_encoder(capture_mcu_handle_t *mcu_handle)
{
	if (mcu_handle->libenc_hnd)
		mcu_handle->encoder_ops(mcu_handle->libenc_hnd, AE_CMD_CLOSE, 0);
	return 0;
}

static int capture_encoder_dsp_open(capture_srv_handle_t *handle, media_init_param_t *param)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    media_capture_param_t *capture = param->capture;
    dsp_vol_t dsp_vol;

    mcu_handle->dsp_session_handle = dsp_open_global_session("MAIN.dsp");
    if (!mcu_handle->dsp_session_handle) {
        SYS_LOG_ERR("dsp_open_global_session failed");
        return -ENODEV;
    }

    dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_OPEN, 0, NULL, 0, NULL);

    struct encoder_dspfunc_params encoder_params = {
        .format = PCM_TYPE,
        .sub_format = 0,
		.sample_rate = get_sample_rate_hz(handle->sample_rate),
        .sample_rate_out = get_sample_rate_hz(handle->sample_rate_out),
        .bit_rate = capture->bit_rate * 1000,
        .complexity = 53,
		.sample_bits = capture->sample_bits,
        .channels = capture->channels_output,
        .channels_out = capture->channels_output,
        .frame_size = capture->frame_size,
        .inbuf = 0,
        .outbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(stream_get_ringbuffer(capture->input_stream))),
        .outbuf2 = 0,
        .encode_time = NULL,
        .header_buf = 0,
    };

    dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_SET_ENCODE_PARAM, 0, &encoder_params, sizeof(encoder_params), NULL);

    dsp_vol.vol = media_db_to_coef30(audio_policy_get_local_record_mic_gain());
    dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_SET_MIC_VOL, 0, &dsp_vol, sizeof(dsp_vol), NULL);
    SYS_LOG_INF("rec gain:%d/0x%x",
        audio_policy_get_local_record_mic_gain(), dsp_vol.vol);

	dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_PREPARE, 0, NULL, 0, NULL);
    return 0;
}

static void capture_encoder_dsp_start(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;

    if(!mcu_handle->dsp_session_handle) {
        return;
    }

    dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_START, 0, NULL, 0, NULL);
}

static void capture_encoder_dsp_stop(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;

    if(!mcu_handle->dsp_session_handle) {
        return;
    }

	dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_STOP, 0, NULL, 0, NULL);
}

static void capture_encoder_dsp_close(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
	os_sem sem;

    if(!mcu_handle->dsp_session_handle) {
        return;
    }

	os_sem_init(&sem, 0, 1);
	dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_CLOSE, 0, NULL, 0, &sem);

	if (os_sem_take(&sem, 100)) {
		SYS_LOG_ERR("stop session timeout\n");
	}

    if (mcu_handle->dsp_session_handle) {
		dsp_close_global_session(mcu_handle->dsp_session_handle);
		mcu_handle->dsp_session_handle = NULL;
	}
}

int capture_encoder_close_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;

#ifdef CONFIG_RESAMPLE
	if (mcu_handle->res_handle) {
		media_resample_close(mcu_handle->res_handle);
		mcu_handle->res_handle = NULL;
	}
#endif

	capture_close_media_encoder(mcu_handle);
    capture_encoder_dsp_close(handle);
	return 0;
}

int capture_encoder_init_mcu(capture_srv_handle_t *handle, media_init_param_t *param)
{
	if (capture_open_media_encoder(handle, param) < 0)
		return -EINVAL;

    if(param->stream_type == AUDIO_STREAM_LOCAL_RECORD) {
        if(capture_encoder_dsp_open(handle, param) < 0)
            return -1;
    }

#ifdef CONFIG_RESAMPLE
    /* capture need resample */
	if (handle->sample_rate != handle->sample_rate_out) {
		_capture_create_resample(handle, param);
	}
#endif // CONFIG_RESAMPLE
	return 0;
}

/* return number of bytes output */
static int _capture_output_encoded_data(capture_srv_handle_t *handle, asenc_frame_info_t *frame_info)
{
	int space = stream_get_space(handle->output_stream);
	int len = frame_info->asout_bs.len;
	int ret = 0;
	capture_mcu_handle_t *mcu_handle = &handle->mcu;

	if (len > space)
		len = space;
	if (len <= 0)
		return 0;

	ret = stream_write(handle->output_stream, frame_info->asout_bs.bs, len);
	if (ret != len) {
		SYS_LOG_WRN("write:%d success:%d", len, ret);
	}

	frame_info->asout_bs.bs = (char *)frame_info->asout_bs.bs + len;
	frame_info->asout_bs.len -= len;
	if (fade_get_state(&mcu_handle->fade) == FADE_STA_OUT_FINISH) {
		mcu_handle->fade_out_finish_cnt += len;
	}

	return len;
}

static int _capture_input_encoding_pcm(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    asin_pcm_t *asin_pcm = &mcu_handle->frame_info.asin_pcm;
    int frame_len = handle->channels_out * mcu_handle->sample_bits/8;

#ifdef CONFIG_RESAMPLE
	if (mcu_handle->res_handle) {
		return _capture_do_resample_pcm(handle, &encoder->asin_pcm, encoder->enc_block_samples);
	}
#endif

	if (asin_pcm->samples >= mcu_handle->enc_block_samples) {
        return 0;
	}

    int space = (mcu_handle->enc_block_samples - asin_pcm->samples) * frame_len;
    int len = stream_get_length(handle->input_stream);
    if(len == 0) {
        return 0;
    }
    if(len > space) {
        len = space;
    }

    stream_read(handle->input_stream, (char*)asin_pcm->pcm[0] + asin_pcm->samples * frame_len, len);
    asin_pcm->samples += len / frame_len;
    return len;
}

int capture_encoder_heavy_loop_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
	as_encoder_ops_t encoder_ops = mcu_handle->encoder_ops;
	int total_process_len = 0;
	int process_len = 0; /* just to judge anything processing */

loop_again:
	if (!mcu_handle->capture_started || mcu_handle->capture_paused)
		return -ENODATA;

	/* output encoded data */
	process_len += _capture_output_encoded_data(handle, &mcu_handle->frame_info);
	if (mcu_handle->frame_info.asout_bs.len > 0)
		goto out_exit;

	process_len += _capture_input_encoding_pcm(handle);

	if (mcu_handle->frame_info.asin_pcm.samples < mcu_handle->enc_block_samples)
		goto out_exit;

	fade_process(&mcu_handle->fade, (int32_t *)mcu_handle->enc_inbuf, mcu_handle->enc_block_samples);

	mcu_handle->frame_info.asout_bs.bs = mcu_handle->enc_inbuf;
    mcu_handle->frame_info.asout_bs.len = 0;

	encoder_ops(mcu_handle->libenc_hnd, AE_CMD_FRAME_ENCODE, (unsigned int)&mcu_handle->frame_info);

	mcu_handle->frame_info.asin_pcm.samples = 0;

	process_len += mcu_handle->enc_block_samples;
	process_len += _capture_output_encoded_data(handle, &mcu_handle->frame_info);

out_exit:
	/* take precedence over playback, optimized for hfp cvsd.
	 *
	 * 1) cvsd encoding frame size is 30 samples, but decoding frame size is 60
	 *    samples, so encoding requires more chance to run.
	 * 2) playback decoder ofter uses blocking stream read, which will also
	 *    block capture encoder, even encoding pcm frame data is enough, since
	 *    decoding and encoding run in the same thread.
	 */
	if (process_len > 0) {
		total_process_len += process_len;
		process_len = 0;
		goto loop_again;
	}

	return total_process_len ? 0 : -ENOBUFS;
}

int capture_encoder_loop_mcu(capture_srv_handle_t *handle)
{
	return 0;
}

int capture_encoder_start_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    as_encoder_ops_t encoder_ops = mcu_handle->encoder_ops;
    asenc_frame_info_t attribute;
    int ret;

	/* occupy the header space */
    attribute.asout_bs.len = 0;
    ret = encoder_ops(mcu_handle->libenc_hnd, AE_CMD_SET_PARA, (unsigned int)&attribute);
    if ((0 == ret) && (attribute.asout_bs.len > 0)) {
	stream_write(handle->output_stream, attribute.asout_bs.bs, attribute.asout_bs.len);
	SYS_LOG_INF("format=%d, header_size=%d\n", handle->format, attribute.asout_bs.len);
    }

    fade_init(&mcu_handle->fade);
    fade_config(&mcu_handle->fade, get_sample_rate_hz(handle->sample_rate_out), handle->channels,
		FADE_STA_IN, 30, (mcu_handle->sample_bits == 16) ? 1 : 2);

    mcu_handle->capture_started = 1;
    mcu_handle->capture_paused = 0;

    capture_encoder_dsp_start(handle);
    return 0;
}

int capture_encoder_stop_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
    //as_encoder_ops_t encoder_ops = mcu_handle->encoder_ops;
    //asenc_frame_info_t attribute;
    //int ret;
    uint32_t start = k_uptime_get_32();

    fade_config(&mcu_handle->fade, get_sample_rate_hz(handle->sample_rate_out), handle->channels,
		FADE_STA_OUT, 15, (mcu_handle->sample_bits == 16) ? 1 : 2);

    while (fade_get_state(&mcu_handle->fade) != FADE_STA_OUT_FINISH) {
        os_sleep(1);
        if(k_uptime_get_32() - start > 30)
        {
	    SYS_LOG_WRN("fade out timeout");
	    break;
        }
    }

    start = k_uptime_get_32();
    while (mcu_handle->fade_out_finish_cnt < mcu_handle->enc_block_samples) {
	os_sleep(1);
        if(k_uptime_get_32() - start > 20)
	{
	    SYS_LOG_WRN("fade_out_finish_cnt:%d", mcu_handle->fade_out_finish_cnt);
            break;
	}
    }

//	/* fill the header content */
//
//    attribute.asout_bs.len = 0;
//    ret = encoder_ops(mcu_handle->libenc_hnd, AE_CMD_GET_FHDR, (unsigned int)&attribute);
//    if ((0 == ret) && (attribute.asout_bs.len > 0)) {
//	if (!stream_seek(handle->output_stream, 0, SEEK_DIR_BEG))
//	    stream_write(handle->output_stream, attribute.asout_bs.bs, attribute.asout_bs.len);
//    }

    mcu_handle->capture_started = 0;
    capture_encoder_dsp_stop(handle);
    return 0;
}

int capture_encoder_pause_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
	mcu_handle->capture_paused = 1;
	return 0;
}

int capture_encoder_resume_mcu(capture_srv_handle_t *handle)
{
    capture_mcu_handle_t *mcu_handle = &handle->mcu;
	mcu_handle->capture_paused = 0;
	return 0;
}

int capture_encoder_get_parameter_mcu(capture_srv_handle_t *handle, media_param_t *param)
{
	return -EINVAL;
}

int capture_encoder_set_parameter_mcu(capture_srv_handle_t *handle, media_param_t *param)
{
    if (param->type == MEDIA_EFFECT_EXT_SET_VOLUME) {
        capture_mcu_handle_t *mcu_handle = &handle->mcu;
		dsp_vol_t dsp_vol;
        int32_t gain = (int32_t)param->pbuf;

        dsp_vol.vol = media_db_to_coef30(gain);
        dsp_session_submit_command(mcu_handle->dsp_session_handle, DSP_CMD_RECORDER_SET_MIC_VOL, 0, &dsp_vol, sizeof(dsp_vol), NULL);
        SYS_LOG_INF("rec gain:%d/0x%x", gain, dsp_vol.vol);
		return 0;
	}

	return -EINVAL;
}

