/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file media service interface
 */
#ifndef __MEDIA_SERVICE_INNER_H__
#define __MEDIA_SERVICE_INNER_H__

#include <os_common_api.h>
#include <msg_manager.h>
#include <mem_manager.h>
#include <audio_policy.h>
#include <audio_system.h>
#include <media_mem.h>
#include <media_player.h>
#include "media_service_config.h"
#include "media_asrc.h"
#include "acts_ringbuf.h"

#include <drivers/asrc.h>
#include <buffer_stream.h>

#if defined(CONFIG_SYS_LOG)
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "media"
#endif

#define MEDIA_SRV_NAME      "mediasrv"

#define MEDIA_SRV_MAX_HANDLE    (7) /*music/call, karaoke, tts, tip; dual music/call, tts, tip*/
#define PARSER_SRV_MAX_HANDLE   (1)
#define PLAYBACK_SRV_MAX_HANDLE (4) /*dual music/call, tts, tip*/
#define CAPTURE_SRV_MAX_HANDLE  (2)
#define KARAOKE_SRV_MAX_HANDLE  (1)
#define MEDIA_SRV_OPEN_TIMEOUT (1000)

typedef struct
{
	uint8_t status;
	media_srv_handle_t handle[MEDIA_SRV_MAX_HANDLE];
} media_srv_context_t;

extern media_srv_context_t media_srv_ctx;

typedef enum
{
	MEDIA_SRV_CONTROL_TYPE_PLAY,
	MEDIA_SRV_CONTROL_TYPE_PAUSE,
	MEDIA_SRV_CONTROL_TYPE_RESUME,
	MEDIA_SRV_CONTROL_TYPE_SEEK,
	MEDIA_SRV_CONTROL_TYPE_STOP,
	MEDIA_SRV_CONTROL_TYPE_CLOSE,
	MEDIA_SRV_CONTROL_TYPE_DATA_PROCESS,
	MEDIA_SRV_CONTROL_TYPE_HEAVY_DATA_PROCESS,
	MEDIA_SRV_CONTROL_TYPE_GET_PARAMETER,
	MEDIA_SRV_CONTROL_TYPE_SET_PARAMETER,
} media_srv_control_type_e;

typedef enum
{
	SEEK_STAGE_PRE,
    SEEK_STAGE_ONGOING,
    SEEK_STAGE_POST,
} seek_stage_e;

typedef struct
{
	int (*play)(void *handle);
	int (*data_process)(void *handle); /* light period task, sharing media service thread */
	int (*pause)(void *handle);
	int (*resume)(void *handle);
	int (*stop)(void *handle);
	int (*close)(void *handle);
	int (*seek)(void *handle, media_seek_info_t *info, seek_stage_e seek_stage);
	int (*get_parameter)(void *handle, media_param_t *param);
	int (*set_parameter)(void *handle, media_param_t *param);
} media_srv_control_func_t;

/* heavy task, like codec, sharing a single thread among sub-services */
typedef int (*heavy_process_func)(void *handle);


typedef int (*match_func_t)(void *handle, int pattern);

typedef void (*media_srv_callback_t)(uint32_t msg_id, void *user_data, void *param);

static inline media_srv_context_t *media_srv_get_ctx(void)
{
    return &media_srv_ctx;
}

static inline void media_srv_set_status(media_srv_handle_t *handle, int status)
{
	handle->prev_status = handle->status;
	handle->status = status;
}

static inline media_srv_control_func_t  *media_service_get_ops(void *handle)
{
	return (media_srv_control_func_t *)(*(int *)handle);
}

static inline heavy_process_func media_service_get_heavy_process_func(void *handle)
{
	return (heavy_process_func)(*((int *)handle + 1));
}

static inline media_srv_handle_t *_media_service_get_handle(struct app_msg *msg)
{
	return (media_srv_handle_t *)msg->ptr;
}

static inline media_srv_init_param_t *_media_service_get_init_param(struct app_msg *msg)
{
	return (media_srv_init_param_t *)msg->ptr;
}

static inline void _media_process_thread_lock(media_srv_handle_t *handle)
{
	os_mutex_lock(&handle->srv_process_mutex, OS_FOREVER);
}

static inline void _media_process_thread_unlock(media_srv_handle_t *handle)
{
	os_mutex_unlock(&handle->srv_process_mutex);
}

static inline void _media_service_notify_event(media_srv_handle_t *handle,
		uint32_t event, void *data, uint32_t len)
{
	if (handle->event_notify)
		handle->event_notify(event, data, len, handle->user_data);
}

void media_service_stream_notify(void *observer, int readoff, int writeoff,
		int total_size, unsigned char *buf, int num, stream_notify_type type);

static inline void _media_service_observe_stream(media_srv_handle_t *handle,
		io_stream_t stream, uint8_t notify_type)
{
	stream_set_observer(stream, handle, media_service_stream_notify, notify_type);
}

static inline void _media_service_remove_observe_stream(media_srv_handle_t *handle,
		io_stream_t stream, uint8_t notify_type)
{
	stream_unset_observer(stream, handle, media_service_stream_notify, notify_type);
}

void media_aec_realign(media_srv_handle_t *handle);

int media_subsrv_get_simple_codec_info(media_srv_handle_t *handle, int subsrv,
		uint8_t *sample_rate, uint8_t *channels);

int media_subsrv_dump_data(media_srv_handle_t *handle, int subsrv,
			media_data_dump_info_t *info);

int media_service_long_time_wait(os_sem *sem, uint32_t timeout);

int media_db_to_coef15(int db);
int media_db_to_coef30(int db);


static inline int get_debug_space(struct acts_ringbuf *debug_buf, int data_size)
{
	if (debug_buf) {
		int space = acts_ringbuf_space(debug_buf);
		if (data_size > space)
			data_size = space;
	}

	return data_size;
}

static inline void put_debug_data(struct acts_ringbuf *debug_buf, void *data, int data_size)
{
	if (debug_buf)
		acts_ringbuf_put(debug_buf, data, data_size);
}

void *media_recorder_open(media_record_info_t *info);
void media_recorder_close(void *recorder_handle);
int media_recorder_attach(void *recorder_handle, media_srv_handle_t *mediasrv_handle);
int media_recorder_detach(void *recorder_handle, media_srv_handle_t *mediasrv_handle);
int media_recorder_process(void *recorder_handle);

void *media_resample_open(uint8_t channels, uint8_t samplerate_in, uint8_t samplerate_out,
		int *samples_in, int *samples_out, uint8_t stream_type);
int media_resample_process(void *handle, uint8_t channels, void *output_buf[2],
		void *input_buf[2], int input_samples);
void media_resample_close(void *handle);

void *media_fade_open(uint8_t sample_rate, uint8_t channels, uint8_t sample_bits, uint8_t is_interweaved);
void media_fade_close(void *handle);
int media_fade_process(void *handle, void **inout_buf, int samples);
int media_fade_in_set(void *handle, int fade_time_ms);
int media_fade_out_set(void *handle, int fade_time_ms);
int media_fade_out_is_finished(void *handle);

void *media_mix_open(uint8_t sample_rate, uint8_t channels, uint8_t is_interweaved);
void media_mix_close(void *handle);
int media_mix_process(void *handle, void **inout_buf, void *mix_buf,
		      int samples);


typedef enum {
	SAMPLE_NULL   = 0,
	SAMPLE_8KHZ   = 8,
	SAMPLE_11KHZ  = 11,   /* 11.025khz */
	SAMPLE_12KHZ  = 12,
	SAMPLE_16KHZ  = 16,
	SAMPLE_22KHZ  = 22,   /* 22.05khz */
	SAMPLE_24KHZ  = 24,
	SAMPLE_32KHZ  = 32,
	SAMPLE_44KHZ  = 44,   /* 44.1khz */
	SAMPLE_48KHZ  = 48,
	SAMPLE_64KHZ  = 64,
	SAMPLE_88KHZ  = 88,   /* 88.2khz */
	SAMPLE_96KHZ  = 96,
	SAMPLE_176KHZ = 176,  /* 176.4khz */
	SAMPLE_192KHZ = 192,
} audio_sample_rate_e;

uint32_t get_sample_rate_hz(uint8_t fs_khz);
uint32_t get_sample_rate_khz(uint32_t fs_hz);
uint32_t get_sample_pairs(uint8_t sample_hz);
#endif /* __MEDIA_SERVICE_INNER_H__ */

