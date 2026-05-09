/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture encode.
*/

#include "capture_service_inner.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "capture"
#endif

int capture_encoder_decide_audio_format(uint8_t format, uint8_t channels,
		uint8_t sample_bits, int sample_rate, int bit_rate)
{
	int pcm_bitrate;

	if (format != WAV_TYPE)
		return 0;

	if (sample_bits > 16)
		return WAVENC_LINEPCM_FORMAT;

	pcm_bitrate = sample_rate * channels * 16;
	if (bit_rate == 0 || (bit_rate > pcm_bitrate * 5 / 8)) {
		return WAVENC_LINEPCM_FORMAT;
	} else if (bit_rate > pcm_bitrate * 3 / 8) {
		return WAVENC_AULAW_FORAMT;
	} else {
		return WAVENC_IMAADPCM_FORMAT;
	}
}

int capture_encoder_stop(capture_srv_handle_t *handle)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_stop_dsp(handle);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_stop_mcu(handle);
#else
    return -EINVAL;
#endif
}

int capture_encoder_close(capture_srv_handle_t *handle)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_close_dsp(handle);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_close_mcu(handle);
#else
    return -EINVAL;
#endif
}

int capture_encoder_play(capture_srv_handle_t *handle)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_start_dsp(handle);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_start_mcu(handle);
#else
    return -EINVAL;
#endif
}

int capture_encoder_pause(capture_srv_handle_t *handle)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_pause_dsp(handle);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_pause_mcu(handle);
#else
    return -EINVAL;
#endif
}

int capture_encoder_resume(capture_srv_handle_t *handle)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_resume_dsp(handle);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_resume_mcu(handle);
#else
    return -EINVAL;
#endif
}

int capture_encoder_init(capture_srv_handle_t *handle, media_init_param_t *param)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (codec_support_hw_acceleration(handle->format, CODEC_ENC)) {
        handle->encode_by_dsp = 1;
		return capture_encoder_init_dsp(handle, param);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_init_mcu(handle, param);
#else
    return -EINVAL;
#endif
}

int capture_encoder_loop(capture_srv_handle_t *handle)
{
	int ret = 0;

	if (!handle) {
		return -EINVAL;
	}

	handle->process_cnt++;
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		ret = capture_encoder_loop_dsp(handle);
	}
#ifdef CONFIG_MEDIA_ENCODER_MCU
    else
	{
		ret = capture_encoder_loop_mcu(handle);
	}
#endif //CONFIG_MEDIA_ENCODER_MCU
#elif defined(CONFIG_MEDIA_ENCODER_MCU)
	ret = capture_encoder_loop_mcu(handle);
#endif //CONFIG_MEDIA_ENCODER_DSP

	if (ret) {
		capture_do_event(handle, CAPTURE_EVENT_STOP_COMPLETE, NULL, 0);
	}

	return ret;
}

int capture_encoder_heavy_loop(capture_srv_handle_t *handle)
{
	int ret = 0;

	if (!handle)
		return -EINVAL;

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp)
		return -EINVAL;
#endif

#ifdef CONFIG_MEDIA_ENCODER_MCU
	ret = capture_encoder_heavy_loop_mcu(handle);
	if (!ret)
		handle->heavy_process_cnt++;
#endif

	return ret;
}

int capture_encoder_get_parameter(capture_srv_handle_t *handle, media_param_t *param)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_get_parameter_dsp(handle, param);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_get_parameter_mcu(handle, param);
#else
    return -EINVAL;
#endif
}

int capture_encoder_set_parameter(capture_srv_handle_t *handle, media_param_t *param)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_set_parameter_dsp(handle, param);
	}
#endif
#ifdef CONFIG_MEDIA_ENCODER_MCU
	return capture_encoder_set_parameter_mcu(handle, param);
#else
    return -EINVAL;
#endif
}

void capture_encoder_aec_realign(capture_srv_handle_t *handle)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		capture_encoder_aec_realign_dsp(handle);
        return;
	}
#endif
}

int capture_encoder_dump_data(capture_srv_handle_t *handle, media_data_dump_info_t *info)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->encode_by_dsp) {
		return capture_encoder_dump_data_dsp(handle, info);
	}
#endif
    return -EINVAL;
}

