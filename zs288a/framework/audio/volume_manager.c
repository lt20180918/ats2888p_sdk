/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file volume manager interface
 */

#include <os_common_api.h>
#include <app_manager.h>
#include <msg_manager.h>
#ifdef CONFIG_UI_MANAGER
#include <ui_manager.h>
#endif
#include "audio_system.h"
#ifdef CONFIG_MEDIA_PLAYER
#include <media_player.h>
#endif
#ifdef CONFIG_ESD_MANAGER
#include <esd_manager.h>
#endif
#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#endif

int system_volume_get(int stream_type)
{
	return audio_system_get_stream_volume(stream_type);
}

static void _system_volume_set_notify(uint32_t volume, bool is_limited)
{
	struct app_msg new_msg = { 0 };

	new_msg.type = MSG_VOLUME_CHANGED_EVENT;
	new_msg.cmd = is_limited;
	new_msg.value = volume;

	send_async_msg("main", &new_msg);
}

int system_volume_set(int stream_type, int volume, bool display)
{
	int ret = 0;
	bool is_limited = false;
	static uint32_t volume_timestampe = 0;
	int old_volume = audio_system_get_stream_volume(stream_type);

	ret = audio_system_set_stream_volume(stream_type, volume);
	if (display) {
		if (ret == MAX_VOLUME_VALUE) {
			if ((uint32_t)(k_cycle_get_32() - volume_timestampe) / (sys_clock_hw_cycles_per_sec() / 1000000)> 500000) {
				//sys_event_notify(SYS_EVENT_MAX_VOLUME);
				
				volume_timestampe = k_cycle_get_32();
			}
			is_limited = true;
		} else if (ret == MIN_VOLUME_VALUE) {
			if ((uint32_t)(k_cycle_get_32() - volume_timestampe) / (sys_clock_hw_cycles_per_sec() / 1000000) > 500000) {
				//sys_event_notify(SYS_EVENT_MIN_VOLUME);

				volume_timestampe = k_cycle_get_32();
			}
			is_limited = true;
		}
	}
	if (old_volume == audio_system_get_stream_volume(stream_type)) {
		is_limited = true;
		ret = old_volume;
		goto exit;
	}

	ret = volume;

#ifdef CONFIG_ESD_MANAGER
	{
		uint16_t volume_info = ((stream_type & 0xff) << 8) | (volume & 0xff);
		esd_manager_save_scene(TAG_VOLUME, (uint8_t *)&volume_info, 2);
	}
#endif

#ifdef CONFIG_MEDIA_PLAYER
	if (stream_type == AUDIO_STREAM_MIC_IN
        || stream_type == AUDIO_STREAM_GUITAR
        || stream_type == AUDIO_STREAM_SYSTEM
        || stream_type == AUDIO_STREAM_MONITOR
        || stream_type == AUDIO_STREAM_LINEOUT
        || ((stream_type >= AUDIO_STREAM_MIC_LOW_FREQ) && (stream_type <= AUDIO_STREAM_MUSIC_HIGH_FREQ))) {
		stream_type = AUDIO_STREAM_KARAOKE;
	}
	media_player_update_volume(stream_type);
#endif

	SYS_LOG_INF("old_volume %d new_volume %d\n", old_volume, volume);
exit:

	if (display) {
		_system_volume_set_notify(ret, is_limited);
	}
	return ret;
}

int system_volume_down(int stream_type, int decrement)
{
	return system_volume_set(stream_type,
				system_volume_get(stream_type) - decrement, true);
}

int system_volume_up(int stream_type, int increment)
{
	return system_volume_set(stream_type,
				system_volume_get(stream_type) + increment, true);
}

int system_volume_update(int stream_type, int volume)
{
	int ret = 0;
	int old_volume = audio_system_get_stream_volume(stream_type);

	ret = audio_system_set_stream_volume(stream_type, volume);

	ret = volume;

#ifdef CONFIG_MEDIA_PLAYER
	media_player_update_volume(stream_type);
#endif

	SYS_LOG_INF("update val--old_volume %d new_volume %d\n", old_volume, volume);

	return ret;
}
