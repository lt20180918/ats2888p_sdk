/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager event notify.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"
#include "bt_manager_internal.h"

static int bt_manager_event_callback(uint8_t event, uint8_t* extra_data, uint32_t extra_data_size)
{
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	int ret = 0;

	if (BT_TWS_RAW_DATA != event && BT_MEDIA_UPDATE_PLAY_POS != event){
		SYS_LOG_INF("event: %s",bt_manager_event_evt2str(event));
	}

	if (bt_manager->event_callback){
		ret = bt_manager->event_callback(event, extra_data, extra_data_size);
	}
	return ret;
}


int bt_manager_event_notify(int event_id, void *event_data, int event_data_size)
{
	return bt_manager_event_callback(event_id, event_data, event_data_size);
}


int bt_manager_aal_get_max_volume(bt_audio_stream_e source)
{
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	if (source == BT_AUDIO_STREAM_BR_CALL){
		return syscfg->btcall_max_vol;
	}
	if (source == BT_AUDIO_STREAM_BR_MUSIC){
		return syscfg->btmusic_max_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_CALL){
		return syscfg->leaudio_max_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_MUSIC){
		return syscfg->leaudio_max_vol;
	}
    return 16;
}


int bt_manager_aal_get_min_volume(bt_audio_stream_e source)
{
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	if (source == BT_AUDIO_STREAM_BR_CALL){
		return syscfg->btcall_min_vol;
	}
	if (source == BT_AUDIO_STREAM_BR_MUSIC){
		return syscfg->btmusic_min_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_CALL){
		return syscfg->leaudio_min_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_MUSIC){
		return syscfg->leaudio_min_vol;
	}

    return 0;
}


int bt_manager_aal_get_volume(bt_audio_stream_e source)
{
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	if (source == BT_AUDIO_STREAM_BR_CALL){
		return syscfg->btcall_vol;
	}
	if (source == BT_AUDIO_STREAM_BR_MUSIC){
		return syscfg->btmusic_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_CALL){
		return syscfg->leaudio_vol;
	}
	if (source == BT_AUDIO_STREAM_LE_MUSIC){
		return syscfg->leaudio_vol;
	}

    return 8;
}

int bt_manager_update_system_volume(bt_audio_stream_e source, uint8_t volume)
{
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	if (source == BT_AUDIO_STREAM_BR_CALL){
		syscfg->btcall_vol = volume;
	}
	if (source == BT_AUDIO_STREAM_BR_MUSIC){
		syscfg->btmusic_vol = volume;
	}
	if (source == BT_AUDIO_STREAM_LE_CALL){
		syscfg->leaudio_vol = volume;
	}
	if (source == BT_AUDIO_STREAM_LE_MUSIC){
		syscfg->leaudio_vol = volume;
	}

    return 0;
}



int bt_manager_aal_set_volume(uint16_t handle, uint8_t from_phone, bt_audio_stream_e source, int volume)
{
	struct bt_manager_volume_report report;
	report.handle = handle;
	report.from_phone = from_phone;
	report.stream_source = source;
	report.volume = volume;

	return bt_manager_event_notify(BT_VOLUME_VALUE, &report, sizeof(report));
}


int bt_manager_aal_get_battery_capacity(void)
{
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();
    return syscfg->battery_capacity;
}

int bt_manager_aal_set_time(struct bt_manager_rtc_report *tm)
{
	return bt_manager_event_notify(BT_RTC_TIME_UPDATE, tm, sizeof(struct bt_manager_rtc_report));
}


int bt_manager_aal_request_high_preformance(void)
{
	return 0;;
}


int bt_manager_aal_release_high_preformance(void)
{
	return 0;
}




