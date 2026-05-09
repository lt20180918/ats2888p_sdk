#include "lcmusic.h"
#include "tws_bms.h"
#include "auracast.h"

#define SEEK_SPEED_LEVEL	(10)
#define MONITOR_TIME_PERIOD	1000//OS_MSEC(500)/* 500ms */


#ifdef CONFIG_SOUNDBAR_SAMPLE_RATE_FILTER
#define LCMUSIC_SOUNDBAR_MIN_SAMPLE_RATE	(44)/* kHz */
#endif

#define SEEK_FUNC

#ifdef SEEK_FUNC
static u32_t start_seek_time;
#endif

//extern void lcmusic_display_song_info(char *song_info, bool direct_update);
//extern void lcmusic_set_play_mode(u8_t play_mode);

/*?*/ //#todo 删除
static void _lcmusic_cancel_num_input_check(struct lcmusic_app_t *lcmusic)
{
#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
	if (lcmusic->num_play) {
		lcmusic->num_play = 0;
		lcmusic->num_play_time = 0;
		lcmusic->track_no = 0;
		lcmusic->filter_track_no = 0;
	#ifdef CONFIG_SEG_LED_MANAGER
		seg_led_manager_set_timeout_event(0, NULL);
	#endif
	}
#endif
}

//#todo 删除
#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
static void _lcmusic_deal_play_num(struct lcmusic_app_t *lcmusic, u8_t num)
{
	if (lcmusic->seek_direction)
		return;

	if (lcmusic->track_no > 999)
		lcmusic->track_no = 0;
	lcmusic->track_no = lcmusic->track_no * 10 + num;
	//lcmusic_display_track_no(lcmusic->track_no, 8000);
	//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_TRACK_NO, NULL);
	lcmusic->num_play = 1;
	lcmusic->num_play_time = 0;
	/*no display bp track_no dearing num play*/
	lcmusic->filter_track_no = 1;
}
#endif

/*music 切换控制*/
static void _lcmusic_force_play_next(struct lcmusic_app_t *lcmusic, bool force_switch)
{
	struct app_msg msg = {
		.type = MSG_LCMUSIC_EVENT,
		.cmd = MSG_LCMPLAYER_AUTO_PLAY_NEXT,
	};

	SYS_LOG_INF("%d\n", force_switch);

	switch(lcmusic->mplayer_mode) 
	{
		case MPLAYER_REPEAT_ONE_MODE:	
			if (!force_switch)
				msg.cmd = MSG_LCMPLAYER_PLAY_CUR;
			break;
		default:
			break;
	}
	if(lcmusic->prev_music_state) 
	{
		//msg.type = MSG_INPUT_EVENT;
		msg.type = MSG_MEDIA_EVENT;
		msg.cmd = BTPLAYER_CMD_MEDIA_PLAY_PREV;  //#todo 修改
		lcmusic->filter_prev_tts = 1; 	//???
	}

	/*fix app message lost:decoder thread sleep 20ms to reduce app message*/
	os_sleep(20);
	send_async_msg(APP_ID_BTPLAYER, &msg);
}

// 注册给media的回调
static void _lcmusic_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	if (!lcmusic)
		return;

	SYS_LOG_INF("lcmusic: play event %d\n", event);

	switch (event) 
	{
		case PLAYBACK_EVENT_STOP_ERROR:
			if (lcmusic->mplayer_state != MPLAYER_STATE_NORMAL)
				lcmusic->mplayer_state = MPLAYER_STATE_ERROR;
			lcmusic->music_state = LCMUSIC_MUSIC_STATE_ERROR;
			_lcmusic_force_play_next(lcmusic, true);	//播放出错，强制切换到下一首
			break;
		case PLAYBACK_EVENT_STOP_COMPLETE:
		//case PARSER_EVENT_STOP_COMPLETE:
			lcmusic->prev_music_state = 0;	//?
			lcmusic->mplayer_state = MPLAYER_STATE_NORMAL;
			lcmusic->full_cycle_times = 0;
			_lcmusic_force_play_next(lcmusic, false);	//播放完成，切换下一首
			break;
		default:

			break;
	}
}

/*清空lcmusic_context中的断点信息*/
static void _lcmusic_clear_breakpoint(struct lcmusic_app_t *lcmusic)
{
	lcmusic->media_bp_info.file_offset = lcmusic->music_bp_info.bp_info.file_offset;
	lcmusic->media_bp_info.time_offset = lcmusic->music_bp_info.bp_info.time_offset;
	lcmusic->music_bp_info.bp_info.file_offset = 0;
	lcmusic->music_bp_info.bp_info.time_offset = 0;
}

static void _lcmusic_get_song_total_time(struct lcmusic_app_t *lcmusic)
{
	if (mplayer_update_media_info(lcmusic->lcplayer, &lcmusic->media_info)) {
		lcmusic->music_bp_info.total_time = 0;
	} else {
		lcmusic->music_bp_info.total_time = lcmusic->media_info.total_time;
	}
}


/*更新lcmusic_context中的断点信息，可选是否将断点信息存入cluster?
*/
static void _lcmusic_esd_save_bp_info(struct lcmusic_app_t *lcmusic, u8_t update_cluster)
{
	mplayer_update_breakpoint(lcmusic->lcplayer, &lcmusic->music_bp_info.bp_info); 
	if (update_cluster) 
	{
		if (lcmusic_get_cluster_by_url(lcmusic))
			SYS_LOG_INF("get cluster faild\n");
		//print_buffer(&lcmusic->music_bp_info, 1, sizeof(lcmusic->music_bp_info), 16, -1);
	}
#ifdef CONFIG_ESD_MANAGER
	esd_manager_save_scene(TAG_BP_INFO, (u8_t *)&lcmusic->music_bp_info, sizeof(lcmusic->music_bp_info));
#endif
}


/*启动播放器并开始播放
*/
void lcmusic_start_play(struct lcmusic_app_t *lcmusic, const char *url, int seek_time)
{
	struct lcplay_param play_param;
	//btplayer_context_t *ctx = btplayer_get_context();

	memset(&play_param, 0, sizeof(struct lcplay_param));
	play_param.url = url;
	play_param.seek_time = seek_time;
	play_param.play_event_callback = _lcmusic_play_event_callback;
	play_param.bp.file_offset = lcmusic->music_bp_info.bp_info.file_offset;
	play_param.bp.time_offset = lcmusic->music_bp_info.bp_info.time_offset;
#ifdef CONFIG_SOUNDBAR_SAMPLE_RATE_FILTER
	play_param.min_sample_rate_khz = LCMUSIC_SOUNDBAR_MIN_SAMPLE_RATE;
#endif
	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	broadcast_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));

	if (thread_timer_is_running(&lcmusic->broadcast_switch_timer))
		thread_timer_stop(&lcmusic->broadcast_switch_timer);

	if (auracast_bmr_sink_inited()) {
		//notify music start
		SYS_LOG_INF("notify music start\n");
		btplayer_auracast_bmr_to_bms();
		return;
	}
	
	if (lcmusic->lcplayer) {
		SYS_LOG_INF(" already open\n");
		return;
	}
	
	lcmusic->lcplayer = mplayer_start_play(&play_param);
	if (!lcmusic->lcplayer) 
	{
		lcmusic->music_state = LCMUSIC_MUSIC_STATE_ERROR;
		if (lcmusic->mplayer_state != MPLAYER_STATE_NORMAL)
			lcmusic->mplayer_state = MPLAYER_STATE_ERROR;
		_lcmusic_force_play_next(lcmusic, true);
	} 
	else 
	{
		bt_player_event_notify(BTPLAYER_EVENT_PLAY_NUM, &lcmusic->music_bp_info.track_no, sizeof(lcmusic->music_bp_info.track_no));
		lcmusic->is_play_in5s = 1;
		lcmusic->play_time = 0;
		lcmusic->music_state = LCMUSIC_MUSIC_STATE_PLAYING;
		lcmusic_store_play_state(lcmusic->cur_dir);
		//lcmusic_display_icon_play();
		//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_ICON_PLAY, NULL);
#ifdef CONFIG_UI_MANAGER
		/*display song name*/
		//lcmusic_display_song_info(lcmusic->cur_dir, false);
#endif
		/*get song total time*/
		_lcmusic_get_song_total_time(lcmusic);
		if (!lcmusic->filter_track_no)
			//lcmusic_display_track_no(lcmusic->music_bp_info.track_no, 3000);
			//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_TRACK_NO, NULL);
		lcmusic->filter_track_no = 0;
	#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&lcmusic->monitor_timer, 0, MONITOR_TIME_PERIOD / 2);
	#endif
		_lcmusic_esd_save_bp_info(lcmusic, 1);

		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
	}
}


/*停止播放，清空或更新lcmusic_context中的断点信息
InParameters: lcmusic
InParameters: updata_bp. 1,更新lcmusic_context中的断点信息  0, 清空lcmusic_context中的断点信息
*/
void lcmusic_stop_play(struct lcmusic_app_t *lcmusic, bool update_bp)
{
	//btplayer_context_t *ctx = btplayer_get_context();
    
	if (!lcmusic->lcplayer)
		return;

	_lcmusic_clear_breakpoint(lcmusic);

	if(update_bp) {
		SYS_LOG_INF("update breakpoint\n");
		mplayer_update_breakpoint(lcmusic->lcplayer, &lcmusic->music_bp_info.bp_info);
		mplayer_update_media_info(lcmusic->lcplayer, &lcmusic->media_info);
	}
#ifdef CONFIG_THREAD_TIMER
	if (thread_timer_is_running(&lcmusic->monitor_timer))
		thread_timer_stop(&lcmusic->monitor_timer);

	if (lcmusic->music_state != LCMUSIC_MUSIC_STATE_SEEK) {
		if (thread_timer_is_running(&lcmusic->seek_timer))
			thread_timer_stop(&lcmusic->seek_timer);
	}
#endif
	
	mplayer_stop_play(lcmusic->lcplayer); 	

	lcmusic->lcplayer = NULL;

	if (auracast_bms_source_inited()) {
		thread_timer_start(&lcmusic->broadcast_switch_timer, 3000, 0);
	}

	if (lcmusic->music_state == LCMUSIC_MUSIC_STATE_PLAYING)
		lcmusic->music_state = LCMUSIC_MUSIC_STATE_STOP;
	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
}



void lcmusic_media_event_proc(struct app_msg *msg)
{
	struct app_msg new_msg = {0};
	struct lcmusic_app_t *lcmusic_context = lcmusic_get_app();
	btplayer_context_t *ctx = btplayer_get_context();
#ifdef SEEK_FUNC
	media_breakpoint_info_t bp;
#endif

	if (!lcmusic_context)
		return;

	SYS_LOG_INF("lcmusic media cmd %d\n", msg->cmd);

	switch (msg->cmd)
	{
		 case BTPLAYER_CMD_MEDIA_PLAY_NEXT: 
		 {
		 	SYS_LOG_INF("MSG_MEDIA_PLAY_NEXT\n");
		 	_lcmusic_cancel_num_input_check(lcmusic_context); 
			
			if (lcmusic_context->disk_scanning || lcmusic_context->seek_direction || lcmusic_context->is_init)
				break;

			lcmusic_context->prev_music_state = 0;
			lcmusic_context->filter_track_no = 0;
			lcmusic_stop_play(lcmusic_context, false);
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NEXT, NULL, 0);
			_lcmusic_clear_breakpoint(lcmusic_context);
			if (lcmusic_play_next_url(lcmusic_context, true)) {
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} else {
				SYS_LOG_INF("failed to find next url\n");
				if (lcmusic_context->cur_url[0] != 0) {
					new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
					new_msg.type = MSG_LCMUSIC_EVENT;
					send_async_msg(APP_ID_BTPLAYER, &new_msg);
				}
#if 0
				lcmusic_switch_app_check(lcmusic_context);
#endif
			}
			break;
		 }

		 case BTPLAYER_CMD_MEDIA_PLAY_PREV:
		 {
		 	SYS_LOG_INF("MSG_MEDIA_PLAY_PREV\n");
		 	_lcmusic_cancel_num_input_check(lcmusic_context);

			if (lcmusic_context->disk_scanning || lcmusic_context->seek_direction || lcmusic_context->is_init)
				break;
			lcmusic_context->prev_music_state = 1;
			_lcmusic_clear_breakpoint(lcmusic_context);
			if (lcmusic_context->is_play_in5s) 
			{
				SYS_LOG_INF("prev: within 5s\n");
				lcmusic_context->is_play_in5s = 0;
				lcmusic_context->filter_track_no = 0;
				lcmusic_stop_play(lcmusic_context, false);
				bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);
				if (!lcmusic_play_prev_url(lcmusic_context)) 
				{
					SYS_LOG_INF("is_play_in5s prev url is null\n");
					if (lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_ERROR) 
					{
						new_msg.cmd = MSG_LCMPLAYER_AUTO_PLAY_NEXT;
					} 
					else 
					{
						new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
					}
				} 
				else 
				{
					new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
				}
				new_msg.type = MSG_LCMUSIC_EVENT;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} 
			else 
			{
				SYS_LOG_INF("prev: out of 5s\n");
				if ((lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING) || (lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_STOP)) 
				{
					SYS_LOG_INF("prev: out of 5s, play current url\n");
					lcmusic_stop_play(lcmusic_context, false);
					lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 0);
				} 
				else 
				{
					lcmusic_stop_play(lcmusic_context, false);
					if (!lcmusic_context->filter_prev_tts) 
					{
						bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);
					}
					lcmusic_context->filter_prev_tts = 0;
					if (lcmusic_play_prev_url(lcmusic_context)) 
					{
						lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 0);
					} 
					else 
					{
						SYS_LOG_INF("prev url is null\n");
						if (lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_ERROR) 
						{
							new_msg.cmd = MSG_LCMPLAYER_AUTO_PLAY_NEXT;
						} 
						else 
						{
							new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
						}
						new_msg.type = MSG_LCMUSIC_EVENT;
						send_async_msg(APP_ID_BTPLAYER, &new_msg);
					}
				}
			}
			break;
		 }

		 case BTPLAYER_CMD_MEDIA_PLAY_NEXT_DIR:
		{
			_lcmusic_cancel_num_input_check(lcmusic_context);

			if (lcmusic_context->disk_scanning || lcmusic_context->seek_direction || lcmusic_context->is_init)
				break;
			lcmusic_context->prev_music_state = 0;
			lcmusic_context->filter_track_no = 0;
			lcmusic_stop_play(lcmusic_context, false);

			if (lcmusic_play_next_folder_url(lcmusic_context)) {
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} else {
				lcmusic_switch_app_check(lcmusic_context);
			}
			break;
		}

		case BTPLAYER_CMD_MEDIA_PLAY_PREV_DIR:
		{
			_lcmusic_cancel_num_input_check(lcmusic_context);

			if (lcmusic_context->disk_scanning || lcmusic_context->seek_direction || lcmusic_context->is_init)
				break;

			lcmusic_context->filter_track_no = 0;
			lcmusic_stop_play(lcmusic_context, false);
			if (lcmusic_play_prev_folder_url(lcmusic_context)) {
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} else {
				lcmusic_switch_app_check(lcmusic_context);
			}
			break;
		}

		 case BTPLAYER_CMD_VOLUME_UP:
		 {
			_lcmusic_cancel_num_input_check(lcmusic_context);
			
			system_volume_up(AUDIO_STREAM_LOCAL_MUSIC, 1);
			app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));
		#ifdef CONFIG_BT_TRANSMIT
			bt_transmit_sync_vol_to_remote();
		#endif
			break;
		 }
		 
		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			_lcmusic_cancel_num_input_check(lcmusic_context);

			system_volume_down(AUDIO_STREAM_LOCAL_MUSIC, 1);
			app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));
		#ifdef CONFIG_BT_TRANSMIT
			bt_transmit_sync_vol_to_remote();
		#endif
			break;
		}

		case BTPLAYER_CMD_VOLUME_SET:
		{
			int volume = 0;
			memcpy(&volume, msg->ptr, sizeof(volume));
			system_volume_set(AUDIO_STREAM_LOCAL_MUSIC, volume, false);
			app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_LOCAL_MUSIC), 1));
		#ifdef CONFIG_BT_TRANSMIT
			bt_transmit_sync_vol_to_remote();
		#endif
			break;
		}

		case BTPLAYER_CMD_MEDIA_PAUSE:
		{
		#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
			if (lcmusic_context->num_play) 
			{
				lcmusic_context->num_play = 0;
				lcmusic_context->num_play_time = 0;
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_TRACK_NO;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
				break;
			}
		#endif
			if(lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING)
			{
				SYS_LOG_INF("LCMUSIC MSG_MEDIA_PAUSE\n");
				lcmusic_context->filter_track_no = 1;
				lcmusic_stop_play(lcmusic_context, true);
				lcmusic_store_play_state(lcmusic_context->cur_dir);
//      			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
				lcmusic_bp_info_save(lcmusic_context); 
		#ifdef CONFIG_SOUNDBAR_LCMUSIC
		#ifdef CONFIG_THREAD_TIMER
			/* to avoid disk pluged out when paused */
				thread_timer_start(&lcmusic_context->soundbar_disk_timer, 1000, 0);
		#endif
		#endif
			}
			break;
		}

		case BTPLAYER_CMD_MEDIA_PLAY:
		{
		#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
			if (lcmusic_context->num_play) 
			{
				lcmusic_context->num_play = 0;
				lcmusic_context->num_play_time = 0;
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_TRACK_NO;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
				break;
			}
		#endif
			SYS_LOG_INF("LCMUSIC MSG_MEDIA_PLAY\n");
//			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
			new_msg.type = MSG_LCMUSIC_EVENT;
			new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
			send_async_msg(APP_ID_BTPLAYER, &new_msg);

			break;
		}
		case BTPLAYER_CMD_MEDIA_SET_PLAY_MODE:	//不是直接设为指定Mode，而是依次递增循环
		{
			_lcmusic_cancel_num_input_check(lcmusic_context);

			if (++lcmusic_context->mplayer_mode >= MPLAYER_NUM_PLAY_MODES)
				lcmusic_context->mplayer_mode = 0;
			lcmusic_play_set_mode(lcmusic_context, lcmusic_context->mplayer_mode);
//      		lcmusic_set_play_mode(lcmusic_context->mplayer_mode);
			SYS_LOG_INF("set mplayer_mode :%d\n", lcmusic_context->mplayer_mode);
			break;
		}
//#todo SEEK FUNCTION
#ifdef SEEK_FUNC
		case BTPLAYER_CMD_MEDIA_SEEK_TIME:
		{
			if(msg->value)
			{
				SYS_LOG_INF("MSG_LCMPLAYER_PLAY_SEEK_TIME %d\n", msg->value);
				if(LCMUSIC_MUSIC_STATE_STOP == lcmusic_context->music_state)
				{
					lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, msg->value);			
				}
				else
				{
					mplayer_seek(lcmusic_context->lcplayer, msg->value, &bp);
				}
			}
			break;
		}

		case BTPLAYER_CMD_MEDIA_SEEK_RELATIVE_TIME:
		{
			if(msg->value)
			{
				SYS_LOG_INF("MSG_LCMPLAYER_PLAY_SEEK_TIME_RELATIVE %d\n", msg->value);
				if(LCMUSIC_MUSIC_STATE_STOP == lcmusic_context->music_state) 
				{//如果当前没有正在播放，则行为和SEEK_TIME是一样的，msg->value被视为绝对时刻
					lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, msg->value);			
				}
				mplayer_seek_relative(lcmusic_context->lcplayer, msg->value, &bp);
			}
			break;
		}

		case BTPLAYER_CMD_MEDIA_SEEKFW_STOP:
		{
			SYS_LOG_INF("BTPLAYER_CMD_MEDIA_SEEKFW_STOP %d\n", lcmusic_context->music_state);
		#ifdef CONFIG_THREAD_TIMER
			if (thread_timer_is_running(&lcmusic_context->seek_timer))
				thread_timer_stop(&lcmusic_context->seek_timer);
		
			lcmusic_context->seek_direction = SEEK_NULL;
			if (LCMUSIC_MUSIC_STATE_SEEK == lcmusic_context->music_state) {
				if (thread_timer_is_running(&lcmusic_context->monitor_timer))
					thread_timer_stop(&lcmusic_context->monitor_timer);

				lcmusic_context->filter_track_no = 1;
				lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 
						   lcmusic_context->music_bp_info.bp_info.time_offset + SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
			}
		#endif
			break;
		}

		case BTPLAYER_CMD_MEDIA_SEEKBW_STOP:
		{
			SYS_LOG_INF("BTPLAYER_CMD_MEDIA_SEEKBW_STOP %d\n", lcmusic_context->music_state);
		#ifdef CONFIG_THREAD_TIMER
			if (thread_timer_is_running(&lcmusic_context->seek_timer))
				thread_timer_stop(&lcmusic_context->seek_timer);

			lcmusic_context->seek_direction = SEEK_NULL;
			if (LCMUSIC_MUSIC_STATE_SEEK == lcmusic_context->music_state) {
				if (thread_timer_is_running(&lcmusic_context->monitor_timer))
					thread_timer_stop(&lcmusic_context->monitor_timer);

				lcmusic_context->filter_track_no = 1;
				lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 
						   lcmusic_context->music_bp_info.bp_info.time_offset -(SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time)));
			}
		#endif
			break;
		}

		case BTPLAYER_CMD_MEDIA_SEEKFW_START:
		{
			SYS_LOG_INF("BTPLAYER_CMD_MEDIA_SEEKBW_START %d\n", lcmusic_context->music_state);
			if (lcmusic_context->music_state != LCMUSIC_MUSIC_STATE_PLAYING)
			{
				break;
			}
			_lcmusic_cancel_num_input_check(lcmusic_context);
			
			lcmusic_context->music_state = LCMUSIC_MUSIC_STATE_SEEK;
			lcmusic_context->seek_direction = SEEK_FORWARD;
			start_seek_time = os_uptime_get_32();
			lcmusic_stop_play(lcmusic_context, true);
		#ifdef CONFIG_THREAD_TIMER
			thread_timer_start(&lcmusic_context->monitor_timer, 1000 / SEEK_SPEED_LEVEL, 1000 / SEEK_SPEED_LEVEL); 
			if (lcmusic_context->media_info.total_time > lcmusic_context->music_bp_info.bp_info.time_offset) {
				thread_timer_start(&lcmusic_context->seek_timer,
							(lcmusic_context->media_info.total_time - lcmusic_context->music_bp_info.bp_info.time_offset) / SEEK_SPEED_LEVEL, 0);
			}
		#endif
			break;
		}

		case BTPLAYER_CMD_MEDIA_SEEKBW_START:
		{
			SYS_LOG_INF("BTPLAYER_CMD_MEDIA_SEEKBW_START %d\n", lcmusic_context->music_state);
			if (lcmusic_context->music_state != LCMUSIC_MUSIC_STATE_PLAYING)
			{
				break;
			}
			_lcmusic_cancel_num_input_check(lcmusic_context);

			lcmusic_context->music_state = LCMUSIC_MUSIC_STATE_SEEK;
			lcmusic_context->seek_direction = SEEK_BACKWARD;
			start_seek_time = os_uptime_get_32();
			lcmusic_stop_play(lcmusic_context, true);
		#ifdef CONFIG_THREAD_TIMER
			thread_timer_start(&lcmusic_context->monitor_timer, 1000 / SEEK_SPEED_LEVEL, 1000 / SEEK_SPEED_LEVEL);
			thread_timer_start(&lcmusic_context->seek_timer,
						lcmusic_context->music_bp_info.bp_info.time_offset / SEEK_SPEED_LEVEL, 0);
		#endif
			break;
		}
#endif

#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
		case BTPLAYER_CMD_SET_PLAY_NUM:
		{
			int num = 0;
			memcpy(&num, msg->ptr, sizeof(num));
			_lcmusic_deal_play_num(lcmusic_context, num);
			printk("num:%d\n", num);
			break;
		}
#endif

		case BTPLAYER_CMD_BMS_INIT:
		{
			if(lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING) {
				lcmusic_context->need_resume_play = 1;
			}
			lcmusic_stop_play(lcmusic_context, true);
			karaoke_player_pause();
			bms_source_init();
			karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			break;
		}

		case BTPLAYER_CMD_BMS_EXIT:
		{
			if(lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING) {
				lcmusic_context->need_resume_play = 1;
			}
			lcmusic_stop_play(lcmusic_context, true);
			karaoke_player_pause();
			bms_source_exit();
			karaoke_player_resume(TWS_PAWR_ROLE_NONE);
			if (lcmusic_context->need_resume_play)
			{
				lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 0);
				lcmusic_context->need_resume_play = 0;
			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_ENTER:
		{
			if (ctx->auracast_mode == 0) {
				ctx->auracast_mode = 1;

				if (lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING || ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS) {
					SYS_LOG_INF("enter bms");
					lcmusic_stop_play(lcmusic_context, true);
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

					if(lcmusic_context->music_state == LCMUSIC_MUSIC_STATE_PLAYING) {
						lcmusic_context->need_resume_play = 1;
					}

					lcmusic_stop_play(lcmusic_context, true);
					karaoke_player_pause();
					auracast_bms_source_exit();
					karaoke_player_resume(TWS_PAWR_ROLE_NONE);
					if (lcmusic_context->need_resume_play)
					{
						lcmusic_start_play(lcmusic_context, lcmusic_context->cur_url, 0);
						lcmusic_context->need_resume_play = 0;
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
				lcmusic_stop_play(lcmusic_context, true);
				karaoke_player_pause();
				auracast_bms_source_init();
				karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_BMS_TO_BMR:
		{
			if (auracast_bms_source_inited()) {
				lcmusic_stop_play(lcmusic_context, true);
				karaoke_player_pause();
				auracast_bms_source_exit();
				karaoke_player_resume(TWS_PAWR_ROLE_NONE);
				auracast_bmr_sink_init();
			}
			break;
		}

		default:
			SYS_LOG_WRN("unknow msg cmd =%d\n", msg->cmd);
			break;	
	}
}

static void _lcmusic_seek_timer(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct app_msg msg = {
		.type = MSG_LCMUSIC_EVENT,
	};
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	if (!lcmusic || !lcmusic->seek_direction)
		return;

	/* replay current url from beginning */
	_lcmusic_clear_breakpoint(lcmusic);  

	SYS_LOG_INF("%d\n", lcmusic->seek_direction);

	lcmusic->mplayer_state = MPLAYER_STATE_NORMAL;
	lcmusic->prev_music_state = 0;
	if (lcmusic->seek_direction == SEEK_FORWARD) {
		_lcmusic_force_play_next(lcmusic, false);
	} else {
		msg.cmd = MSG_LCMPLAYER_PLAY_CUR;	 
		send_async_msg(APP_ID_BTPLAYER, &msg);
	}
	lcmusic->seek_direction = SEEK_NULL;
}

static void _lcmusic_monitor_timer(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();
	struct app_msg msg = { 0 };

	if (!lcmusic)
		return;
	if (lcmusic->is_init) 
	{
		//if (btplayer_get_mode() == BTPLAYER_MODE_USB_PLAYER) 
//      	if(BTPLAYER_MODE_USB_PLAYER == lcmusic->current_play_source)
//      	{
//      		if (++lcmusic->check_usb_plug_time < 5)
//      		{
//      			//if (!fs_manager_get_volume_state("/USB:"))
//      			{
//      				if (usb_hotplug_get_otgstate(0) == 9)//OTG_STATE_A_HOST
//      				{
//      					printk("usb host ready\n");
//      					thread_timer_stop(&lcmusic->monitor_timer);
//      				}else{
//      				#ifdef CONFIG_THREAD_TIMER
//      					thread_timer_start(&lcmusic->monitor_timer, 1000, 0);
//      				#endif
//      					return;
//      				}
//      			}
//      		}
//      	}

		lcmusic->check_usb_plug_time = 0;
		lcmusic->is_init = 0;
		lcmusic->music_state = LCMUSIC_MUSIC_STATE_STOP;
		msg.type = MSG_LCMUSIC_EVENT;
		msg.cmd = MSG_LCMPLAYER_INIT;
		msg.reserve = btplayer_get_mode();
		send_async_msg(APP_ID_BTPLAYER, &msg);
		printk("lcplayer init\n");
		return;
	}

//      SYS_LOG_INF("scan info:%d--%d\n", lcmusic->scan_thread_running, lcmusic->disk_scan_over);

	/*display seek progress*/
	if (LCMUSIC_MUSIC_STATE_SEEK == lcmusic->music_state) 
	{
		if (lcmusic->seek_direction == SEEK_FORWARD) {
			//lcmusic_display_play_time(lcmusic, SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
			//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_PLAY_TIME, NULL);
		} else if (lcmusic->seek_direction == SEEK_BACKWARD) {
			//lcmusic_display_play_time(lcmusic, -SEEK_SPEED_LEVEL * (os_uptime_get_32() - start_seek_time));
			//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_PLAY_TIME, NULL);
		}
	}

#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
	if (lcmusic->num_play) 
	{
		/*no display bp track_no dearing num play*/
		lcmusic->filter_track_no = 1;
		if (++lcmusic->num_play_time > 8000 / MONITOR_TIME_PERIOD) {
			lcmusic->num_play_time = 0;
			lcmusic->num_play = 0;
			msg.type = MSG_LCMUSIC_EVENT;
			msg.cmd = MSG_LCMPLAYER_PLAY_TRACK_NO;
			send_async_msg(APP_ID_BTPLAYER, &msg);
		}
	}
#endif

	if (!lcmusic->lcplayer || lcmusic->music_state != LCMUSIC_MUSIC_STATE_PLAYING)
		return;

	lcmusic->play_time++;
	if (lcmusic->is_play_in5s) 
	{	
		if (lcmusic->play_time > 5000 / MONITOR_TIME_PERIOD) {
			lcmusic->is_play_in5s = 0;
			SYS_LOG_INF("play 5s\n");
		}
	}
	_lcmusic_esd_save_bp_info(lcmusic, 0);
	bt_player_event_notify(BTPLAYER_EVENT_PLAY_TIME, &lcmusic->music_bp_info.bp_info.time_offset, sizeof(lcmusic->music_bp_info.bp_info.time_offset));
	//lcmusic_display_play_time(lcmusic, 0);
	//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_PLAY_TIME, NULL);
	if((lcmusic->play_time%(5000/MONITOR_TIME_PERIOD)) == 1) {
		SYS_LOG_INF("bp_t=%d,bp_f=%d\n", lcmusic->music_bp_info.bp_info.time_offset, lcmusic->music_bp_info.bp_info.file_offset);
	}
}

//#todo 删除，热插拔检测
#ifdef CONFIG_SOUNDBAR_LCMUSIC
static void _lcmusic_soundbar_timer(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	/* disk in but no file or music paused, keep checking if disk pluged out */
	if (lcmusic->soundbar_check_disk_out || lcmusic->music_state == LCMUSIC_MUSIC_STATE_STOP) 
	{
		if (_check_disk_plugout()) {
			lcmusic->is_init = 1;	/* disk out, need reinitialize */
			lcmusic_exit_iterator();
			lcmusic->soundbar_check_disk_out = 0;
			lcmusic->music_state = LCMUSIC_MUSIC_STATE_ERROR;
		}
	#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&lcmusic->soundbar_disk_timer, 1000, 0);
	#endif
		return;
	}

	if (_check_disk_plugout() == false) 
	{
		/* disk in, start monitor timer to initialize */
	#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&lcmusic->monitor_timer, 0, 0);
	#endif
		return;
	}

	/* disk out, keep checking if disk pluged in */
#ifdef CONFIG_THREAD_TIMER
	thread_timer_start(&lcmusic->soundbar_disk_timer, 1000, 0);
#endif
}
#endif


void lcmusic_thread_timer_init(struct lcmusic_app_t *lcmusic)
{
#ifdef CONFIG_THREAD_TIMER
	thread_timer_init(&lcmusic->monitor_timer, _lcmusic_monitor_timer, NULL);
	thread_timer_init(&lcmusic->seek_timer, _lcmusic_seek_timer, NULL);
#ifdef CONFIG_SOUNDBAR_LCMUSIC
	thread_timer_init(&lcmusic->soundbar_disk_timer, _lcmusic_soundbar_timer, NULL);
#endif
#endif
}

void lcmusic_thread_timer_exit(struct lcmusic_app_t *lcmusic)
{
#ifdef CONFIG_THREAD_TIMER
	thread_timer_stop(&lcmusic->monitor_timer);
	thread_timer_stop(&lcmusic->seek_timer);
#ifdef CONFIG_SOUNDBAR_LCMUSIC
	thread_timer_stop(&lcmusic->soundbar_disk_timer);
#endif
#endif
}

