/*
 * Copyright (c) 2020 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <arithmetic.h>
#include <section_overlay.h>
#include <mem_manager.h>
#include "media_service_inner.h"

#ifdef CONFIG_MUSIC_DAE_FADE

typedef struct media_dae_fade_handle {
	void *lib_hnd;
	uint8_t channels;
    uint8_t sample_bits;
	uint8_t is_interweaved : 1;
} media_dae_fade_handle_t;

void *media_fade_open(uint8_t sample_rate, uint8_t channels, uint8_t sample_bits, uint8_t is_interweaved)
{
	media_dae_fade_handle_t *fade_handle = NULL;
	as_fade_p_open_t open_info;
	int res = 0;

	fade_handle = media_mem_malloc(sizeof(*fade_handle), MCU_MEMORY);
	if (!fade_handle)
		return NULL;

	memset(&open_info, 0, sizeof(open_info));
	open_info.as_fade_p_init.sample_rate = get_sample_rate_hz(sample_rate);
	/* fade time can be overridden later */
	open_info.as_fade_p_init.fade_in_time_ms = 100;
	open_info.as_fade_p_init.fade_out_time_ms = 200;

#ifdef CONFIG_SECTION_OVERLAY
	overlay_section_init(OVERLAY_ID_LIBAPFAD);
#endif

	res = as_fade_p_ops(NULL, AS_FADE_P_CMD_MEM_REQUIRE,
			    (unsigned int)&open_info.as_mem_info);
	if (res) {
		SYS_LOG_ERR("MEM_REQUIRE failed");
		goto err_exit;
	}

	if (open_info.as_mem_info.global_buf_len[0] > 0 ||
	    open_info.as_mem_info.share_buf_len[0] > 0) {
		SYS_LOG_ERR("mem lack (g: 0 < %d, s: 0 < %d)",
			    open_info.as_mem_info.global_buf_len[0],
			    open_info.as_mem_info.share_buf_len[0]);
		goto err_exit;
	}

	res = as_fade_p_ops((void *)&fade_handle->lib_hnd, AS_FADE_P_CMD_OPEN,
			    (unsigned int)&open_info);
	if (res || !fade_handle->lib_hnd) {
		SYS_LOG_ERR("OPEN failed (res=%d)", res);
		goto err_exit;
	}

	fade_handle->channels = channels;
    fade_handle->sample_bits = sample_bits;
	fade_handle->is_interweaved = !!is_interweaved;
	return fade_handle;
err_exit:
	media_mem_free(fade_handle);
	return NULL;
}

void media_fade_close(void *handle)
{
	media_dae_fade_handle_t *fade_handle = handle;

	if (fade_handle) {
		as_fade_p_ops(fade_handle->lib_hnd, AS_FADE_P_CMD_CLOSE, 0);
		media_mem_free(fade_handle);
	}
}

int media_fade_process(void *handle, void **inout_buf, int samples)
{
	media_dae_fade_handle_t *fade_handle = handle;
	as_fade_p_pcm_t frame_info;

	if (!fade_handle)
		return -EFAULT;

	frame_info.channels = fade_handle->channels;
	frame_info.samples = samples;
	frame_info.sample_bits = fade_handle->sample_bits;
	frame_info.frac_bits = 0;
	frame_info.pcm_in_out[0] = inout_buf[0];
	frame_info.pcm_in_out[1] =
		(fade_handle->channels > 1 && !fade_handle->is_interweaved) ?
			inout_buf[1] : NULL;

	return as_fade_p_ops(fade_handle->lib_hnd, AS_FADE_P_CMD_FRAME_PROCESS,
			     (unsigned int)&frame_info);
}

int media_fade_in_set(void *handle, int fade_time_ms)
{
	media_dae_fade_handle_t *fade_handle = handle;

	if (!fade_handle)
		return -EFAULT;

	return as_fade_p_ops(fade_handle->lib_hnd, AS_FADE_P_CMD_SET_FADE_IN,
			     fade_time_ms);
}

int media_fade_out_set(void *handle, int fade_time_ms)
{
	media_dae_fade_handle_t *fade_handle = handle;

	if (!fade_handle)
		return -EFAULT;

	return as_fade_p_ops(fade_handle->lib_hnd,
			     AS_FADE_P_CMD_SET_FADE_OUT, fade_time_ms);
}

int media_fade_out_is_finished(void *handle)
{
	media_dae_fade_handle_t *fade_handle = handle;

	if (!fade_handle)
		return 1;

	return as_fade_p_ops(fade_handle->lib_hnd,
			     AS_FADE_P_CMD_GET_FADE_OUT_STATUS, 0) != 1;
}

#endif
