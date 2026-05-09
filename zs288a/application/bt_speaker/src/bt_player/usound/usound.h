/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief usound function.
 */


#ifndef USOUND_H
#define USOUND_H


#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "usound"
#define CONFIG_LIVE_UPLOAD
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/logging/log.h>
#include <mem_manager.h>
#include <volume_manager.h>
#include <msg_manager.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <audio_record.h>
#include <zephyr/kernel.h>
#include <bt_manager.h>
#include <stream.h>
#include <hotplug_manager.h>
#include <uacv1_hal.h>
//#include <usb_audio.h>
#include <drivers/dvfs.h>
#include "app_defines.h"
#include "bt_player_private.h"


enum {
	MSG_USOUND_EVENT = MSG_APP_MESSAGE_START,
};

enum {
	MSG_USOUND_PLAY_PAUSE_RESUME = 1,
	MSG_USOUND_PLAY_VOLUP,
	MSG_USOUND_PLAY_VOLDOWN,
	MSG_USOUND_PLAY_NEXT,
	MSG_USOUND_PLAY_PREV,
};

enum {
	MSG_USOUND_STREAM_START = 1,
	MSG_USOUND_STREAM_STOP,
};

enum USOUND_PLAY_STATUS {
	USOUND_STATUS_NULL = 0x0000,
	USOUND_STATUS_PLAYING = 0x0001,
	USOUND_STATUS_PAUSED = 0x0002,
};

enum USOUND_VOLUME_REQ_TYPE {
	USOUND_VOLUME_NONE = 0x0000,
	USOUND_VOLUME_DEC = 0x0001,
	USOUND_VOLUME_INC = 0x0002,
};

#define USOUND_STATUS_ALL  (USOUND_STATUS_PLAYING | USOUND_STATUS_PAUSED)

typedef struct usound_context {
	media_player_t *player;
	struct thread_timer monitor_timer;
	struct thread_timer broadcast_switch_timer;
	u8_t playing : 1;
	u8_t rec_play_pause : 1;
	u8_t need_resume_play : 1;
	u8_t media_opened : 1;
	u8_t volume_req_type : 2;		//?
	short volume_req_level : 8;
	short current_volume_level : 8;
	io_stream_t download_stream;		//speaker_stream --- download_stream
	io_stream_t upload_stream;		//mic_record_stream --- usb_hid_hal.c usb_upload_stream
	struct audio_record_t *audio_record;
	u8_t sample_bits;
}usound_context_t;


usound_context_t *usound_get_context(void);

int usound_download_start_play(void);
void usound_download_stop_play(void);
int usound_upload_start_play(u8_t sample_bits);
void usound_upload_stop_play(void);

u32_t usound_get_audio_stream_type(char *app_name);
void usound_event_proc(struct app_msg *msg);
void usound_media_event_proc(struct app_msg *msg);
void usound_bt_event_proc(struct app_msg *msg);

#endif  /* _USOUND_APP_H */

