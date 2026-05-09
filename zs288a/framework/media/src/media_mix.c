/*
 * Copyright (c) 2020 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <arithmetic.h>
#include <mem_manager.h>
#include "media_service_inner.h"

typedef struct media_mix_handle {
	void *lib_hnd;
	uint8_t channels;
	uint8_t is_interweaved : 1;
} media_mix_handle_t;

void *media_mix_open(uint8_t sample_rate, uint8_t channels, uint8_t is_interweaved)
{
	media_mix_handle_t *mix_handle = NULL;
	as_mix_p_open_t open_info;
	int res = 0;

	mix_handle = media_mem_malloc(sizeof(*mix_handle), MCU_MEMORY);
	if (!mix_handle)
		return NULL;

	memset(&open_info, 0, sizeof(open_info));
	open_info.as_mix_p_init.sample_rate =
			get_sample_rate_hz(sample_rate);

	res = as_mix_p_ops(NULL, AS_MIX_P_CMD_MEM_REQUIRE,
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

	res = as_mix_p_ops((void *)&mix_handle->lib_hnd, AS_MIX_P_CMD_OPEN,
			   (unsigned int)&open_info);
	if (res || !mix_handle->lib_hnd) {
		SYS_LOG_ERR("OPEN failed (res=%d)", res);
		goto err_exit;
	}

	mix_handle->channels = channels;
	mix_handle->is_interweaved = !!is_interweaved;
	return mix_handle;
err_exit:
	media_mem_free(mix_handle);
	return NULL;
}

void media_mix_close(void *handle)
{
	media_mix_handle_t *mix_handle = handle;

	if (mix_handle) {
		as_mix_p_ops(mix_handle->lib_hnd, AS_MIX_P_CMD_CLOSE, 0);
		media_mem_free(mix_handle);
	}
}

int media_mix_process(void *handle, void **inout_buf, void *mix_buf, int samples)
{
	media_mix_handle_t *mix_handle = handle;
	as_mix_p_pcm_t frame_info;

	if (!mix_handle)
		return -EFAULT;

	frame_info.channels = mix_handle->channels;
	frame_info.samples = samples;
	frame_info.sample_bits = 16;
	frame_info.frac_bits = 0;
	frame_info.mix_src_in[0] = mix_buf;
	frame_info.pcm_in_out[0] = inout_buf[0];
	frame_info.pcm_in_out[1] =
		(mix_handle->channels > 1 && !mix_handle->is_interweaved) ?
			inout_buf[1] : NULL;

	return as_mix_p_ops(mix_handle->lib_hnd, AS_MIX_P_CMD_FRAME_PROCESS,
			    (unsigned int)&frame_info);
}
