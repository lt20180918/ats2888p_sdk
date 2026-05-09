/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief record app
 */
#ifndef _RECORDER_APP_H
#define _RECORDER_APP_H



#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "record"


#include <zephyr/logging/log.h>
#include <mem_manager.h>
#include <app_manager.h>
#include <srv_manager.h>
#include <volume_manager.h>
#include <msg_manager.h>
#include <thread_timer.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <stream.h>
#include <file_stream.h>
#include <zephyr/sys/byteorder.h>

#include <drivers/dvfs.h>
#include <thread_timer.h>

#include "bt_player_private.h"
#include "app_defines.h"
#include "sys_manager.h"

#ifdef CONFIG_FS_MANAGER
#include <fs_manager.h>
#endif

#include "../local_player/local_player.h"


#define MONITOR_TIME_PERIOD (1000)
#define RECORD_DIR_LEN	(16)
#define RECORD_FILE_PATH_LEN	(32)
#define MAX_RECORD_FILES (99999)

//#define RECORD_FILE_BITMAP

enum RECORDER_MSG_EVENT_TYPE {
    /* record key message */
	MSG_RECORD_EVENT = MSG_APP_MESSAGE_START,
};

enum RECORDER_MSG_EVENT_CMD {
	MSG_RECPLAYER_INIT = 0,
	MSG_RECPLAYER_PLAY_URL,
	MSG_RECPLAYER_PLAY_CUR,
	MSG_RECPLAYER_PLAY_NEXT,
	MSG_RECPLAYER_PLAY_PREV,
	MSG_RECPLAYER_AUTO_PLAY_NEXT,
	MSG_RECPLAYER_PLAY_VOLUP,
	MSG_RECPLAYER_PLAY_VOLDOWN,
	MSG_RECPLAYER_PLAY_PAUSE,
	MSG_RECPLAYER_PLAY_PLAYING,
	MSG_RECPLAYER_PLAY_SEEK_FORWARD,
	MSG_RECPLAYER_PLAY_SEEK_BACKWARD,
	MSG_RECPLAYER_SEEKFW_START_CTIME,
	MSG_RECPLAYER_SEEKBW_START_CTIME,
	MSG_RECPLAYER_SET_PLAY_MODE,
};


#define RECPLAYER_STATE_INIT 0
#define RECPLAYER_STATE_NORMAL 1
#define RECPLAYER_STATE_ERROR 2

#define SPECIFY_DIR_NAME 10
#define RECFILE_STATUS_ALL  (RECFILE_STATUS_PLAYING | RECFILE_STATUS_SEEK | RECFILE_STATUS_ERROR | RECFILE_STATUS_STOP)

enum RECPLAYER_PLAY_MODE {
	RECPLAYER_REPEAT_ALL_MODE = 0,
	RECPLAYER_REPEAT_ONE_MODE,
	RECPLAYER_NORMAL_ALL_MODE,

	RECPLAYER_NUM_PLAY_MODES,
};

enum RECFLIE_PLAY_STATUS {
	RECFILE_STATUS_NULL    = 0x0000,
	RECFILE_STATUS_PLAYING = 0x0004,
	RECFILE_STATUS_SEEK    = 0x0008,
	RECFILE_STATUS_ERROR   = 0x0010,
	RECFILE_STATUS_STOP    = 0x0020,
};

enum RECFLIE_SEEK_STATUS {
	SEEK_NULL = 0,
	SEEK_FORWARD,
	SEEK_BACKWARD,
};

struct recplayer_bp_info_t {
	media_breakpoint_info_t bp_info;
	char file_path[RECORD_FILE_PATH_LEN];
};

struct record_app_t {
	media_player_t *player;
	struct thread_timer monitor_timer;
	struct thread_timer seek_timer;
	struct thread_timer broadcast_switch_timer;

	char dir[RECORD_DIR_LEN + 1];
#ifdef RECORD_FILE_BITMAP
	u32_t file_bitmaps[MAX_RECORD_FILES / 32 + 1];
#endif
	u32_t file_count;
	u32_t file_num;
	u32_t need_update_file_num : 1;
	u32_t need_resume_play : 1;	//tws 组队和断开组队，是否恢复播放
	u32_t prev_music_state : 1;
	u32_t seek_direction : 2;/*1--forward,2--backward*/
	u32_t is_init : 1;
	u32_t is_play_in5s : 1;
	u32_t play_time : 4;
	u32_t full_cycle_times : 3;

	u8_t restart_iterator_times;
	u8_t music_state;
	u8_t mplayer_state;
	u8_t mplayer_mode;
	u8_t volume_backup;
	u16_t is_disk_check : 1;
	u16_t check_disk_plug_time : 3;
	struct recplayer_bp_info_t recplayer_bp_info;
	char cur_play_file_path[RECORD_FILE_PATH_LEN];
	media_info_t media_info;
	struct local_player_t *lcplayer;
	mixer_param_t mic_mix;
};

struct record_app_t *record_get_app(void);
void record_media_event_proc(struct app_msg *msg);
void record_event_proc(struct app_msg *msg);
void record_bt_event_proc(struct app_msg *msg);
void recplayer_bp_save(struct record_app_t *record);
void recplayer_bp_info_save(const char *dir, struct recplayer_bp_info_t recplayer_bp_info);
const char *recplayer_play_next_url(struct record_app_t *record, bool force_switch);
int recplayer_bp_info_resume(const char *dir, struct recplayer_bp_info_t *recplayer_bp_info);
const char *recplayer_play_prev_url(struct record_app_t *record);
void recplayer_stop(struct record_app_t *record, bool need_updata_bp);
void record_init_timer(struct record_app_t *record);
void record_deinit_timer(struct record_app_t *record);
void record_store_play_state(void);

u32_t record_get_count_from_name(char *name);
int max_file_num(struct record_app_t *record, u32_t *max_num);

int check_file_dir_exists(const char *path);

int record_prepare(char *dir);

#endif  /* _RECORDER_APP_H */

