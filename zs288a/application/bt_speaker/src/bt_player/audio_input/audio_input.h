/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio input app
 */

#ifndef _AUDIO_INPUT_APP_H
#define _AUDIO_INPUT_APP_H


#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "audio_input"
#ifdef SYS_LOG_LEVEL
#undef SYS_LOG_LEVEL
#endif

#include <mem_manager.h>
#include <app_manager.h>
#include <srv_manager.h>
#include <volume_manager.h>
#include <msg_manager.h>
#include <thread_timer.h>
#include <property_manager.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
//#include <audiolcy_common.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stream.h>
#include <thread_timer.h>
#include "bt_player_private.h"
#include "soc_dsp.h"

#include "broadcast.h"

#include "app_defines.h"
#include "ui_event.h"

#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#endif

#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#endif

#include <acts_ringbuf.h>

//#define CONFIG_ATTACH_STREAM_TEST

#define SAMPLE_RATE_INPUT  48
#define CHANNELS_INPUT     2 /*only auxin-dac, without karaoke*/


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

	MSG_BT_PLAY_KARAOKE_SWITCH, /*FIXME? for karaoke*/
	MSG_BT_PLAY_KARAOKE_VOLUP,
	MSG_BT_PLAY_KARAOKE_VOLDOWN,
};

enum {
	AUDIO_INPUT_MODE_AUXIN = 0,
	AUDIO_INPUT_MODE_I2SRX = 1,
	AUDIO_INPUT_MODE_I2SRX1 = 2,
	AUDIO_INPUT_MODE_SPDIF = 3,
	AUDIO_INPUT_MODE_MIC_IN = 4,
};

struct audio_input_app_t {
	media_player_t *player;
	struct thread_timer monitor_timer;
	struct thread_timer broadcast_switch_timer;
	u16_t playing : 1;
	u16_t need_resume_play : 1;
	u16_t media_opened : 1;
	u16_t need_resample : 1;
	u16_t player_run : 1;
	u16_t need_start_play : 1;
	u16_t need_restart_play : 1;
	u16_t karaoke_playing : 1;

	u16_t audio_input_mode : 3;

	io_stream_t audio_input_stream;

	u8_t dae_enalbe;
	u8_t multidae_enable;
	u8_t current_dae;
	u8_t dae_cfg_nums;
//	u8_t cfg_dae_data[CFG_SIZE_BT_MUSIC_DAE_AL];

	struct audio_record_t *audio_input_record;
	struct audio_record_t *audio_input_record_karaoke;
	struct acts_ringbuf *audio_input_session_inbuf;
	struct acts_ringbuf *audio_input_session_inbuf_karaoke;
	io_stream_t input_stream_karaoke;
	media_player_t *karaoke_player;
	u8_t sample_rate_khz;

#ifdef CONFIG_TOOL
    struct thread_timer sys_cmd_process_timer;
#endif

#ifdef CONFIG_ATTACH_STREAM_TEST
	io_stream_t attach_input_stream;
#endif
};

struct audio_input_app_t *audio_input_get_app(void);
int audio_input_get_status(void);
void audio_input_start_play(void);
void audio_input_stop_play(void);
void audio_input_media_process(u8_t keyfunc);
void audio_input_media_event_proc(struct app_msg *msg);
void audio_input_bt_event_proc(struct app_msg *msg);
int audio_input_get_stream_type(u16_t audio_mode);


#endif  /* _AUDIO_INPUT_APP_H */

