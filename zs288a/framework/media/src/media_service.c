/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file media service interface
 */

#include <zephyr/init.h>
#include <string.h>
#include <srv_manager.h>
#include "media_service_inner.h"
#include "media_service.h"
#include "parser_service.h"
#include "playback_service.h"
#include "capture_service.h"
#include "karaoke_service.h"
#include "sdfs.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "media"
#endif

#define DATA_PROCESS_PERIOD 2

#define SRV_THREAD_STACK_SIZE (1536)

media_srv_context_t media_srv_ctx;

static media_srv_handle_t * _media_service_handle_find(media_srv_context_t *ctx,
												match_func_t match_func, int pattern)
{
	int i;
	media_srv_handle_t *handle = NULL;

	if (match_func == NULL || pattern == 0) return handle;

	for (i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
		if (match_func((void *) (&ctx->handle[i]), pattern)) {
			handle = &ctx->handle[i];
		}
	}

	return handle;
}

static int _media_match_handle_unused(media_srv_handle_t *handle, int pattern)
{
	return ((handle->flag & pattern) == 0);
}

static int _media_sub_service_control(void *handle, int ctrl_type, void *param)
{
	int result = -EINVAL;
	media_srv_control_func_t *ops = media_service_get_ops(handle);

	if (!ops) {
		return -EINVAL;
	}

	switch(ctrl_type){
		case MEDIA_SRV_CONTROL_TYPE_PLAY:
			if (ops->play) {
				result = ops->play(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_PAUSE:
			if (ops->pause) {
				result = ops->pause(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_RESUME:
			if (ops->resume) {
				result = ops->resume(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_SEEK:
			if (ops->seek) {
				//result = ops->seek(handle, (media_seek_info_t *)param);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_STOP:
			if (ops->stop) {
				result = ops->stop(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_CLOSE:
			if (ops->close) {
				result = ops->close(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_DATA_PROCESS:
			if (ops->data_process) {
				result = ops->data_process(handle);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_GET_PARAMETER:
			if (ops->get_parameter) {
				result = ops->get_parameter(handle, param);
			}
			break;
		case MEDIA_SRV_CONTROL_TYPE_SET_PARAMETER:
			if (ops->set_parameter) {
				result = ops->set_parameter(handle, param);
			}
			break;
		default:
			return -EINVAL;
	}

	return result;
}

static int _media_service_control(media_srv_handle_t *handle, int ctrl_type, void *param)
{
	int result = -EINVAL;
	int res, i;

	for (i = 0; i < ARRAY_SIZE(handle->subsrv_handles); i++) {
		if (!handle->subsrv_handles[i])
			continue;

		res = _media_sub_service_control(handle->subsrv_handles[i], ctrl_type, param);
		if (res) {
			SYS_LOG_DBG("subsrv %d ctrl_type %d failed (res=%d)", i, ctrl_type, res);
		} else {
			result = 0;
		}
	}

	return result;
}

static int _media_service_control_for_get_ops(media_srv_handle_t *handle, int ctrl_type, void *param)
{
	int result = -EINVAL;
	int i;

	for (i = 0; i < ARRAY_SIZE(handle->subsrv_handles); i++) {
		if (!handle->subsrv_handles[i])
			continue;

		result = _media_sub_service_control(handle->subsrv_handles[i], ctrl_type, param);
		if (!result)
			break;
	}

	return result;
}

static void _media_service_data_process(struct thread_timer *ttimer, void *expiry_fn_arg)
{
    media_srv_handle_t *handle = (media_srv_handle_t *)expiry_fn_arg;

	if (_media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_DATA_PROCESS, NULL)) {
		media_srv_set_status(handle, MEDIA_SRV_STATUS_FINISHED);
	}
}

static int _check_need_heavy_loop(media_srv_handle_t *handle)
{
    int i;

    for (i = 0; i < ARRAY_SIZE(handle->subsrv_handles); i++) {
		if (!handle->subsrv_handles[i])
			continue;

		if (media_service_get_heavy_process_func(handle->subsrv_handles[i]))
			return 1;
	}

    return 0;
}

int media_service_long_time_wait(os_sem *sem, uint32_t timeout)
{
    media_srv_context_t *ctx = media_srv_get_ctx();
    media_srv_handle_t *handle;
    uint32_t time_start = os_uptime_get_32();

    while((os_uptime_get_32() - time_start) < timeout) {
#ifdef CONFIG_THREAD_TIMER
        for (int i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
            handle = &ctx->handle[i];
    		if (_media_match_handle_unused(handle, MEDIA_SRV_DEVICE_USED_FLAG)) {
                continue;
    		}
            if(handle->status != MEDIA_SRV_STATUS_PLAY) {
                continue;
            }
			_media_service_data_process(NULL, handle);
    	}
#endif

        if(sem) {
            if (os_sem_take(sem, 2) == 0) {
        		return 0;
        	}
        } else {
            os_sleep(2);
        }
    }

    return -1;
}

static int _media_service_init(media_srv_handle_t *handle, media_srv_init_param_t *srv_param)
{
	media_init_param_t *param = srv_param->user_param;

	memset(handle, 0, sizeof(media_srv_handle_t));

	handle->event_notify = param->event_notify_handle;
	handle->user_data = param->user_data;
	handle->stream_type = param->stream_type;

	if (audio_policy_get_record_channel_support_aec(param->stream_type) && param->playback) {
		int buf_size = media_mem_get_cache_pool_size(AEC_REFBUF0, param->stream_type);
		if (param->playback->format == CVSD_TYPE) /* CVSD_TYPE requires half of MSBC_TYPE */
			buf_size /= 2;

		/* 256 samples per frame in most cases */
		handle->refbuf = acts_ringbuf_init_ext(
			media_mem_get_cache_pool(AEC_REFBUF0, param->stream_type), buf_size);
		if (!handle->refbuf) {
			return -ENOMEM;
		}
	}

	os_mutex_init(&handle->srv_process_mutex);
	os_sem_init(&handle->srv_process_sem, 0, 1);

#ifdef CONFIG_PARSER_SERVICE
	if (param->type & MEDIA_SRV_TYPE_PARSER) {
		handle->subsrv_handles[MEDIA_PARSER] = parser_service_open(srv_param);
		if (!handle->subsrv_handles[MEDIA_PARSER]) {
			SYS_LOG_ERR("parser_service_open failed");
			goto err_exit;
		}
	}
#endif

#ifdef CONFIG_PLAYBACK_SERVICE
	if (param->type & MEDIA_SRV_TYPE_PLAYBACK) {
		handle->subsrv_handles[MEDIA_PLAYBACK] = playback_service_open(srv_param);
		if (!handle->subsrv_handles[MEDIA_PLAYBACK]) {
			SYS_LOG_ERR("playback_service_open failed");
			goto err_exit;
		}
	}
#endif

#ifdef CONFIG_CAPTURE_SERVICE
	if (param->type & MEDIA_SRV_TYPE_CAPTURE) {
		handle->subsrv_handles[MEDIA_CAPTURE] = capture_service_open(srv_param);
		if (!handle->subsrv_handles[MEDIA_CAPTURE]) {
			SYS_LOG_ERR("capture_service_open failed");
			goto err_exit;
		}
	}
#endif

#ifdef CONFIG_KARAOKE_SERVICE
	if (param->type & MEDIA_SRV_TYPE_KARAOKE) {
		handle->subsrv_handles[MEDIA_KARAOKE] = karaoke_service_open(srv_param);
		if (!handle->subsrv_handles[MEDIA_KARAOKE]) {
			SYS_LOG_ERR("karaoke_service_open failed");
			goto err_exit;
		}
	}
#endif

    if(_check_need_heavy_loop(handle)) {
        handle->srv_thread_stack_size = media_mem_get_cache_pool_size(
            CODEC_STACK, param->stream_type);
        if (handle->srv_thread_stack_size > 0) {
            handle->srv_thread_stack = media_mem_get_cache_pool(
            CODEC_STACK, param->stream_type);
        } else {
            handle->srv_thread_stack_size = SRV_THREAD_STACK_SIZE;
            handle->srv_thread_stack = media_mem_malloc(SRV_THREAD_STACK_SIZE, MCU_MEMORY);
            if (!handle->srv_thread_stack) {
                SYS_LOG_ERR("srv_thread_stack malloc failed");
                goto err_exit;
            }

            handle->srv_thread_stack_allocated = 1;
        }
    }

	handle->type = param->type;

#ifdef CONFIG_THREAD_TIMER
	thread_timer_init(&handle->srv_data_process_timer, _media_service_data_process, handle);
#endif
	MEDIA_SRV_SET_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);

	media_srv_set_status(handle, MEDIA_SRV_STATUS_READY);

	return 0;
err_exit:
	if (handle->srv_thread_stack_allocated)
		media_mem_free(handle->srv_thread_stack);

	if (handle->refbuf)
		acts_ringbuf_destroy_ext(handle->refbuf);

	_media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_CLOSE, NULL);
	return -ENOMEM;
}

/** public interface for media service */
void *media_service_open(struct app_msg *msg)
{
	media_srv_handle_t *handle = NULL;
	media_srv_init_param_t *srv_param = _media_service_get_init_param(msg);
	media_srv_context_t *ctx = media_srv_get_ctx();

	handle = _media_service_handle_find(ctx,
					(match_func_t) _media_match_handle_unused,
					MEDIA_SRV_DEVICE_USED_FLAG);
	if (!handle) {
		SYS_LOG_ERR("too many opened handles (> %d)", MEDIA_SRV_MAX_HANDLE);
		return NULL;
	}

	/* sub-services initialization may require media service handle */
	srv_param->mediasrv_handle = handle;

	if (_media_service_init(handle, srv_param)) {
		SYS_LOG_ERR("media service open failed ");
		srv_param->mediasrv_handle = NULL;
		return NULL;
	}
	return handle;
}

static void _media_service_thread_loop(void *p1, void *p2, void *p3)
{
	media_srv_handle_t *handle = p1;
	heavy_process_func heavy_process;

	SYS_LOG_INF("enter! prio:%x", (uint32_t)os_thread_priority_get(os_current_get()));

	while (!handle->srv_thread_terminal) {
		int run_count = 0;
		int i;

		for (i = 0; i < ARRAY_SIZE(handle->subsrv_handles); i++) {
			if (!handle->subsrv_handles[i])
				continue;

			heavy_process = media_service_get_heavy_process_func(handle->subsrv_handles[i]);
			if (heavy_process)
				run_count += heavy_process(handle->subsrv_handles[i]) ? 0 : 1;
		}

		if (run_count == 0) {
			os_sem_reset(&handle->srv_process_sem);
			os_sem_take(&handle->srv_process_sem, 2);
		}

		os_sleep(1);
	}

	/**make sure sub stread exit first*/
	os_thread_priority_set(os_current_get(), -1);
	handle->srv_thread_terminaled = 1;
	SYS_LOG_INF("exit!");
}

void media_service_stream_notify(void *observer, int readoff, int writeoff,
		int total_size, unsigned char *buf, int num, stream_notify_type type)
{
	media_srv_handle_t *handle = observer;

	os_sem_give(&handle->srv_process_sem);
}

int media_service_play(struct app_msg *msg)
{
	media_srv_handle_t *handle = _media_service_get_handle(msg);
	int ret = 0;

	if ((handle->status != MEDIA_SRV_STATUS_READY) && (handle->status != MEDIA_SRV_STATUS_STOP))
		goto exit;

	if(!_media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_PLAY, NULL)) {
		media_srv_set_status(handle, MEDIA_SRV_STATUS_PLAY);
#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&handle->srv_data_process_timer, 0, DATA_PROCESS_PERIOD);
#endif
	}

    if(handle->srv_thread_stack) {
        handle->srv_thread_terminal = 0;
        handle->srv_thread_terminaled = 0;
        handle->srv_thread = (os_tid_t)
			os_thread_create(handle->srv_thread_stack, handle->srv_thread_stack_size,
					_media_service_thread_loop, handle, NULL, NULL,
					CONFIG_DECODE_THREAD_PRIORITY, 0, 0);

		os_thread_name_set(handle->srv_thread, "decoder");
    }
exit:
	return ret;
}

int media_service_data_process(struct app_msg *msg)
{
	int ret = 0;
	media_srv_handle_t *handle = _media_service_get_handle(msg);

	if (handle->status != MEDIA_SRV_STATUS_PLAY) {
		goto exit;
	}

	/**if return no zero, means finised or decode error */
	if (_media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_DATA_PROCESS, NULL)) {
		media_srv_set_status(handle, MEDIA_SRV_STATUS_FINISHED);
	}

exit:
	return ret;
}

int media_service_pause(struct app_msg *msg)
{
	int ret = 0;
	media_srv_handle_t *handle = _media_service_get_handle(msg);

	if (handle->status != MEDIA_SRV_STATUS_PLAY)
		return -EINVAL;

	ret = _media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_PAUSE, NULL);
	if(!ret) {
		media_srv_set_status(handle, MEDIA_SRV_STATUS_PAUSE);
#ifdef CONFIG_THREAD_TIMER
		thread_timer_stop(&handle->srv_data_process_timer);
#endif
	}

	return ret;
}

int media_service_resume(struct app_msg *msg)
{
	int ret = 0;
	media_srv_handle_t *handle = _media_service_get_handle(msg);

	if (handle->status != MEDIA_SRV_STATUS_PAUSE)
		return -EINVAL;

	ret = _media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_RESUME, NULL);
	if (!ret) {
		media_srv_set_status(handle, MEDIA_SRV_STATUS_PLAY);
	#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&handle->srv_data_process_timer, 0, DATA_PROCESS_PERIOD);
	#endif
	}

	return ret;
}

int media_service_seek(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;
	media_srv_handle_t *handle = srv_param->handle;
    media_seek_info_t *info = (media_seek_info_t *)srv_param->param.pbuf;
    int (*parser_seek)(void *handle, media_seek_info_t *info, seek_stage_e seek_stage);
    int (*player_seek)(void *handle, media_seek_info_t *info, seek_stage_e seek_stage);
    int ret = 0;

	if (handle->status == MEDIA_SRV_STATUS_STOP) {
		return -EINVAL;
	}
    if(!handle->subsrv_handles[MEDIA_PLAYBACK] || !handle->subsrv_handles[MEDIA_PARSER]) {
        return -EINVAL;
    }
/*
pre:
  audio track fadeout and stop，player sync pause

cur:
  parser seek and pause，
  player clear cache：dsp clear input/decoder/output buffer、clear decoder cache

post:
  parser resume
*/
    parser_seek = media_service_get_ops(handle->subsrv_handles[MEDIA_PARSER])->seek;
    player_seek = media_service_get_ops(handle->subsrv_handles[MEDIA_PLAYBACK])->seek;
    if(!parser_seek || !player_seek) {
        return -EINVAL;
    }

    ret |= parser_seek(handle->subsrv_handles[MEDIA_PARSER], info, SEEK_STAGE_PRE);
    ret |= player_seek(handle->subsrv_handles[MEDIA_PLAYBACK], info, SEEK_STAGE_PRE);

    ret |= parser_seek(handle->subsrv_handles[MEDIA_PARSER], info, SEEK_STAGE_ONGOING);
    ret |= player_seek(handle->subsrv_handles[MEDIA_PLAYBACK], info, SEEK_STAGE_ONGOING);

    ret |= parser_seek(handle->subsrv_handles[MEDIA_PARSER], info, SEEK_STAGE_POST);
    ret |= player_seek(handle->subsrv_handles[MEDIA_PLAYBACK], info, SEEK_STAGE_POST);

	return ret;
}

int media_service_stop(struct app_msg *msg)
{
	int ret = 0;
	media_srv_handle_t *handle = _media_service_get_handle(msg);

    if(handle->status == MEDIA_SRV_STATUS_STOP) {
        return 0;
    }

#ifdef CONFIG_THREAD_TIMER
	thread_timer_stop(&handle->srv_data_process_timer);
#endif

	ret = _media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_STOP, NULL);

	if (handle->srv_thread) {
		handle->srv_thread_terminal = 1;
		os_thread_prepare_terminal((int)handle->srv_thread);
		os_sem_give(&handle->srv_process_sem);

		while (!handle->srv_thread_terminaled)
			os_sleep(1);
		os_thread_wait_terminal((int)handle->srv_thread);
		handle->srv_thread = NULL;
	}

	media_srv_set_status(handle, MEDIA_SRV_STATUS_STOP);

	return ret;
}

int media_service_close(struct app_msg *msg)
{
	int ret = 0;
	media_srv_handle_t *handle = _media_service_get_handle(msg);

	__ASSERT(handle->flag == MEDIA_SRV_DEVICE_USED_FLAG, "handle flag error %d\n", handle->flag);

	ret = _media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_CLOSE, NULL);

	memset(handle->subsrv_handles, 0, sizeof(handle->subsrv_handles));

	if (handle->srv_thread_stack_allocated)
		media_mem_free(handle->srv_thread_stack);

	if (handle->refbuf)
		acts_ringbuf_destroy_ext(handle->refbuf);

	MEDIA_SRV_CLEAR_USED_FLAG(handle, MEDIA_SRV_DEVICE_USED_FLAG);

	return ret;
}

int media_service_get_parameter(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;
	media_srv_handle_t *handle = srv_param->handle;
	int ret = 0;

	if (!handle)
		return -EFAULT;

	ret = _media_service_control_for_get_ops(handle,
			MEDIA_SRV_CONTROL_TYPE_GET_PARAMETER, &srv_param->param);

	/* FIXME: this is synchronized message */
	if (msg->sync_sem) {
		srv_param->result = ret;
	} else {
		media_mem_free(srv_param);
	}

	return ret;
}

int media_service_set_parameter(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;
	media_srv_handle_t *handle = srv_param->handle;
	int ret = 0;

	if (!handle)
		return -EFAULT;

	_media_service_control(handle, MEDIA_SRV_CONTROL_TYPE_SET_PARAMETER, &srv_param->param);

	/* FIXME: this is synchronized message */
	if (msg->sync_sem) {
		srv_param->result = ret;
	} else {
		media_mem_free(srv_param);
	}

	return ret;
}

int media_service_get_global_parameter(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;

	/* FIXME: this is synchronized message */
	if (msg->sync_sem) {
		srv_param->result = -EINVAL;
	} else {
		media_mem_free(srv_param);
	}

	return -EINVAL;
}

int media_service_set_global_parameter(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;
	media_param_t *param = &srv_param->param;
	int ret = -EINVAL;

	switch (param->type) {
    case MEDIA_PARAM_UPDATE_VOLUME:
    	{
            int stream_type = (int)param->pbuf;
            media_srv_context_t *ctx = media_srv_get_ctx();

            for (int i = 0; i < ARRAY_SIZE(ctx->handle); i++) {
        		if (ctx->handle[i].flag
                    && ((ctx->handle[i].stream_type == stream_type) || (AUDIO_STREAM_DEFAULT == stream_type))) {
                    _media_service_control(&ctx->handle[i], MEDIA_SRV_CONTROL_TYPE_SET_PARAMETER, &srv_param->param);
        		}
        	}
        }
        break;
	default:
		break;
	}

	/* FIXME: this is synchronized message */
	if (msg->sync_sem) {
		srv_param->result = ret;
	} else {
		media_mem_free(srv_param);
	}

	return ret;
}

int media_subsrv_dump_data(media_srv_handle_t *handle, int subsrv,
		media_data_dump_info_t *info)
{
	if (!handle || !handle->subsrv_handles[subsrv])
		return -EINVAL;

	switch (subsrv) {
#ifdef CONFIG_PLAYBACK_SERVICE
	case MEDIA_PLAYBACK:
		return playback_service_dump_data(
				handle->subsrv_handles[MEDIA_PLAYBACK], info);
#endif

#ifdef CONFIG_CAPTURE_SERVICE
	case MEDIA_CAPTURE:
		return capture_service_dump_data(
				handle->subsrv_handles[MEDIA_CAPTURE], info);
#endif

#ifdef CONFIG_KARAOKE_SERVICE
	case MEDIA_KARAOKE:
		return karaoke_service_dump_data(
				handle->subsrv_handles[MEDIA_KARAOKE], info);
#endif
	default:
		return -EINVAL;
	}
}

int media_service_dump_data(struct app_msg *msg)
{
	media_srv_param_t *srv_param = msg->ptr;
	media_srv_handle_t *handle = srv_param->handle;

	if (!handle)
		return -EFAULT;

	media_subsrv_dump_data(handle, MEDIA_PLAYBACK, srv_param->param.pbuf);
	media_subsrv_dump_data(handle, MEDIA_CAPTURE, srv_param->param.pbuf);
    media_subsrv_dump_data(handle, MEDIA_KARAOKE, srv_param->param.pbuf);
	return 0;
}

int media_subsrv_get_simple_codec_info(media_srv_handle_t *handle, int subsrv,
		uint8_t *sample_rate, uint8_t *channels)
{
	if (!handle || !handle->subsrv_handles[subsrv])
		return -EINVAL;

	switch (subsrv) {
	case MEDIA_PLAYBACK:
		return playback_get_simple_decode_info(
				handle->subsrv_handles[MEDIA_PLAYBACK], sample_rate, channels);
	case MEDIA_CAPTURE:
		return capture_get_simple_encode_info(
				handle->subsrv_handles[MEDIA_CAPTURE], sample_rate, channels);
	default:
		return -EINVAL;
	}
}

void media_aec_realign(media_srv_handle_t *handle)
{
#ifdef CONFIG_CAPTURE_SERVICE
	if (handle->subsrv_handles[MEDIA_CAPTURE])
		capture_aec_realign(handle->subsrv_handles[MEDIA_CAPTURE]);
#endif
}

void media_service_main_loop(void *parama1, void *parama2, void *parama3)
{
	struct app_msg msg = {0};
	bool terminaltion = false;
	int result = 0;

	SYS_LOG_INF("ok");
    media_asrc_init();

	while (!terminaltion) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			switch (msg.type) {
			case MSG_EXIT_APP:
				break;
			case MSG_INIT_APP:
				memset(&media_srv_ctx, 0, sizeof(media_srv_context_t));
				break;
			case MSG_MEDIA_SRV_OPEN:
				result = (int)media_service_open(&msg);
				break;
			case MSG_MEDIA_SRV_CLOSE:
				result = media_service_close(&msg);
				break;
			case MSG_MEDIA_SRV_PLAY:
				result = media_service_play(&msg);
				break;
			case MSG_MEDIA_SRV_STOP:
				result = media_service_stop(&msg);
				break;
			case MSG_MEDIA_SRV_PAUSE:
				result = media_service_pause(&msg);
				break;
			case MSG_MEDIA_SRV_RESUME:
				result = media_service_resume(&msg);
				break;
			case MSG_MEDIA_SRV_SEEK:
				result = media_service_seek(&msg);
				break;
			case MSG_MEDIA_SRV_DATA_PROCESS:
				result = media_service_data_process(&msg);
				break;
			case MSG_MEDIA_SRV_DUMP_DATA:
				result = media_service_dump_data(&msg);
				break;
			case MSG_MEDIA_SRV_GET_PARAMETER:
				result = media_service_get_parameter(&msg);
				break;
			case MSG_MEDIA_SRV_SET_PARAMETER:
				result = media_service_set_parameter(&msg);
				break;
			case MSG_MEDIA_SRV_GET_GLOBAL_PARAMETER:
				result = media_service_get_global_parameter(&msg);
				break;
			case MSG_MEDIA_SRV_SET_GLOBAL_PARAMETER:
				result = media_service_set_global_parameter(&msg);
				break;
			default:
				break;
			}
			if (msg.callback) {
				msg.callback(&msg, result, NULL);
			}
		}
	}
}

int media_service_init(void)
{
	if (!srv_manager_check_service_is_actived(MEDIA_SERVICE_NAME)) {
		if (!srv_manager_active_service(MEDIA_SERVICE_NAME))
			SYS_LOG_ERR("failed\n");
		else
			SYS_LOG_INF("successed\n");
	}

	return 0;
}

