/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief record app event
 */

#include "record.h"
#ifdef CONFIG_ESD_MANAGER
#include "esd_manager.h"
#endif
#include "tws_bms.h"
#include "auracast.h"

#define CONFIG_DROP_RCC_END

#define SEEK_SPEED_LEVEL	(10)
static u32_t start_seek_time;
extern char record_cache_read_temp[0x800];
static char record_file[RECORD_FILE_PATH_LEN];

static int _record_file_del(struct record_app_t *record);

static bool _check_disk_plugout(struct record_app_t *record)
{
#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
	if (strncmp(record->dir, "/USB://RECORD", strlen("/USB://RECORD")) == 0) {
		if (disk_access_status("USB"))
			return true;
	} else if (strncmp(record->dir, "/SD://RECORD", strlen("/SD://RECORD")) == 0) {
		if (disk_access_status("SD"))
			return true;
	}
#endif
	return false;
}

static void _recplayer_clear_breakpoint(struct record_app_t *record)
{
	record->recplayer_bp_info.bp_info.file_offset = 0;
	record->recplayer_bp_info.bp_info.time_offset = 0;
}

static void _recplayer_force_play_next(struct record_app_t *record, bool force_switch)
{
	struct app_msg msg = {
		.type = MSG_RECORD_EVENT,
		.cmd = MSG_RECPLAYER_AUTO_PLAY_NEXT,
	};

	SYS_LOG_INF("%d\n", force_switch);

	switch (record->mplayer_mode) {
	case RECPLAYER_REPEAT_ONE_MODE:
		if (!force_switch)
			msg.cmd = MSG_RECPLAYER_PLAY_CUR;
		break;
	default:
		break;
	}

	if (record->prev_music_state) {
		msg.type = MSG_MEDIA_EVENT;
		msg.cmd = BTPLAYER_CMD_MEDIA_PLAY_PREV;
	}
	/*fix app message lost:decoder thread sleep 20ms to reduce app message*/
	os_sleep(20);
	send_async_msg(APP_ID_BTPLAYER, &msg);
}

static void _recplayer_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	struct record_app_t *record = record_get_app();

	if (!record)
		return;

	SYS_LOG_INF("event %d\n", event);

	switch (event) {
	case PLAYBACK_EVENT_STOP_ERROR:
		if (record->mplayer_state != RECPLAYER_STATE_NORMAL)
			record->mplayer_state = RECPLAYER_STATE_ERROR;
		record->music_state = RECFILE_STATUS_ERROR;
		_recplayer_force_play_next(record, true);
		break;
	case PLAYBACK_EVENT_STOP_COMPLETE:
		record->prev_music_state = 0;
		record->mplayer_state = RECPLAYER_STATE_NORMAL;
		record->restart_iterator_times = 0;
		_recplayer_force_play_next(record, false);
		break;
	default:

		break;
	}
}

static void _recplayer_seek_timer(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct app_msg msg = {
		.type = MSG_RECORD_EVENT,
	};
	struct record_app_t *record = record_get_app();

	if (!record || !record->seek_direction)
		return;
	/*need to clear bp after tts play */
	_recplayer_clear_breakpoint(record);

	SYS_LOG_INF("%d\n", record->seek_direction);
	record->mplayer_state = RECPLAYER_STATE_NORMAL;
	record->prev_music_state = 0;
	if (record->seek_direction == SEEK_FORWARD) {
		_recplayer_force_play_next(record, false);
	} else {
		msg.cmd = MSG_RECPLAYER_PLAY_CUR;
		send_async_msg(APP_ID_BTPLAYER, &msg);
	}
	record->seek_direction = SEEK_NULL;
}

static void _record_esd_save_bp_info(struct record_app_t *record)
{
#ifdef CONFIG_ESD_MANAGER
	esd_manager_save_scene(TAG_BP_INFO, (u8_t *)&record->recplayer_bp_info, sizeof(struct recplayer_bp_info_t));
#endif
}

static void _record_disk_check(struct record_app_t *record)
{
#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
	struct app_msg msg = { 0 };

	if (++record->check_disk_plug_time < 5) {
		if (fs_manager_get_volume_state("/USB:") && !disk_access_status("USB")) {
			record_prepare("/USB://RECORD");
			record->is_disk_check = 0;
			record->check_disk_plug_time = 0;
		} else if (fs_manager_get_volume_state("/SD:") && !disk_access_status("SD")) {
			record_prepare("/SD://RECORD");
			record->is_disk_check = 0;
			record->check_disk_plug_time = 0;
		} else {
			thread_timer_start(&record->monitor_timer, 1000, 0);
		}
	} else {
		SYS_LOG_ERR("disk check timer out\n");
		msg.type = MSG_SWITCH_APP;
		msg.value = BTPLAYER_MODE_BR_MUSIC;
		msg.ptr = NULL;
		/* change to next app */
		send_async_msg(APP_ID_BTPLAYER, &msg);
	}
#else
	record->is_disk_check = 0;
	record_prepare("/USB://RECORD");
#endif
}

static void _record_monitor_timer(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct record_app_t *record = record_get_app();
	struct app_msg msg = { 0 };

	if (!record)
		return;

	if (record->is_disk_check) {
		_record_disk_check(record);
		return;
	}
	
	if (record->is_init) {
		record->is_init = 0;
		msg.type = MSG_RECORD_EVENT;
		msg.cmd = MSG_RECPLAYER_PLAY_URL;
		send_async_msg(APP_ID_BTPLAYER, &msg);
		return;
	}
	/*display seek progress*/
	if (record->music_state == RECFILE_STATUS_SEEK) {
		if (record->seek_direction == SEEK_FORWARD) {
//			recplayer_display_play_time(record, SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
		} else if (record->seek_direction == SEEK_BACKWARD) {
//			recplayer_display_play_time(record, -SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
		}
	}

	if (!record->lcplayer || (record->music_state != RECFILE_STATUS_PLAYING))
		return;
	if (record->is_play_in5s) {
		if (++record->play_time > 10) {
			record->is_play_in5s = 0;
			record->play_time = 0;
			SYS_LOG_INF("play 5s\n");
		}
	}

	mplayer_update_breakpoint(record->lcplayer, &record->recplayer_bp_info.bp_info);
//	recplayer_display_play_time(record, 0);

	_record_esd_save_bp_info(record);

#ifdef CONFIG_DROP_RCC_END
	if (record->lcplayer) {
		if (record->media_info.total_time > 3000 && record->media_info.total_time - record->recplayer_bp_info.bp_info.time_offset < 1500) {
			printk("drop record file end. total_time:%d cur_time:%d\n", record->media_info.total_time, record->recplayer_bp_info.bp_info.time_offset);
			record->prev_music_state = 0;
			_recplayer_force_play_next(record, true);
		}
	}
#endif
}

void record_init_timer(struct record_app_t *record)
{
	thread_timer_init(&record->seek_timer, _recplayer_seek_timer, NULL);
	thread_timer_init(&record->monitor_timer, _record_monitor_timer, NULL);
}


void record_deinit_timer(struct record_app_t *record)
{
	if (thread_timer_is_running(&record->seek_timer))
		thread_timer_stop(&record->seek_timer);
	
	if (thread_timer_is_running(&record->monitor_timer))
		thread_timer_stop(&record->monitor_timer);

}





void recplayer_bp_save(struct record_app_t *record)
{
	if ((record->music_state == RECFILE_STATUS_ERROR) || (record->music_state == RECFILE_STATUS_NULL))
		return;

	mplayer_update_breakpoint(record->lcplayer, &record->recplayer_bp_info.bp_info);
	recplayer_bp_info_save(record->dir, record->recplayer_bp_info);
}

static void _record_get_file_total_time(struct record_app_t *record)
{
	if (mplayer_update_media_info(record->lcplayer, &record->media_info)) {
		memset(&record->media_info, 0, sizeof(record->media_info));
	}
}

static void _recplayer_start(struct record_app_t *record, const char *url, int seek_time)
{
	struct lcplay_param play_param;

	memset(&play_param, 0, sizeof(struct lcplay_param));
	play_param.url = url;
	play_param.seek_time = seek_time;
	play_param.play_event_callback = _recplayer_play_event_callback;
	play_param.bp.time_offset = record->recplayer_bp_info.bp_info.time_offset;
	play_param.bp.file_offset = record->recplayer_bp_info.bp_info.file_offset;

	if (check_file_dir_exists(url)) {
		record->is_play_in5s = 1;
		_recplayer_force_play_next(record, true);
		return;
	}
	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	broadcast_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));

	if (thread_timer_is_running(&record->broadcast_switch_timer))
		thread_timer_stop(&record->broadcast_switch_timer);

	if (auracast_bmr_sink_inited()) {
		//notify music start
		SYS_LOG_INF("notify music start\n");
		btplayer_auracast_bmr_to_bms();
		return;
	}

	if (record->lcplayer) {
		SYS_LOG_INF(" already open\n");
		return;
	}

	record->lcplayer = mplayer_start_play(&play_param);
	if (!record->lcplayer) {
		record->music_state = RECFILE_STATUS_ERROR;
		if (record->mplayer_state != RECPLAYER_STATE_NORMAL) {
			record->mplayer_state = RECPLAYER_STATE_ERROR;
			record_store_play_state();
		}
//		_recplayer_force_play_next(record, true);
		memcpy(record->cur_play_file_path, url, sizeof(record->cur_play_file_path));
		_record_file_del(record);
	} else {
		_record_get_file_total_time(record);
//      	//delete record file less than 3s
//      	if (record->media_info.total_time < 3000) {
//      		SYS_LOG_INF("file tatal time:%d", record->media_info.total_time);
//      		recplayer_stop(record, false);
//      		_record_file_del(record);
//      		return;
//      	}
		record->is_play_in5s = 1;
		record->play_time = 0;
		record->music_state = RECFILE_STATUS_PLAYING;
		record_store_play_state();

		_record_get_file_total_time(record);

		thread_timer_start(&record->monitor_timer, 0, MONITOR_TIME_PERIOD / 2);

		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);

		memcpy(record->cur_play_file_path, url, sizeof(record->cur_play_file_path));
	}
}
void recplayer_stop(struct record_app_t *record, bool need_updata_bp)
{
	_recplayer_clear_breakpoint(record);

	if (!record->lcplayer)
		return;

	if (need_updata_bp) {
		mplayer_update_breakpoint(record->lcplayer, &record->recplayer_bp_info.bp_info);
		mplayer_update_media_info(record->lcplayer, &record->media_info);
	}

	if (record->music_state != RECFILE_STATUS_SEEK) {
		if (thread_timer_is_running(&record->seek_timer))
			thread_timer_stop(&record->seek_timer);
	}

	if (thread_timer_is_running(&record->monitor_timer))
		thread_timer_stop(&record->monitor_timer);

	mplayer_stop_play(record->lcplayer);

	record->lcplayer = NULL;

	if (auracast_bms_source_inited()) {
		thread_timer_start(&record->broadcast_switch_timer, 3000, 0);
	}

	if (record->music_state == RECFILE_STATUS_PLAYING)
		record->music_state = RECFILE_STATUS_STOP;

	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
}

static void _recplayer_switch_app_check(struct record_app_t *record)
{
	if (record->mplayer_state == RECPLAYER_STATE_ERROR) 
	{
		if (_check_disk_plugout(record)) {
			SYS_LOG_WRN("disk pluged out\n");
		} else {
			SYS_LOG_WRN("no music file\n");
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NO_SOURCE, NULL, 0);
		}
	} else {
//		/*update play time to 00:00*/
//		recplayer_display_play_time(record, 0);
		record->music_state = RECFILE_STATUS_ERROR;
		SYS_LOG_INF("not switch\n");
	}

}

static int _record_file_del(struct record_app_t *record)
{
//    u32_t count = 0;
    struct app_msg new_msg = { 0 };
    char *tmp_start;
    char *tmp_end;
    u32_t file_num = 0;

    if (record->cur_play_file_path && strlen(record->cur_play_file_path) > 0) {
//	count = record_get_count_from_name(record->recplayer_bp_info.file_path);
//	if (count == record->file_count) {
//	    _recplayer_force_play_next(record, true);
//	}
	memcpy(record_file, record->cur_play_file_path, sizeof(record_file));
	tmp_start = strstr(record_file, "RECORD/REC");
	if (!tmp_start) {
	    SYS_LOG_WRN(" file path unmatched\n");
	    return -1;
	}
	tmp_start += strlen("RECORD/REC");
	tmp_end = strstr(tmp_start, RECORD_FILE_FORMAT);
	if (!tmp_end) {
	    SYS_LOG_WRN("format unmatched\n");
	    return -1;
	}
	tmp_end[0] = 0;
	file_num = atoi(tmp_start);
	if (file_num == record->file_count) {
	    record->need_update_file_num = 1;
	}
	//resume file path
	memset(record_file, 0, sizeof(record_file));
	snprintf(record_file, sizeof(record->cur_play_file_path), "%s/REC%05u%s", record->dir, file_num, RECORD_FILE_FORMAT);
	SYS_LOG_INF("path:%s file_num:%d", record->cur_play_file_path, file_num);
	memset(record->cur_play_file_path, 0, sizeof(record->cur_play_file_path));
    }else{
	SYS_LOG_INF("path NULL");
	return -1;
    }

    record->file_num--;
    //update bitmap
    //wait todo

    SYS_LOG_INF("file num from %d to %d", record->file_num + 1, record->file_num);
    new_msg.type = MSG_RECORD_FILE_DEL;
    new_msg.cmd = 1;
    new_msg.ptr = record_file;
    send_async_msg(APP_ID_BTPLAYER, &new_msg);

    record->prev_music_state = 0;
    _recplayer_force_play_next(record, true);
    return 0;
}

void record_media_event_proc(struct app_msg *msg)
{
	struct record_app_t *record = record_get_app();
	btplayer_context_t *ctx = btplayer_get_context();
	struct app_msg new_msg = { 0 };
	u8_t temp_mode = 0;

	if (!record)
		return;

	SYS_LOG_INF("msg cmd =%d\n", msg->cmd);

	if (record->file_num <= 0) {
		record->mplayer_state = RECPLAYER_STATE_ERROR;
		_recplayer_switch_app_check(record);
		return;
	}

	switch (msg->cmd) {
	case BTPLAYER_CMD_MEDIA_PLAY_NEXT:
		record->prev_music_state = 0;
		recplayer_stop(record, false);
		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NEXT, NULL, 0);
		temp_mode = record->mplayer_mode; /* save current mplay mode */
		if (record->mplayer_mode != RECPLAYER_REPEAT_ALL_MODE) {
			record->mplayer_mode = RECPLAYER_REPEAT_ALL_MODE;
		}

		if (recplayer_play_next_url(record, true)) {
			/*play tts first*/
			new_msg.type = MSG_RECORD_EVENT;
			new_msg.cmd = MSG_RECPLAYER_PLAY_URL;
			send_async_msg(APP_ID_BTPLAYER, &new_msg);
		} else {
			_recplayer_switch_app_check(record);
		}
		record->mplayer_mode = temp_mode; /* resume mplayer mode */
		break;
	case BTPLAYER_CMD_MEDIA_PLAY_PREV:
		record->prev_music_state = 1;
		if (record->is_play_in5s) {
			record->is_play_in5s = 0;
			recplayer_stop(record, false);
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);

			if (recplayer_play_prev_url(record)) {
				/*play tts first*/
				new_msg.type = MSG_RECORD_EVENT;
				new_msg.cmd = MSG_RECPLAYER_PLAY_URL;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} else {
				_recplayer_switch_app_check(record);
			}
		} else {
			if ((record->music_state == RECFILE_STATUS_PLAYING) || (record->music_state == RECFILE_STATUS_STOP)) {
				recplayer_stop(record, false);
				_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
			} else {
				recplayer_stop(record, false);
				bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);
				if (recplayer_play_prev_url(record)) {
					_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
				} else {
					_recplayer_switch_app_check(record);
				}
			}
		}
		break;
	case BTPLAYER_CMD_VOLUME_UP:
		system_volume_up(AUDIO_STREAM_LOCAL_MUSIC, 1);
		app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));
		break;
	case BTPLAYER_CMD_VOLUME_DOWN:
		system_volume_down(AUDIO_STREAM_LOCAL_MUSIC, 1);
		app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));
		break;
	case BTPLAYER_CMD_MEDIA_PAUSE:
		if (record->music_state == RECFILE_STATUS_PLAYING) {
			recplayer_stop(record, true);
			record_store_play_state();
//			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
			recplayer_bp_save(record);
		}
		break;
	case BTPLAYER_CMD_MEDIA_PLAY:
//		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);

		new_msg.type = MSG_RECORD_EVENT;
		new_msg.cmd = MSG_RECPLAYER_PLAY_URL;
		send_async_msg(APP_ID_BTPLAYER, &new_msg);
		break;
	case BTPLAYER_CMD_MEDIA_SEEKFW_STOP:
		if (thread_timer_is_running(&record->seek_timer))
			thread_timer_stop(&record->seek_timer);

		record->seek_direction = SEEK_NULL;
		if (record->music_state == RECFILE_STATUS_SEEK) {
			if (thread_timer_is_running(&record->monitor_timer))
				thread_timer_stop(&record->monitor_timer);

			_recplayer_start(record, record->recplayer_bp_info.file_path, SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
		}
		break;
	case BTPLAYER_CMD_MEDIA_SEEKBW_STOP:
		if (thread_timer_is_running(&record->seek_timer))
			thread_timer_stop(&record->seek_timer);

		record->seek_direction = SEEK_NULL;
		if (record->music_state == RECFILE_STATUS_SEEK) {
			if (thread_timer_is_running(&record->monitor_timer))
				thread_timer_stop(&record->monitor_timer);

			_recplayer_start(record, record->recplayer_bp_info.file_path, -(SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time)));
		}
		break;
	case BTPLAYER_CMD_MEDIA_SEEKFW_START:
		record->music_state = RECFILE_STATUS_SEEK;
		record->seek_direction = SEEK_FORWARD;
		start_seek_time = os_uptime_get_32();
		recplayer_stop(record, true);
		thread_timer_start(&record->monitor_timer, MONITOR_TIME_PERIOD / 10, MONITOR_TIME_PERIOD / 10);
		if (record->media_info.total_time > record->recplayer_bp_info.bp_info.time_offset) {
			thread_timer_start(&record->seek_timer,
			    (record->media_info.total_time - record->recplayer_bp_info.bp_info.time_offset) / SEEK_SPEED_LEVEL, 0);
		}
		break;
	case BTPLAYER_CMD_MEDIA_SEEKBW_START:
		record->music_state = RECFILE_STATUS_SEEK;
		record->seek_direction = SEEK_BACKWARD;
		start_seek_time = os_uptime_get_32();
		recplayer_stop(record, true);
		thread_timer_start(&record->monitor_timer, MONITOR_TIME_PERIOD / 10, MONITOR_TIME_PERIOD / 10);
		thread_timer_start(&record->seek_timer,
		    record->recplayer_bp_info.bp_info.time_offset / SEEK_SPEED_LEVEL, 0);
		break;
	case BTPLAYER_CMD_MEDIA_SET_PLAY_MODE:
		if (++record->mplayer_mode >= RECPLAYER_NUM_PLAY_MODES)
			record->mplayer_mode = 0;
		SYS_LOG_INF("set mplayer_mode :%d\n", record->mplayer_mode);
		break;
	case BTPLAYER_CMD_REC_FILE_DEL:
		recplayer_stop(record, false);
		_record_file_del(record);
		break;

	case BTPLAYER_CMD_BMS_INIT:
	{
		if(record->music_state == RECFILE_STATUS_PLAYING) {
			record->need_resume_play = 1;
		}
		recplayer_stop(record, true);
		karaoke_player_pause();
		bms_source_init();
		karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		break;
	}

	case BTPLAYER_CMD_BMS_EXIT:
	{
		if(record->music_state == RECFILE_STATUS_PLAYING) {
			record->need_resume_play = 1;
		}
		recplayer_stop(record, true);
		karaoke_player_pause();
		bms_source_exit();
		karaoke_player_resume(TWS_PAWR_ROLE_NONE);
		if (record->need_resume_play)
		{
			_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
			record->need_resume_play = 0;
		}
		break;
	}


	case BTPLAYER_CMD_AURACAST_ENTER:
	{
		if (ctx->auracast_mode == 0) {
			ctx->auracast_mode = 1;
			if (record->music_state == RECFILE_STATUS_PLAYING || ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS) {
				SYS_LOG_INF("enter bms");
				recplayer_stop(record, true);
				karaoke_player_pause();
				auracast_bms_source_init();
				karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			}else{
				auracast_bmr_sink_init();
			}
		}else{
			SYS_LOG_WRN("already enter auracast");
		}
		break;
	}
	
	case BTPLAYER_CMD_AURACAST_EXIT:
	{
		if (ctx->auracast_mode == 1) {
			if (auracast_bms_source_inited()) {
				//bms inited
				SYS_LOG_INF("exit bms");

				if(record->music_state == RECFILE_STATUS_PLAYING) {
					record->need_resume_play = 1;
				}

				recplayer_stop(record, true);
				karaoke_player_pause();
				auracast_bms_source_exit();
				karaoke_player_resume(TWS_PAWR_ROLE_NONE);
				if (record->need_resume_play)
				{
					_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
					record->need_resume_play = 0;
				}
			}
			else{
				//bmr inited
				SYS_LOG_INF("exit bmr");
				auracast_bmr_sink_exit();
			}
			ctx->auracast_mode = 0;
		}else{
			SYS_LOG_WRN("already exit auracast");
		}
		break;
	}

	case BTPLAYER_CMD_AURACAST_BMR_TO_BMS:
	{
		if (auracast_bmr_sink_inited()) {
			printk("switch bmr to bms");
			auracast_bmr_sink_exit();
			recplayer_stop(record, true);
			karaoke_player_pause();
			auracast_bms_source_init();
			karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		}
		break;
	}

	case BTPLAYER_CMD_AURACAST_BMS_TO_BMR:
	{
		if (auracast_bms_source_inited()) {
			recplayer_stop(record, true);
			karaoke_player_pause();
			auracast_bms_source_exit();
			karaoke_player_resume(TWS_PAWR_ROLE_NONE);
			auracast_bmr_sink_init();
		}
		break;
	}

	default:
		break;
	}
}

static int _record_update_file_count(int limit_num)
{
	struct record_app_t *record = record_get_app();
	int res;
	u32_t count = 0, max_seq = 0;
	struct fs_dirent *entry = app_mem_malloc(sizeof(struct fs_dirent));
	struct fs_dir_t *dirp = app_mem_malloc(sizeof(struct fs_dir_t));

	if (!entry || !dirp)
		return -ENOMEM;

	/* Verify fs_opendir() */
	res = fs_opendir(dirp, record->dir);
	if (res) {
		SYS_LOG_ERR("Error opening dir %s [%d]\n", record->dir, res);
		app_mem_free(entry);
		app_mem_free(dirp);
		return -EINVAL;
	}
	u32_t begin = k_uptime_get_32();
	for (;;) {
		/* Verify fs_readdir() */
		res = fs_readdir(dirp, entry);

		/* entry.name[0] == 0 means end-of-dir */
		if (res || entry->name[0] == 0)
			break;

		if (entry->type != FS_DIR_ENTRY_FILE)
			continue;

		count = record_get_count_from_name(entry->name);
//		printk("name:%s %d\n", entry->name, count);
		if (count > max_seq && count < limit_num && count <= MAX_RECORD_FILES) {
			max_seq = count;
		}
	}
	SYS_LOG_INF("update time:%d, max seq:%d", k_uptime_get_32() - begin, max_seq);
	/* Verify fs_closedir() */
	fs_closedir(dirp);
	record->file_count = max_seq;
	record->file_num = max_seq;
	app_mem_free(entry);
	app_mem_free(dirp);
	return 0;
}

void record_event_proc(struct app_msg *msg)
{
	struct record_app_t *record = record_get_app();

	if (!record)
		return;

	SYS_LOG_INF("msg cmd =%d\n", msg->cmd);

	if (record->need_update_file_num) {
		record->need_update_file_num = 0;
		_record_update_file_count(record->file_count);
	}

	if (record->file_num <= 0) {
		record->mplayer_state = RECPLAYER_STATE_ERROR;
		_recplayer_switch_app_check(record);
		return;
	}

	switch (msg->cmd) {
	case MSG_RECPLAYER_INIT:
		break;
	case MSG_RECPLAYER_AUTO_PLAY_NEXT:
		recplayer_stop(record, false);
		if (recplayer_play_next_url(record, false)) {
			_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
		} else {
			_recplayer_switch_app_check(record);
		}
		break;
	case MSG_RECPLAYER_PLAY_URL:
		if (record->lcplayer) {
			recplayer_stop(record, false);
		}
		_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
		break;
	case MSG_RECPLAYER_PLAY_CUR:
		recplayer_stop(record, false);
		_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
		break;
	default:
		break;
	}
}

static int record_bms_handle_source_config(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_config(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_config(req);
	}else{
		SYS_LOG_ERR("");
	}
	return 0;
}

static int record_handle_source_enable(void *req)
{
	struct record_app_t *record = record_get_app();

	if (tws_bms_source_inited()) {
		bms_handle_source_enable(req);
//		karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		if (record->need_resume_play) {
			_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
			record->need_resume_play = 0;
		}
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_enable(req);
//		karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		_recplayer_start(record, record->recplayer_bp_info.file_path, 0);
	}else{
		SYS_LOG_ERR("");
	}

	return 0;
}

static int record_handle_source_disable(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_disable(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_disable(req);
	}else{
		SYS_LOG_ERR("");
	}
	return 0;
}

static int record_handle_source_release(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_release(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_release(req);
	}else{
		SYS_LOG_ERR("");
	}
	return 0;
}

void record_bt_event_proc(struct app_msg *msg)
{
	struct record_app_t *record = record_get_app();

	if (!record)
		return;

	SYS_LOG_INF("record: bt cmd %d\n", msg->cmd);

	switch (msg->cmd) {
//        case BT_TWS_CONNECTED: //18
////      	record_handle_tws_connected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//		break;
//
//	case BT_TWS_DISCONNECTED: //19
////      	record_handle_tws_disconnected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//		break;

	case BT_BMS_CONFIG:
		record_bms_handle_source_config(msg->ptr);
		break;

	case BT_BMS_ENABLE:
		record_handle_source_enable(msg->ptr);
		break;

	case BT_BMS_DISABLE:
		record_handle_source_disable(msg->ptr);
		break;

	case BT_BMS_RELEASE:
		record_handle_source_release(msg->ptr);
		break;

	case BT_BMR_BASE_CONFIG:
		auracst_bmr_handle_sink_base_config(msg->ptr);
		break;
	
	case BT_BMR_CONFIG:
		auracast_bmr_handle_sink_config(msg->ptr);
		break;
	
	case BT_BMR_ENABLE:
		auracast_bmr_handle_sink_enable(msg->ptr);
		btplayer_do_mode_switch(BTPLAYER_MODE_AURACAST_BMR);
		break;
	case BT_BMR_DISABLE:
		auracast_bmr_handle_sink_disable(msg->ptr);
		auracst_bmr_sink_start_scan();
		break;
	case BT_BMR_RELEASE:
		auracast_bmr_handle_sink_release(msg->ptr);
		break;	

	default:
		break;
	}
}

