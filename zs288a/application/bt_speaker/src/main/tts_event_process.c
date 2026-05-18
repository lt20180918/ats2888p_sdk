/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/util.h>
#include <soc.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <sys_monitor.h>
#include <app_manager.h>
#include <input_keypad.h>
#include <tts_manager.h>
#include <sys_event.h>
#include <os_common_api.h>
#include <ui_event.h>
#include <string.h>
#include <audio_system.h>
#ifdef CONFIG_OTA_APP
#include "ota_app.h"
#endif
#include "main.h"
#include <bt_player.h>
#include <volume_manager.h>
#include <audio_policy.h>

#define MUSIC_TEMP_VOLUME 5

/*----------------------------tts event process--------------------------*/
static void _event_notify_cb(struct app_msg *msg, int result, void *not_used)
{
	if (msg && msg->ptr)
		app_mem_free(msg->ptr);
}

int tts_event_notify(uint8_t msg_cmd, char *tts_name, bool is_num_string)
{
#ifdef CONFIG_OTA_APP
	if(ota_is_in_process() == 1) {
		SYS_LOG_INF("Current in OTA, not play tts\n");
		return -1;
	}
#endif
	main_context_t *main_ctx = get_main_context();
	if(tts_manager_is_locked() && main_ctx->suspend_record.suspended) {
		if(!strncmp(tts_name, "linked.act", strlen("linked.act")) || 
			!strncmp(tts_name, "unlinked.act", strlen("unlinked.act"))) {
			memcpy(main_ctx->suspend_record.tts_name, tts_name, strlen(tts_name));
		}
		return 0;
	}

	struct app_msg  msg = {0};

	msg.type = MSG_TTS_EVENT;

	if(tts_name)
	{
		msg.ptr = app_mem_malloc(strlen(tts_name) + 1);
		if (!msg.ptr)
			return -ENOMEM;
		memset(msg.ptr, 0, strlen(tts_name) + 1);
		memcpy(msg.ptr, tts_name, strlen(tts_name));
		msg.callback = _event_notify_cb;
	}
	
	msg.cmd = msg_cmd;
	msg.reserve = is_num_string;

	return send_async_msg("main", &msg);
}


void tts_event_process(struct app_msg *msg);

/* 把这个接口的TTS播放做成立即break in的形式，且不能再被其他TTS打断 */
int tts_event_direct_notify(uint8_t msg_cmd, char *tts_name, bool is_num_string, bool block)
{
	main_context_t *main_ctx = get_main_context();
	if(SCENE_POWER_OFF == main_ctx->next_scene) {
		if(strcmp("no_pwr.act", tts_name) && strcmp("pwr_off.act", tts_name)) {
			return -1;
		}
	}

	struct app_msg  msg = {0};
	os_sem callback_sem;

	if(block) {
		os_sem_init(&callback_sem, 0, 1);
		msg.sync_sem = &callback_sem;
	}	
	
	if(tts_name)
	{
		msg.ptr = app_mem_malloc(strlen(tts_name) + 1);
		if (!msg.ptr)
			return -ENOMEM;
		memset(msg.ptr, 0, strlen(tts_name) + 1);
		memcpy(msg.ptr, tts_name, strlen(tts_name));
	}

	msg.type = MSG_TTS_EVENT;
	msg.callback = _event_notify_cb;
	msg.cmd = msg_cmd;
	msg.reserve = is_num_string;

	tts_event_process(&msg);

	if(block && msg.sync_sem) {
		SYS_LOG_INF("block to wait tts play\n");
	
		if(os_sem_take(msg.sync_sem, 100000))
			SYS_LOG_ERR("tts_event_sync_notify timeout\n");

		SYS_LOG_INF("tts play finished\n");
	}
	
	_event_notify_cb(&msg, 0, NULL);
	return 0;
}


typedef struct tts_callback_arg
{
	char file_name[8+4+1];
	os_sem *sync_sem;
}tts_callback_arg_t;

__unused static int _select_stream_type(int mode)
{
	int stream_type = AUDIO_STREAM_DEFAULT;
	switch(mode) 
	{
		case BTPLAYER_MODE_BR_MUSIC:
			stream_type = AUDIO_STREAM_MUSIC;
			break;

		case BTPLAYER_MODE_LINE_IN:
			stream_type = AUDIO_STREAM_LINEIN;
			break;

		case BTPLAYER_MODE_LE_AUDIO:
			stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;  //AUDIO_STREAM_LE_AUDIO_CALL
			break;

		case BTPLAYER_MODE_USOUND:
			stream_type = AUDIO_STREAM_USOUND;
			break;

		case BTPLAYER_MODE_SDCARD_PLAYER:
		case BTPLAYER_MODE_USB_PLAYER:
		case BTPLAYER_MODE_NOR_PLAYER:
		case BTPLAYER_MODE_RECORD:
			stream_type = AUDIO_STREAM_LOCAL_MUSIC;
			break;

		case BTPLAYER_MODE_SPDIF:
			stream_type = AUDIO_STREAM_SPDIF_RX;
			break;

		default:
			stream_type = AUDIO_STREAM_DEFAULT;
			break;
	}

	return stream_type;
}

/*
Parameters: 
	event: tts_event_e
	cb_arg: tts file name
*/
__unused static void _tts_player_callback(tts_event_e event, void** cb_arg)
{
#ifdef CONFIG_MUSIC_AVOID_TTS
	static int current_volume = 0;
	static btplayer_mode_e cur_mode = BTPLAYER_MODE_NONE;
	static int stream_type = AUDIO_STREAM_DEFAULT;
    
    #ifndef CONFIG_TTS_MIX
	static int tts_fadeout_count = 0;
    #endif

	if(!*cb_arg){
		SYS_LOG_ERR("NULL arg\n");
		return;
	}
	tts_callback_arg_t *arg = (tts_callback_arg_t*)*cb_arg;

	switch(event)
	{
		case TTS_EVENT_START_PLAY_TTS:
		{
			if(arg)
				SYS_LOG_INF("START_PLAY_TTS, file_name: %s\n", arg->file_name);
#ifndef CONFIG_TTS_MIX
			if(0 == tts_fadeout_count) {
				karaoke_palyer_bgmusic_fade_out();
				tts_fadeout_count++;
				SYS_LOG_INF("tts_fadeout_count: %d -> %d\n", tts_fadeout_count-1, tts_fadeout_count);
			}
#else
			cur_mode = btplayer_get_mode();
			if(BTPLAYER_MODE_BR_CALL != cur_mode)
			{
				stream_type = _select_stream_type(cur_mode);
				current_volume = system_volume_get(stream_type);
				SYS_LOG_INF("stream_type: %d\n", stream_type);
				SYS_LOG_INF("current_volume: %d\n", current_volume);

//				//modify music volume
//				if((AUDIO_STREAM_DEFAULT != stream_type) && (current_volume > MUSIC_TEMP_VOLUME))
//				{
//					//btplayer_set_vol(3);
//					//audio_policy_set_save_volume_to_nvram(0);
//					system_volume_set(stream_type, MUSIC_TEMP_VOLUME, false);
//					//audio_policy_set_save_volume_to_nvram(1);
//				}

				if(current_volume < MUSIC_TEMP_VOLUME)
				{
					system_volume_set(AUDIO_STREAM_TTS, MUSIC_TEMP_VOLUME, false);
				}else{
					system_volume_set(AUDIO_STREAM_TTS, current_volume, false);
				}
			}
#endif
			break;
		}

		case TTS_EVENT_STOP_PLAY_TTS:
		{
			if(arg)
				SYS_LOG_INF("STOP_PLAY_TTS, file_name: %s\n", arg->file_name);
#ifndef CONFIG_TTS_MIX
				if(!tts_player_is_playing() && 1 == tts_fadeout_count) {
					karaoke_palyer_bgmusic_fade_in();
					tts_fadeout_count--;
					SYS_LOG_INF("tts_fadeout_count: %d -> %d\n", tts_fadeout_count+1, tts_fadeout_count);
				}
#endif
				
//      		if(BTPLAYER_MODE_BR_CALL != cur_mode)
//      		{
//      			if((AUDIO_STREAM_DEFAULT != stream_type) && (current_volume > MUSIC_TEMP_VOLUME)
//      				&& (system_volume_get(stream_type) == MUSIC_TEMP_VOLUME))
//      			{
//      				SYS_LOG_INF("resume volume\n");
//      				SYS_LOG_INF("stream_type: %d\n", stream_type);
//      				if(BTPLAYER_MODE_BR_MUSIC == cur_mode)
//      				{
//      					btplayer_set_vol_sync_bt(current_volume);
//      				}
//      				else
//      				{
//      					//btplayer_set_vol(current_volume);
//      					//audio_policy_set_save_volume_to_nvram(0);
//      					system_volume_set(stream_type, current_volume, false);
//      					//audio_policy_set_save_volume_to_nvram(1);
//      				}
//
//      			}
//      		}

			if(!strcmp(arg->file_name, "pwr_off.act")){
				sys_event_notify(SYS_EVENT_CHECK_POWER_OFF_CONDITION, NULL);
			}

			if(arg->sync_sem) {
				os_sem_give(arg->sync_sem);
			}

			cur_mode = BTPLAYER_MODE_NONE;
			stream_type = AUDIO_STREAM_DEFAULT;
			current_volume = 0;
			mem_free(*cb_arg);
			*cb_arg = NULL;
			break;
		}

		default:
			break;
	}
#endif
}


__unused static void _tip_player_callback(tts_event_e event, void** cb_arg)
{
#ifdef CONFIG_MUSIC_AVOID_TTS
	static int current_volume = 0;
	static btplayer_mode_e cur_mode = BTPLAYER_MODE_NONE;
	static int stream_type = AUDIO_STREAM_DEFAULT;
	if(!*cb_arg){
		SYS_LOG_ERR("NULL arg\n");
		return;
	}
	tts_callback_arg_t *arg = (tts_callback_arg_t*)*cb_arg;
	
	switch(event)
	{
		case TTS_EVENT_START_PLAY_TIP:
		{
			if(!strcmp(arg->file_name, "warning.pcm"))
			{
				SYS_LOG_INF("START_PLAY_TIP, file_name: %s\n", arg->file_name);
			
//      			cur_mode = btplayer_get_mode();
//      			if(BTPLAYER_MODE_BR_CALL != cur_mode)
//      			{
//      				stream_type = _select_stream_type(cur_mode);
//      				current_volume = system_volume_get(stream_type);
//      				SYS_LOG_INF("stream_type: %d\n", stream_type);
//      				SYS_LOG_INF("current_volume: %d\n", current_volume);
//
//      				if((AUDIO_STREAM_DEFAULT != stream_type) && (current_volume > MUSIC_TEMP_VOLUME))
//      				{
//      				    //audio_policy_set_save_volume_to_nvram(0);
//      					system_volume_set(stream_type, MUSIC_TEMP_VOLUME, false);
//      					//audio_policy_set_save_volume_to_nvram(1);
//      				}
//      			}
			}
			break;
		}

		case TTS_EVENT_STOP_PLAY_TIP:
		{
			if(!strcmp(arg->file_name, "warning.pcm"))
			{
				SYS_LOG_INF("STOP_PLAY_TIP, file_name: %s\n", arg->file_name);
			
//      			if(BTPLAYER_MODE_BR_CALL != btplayer_get_mode())
//      			{
//      				if(AUDIO_STREAM_MUSIC == stream_type)
//      					SYS_LOG_INF("get_volume: %d\n", system_volume_get(stream_type));
//      				if((AUDIO_STREAM_DEFAULT != stream_type) && (current_volume > MUSIC_TEMP_VOLUME)
//      					&& (system_volume_get(stream_type) == MUSIC_TEMP_VOLUME))
//      				{
//      					SYS_LOG_INF("resume volume\n");
//      					SYS_LOG_INF("stream_type: %d\n", stream_type);
//      					//audio_policy_set_save_volume_to_nvram(0);
//      					system_volume_set(stream_type, current_volume, false);
//      					//audio_policy_set_save_volume_to_nvram(1);
//      				}
//      			}
			}
			cur_mode = BTPLAYER_MODE_NONE;
			stream_type = AUDIO_STREAM_DEFAULT;
			current_volume = 0;
			mem_free(*cb_arg);
			*cb_arg = NULL;
			break;
		}

		default:
			break;
	}
#endif
}

void tts_event_process(struct app_msg *msg)
{
	SYS_LOG_INF("TTS EVENT:%d. mode: %x name: %s\n",msg->cmd, msg->reserve, msg->ptr);

	switch(msg->cmd)
	{
#ifdef CONFIG_TTS_PLAYER
		case TTS_EVENT_START_PLAY_TTS:
		{
			if(!msg->ptr)
				return;

			if(strlen((char*)msg->ptr) > 12)
			{
				SYS_LOG_ERR("tts file name too long: %s\n", (char*)msg->ptr);
				return;
			}
			
			tts_callback_arg_t *cb_arg = mem_malloc(sizeof(tts_callback_arg_t));
			if(!cb_arg){
				SYS_LOG_ERR("cb_arg malloc failed\n");
				return;
			}
			memset(cb_arg, 0, sizeof(tts_callback_arg_t));
			memcpy(cb_arg->file_name, msg->ptr, 13);
			if(msg->sync_sem) {
				cb_arg->sync_sem = msg->sync_sem;
			}
			
			tts_player_play(msg->ptr, _tts_player_callback, cb_arg, UINT64_MAX, (bool)msg->reserve);
			break;
		}

		case TTS_EVENT_STOP_PLAY_TTS:
		{	
			SYS_LOG_INF("main TTS STOPPING\n");
			tts_player_stop();
			break;
		}
#endif
#ifdef CONFIG_TIP_PLAYER
		case TTS_EVENT_START_PLAY_TIP :  //按键音
		{	
			if(!msg->ptr)
				return;
			
	#ifndef CONFIG_AUDIO_INPUT_WITH_KARAOKE
			tts_callback_arg_t *cb_arg = mem_malloc(sizeof(tts_callback_arg_t));
			if(!cb_arg){
				SYS_LOG_ERR("cb_arg malloc failed\n");
				return;
			}
			memset(cb_arg, 0, sizeof(tts_callback_arg_t));
			memcpy(cb_arg->file_name, msg->ptr, 12);
			
			tip_player_play(msg->ptr, (void*)_tip_player_callback, cb_arg, UINT64_MAX);
	#endif
			break;
		}

		case TTS_EVENT_STOP_PLAY_TIP:
		{
			tip_player_stop();
			break;
		}
#endif
		default:
			break;
	}
}

