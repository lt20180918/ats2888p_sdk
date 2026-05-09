/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt music
 */

#ifndef _BT_MUSIC_APP_H_
#define _BT_MUSIC_APP_H_

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "btmusic"
#include <zephyr/logging/log.h>
#endif

#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <stream.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <volume_manager.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <bt_player_private.h>


typedef struct btmusic_app {
	media_player_t *player;
	struct thread_timer monitor_timer;
	struct thread_timer play_timer;
	uint8_t playing:1;
	uint8_t need_resume_play:1;
	uint8_t media_opened:1;
	uint8_t media_ctrl_connected:1;
    uint8_t app_exiting : 1;
	io_stream_t sink_stream;
#ifdef CONFIG_DMA_APP
	io_stream_t upload_stream;
#endif

	/* Audio Sink: BT -> sink_stream -> playback_stream */
	struct bt_audio_chan sink_chan;
#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	uint8_t set_dvfs_level;
#endif

#ifdef CONFIG_TOOL
	struct thread_timer sys_cmd_process_timer;
#endif
	struct thread_timer broadcast_switch_timer;
}btmusic_app_t;

enum {
	/* bt play key message */
	MSG_BT_PLAY_PAUSE_RESUME = MSG_APP_MESSAGE_START,

	MSG_BT_PLAY_NEXT,

	MSG_BT_PLAY_PREVIOUS,

	MSG_BT_PLAY_VOLUP,

	MSG_BT_PLAY_VOLDOWN,

	MSG_BT_PLAY_SEEKFW_START,

	MSG_BT_PLAY_SEEKBW_START,

	MSG_BT_PLAY_SEEKFW_STOP,

	MSG_BT_PLAY_SEEKBW_STOP,

	MSG_ENTER_BROADCAST_BR,

};


btmusic_app_t *btmusic_get_app(void);

int bt_music_handle_start(struct bt_audio_report *rep);
int bt_music_start_play(void);
int bt_music_stop_play(void);
int bt_music_handle_stop(struct bt_audio_report *rep);
int bt_music_handle_release(struct bt_audio_report *rep);
int bt_music_handle_disable(struct bt_audio_report *rep);

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
int bt_music_a2dp_get_freqpoint_energy(media_freqpoint_energy_info_t * info);
#endif

void btmusic_bt_event_proc(struct app_msg *msg);
void btmusic_media_event_proc(struct app_msg *msg);

void bt_music_delay_resume(struct thread_timer *ttimer, void *expiry_fn_arg);

int btmusic_set_volume(int volume, bool set_to_bt);
int btmusic_handle_volume(bool up);



#endif				/* _BT_MUSIC_APP_H */
