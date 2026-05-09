/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief system service playback.

*/
#include <section_overlay.h>
#include <stream.h>
#include <ringbuff_stream.h>
#include "parser_service.h"
#include "parser_service_inner.h"
#include "media_service_inner.h"
#include "dsp_hal.h"
#include <stdio.h>

//#define ENABLE_PARSER_DUMPSTREAM
#ifdef ENABLE_PARSER_DUMPSTREAM
static io_stream_t dumpstream = NULL;
static unsigned int dumpstream_count = 0;
#endif

#define BUFFER_TIME_MS  (64) /* playback_parser_loop is called about every 4 ms*/

#define CHUNK_TYPE_SHIFT (15)
#define CHUNK_TYPE_MASK  BIT(CHUNK_TYPE_SHIFT)
#define CHUNK_SIZE_MASK  BIT_MASK(CHUNK_TYPE_SHIFT)

#define CHUNK_TYPE(head) ((head) & CHUNK_TYPE_MASK)
#define CHUNK_SIZE(head) ((head) & CHUNK_SIZE_MASK)

enum {
	CHUNK_TYPE_DATA = 0 << CHUNK_TYPE_SHIFT,
	CHUNK_TYPE_REST = 1 << CHUNK_TYPE_SHIFT,
};

parser_srv_context_t parser_srv_ctx;

static int _parser_service_handle_init(parser_srv_handle_t *handle, media_srv_init_param_t *srv_param);
static void _parser_service_handle_cleanup(parser_srv_handle_t *handle);
static int parser_parse_loop(parser_srv_handle_t *handle);
static int parser_service_data_process(void *handle);
static int parser_service_seek(void *handle_param, media_seek_info_t *info, seek_stage_e seek_stage);
static int parser_service_get_breakpoint(parser_srv_handle_t *handle, media_breakpoint_info_t *info);
static int parser_service_get_mediainfo(parser_srv_handle_t *handle, media_info_t *info);
static int parser_service_get_parameter(void *handle_param, media_param_t *param);
static int parser_service_play(void *handle_param);
static int parser_service_stop(void *handle_param);
static int parser_service_pause(void *handle_param);
static int parser_service_resume(void *handle_param);
static int parser_service_close(void *handle_param);

static const media_srv_control_func_t parser_service_ops = {
	.pause = parser_service_pause,
	.resume = parser_service_resume,
	.play = parser_service_play,
	.stop = parser_service_stop,
	.data_process = parser_service_data_process,
	.seek = parser_service_seek,
	.get_parameter = parser_service_get_parameter,
	.close = parser_service_close,
};

static int _parser_match_handle_unused(parser_srv_handle_t *handle, int pattern)
{
	return ((handle->flag & pattern) == 0);
}

static parser_srv_handle_t *_parser_service_handle_find(parser_srv_context_t *ctx,
															 match_func_t match_func,
															 int pattern)
{
	int i;
	parser_srv_handle_t *handle = NULL;

	if (match_func == NULL || pattern == 0) return handle;

	for (i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
		if (match_func((void *) (&ctx->handle[i]), pattern)) {
			handle = &ctx->handle[i];
		}
	}
	return handle;
}

static uint8_t _parser_check_format(parser_srv_handle_t *handle, io_stream_t input_stream, uint8_t input_format)
{
	uint8_t format = input_format;
	storage_io_t *storage_io;
	char extension[8];
    int ret;

	 /* TODO: ACT_TYPE not supported at present, so just return */
	if (format == ACT_TYPE) {
		return format;
	}

	storage_io = storage_io_wrap_stream(input_stream);
	if (!storage_io)
		return format;

#ifdef CONFIG_SECTION_OVERLAY
	//overlay_section_init(OVERLAY_ID_LIBFMTCHK);
#endif

	memset(extension, 0, sizeof(extension));
	ret = as_decoder_format_check(storage_io, extension, (char*)handle->chunk);
	storage_io_unwrap_stream(storage_io);

	if (ret) {
		SYS_LOG_ERR("format_check failed (ret=%d)\n", ret);
		return format;
	}

	SYS_LOG_INF("extension = %s\n", extension);

	if (!strcmp(extension, "mp3")) {
		format = MP3_TYPE;
	} else if (!strcmp(extension, "wav")) {
		format = WAV_TYPE;
	} else if (!strcmp(extension, "wma")) {
		format = WMA_TYPE;
	} else if (!strcmp(extension, "ape")) {
		format = APE_TYPE;
	} else if (!strcmp(extension, "flac")) {
		format = FLA_TYPE;
	}  else if (!strcmp(extension, "aac")) {
		format = M4A_TYPE;
	}  else if (!strcmp(extension, "act")) {
		format = ACT_TYPE;
	}else if (!strcmp(extension, "sbc")) {
		format = SBC_TYPE;
	} else if (!strcmp(extension, "nav")) {
		format = NAV_TYPE;
	} else{
		/* TODO: add more format extension comparing */
        format = UNSUPPORT_TYPE;
	}

	return format;
}

void *parser_service_open(media_srv_init_param_t *srv_param)
{
	parser_srv_context_t *ctx = parser_srv_get_ctx();
	parser_srv_handle_t *handle = _parser_service_handle_find(ctx,
						(match_func_t) _parser_match_handle_unused,
						MEDIA_SRV_DEVICE_USED_FLAG);

	if (!handle) {
		SYS_LOG_ERR("too many opened handles (> %d)\n", PARSER_SRV_MAX_HANDLE);
		return NULL;
	}

	if (_parser_service_handle_init(handle, srv_param))
		return NULL;

	handle->status = PARSER_READY;
	return handle;
}

parser_public_info_t *parser_service_get_public_info(void *handle)
{
	return handle ? &((parser_srv_handle_t *)handle)->info : NULL;
}

bool parser_service_check_eof(void *handle)
{
	return handle ? ((parser_srv_handle_t *)handle)->input_eof : true;
}

static void parser_do_event(parser_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len)
{
	_media_service_notify_event(handle->media_srv_handle, event, param, param_len);
}

static void _parser_open_dumpstream(parser_srv_handle_t *handle)
{
#ifdef ENABLE_PARSER_DUMPSTREAM
	char buffer[16];
	snprintf(buffer, sizeof(buffer), "/SD:/%u.raw", dumpstream_count++);
	dumpstream = file_stream_create((void *)buffer);
	if (dumpstream) {
		int ret = stream_open(dumpstream, MODE_OUT);
		if (ret) {
			SYS_LOG_WRN("open dumpstream file %s failed (ret=%d)\n", buffer, ret);
			stream_destroy(dumpstream);
			dumpstream = NULL;
		} else {
			SYS_LOG_INF("open dumpstream file %s\n", buffer);
		}
	}
#endif
}

static void _parser_close_dumpstream(parser_srv_handle_t *handle)
{
#ifdef ENABLE_PARSER_DUMPSTREAM
	if (dumpstream) {
		stream_close(dumpstream);
		stream_destroy(dumpstream);
		dumpstream = NULL;
		SYS_LOG_INF("close dumpstream file\n");
	}
#endif
}

static void _parser_set_breakpoint(parser_srv_handle_t *handle, media_init_param_t *param)
{
    media_playback_param_t *playback = param->playback;

	if (playback->bp_time_offset <= 0)
		return;

	SYS_LOG_INF("breakpoint: bp_time_offset=%d, bp_file_offset=%d\n",
			playback->bp_time_offset, playback->bp_file_offset);

	if (handle->format == WMA_TYPE) {
		/* wma cannot seek until decoder opened successfully, so pass the
		 * breakpoint to decoder, which will handle it after initialization.
		 */
		parser_w13_t *parser_wma = handle->info.ap_info.buf;
		parser_wma->time_offset = playback->bp_time_offset;
        handle->base_time = parser_wma->time_offset;
	} else {
		asparse_seek_info_t seek_info = {
			.origin = AP_SEEK_SET,
			.time_offset = playback->bp_time_offset,
			.file_offset_for_time_offset = playback->bp_file_offset,
		};

		int ret = handle->parser_cfg->ops(handle->hlib, AP_CMD_SEEK, (unsigned int)&seek_info);
		if (ret) {
			SYS_LOG_WRN("AP_CMD_SEEK failed (ret=%d)\n", ret);
		} else {
		    handle->base_time = seek_info.chunk_start_time;
		}
	}
}

static struct acts_ringbuf output_rbuf __in_section_unique(DSP_SHARE_RAM);
static int _parser_service_handle_init(parser_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	media_init_param_t *param = srv_param->user_param;
    media_playback_param_t *playback = param->playback;
	asparse_param_t parser_param;
	int parser_chuck_size = 0;
	int required_output_size = 0;
	int ret = -EINVAL;

	memset(handle, 0, sizeof(parser_srv_handle_t));

	handle->chunk = (parser_chunk_t *)media_mem_get_cache_pool(PARSER_CHUCK, param->stream_type);
	parser_chuck_size = media_mem_get_cache_pool_size(PARSER_CHUCK, param->stream_type);
	if (!handle->chunk || parser_chuck_size < CHUNK_HDRSZ) {
		SYS_LOG_ERR("chunk alloc failed or too small (ptr=%p, size=%d)\n", handle->chunk, parser_chuck_size);
		return -ENOMEM;
	}

	parser_chuck_size = ROUND_DOWN(parser_chuck_size - CHUNK_HDRSZ, 2);

	/* local music requires format check */
	playback->format = _parser_check_format(handle, playback->input_stream, playback->format);
	if (playback->format == UNSUPPORT_TYPE)
		return -EINVAL;

	handle->parser_cfg = parser_get_config(playback->format);
	if (!handle->parser_cfg || !handle->parser_cfg->ops) {
		SYS_LOG_ERR("parser not config %d \n", playback->format);
		return -EFAULT;
	}

	handle->ops = &parser_service_ops;
	handle->format = playback->format;

	if (srv_param->user_param->type == MEDIA_SRV_TYPE_PARSER) {
		handle->output_stream = playback->output_stream;
		handle->only_parser = 1;
	} else {
		handle->output_rbuf = &output_rbuf;
		acts_ringbuf_init(handle->output_rbuf,
				media_mem_get_cache_pool(OUTPUT_PARSER, param->stream_type),
				media_mem_get_cache_pool_size(OUTPUT_PARSER, param->stream_type));
		handle->only_parser = 0;
		handle->output_stream = ringbuff_stream_create(handle->output_rbuf);
		if (!handle->output_stream) {
			SYS_LOG_ERR("output_stream create failed\n");
			ret = -ENOMEM;
			goto fail_close_libs;
		}

		if (stream_open(handle->output_stream, MODE_IN_OUT)) {
			SYS_LOG_ERR("output_stream open failed\n");
			stream_destroy(handle->output_stream);
			handle->output_stream = NULL;
			ret = -EIO;
			goto fail_close_libs;
		}
	}

	memset(handle->chunk, 0, CHUNK_HDRSZ);
	handle->info.bs_info.outbuf = handle->chunk->data;

	handle->input_storage = storage_io_wrap_block_stream(playback->input_stream);
	if (!handle->input_storage) {
		SYS_LOG_ERR("storage_io_wrap_stream failed\n");
		return -ENOMEM;
	}

	/* some parser, like wma and ape, require feedback from decoder */
	handle->info.evtbuf = dsp_session_buf_init(NULL,
							media_mem_get_cache_pool(PARSER_EVT_BUFFER, param->stream_type),
							media_mem_get_cache_pool_size(PARSER_EVT_BUFFER, param->stream_type));
	if (!handle->info.evtbuf) {
		SYS_LOG_ERR("acts_ringbuf_alloc failed\n");
		ret = -ENOMEM;
		goto fail_close_libs;
	}

#ifdef CONFIG_SECTION_OVERLAY
	if (handle->parser_cfg->overlay_id > 0)
		overlay_section_init(handle->parser_cfg->overlay_id);
#endif

	parser_param.storage_io = handle->input_storage;
	parser_param.evtbuf = handle->info.evtbuf;

	handle->parser_cfg->ops(&handle->hlib, AP_CMD_OPEN, (unsigned int)&parser_param);
	if (!handle->hlib) {
		SYS_LOG_ERR("AP_CMD_OPEN failed !\n");
		ret = -EFAULT;
		goto fail_close_libs;
	}

	ret = handle->parser_cfg->ops(handle->hlib, AP_CMD_PARSER_HEADER, (unsigned int)&(handle->info.ap_info));
	if (ret) {
		SYS_LOG_ERR("AP_CMD_PARSER_HEADER failed (err=%d)\n", ret);
		goto fail_close_libs;
	}

    if (handle->format == MP3_TYPE) {
        int16_t *ap_info_buf = handle->info.ap_info.buf;
        handle->info.sub_format = ap_info_buf[11];
    } else if (handle->format == WMA_TYPE) {
        parser_w13_t *parser_w13 = (parser_w13_t*)handle->info.ap_info.buf;
        handle->info.sub_format = parser_w13->wb_flag;
        printk("file len: %d\n", parser_w13->file_len);
    }

	SYS_LOG_INF("format=%s/%d,max_chunksize=%d,total_time=%d,avg_bitrate=%d,sample_rate=%d,sample_bits=%d,channels=%d\n",
			handle->info.ap_info.extension, handle->info.sub_format, handle->info.ap_info.max_chunksize,
			handle->info.ap_info.total_time, handle->info.ap_info.avg_bitrate,
			handle->info.ap_info.sample_rate, handle->info.ap_info.sample_bits,
			handle->info.ap_info.channels);

	if ((handle->info.ap_info.sample_rate > PARSER_MAX_SAMPLE_RATE) || (handle->info.ap_info.channels > 2)) {
		SYS_LOG_ERR("sample rate exceed %d, channel exceed 2\n", PARSER_MAX_SAMPLE_RATE);
		ret = -ENOTSUP;
		goto fail_close_libs;
	}

	if (handle->info.ap_info.max_chunksize > parser_chuck_size) {
		SYS_LOG_ERR("max_chunksize too large (%d > %d)\n",
				handle->info.ap_info.max_chunksize, parser_chuck_size);
		ret = -ENOMEM;
		goto fail_close_libs;
	}
	
	if (handle->output_rbuf) {
		required_output_size = CHUNK_HDRSZ + handle->info.ap_info.max_chunksize;
		if (required_output_size > acts_ringbuf_size(handle->output_rbuf)) {
			SYS_LOG_ERR("output buf too small to hold the largest chunk (%d < %d)\n",
					acts_ringbuf_size(handle->output_rbuf), required_output_size);
			ret = -ENOMEM;
			goto fail_close_libs;
		}
	}

	if (handle->format == M4A_TYPE) {
		handle->output_buf_level = sizeof(short) * handle->info.ap_info.sample_rate *
				handle->info.ap_info.channels * 10 / 1000;
	} else {
		handle->output_buf_level = sizeof(short) * handle->info.ap_info.sample_rate *
				handle->info.ap_info.channels * BUFFER_TIME_MS / 1000;
	}

	if (handle->output_buf_level > acts_ringbuf_size(handle->output_rbuf))
		handle->output_buf_level = acts_ringbuf_size(handle->output_rbuf);

	SYS_LOG_INF("output_buf_level = %u bytes\n", handle->output_buf_level);

	_parser_set_breakpoint(handle, param);
	_parser_open_dumpstream(handle);

	/* sync back parameters for playback service */
	playback->sample_rate = handle->info.ap_info.sample_rate / 1000;
	//playback->sample_bits = MAX(16, handle->info.ap_info.sample_bits);
	playback->channels = 2; /* dsp decoder always output 2 channels */
	playback->input_stream = handle->output_stream;

	MEDIA_SRV_SET_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);
	handle->media_srv_handle = srv_param->mediasrv_handle;
	return 0;

fail_close_libs:
	_parser_service_handle_cleanup(handle);
	return ret;
}

static void _parser_service_handle_cleanup(parser_srv_handle_t *handle)
{
	if (handle->hlib) {
		handle->parser_cfg->ops(handle->hlib, AP_CMD_CLOSE, 0);
		handle->hlib = NULL;
	}

	if (handle->input_storage) {
		storage_io_unwrap_block_stream(handle->input_storage);
		handle->input_storage = NULL;
	}

	if (handle->info.evtbuf) {
		dsp_session_buf_destroy(handle->info.evtbuf);
		handle->info.evtbuf = NULL;
	}

	if (handle->output_stream && !handle->only_parser) {
		stream_close(handle->output_stream);
		stream_destroy(handle->output_stream);
		handle->output_stream = NULL;
	}

	_parser_close_dumpstream(handle);
}

static int parser_service_close(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;

	SYS_LOG_INF("--enter--\n");

	if (handle) {
		_parser_service_handle_cleanup(handle);
		MEDIA_SRV_CLEAR_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);
	}

	return 0;
}

static int _parser_get_chunk(parser_srv_handle_t *handle, bool force_end)
{
	int ret;
    asparse_bs_info_t bs_info;

	if (handle->input_eof)
		return -ENODATA;

    memset(&bs_info, 0, sizeof(bs_info));
    bs_info.outbuf = handle->info.bs_info.outbuf;

	if (force_end) {
		/* mark "eof */
		handle->input_eof = 1;

		/* not all parsers support AP_CMD_FORCE_ENDFILE or have "EOF" chunk */
		ret = handle->parser_cfg->ops(handle->hlib, AP_CMD_FORCE_ENDFILE, (unsigned int)&bs_info);
		if (ret || !bs_info.chunk_bytes) {
			handle->chunk->head = 0;
			return -ENODATA;
		}

		SYS_LOG_INF("force_end = %d, chunk_bytes = %d\n", force_end, bs_info.chunk_bytes);
	} else {
		ret = handle->parser_cfg->ops(handle->hlib, AP_CMD_GET_CHUNK, (unsigned int)&bs_info);
		if (ret) { /* AP_RET_ENDFILE */
			SYS_LOG_INF("reach end (ret=%d, chunks=%u)\n", ret, handle->chunkcnt);
			handle->input_eof = 1;
			return -ENODATA;
		}
	}

	/* pad one "0" byte for odd chunk */
	if (bs_info.chunk_bytes & 0x1)
		handle->chunk->data[bs_info.chunk_bytes] = 0;

	handle->chunk->head = bs_info.chunk_bytes;
	handle->chunk->head |= bs_info.chunk_rest ?
							CHUNK_TYPE_REST : CHUNK_TYPE_DATA;
	handle->chunkcnt++;
    handle->info.bs_info.chunk_start_time = bs_info.chunk_start_time;
    handle->info.bs_info.chunk_start_offset = bs_info.chunk_start_offset;

#if 0
	if (handle->chunkcnt % 10 == 0) {
		SYS_LOG_INF("chunk_start_time:%d, chunk_start_file:%d, bytes: %d, reset: %d, buf: %p\n",
				bs_info.chunk_start_time,
				//handle->input_storage->tell(handle->input_storage, STORAGEIO_TELL_CUR),
				bs_info.chunk_start_offset,
				bs_info.chunk_bytes, bs_info.chunk_rest, bs_info.outbuf);
	}
#endif

	return 0;
}

static int _parser_put_chunk(parser_srv_handle_t *handle)
{
	if (handle->chunk->head) {
		unsigned int chunk_size = CHUNK_SIZE(handle->chunk->head);
		/* dsp requires 16-bit word alignment */
		unsigned int chunk_bytes = CHUNK_HDRSZ + ROUND_UP(chunk_size, 2);

		if (stream_get_space(handle->output_stream) < chunk_bytes) {
			SYS_LOG_DBG("no enough space (%d) to put chunk (%d)\n",
					stream_get_space(handle->output_stream), chunk_bytes);
			return -ENOBUFS;
		}

	#ifdef ENABLE_PARSER_DUMPSTREAM
		if (dumpstream)
			stream_write(dumpstream, (void *)handle->chunk, chunk_bytes);
	#endif

		stream_write(handle->output_stream, (void *)handle->chunk, chunk_bytes);
		handle->chunk->head = 0;
	}

	return 0;
}

static int parser_parse_loop(parser_srv_handle_t *handle)
{
    int parser_count = 0;
    
	if (handle->input_eof && !handle->output_eof) {
		/* make sure all data have been read */
		if (stream_get_length(handle->output_stream) <= 0) {
			SYS_LOG_INF("output stream empty now\n");
			handle->output_eof = 1;
		}

		/* Trick to check whether anyone has read the output stream */
		if (handle->output_rbuf->head == 0) {
			_parser_close_dumpstream(handle);
			SYS_LOG_WRN("(dsp) decoder not started yet ?\n");
			handle->output_eof = 1;
		}

		if (handle->output_eof) {
			parser_do_event(handle, PARSER_EVENT_STOP_COMPLETE, NULL, 0);
		}

		return 0;
	}

	do {
		int len = stream_get_length(handle->output_stream);
		//printk("len %d output_buf_level %d space %d \n",len,handle->output_buf_level,stream_get_space(handle->output_stream));
		if (len >= handle->output_buf_level && !handle->only_parser) {
			break;
		}

		if (_parser_put_chunk(handle))
			break;

		if (_parser_get_chunk(handle, false))
			break;

        parser_count++;
        //no normal stream, sleep a moment.
        if(parser_count >= 10)
            break;
	} while (1);

	return 0;
}

#ifdef CONFIG_PARSER_SINGLE_THREAD
static void parser_thread_loop(void *p1, void *p2, void *p3)
{
	parser_srv_handle_t *handle = p1;
	int ret = 0;

	os_sem_give(&handle->thread_sem);
    handle->parser_start_time = os_uptime_get_32();

	do {
		if (handle->status == PARSER_PAUSED)
			os_sem_take(&handle->thread_sem, OS_FOREVER);

		os_mutex_lock(&handle->thread_mutex, OS_FOREVER);
        if(!handle->parser_supend) {
    		ret = parser_parse_loop(handle);
        }
		os_mutex_unlock(&handle->thread_mutex);

		if (!ret && ((os_uptime_get_32() - handle->parser_start_time) > 3000))
			os_sleep(2);
	} while (!ret && handle->status != PARSER_STOPPED);

	os_thread_priority_set(os_current_get(), -CONFIG_NUM_COOP_PRIORITIES);
	handle->thread_quited = true;
}
#endif /* #ifdef CONFIG_PARSER_SINGLE_THREAD */

static int parser_service_play(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;

	SYS_LOG_INF("--handle %p--\n", handle);

	if (!handle->output_stream)
		return -EPIPE;

	handle->status = PARSER_PLAYING;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	handle->thread_stack = media_mem_get_cache_pool(PARSER_STACK, AUDIO_STREAM_LOCAL_MUSIC);
	if (!handle->thread_stack) {
		SYS_LOG_WRN("malloc thread stack failed\n");
		return 0;
	}

	os_mutex_init(&handle->thread_mutex);
	os_sem_init(&handle->thread_sem, 0, 1);

	handle->thread_quited = false;
	handle->tid = (os_tid_t)os_thread_create(
			handle->thread_stack, media_mem_get_cache_pool_size(PARSER_STACK, AUDIO_STREAM_LOCAL_MUSIC),
			parser_thread_loop, handle, NULL, NULL,
			CONFIG_PARSER_THREAD_PRIORITY, 0, OS_NO_WAIT);
	os_thread_name_set((os_tid_t)handle->tid, "parser");

	if (os_sem_take(&handle->thread_sem, 2000))
		SYS_LOG_WRN("thread create timeout\n");
#endif

	return 0;
}

static int parser_service_stop(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;

	SYS_LOG_INF("--handle %p--\n", handle);

	handle->status = PARSER_STOPPED;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	if (handle->thread_stack) {
		os_thread_prepare_terminal((int)handle->tid);
		os_sem_give(&handle->thread_sem);
		while (!handle->thread_quited) {
			os_sleep(1);
		}
		os_thread_wait_terminal((int)handle->tid);
		handle->thread_stack = NULL;
		handle->tid = NULL;
	}
#endif

	if (!handle->input_eof && handle->output_stream) {
		/* send "EOF* chunk to codec */
		if (!_parser_get_chunk(handle, true)) {
			int try_count = 50;
			while (_parser_put_chunk(handle) && --try_count > 0) {
				os_sleep(1);
			}

			if (try_count <= 0)
				SYS_LOG_ERR("fail to put ENDFILE chunk, decoder may wait deadly\n");
		}
	}

	return 0;
}

static int parser_service_pause(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;

	SYS_LOG_INF("--handle %p--\n", handle);

	if (handle->status != PARSER_PLAYING)
		return -EINVAL;

	handle->status = PARSER_PAUSED;
	return 0;
}

static int parser_service_resume(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;

	SYS_LOG_INF("--handle %p--\n", handle);

	if (handle->status != PARSER_PAUSED)
		return -EINVAL;

	handle->status = PARSER_PLAYING;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	if (handle->thread_stack)
		os_sem_give(&handle->thread_sem);
#endif

	return 0;
}

static int parser_service_data_process(void *handle_param)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;
	int ret = 0;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	if (!handle->thread_stack) {
		ret = parser_parse_loop(handle);
	} else {
    	storage_io_block_stream_preload(handle->input_storage);
	}
#else
	ret = parser_parse_loop(handle);
#endif

	return ret;
}

static int parser_service_seek(void *handle_param, media_seek_info_t *info, seek_stage_e seek_stage)
{
	parser_srv_handle_t *handle = (parser_srv_handle_t *)handle_param;
	asparse_seek_info_t seek_info;
	int ret = -ENOSYS;

	if (!handle)
		return -EFAULT;

    switch(seek_stage) {
    case SEEK_STAGE_ONGOING:
        {
            handle->parser_supend = 1;
        	parser_do_event(handle, PARSER_EVENT_SEEK, NULL, 0);


#ifdef CONFIG_PARSER_SINGLE_THREAD
        	if (handle->thread_stack)
        		os_mutex_lock(&handle->thread_mutex, OS_FOREVER);
#endif

            if(info->whence == AP_SEEK_SET) {
                if(info->time_offset < 0) {
                    info->time_offset = 0;
                } else if(info->time_offset > handle->info.ap_info.total_time) {
                    info->time_offset = handle->info.ap_info.total_time;
                }
            }

        	seek_info.origin = info->whence;
        	seek_info.time_offset = info->time_offset;
        	seek_info.file_offset_for_time_offset = info->file_offset;
        	SYS_LOG_INF("origin=%d, time_offset=%d, file_offset=%d\n",
        			seek_info.origin, seek_info.time_offset, seek_info.file_offset_for_time_offset);

        	ret = handle->parser_cfg->ops(handle->hlib, AP_CMD_SEEK, (unsigned int)&seek_info);

#ifdef CONFIG_PARSER_SINGLE_THREAD
        	if (handle->thread_stack)
        		os_mutex_unlock(&handle->thread_mutex);
#endif

            if(info->time_offset >= handle->info.ap_info.total_time) {
                handle->input_eof = 1;
                seek_info.chunk_start_time = info->time_offset;
                ret = 0;
            }

        	if (ret) {
        		SYS_LOG_ERR("AP_CMD_SEEK failed (ret=%d)\n", ret);
        		return ret;
        	}

        	SYS_LOG_INF("chunk_start_time = %d\n", seek_info.chunk_start_time);
            if(seek_info.chunk_start_time < 0) {
                //fixme: wma seek chunk_start_time return -1
                seek_info.chunk_start_time = info->time_offset;
            }
            
        	info->chunk_time_offset = seek_info.chunk_start_time;
            handle->base_time = seek_info.chunk_start_time;
            handle->input_eof = 0;
            handle->output_eof = 0;
        }
        break;
    case SEEK_STAGE_POST:
        //drop old data
        handle->chunk->head = 0;
        //resume parser
        handle->parser_supend = 0;
        break;
    default:
        break;
    }

	return ret;
}

static int parser_service_get_breakpoint(parser_srv_handle_t *handle, media_breakpoint_info_t *info)
{
#ifdef CONFIG_PARSER_SINGLE_THREAD
	if (handle->thread_stack)
		os_mutex_lock(&handle->thread_mutex, OS_FOREVER);
#endif

	//info->time_offset = handle->info.bs_info.chunk_start_time;
	info->time_offset += handle->base_time;
	info->file_offset = handle->info.bs_info.chunk_start_offset;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	if (handle->thread_stack)
		os_mutex_unlock(&handle->thread_mutex);
#endif

    if(info->time_offset > handle->info.ap_info.total_time) {
        info->time_offset = handle->info.ap_info.total_time;
    }

    //SYS_LOG_INF("chunk_start_time=%d/%d, chunk_start_file=%d\n",
	//		handle->info.bs_info.chunk_start_time,
	//		info->time_offset,
	//		handle->info.bs_info.chunk_start_offset);
	return 0;
}

static int parser_service_get_mediainfo(parser_srv_handle_t *handle, media_info_t *info)
{
	asparse_info_t *parser_info;

	if (!handle)
		return -EFAULT;

	parser_info = &handle->info.ap_info;

	info->total_time = parser_info->total_time;
	info->avg_bitrate = parser_info->avg_bitrate;
	info->sample_rate = parser_info->sample_rate;
	info->channels = parser_info->channels;
	return 0;
}
static int parser_service_get_parameter(void *handle_param, media_param_t *param)
{
	switch (param->type) {
	case MEDIA_PARAM_MEDIAINFO:
		return parser_service_get_mediainfo(handle_param, param->pbuf);
	case MEDIA_PARAM_BREAKPOINT:
		return parser_service_get_breakpoint(handle_param, param->pbuf);
	default:
		return -EINVAL;
	}
}
