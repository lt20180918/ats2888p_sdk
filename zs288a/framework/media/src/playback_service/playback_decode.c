/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback decode.
*/

#include "playback_service_inner.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "playback"
#endif

static bool _is_local_format(uint8_t format, uint8_t stream_type)
{
	switch (format) {
	case SBC_TYPE:
	case MSBC_TYPE:
	case CVSD_TYPE:
		return false;
    case PCM_MCU_TYPE:
        return (stream_type == AUDIO_STREAM_TIP || stream_type == AUDIO_STREAM_LOCAL_MUSIC);
	case PCM_TYPE:
        return false;
	case AAC_TYPE:
		return (stream_type != AUDIO_STREAM_MUSIC);
	case NAV_TYPE:
		return (stream_type != AUDIO_STREAM_LE_AUDIO 
			&& stream_type != AUDIO_STREAM_LE_AUDIO_MUSIC 
			&& stream_type != AUDIO_STREAM_LE_AUDIO_GAME);
	default:
		return true;
	}
}

static bool _is_tws_decoder_required(playback_srv_handle_t *handle, uint8_t stream_type)
{
	if (!handle->tws_observer) {
		return false;
	}

    if((stream_type == AUDIO_STREAM_TTS) || (stream_type == AUDIO_STREAM_TIP)) {
        return false;
    }

	if (handle->is_local_format) {
		return true;
	}

	if (handle->format == PCM_TYPE) {
		return true;
	}

	if (handle->format == AAC_TYPE && (stream_type != AUDIO_STREAM_MUSIC)) {
		return true;
	}
#if 0
	if (handle->tws_mode == MEDIA_TWS_MODE_MONO && handle->format == SBC_TYPE) {
		tws_runtime_observer_t *tws_observer = handle->tws_observer;
		if (tws_observer->get_role() == BTSRV_TWS_MASTER)
			return true;
	}
#endif
	return false;
}

int playback_decoder_init(playback_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	media_init_param_t *param = srv_param->user_param;
	int ret = 0;

	if (!handle) {
		return -EINVAL;
	}

	/* decide format category */
	handle->is_local_format = _is_local_format(handle->format, param->stream_type);

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (codec_support_hw_acceleration(handle->format,CODEC_DEC)) {
        handle->decode_by_dsp = 1;
		ret = playback_decoder_init_dsp(handle, param);
	} else {
		ret = playback_decoder_init_mcu(handle, param);
	}
#else
	ret = playback_decoder_init_mcu(handle, param);
#endif

	/* tws decoder must know the exact decoder output channels */
	if (!ret && _is_tws_decoder_required(handle, param->stream_type)) {
		SYS_LOG_ERR("tws_decoder not enabled\n");
		handle->tws_observer = NULL;
	}

	return ret;
}

int playback_decoder_close(playback_srv_handle_t *handle)
{
	int ret = 0;

	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		ret = playback_decoder_close_dsp(handle);
	} else {
		ret = playback_decoder_close_mcu(handle);
	}
#else
	ret = playback_decoder_close_mcu(handle);
#endif

	return ret;
}

int playback_decoder_seek(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage)
{
	if (!handle) {
		return -EINVAL;
	}

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_seek_dsp(handle, info, seek_stage);
	} else {
		return playback_decoder_seek_mcu(handle, info, seek_stage);
	}

#else
	return playback_decoder_seek_mcu(handle, info, seek_stage);
#endif
}

int playback_decoder_loop(playback_srv_handle_t *handle)
{
	int ret = 0;

	if (!handle) {
		return -EINVAL;
	}

	handle->process_cnt++;
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		ret = playback_decoder_loop_dsp(handle);
	} else {
		ret = playback_decoder_loop_mcu(handle);
	}
#else
	ret = playback_decoder_loop_mcu(handle);
#endif
	return ret;
}

int playback_decoder_heavy_loop(playback_srv_handle_t *handle)
{
	int ret;

	if (!handle)
		return -EINVAL;

#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp)
		return -EINVAL;
#endif

	ret = playback_decoder_heavy_loop_mcu(handle);
	if (!ret)
		handle->heavy_process_cnt++;

	return ret;
}

int playback_decoder_get_state(playback_srv_handle_t *handle, int state_type)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		//return playback_decoder_get_state_dsp(handle, state_type);
	} else {
	//	return playback_decoder_get_state_mcu(handle, state_type);
	}
	return 0;
#else
	return playback_decoder_get_state_mcu(handle, state_type);
#endif
}

int playback_decoder_play(playback_srv_handle_t *handle)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_start_dsp(handle);
	} else {
		return playback_decoder_start_mcu(handle);
	}
#else
	return playback_decoder_start_mcu(handle);
#endif
}

int playback_decoder_stop(playback_srv_handle_t *handle)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_stop_dsp(handle);
	} else {
		return playback_decoder_stop_mcu(handle);
	}
#else
	return playback_decoder_stop_mcu(handle);
#endif
}

int playback_decoder_pause(playback_srv_handle_t *handle)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_pause_dsp(handle);
	} else {
		return playback_decoder_pause_mcu(handle);
	}
#else
	return playback_decoder_pause_mcu(handle);
#endif
}

int playback_decoder_resume(playback_srv_handle_t *handle)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_resume_dsp(handle);
	} else {
		return playback_decoder_resume_mcu(handle);
	}
#else
	return playback_decoder_resume_mcu(handle);
#endif
}

int playback_decoder_get_parameter(playback_srv_handle_t *handle, media_param_t *param)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_get_parameter_dsp(handle, param);
	} else {
		return playback_decoder_get_parameter_mcu(handle, param);
	}
#else
	return playback_decoder_get_parameter_mcu(handle, param);
#endif
}

int playback_decoder_set_parameter(playback_srv_handle_t *handle, media_param_t *param)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_set_parameter_dsp(handle, param);
	} else {
		return playback_decoder_set_parameter_mcu(handle, param);
	}
#else
	return playback_decoder_set_parameter_mcu(handle, param);
#endif
}

void playback_decoder_set_aps_level(void *handle, int16_t level_ppm)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
    playback_srv_handle_t *hd = (playback_srv_handle_t*)handle;
	if (hd->decode_by_dsp) {
		return playback_decoder_set_aps_level_dsp(hd, level_ppm);
	}
#endif
}

int playback_decoder_dump_data(playback_srv_handle_t *handle, media_data_dump_info_t *info)
{
#ifdef CONFIG_SUPPORT_HW_ACCELERATION
	if (handle->decode_by_dsp) {
		return playback_decoder_dump_data_dsp(handle, info);
	}
#endif
    return -EINVAL;
}

