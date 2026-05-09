/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt call 
 */

#ifndef _BT_CALL_APP_H_
#define _BT_CALL_APP_H_

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "btcall"
#endif

#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stream.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <volume_manager.h>
#include <media_player.h>
#include <audio_policy.h>
#include <audio_system.h>
#include <bt_player_private.h>
#include <bt_manager.h>

//#include <media_effect.h>


enum BTCALL_APP_EVENT_ID
{
	PHONENUM_PRE_PLAY_EVENT,
	RING_REPEATE_EVENT,
};

typedef enum
{
    SWITCH_SOURCE_MODE_NONE,
    SWITCH_SOURCE_MODE_IN,
    SWITCH_SOURCE_MODE_OUT,
    SWITCH_SOURCE_MODE_OUT_STEP2,
    SWITCH_SOURCE_MODE_OUT_STEP3,
}switch_source_mode_e;

struct btcall_app_t {
    media_player_t *player;
    struct thread_timer sco_check_timer;
	
    uint8_t ring_phone_num[MAX_PHONE_NUM_LEN];
    uint16_t mic_mute : 1;
    uint16_t need_resume_play:1;
    uint16_t sco_established : 1;
    uint16_t siri_mode : 1;
    uint16_t hfp_ongoing : 1;
    uint16_t upload_stream_outer : 1;
    uint16_t app_exiting : 1;
    uint16_t switch_source_mode:4;  //switch_source_mode_e
    uint16_t hfp_3way_status;
    io_stream_t bt_stream;
    io_stream_t upload_stream;
    struct bt_audio_chan bt_chan;

	//aadt_session_set_t aadt_session_set;
#ifdef CONFIG_TOOL
    struct thread_timer sys_cmd_process_timer;
#endif
};

void btcall_volume_set(int vol, bool set_to_bt);
void btcall_bt_event_proc(struct app_msg *msg);
void btcall_input_event_proc(struct app_msg *msg);
void btcall_media_event_proc(struct app_msg *msg);
void btcall_app_event_proc(struct app_msg *msg);
void btcall_start_play(void);
void btcall_stop_play(void);
int btcall_handle_enable(struct bt_audio_report *rep);
void btcall_media_mutex_stop(void);
void btcall_media_mutex_resume(void);

struct btcall_app_t *btcall_get_app(void);

void _btcall_sco_check(struct thread_timer *ttimer, void *expiry_fn_arg);

#endif  // _BT_CALL_APP_H_


