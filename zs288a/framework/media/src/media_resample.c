/*
 * Copyright (c) 2020 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <arithmetic.h>
#include "media_service_inner.h"

void *media_resample_open(uint8_t channels, uint8_t samplerate_in, uint8_t samplerate_out,
		int *samples_in, int *samples_out, uint8_t stream_type)
{
	as_res_open_param_t open_param = {
		.channels = channels,
		.samplerate_in = get_sample_rate_hz(samplerate_in),
		.samplerate_out = get_sample_rate_hz(samplerate_out),
	};
	void *handle = NULL;
	int global_size, share_size;
	int res = 0;

	res = as_res_ops(NULL, RES_CMD_MEM_REQUIRE, (unsigned int)&open_param);
	if (res) {
		SYS_LOG_ERR("RES_CMD_MEM_REQUIRE failed");
		return NULL;
	}

	global_size = media_mem_get_cache_pool_size(RESAMPLE_GLOBAL_DATA, stream_type);
	share_size = media_mem_get_cache_pool_size(RESAMPLE_SHARE_DATA, stream_type);

	if ((open_param.global_buf_len > global_size) || (open_param.share_buf_len > share_size)) {
		SYS_LOG_ERR("mem lack (g: %d < %d, s: %d < %d)",
				global_size, open_param.global_buf_len,
				share_size, open_param.share_buf_len);
		return NULL;
	}

	open_param.global_buf_addr = media_mem_get_cache_pool(RESAMPLE_GLOBAL_DATA, stream_type);
	open_param.share_buf_addr = media_mem_get_cache_pool(RESAMPLE_SHARE_DATA, stream_type);
	memset(open_param.global_buf_addr, 0, open_param.global_buf_len);

	res = as_res_ops((void *)&handle, RES_CMD_OPEN, (unsigned int)&open_param);
	if (res || !handle) {
		SYS_LOG_ERR("RES_CMD_OPEN failed (res=%d)", res);
		return NULL;
	}

	*samples_in = open_param.input_samples;
	*samples_out = open_param.output_samples;

	return handle;
}

void media_resample_close(void *handle)
{
	if (handle)
		as_res_ops(handle, RES_CMD_CLOSE, 0);
}

int media_resample_process(void *handle, uint8_t channels, void *output_buf[2], void *input_buf[2], int input_samples)
{
	as_res_process_param_t frame_param;
	int i;

	if (!handle)
		return -EFAULT;

	frame_param.input_samples = input_samples;
	frame_param.output_samples = 0;

	for (i = 0; i < channels; i++) {
		frame_param.channel = i;
		frame_param.input_buf = input_buf[i];
		frame_param.output_buf = output_buf[i];
		frame_param.output_samples = 0;

		as_res_ops(handle, RES_CMD_PROCESS, (unsigned int)&frame_param);
		if (frame_param.output_samples <= 0)
			break;
	}

	return frame_param.output_samples;
}
