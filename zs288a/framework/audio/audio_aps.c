/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio stream.
*/

#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <audio_hal.h>
#include <audio_system.h>
#include <audio_track.h>
#include <media_type.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stream.h>

#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#endif

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "audio_aps"

#define AUDIO_APS_ADJUST_INTERVAL            500

static const int16_t aps_level_ppm[] = {
    -3000, -2500, -2000, -1500, -1000, -600, -400, -250, -150, -100, -70, -50, -30, -20, -10, -5,
    0, 5, 10, 20, 30, 50, 70, 100, 150, 250, 400, 600, 1000, 1500, 2000, 2500,
};

static aps_monitor_info_t aps_monitor;

aps_monitor_info_t *audio_aps_monitor_get_instance(void)
{
	return &aps_monitor;
}

void audio_aps_monitor_set_aps(struct audio_track_t *audio_track, uint8_t status, int level, int stream_length_us)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();
	uint8_t aps_mode = (handle->audiopll_mode == 1)? (APS_LEVEL_AUDIOPLL_F): (APS_LEVEL_AUDIOPLL);
    uint8_t set_aps = false;

    if (status & APS_OPR_SET) {
       handle->dest_level = level;
    }

    if (status & APS_OPR_FAST_SET) {
		handle->dest_level = level;
		handle->current_level = level;
		set_aps = true;
    }

    if (handle->current_level > handle->dest_level) {
		handle->current_level--;
		set_aps = true;
    }
    if (handle->current_level < handle->dest_level) {
		handle->current_level++;
		set_aps = true;
    }

    if (set_aps) {
		SYS_LOG_INF("level: %d, %d us\n",  handle->current_level, stream_length_us);
        if(handle->aps_set) {
            handle->aps_set(handle->aps_handle, -aps_level_ppm[handle->current_level]);
        } else if(audio_track){
    		hal_aout_channel_set_aps(audio_track->audio_handle, handle->current_level, aps_mode);
        }
    }
}

void audio_aps_monitor_normal(aps_monitor_info_t *handle, int stream_length_us, uint8_t aps_max_level, uint8_t aps_min_level, uint8_t aps_level)
{
	uint32_t mid_threshold_us = 0;
	uint32_t diff_threshold_us = 0;
	/* SYS_LOG_INF("---in stream --- %d out stream %d\n",stream_length, stream_get_length(audio_track_get_stream(handle->audio_track))); */

	if (!handle->need_aps) {
		return;
	}

	diff_threshold_us = (handle->aps_increase_water_mark - handle->aps_reduce_water_mark);
    mid_threshold_us = handle->aps_increase_water_mark - (diff_threshold_us / 2);

    switch (handle->aps_status) {
	case APS_STATUS_DEFAULT:
	    if (stream_length_us > handle->aps_increase_water_mark) {
    		SYS_LOG_DBG("inc aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_FAST_SET, aps_max_level, stream_length_us);
    		handle->aps_status = APS_STATUS_INC;
	    } else if (stream_length_us < handle->aps_reduce_water_mark) {
    		SYS_LOG_DBG("fast dec aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_FAST_SET, aps_min_level, stream_length_us);
    		handle->aps_status = APS_STATUS_DEC;
	    } else {
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_ADJUST, 0, stream_length_us);
	    }
	    break;

	case APS_STATUS_INC:
	    if (stream_length_us < handle->aps_reduce_water_mark) {
    		SYS_LOG_DBG("fast dec aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_FAST_SET, aps_min_level, stream_length_us);
    		handle->aps_status = APS_STATUS_DEC;
	    } else if (stream_length_us <= mid_threshold_us) {
    		SYS_LOG_DBG("default aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_SET, aps_level, stream_length_us);
    		handle->aps_status = APS_STATUS_DEFAULT;
	    } else {
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_ADJUST, 0, stream_length_us);
	    }
	    break;

	case APS_STATUS_DEC:
	    if (stream_length_us > handle->aps_increase_water_mark) {
    		SYS_LOG_DBG("fast inc aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_FAST_SET,  aps_max_level, stream_length_us);
    		handle->aps_status = APS_STATUS_INC;
	    } else if (stream_length_us >= mid_threshold_us) {
    		SYS_LOG_DBG("default aps\n");
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_SET, aps_level, stream_length_us);
    		handle->aps_status = APS_STATUS_DEFAULT;
	    } else {
    		audio_aps_monitor_set_aps(handle->audio_track, APS_OPR_ADJUST, 0, stream_length_us);
	    }
	    break;
    }
}
extern void audio_aps_monitor_slave(aps_monitor_info_t *handle, int stream_length_us, uint8_t aps_max_level, uint8_t aps_min_level, uint8_t slave_aps_level);
extern void audio_aps_monitor_master(aps_monitor_info_t *handle, int stream_length_us, uint8_t aps_max_level, uint8_t aps_min_level, uint8_t slave_aps_level);

/* Run interval DATA_PROCESS_PERIOD =  (4) */
void audio_aps_monitor(int pcm_time)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();
	static uint32_t s_time;
    static uint32_t s_log_time;

    if(!handle->need_aps) {
        return;
    }
    if(pcm_time > handle->pcm_time_max) {
        handle->pcm_time_max = pcm_time;
    }

	/* Adjust aps every AUDIO_APS_ADJUST_INTERVAL */
	if ((k_uptime_get_32() - s_time) < handle->duration) {
		return;
	}

	s_time = k_uptime_get_32();
    if ((s_time - s_log_time) > 5000) {
        printk("pcm_time: %d\n", handle->pcm_time_max);
        s_log_time = s_time;
	}

#ifdef CONFIG_TWS
	if (handle->role == BTSRV_TWS_NONE) {
		audio_aps_monitor_normal(handle, handle->pcm_time_max, handle->aps_max_level, handle->aps_min_level, handle->aps_default_level);
	} else if (handle->role == BTSRV_TWS_MASTER) {
		audio_aps_monitor_master(handle, handle->pcm_time_max, handle->aps_max_level, handle->aps_min_level, handle->aps_default_level);
	} else if (handle->role == BTSRV_TWS_SLAVE) {
		audio_aps_monitor_slave(handle, handle->pcm_time_max, handle->aps_max_level, handle->aps_min_level, handle->current_level);
	}
#else
	audio_aps_monitor_normal(handle, handle->pcm_time_max, handle->aps_max_level, handle->aps_min_level, handle->aps_default_level);
#endif

    handle->pcm_time_max = 0;
}

/* get audiopll type, 0-AUDIOPLL0, 1-AUDIOPLL1 */
int audio_aps_get_apll_type(void)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();

	if (handle->audio_track && handle->audio_track->audio_handle) {
		return hal_aout_channel_get_apll_type(handle->audio_track->audio_handle);
	} else {
		return -1;
	}
}

void audio_aps_set_latency(int latency_us)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();
	handle->aps_increase_water_mark = latency_us + 100;
	handle->aps_reduce_water_mark = latency_us - 100;
	SYS_LOG_INF("%d", latency_us);
}

u32_t audio_aps_get_latency(void)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();
	return handle->aps_increase_water_mark;
}

void audio_aps_monitor_init(int format, int stream_type, void *tws_observer, struct audio_track_t *audio_track, audio_aps_set_level aps_set, void *aps_handle)
{
	aps_monitor_info_t *handle = audio_aps_monitor_get_instance();

    SYS_LOG_INF("tws_observer %p audio_track %p\n", tws_observer, audio_track);

	memset(handle, 0, sizeof(aps_monitor_info_t));
	handle->audio_track = audio_track;
    handle->aps_set = aps_set;
    handle->aps_handle = aps_handle;

	handle->aps_status = APS_STATUS_DEFAULT;
	handle->aps_min_level = 9;
	handle->aps_max_level = 23;
	handle->aps_default_level = 16;
	handle->aps_increase_water_mark = audio_policy_get_increase_threshold(stream_type, format, 0);
	handle->aps_reduce_water_mark = audio_policy_get_reduce_threshold(stream_type, format, 0);
	handle->duration = AUDIO_APS_ADJUST_INTERVAL;
	handle->need_aps = 1;
    if(audio_track) {
    	handle->audiopll_mode = audio_track->audiopll_mode;
    }

	switch (stream_type) {
	case AUDIO_STREAM_MUSIC:
		if (system_check_low_latencey_mode()) {
			handle->aps_min_level = 7;
			handle->aps_max_level = 25;
			handle->duration = 6;
		} 
#ifdef CONFIG_TWS
		if (tws_observer) {
			audio_aps_monitor_tws_init(tws_observer);
			audio_track_set_waitto_start(audio_track, true);
		}
#endif
		break;

	case AUDIO_STREAM_VOICE:
		if (system_check_low_latencey_mode()) {
			handle->aps_min_level = 7;
			handle->aps_max_level = 25;
			handle->duration = 6;
		}
		break;

	case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
#ifdef CONFIG_TWS
		if (tws_observer) {
			audio_aps_monitor_tws_init(tws_observer);
			audio_track_set_waitto_start(audio_track, true);
		}
#endif
		break;

	default:
		handle->need_aps = 0;
#ifdef CONFIG_TWS
		if (tws_observer) {
			audio_aps_monitor_tws_init(tws_observer);
			audio_track_set_waitto_start(audio_track, true);
		}
#endif
		break;
	}

	handle->current_level = handle->aps_default_level;
	handle->dest_level = handle->current_level;

	if (handle->need_aps) {
        SYS_LOG_INF("aps level: %u,%u,%u, water mark: %u~%u, duration: %u, apll mode: %u\n",
            handle->aps_min_level, handle->aps_default_level, handle->aps_max_level,
            handle->aps_reduce_water_mark, handle->aps_increase_water_mark,
            handle->duration, handle->audiopll_mode);
        audio_aps_monitor_set_aps(audio_track, APS_OPR_FAST_SET, handle->aps_default_level, 0);
	}
}

void audio_aps_notify_decode_err(uint16_t err_cnt)
{
#ifdef CONFIG_TWS
	audio_aps_tws_notify_decode_err(err_cnt);
#endif
}

void audio_aps_monitor_deinit(int format, void *tws_observer, struct audio_track_t *audio_track)
{
    aps_monitor_info_t *handle = audio_aps_monitor_get_instance();

#ifdef CONFIG_TWS
	/* Be consistent with audio_aps_monitor_init */
	switch (format) {
		case ACT_TYPE:
		case MSBC_TYPE:
		case CVSD_TYPE:
			break;
		case SBC_TYPE:
		case AAC_TYPE:
		default:
			if (tws_observer) {
				audio_aps_monitor_tws_deinit(tws_observer);
			}
			break;
	}
#endif

	memset(handle, 0, sizeof(aps_monitor_info_t));
}

