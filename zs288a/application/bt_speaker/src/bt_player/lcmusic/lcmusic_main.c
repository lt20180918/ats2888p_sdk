/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief lcmusic app main.
 */

#include "lcmusic.h"
#include "tts_manager.h"
#include <bt_manager.h>
#ifdef CONFIG_PROPERTY
#include "property_manager.h"
#endif

static struct lcmusic_app_t *p_local_music = NULL;


u8_t lcmusic_get_play_state(const char *dir)
{
	if(!p_local_music){
		SYS_LOG_INF("lcmusic not init yet\n");
		return LCMUSIC_MUSIC_STATE_NULL;
	}
		
	if (memcmp(dir, "/SD:", strlen("/SD:")) == 0)
		return p_local_music->sd_music_init_state;
	else if (memcmp(dir, "/USB:", strlen("/USB:")) == 0)
		return p_local_music->uhost_music_init_state;
	else if (memcmp(dir, "/NOR:", strlen("/NOR:")) == 0)
		return p_local_music->nor_music_init_state;
	else if (memcmp(dir, "/NAND:", strlen("/NAND:")) == 0)
		return p_local_music->nand_music_init_state;
	else {
		SYS_LOG_INF("dir :%s error\n", dir);
		return LCMUSIC_MUSIC_STATE_PLAYING;
	}
}

/*
4种播放介质，将当前music_state保存在介质对应的变量中
*/
void lcmusic_store_play_state(const char *dir)
{
	if (memcmp(dir, "/SD:", strlen("/SD:")) == 0)
		p_local_music->sd_music_init_state = p_local_music->music_state;
	else if (memcmp(dir, "/USB:", strlen("/USB:")) == 0)
		p_local_music->uhost_music_init_state = p_local_music->music_state;
	else if (memcmp(dir, "/NOR:", strlen("/NOR:")) == 0)
		p_local_music->nor_music_init_state = p_local_music->music_state;
	else if (memcmp(dir, "/NAND:", strlen("/NAND:")) == 0)
		p_local_music->nand_music_init_state = p_local_music->music_state;
	else {
		SYS_LOG_INF("dir :%s error\n", dir);
	}
}

//void lcmusic_set_play_mode(u8_t play_mode)
//{
//	p_local_music->lcmusic_play_mode = play_mode;
//}

static void _lcmusic_restore_play_state(void)
{
	if(p_local_music)
	{
		p_local_music->is_init = 1;
#ifdef CONFIG_THREAD_TIMER
		thread_timer_start(&p_local_music->monitor_timer, 10, 0);
#endif
	}
}

static void _lcmusic_auracast_switch_handler(struct thread_timer *ttimer,
				   void *expiry_fn_arg){
	if (!p_local_music) {
		return;
	}
	if(!p_local_music->lcplayer && auracast_bms_source_inited()){
		SYS_LOG_INF("notify lcmusic stop\n");
		btplayer_auracast_bms_to_bmr();
	}
}

static int _lcmusic_init(void)
{
	if (p_local_music)
		return 0;

	p_local_music = app_mem_malloc(sizeof(struct lcmusic_app_t));
	if (!p_local_music) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}

#ifdef CONFIG_RECORDER
	recorder_start_stop(0);
#endif
	memset(p_local_music, 0, sizeof(struct lcmusic_app_t));

	p_local_music->sd_music_init_state = LCMUSIC_MUSIC_STATE_PLAYING;
  	p_local_music->uhost_music_init_state = LCMUSIC_MUSIC_STATE_PLAYING;
	p_local_music->nor_music_init_state = LCMUSIC_MUSIC_STATE_PLAYING;
	p_local_music->nand_music_init_state = LCMUSIC_MUSIC_STATE_PLAYING;
//	p_local_music->lcmusic_play_mode = MPLAYER_REPEAT_ALL_MODE;
	p_local_music->mplayer_mode = property_get_int("LCMUSIC_PLAY_MODE", 0);
	SYS_LOG_INF("play mode:%d", p_local_music->mplayer_mode);

	p_local_music->current_play_source = btplayer_get_mode();
	switch(p_local_music->current_play_source)
	{
		case BTPLAYER_MODE_SDCARD_PLAYER:
			strcpy(p_local_music->cur_dir,"/SD:/");
			break;
		case BTPLAYER_MODE_USB_PLAYER:
			strcpy(p_local_music->cur_dir,"/USB:/");
			break;
		case BTPLAYER_MODE_NOR_PLAYER:
			strcpy(p_local_music->cur_dir,"/NOR:/");
			break;
	}
	SYS_LOG_INF("current path: %s",p_local_music->cur_dir);
	
	//"/SD:/"
	//snprintf(p_local_music->cur_dir, sizeof(p_local_music->cur_dir), "%s", dir);

	/* resume track_no */
	lcmusic_bpinfo_resume(p_local_music->cur_dir, &p_local_music->music_bp_info);

	lcmusic_thread_timer_init(p_local_music);
	
	thread_timer_init(&p_local_music->broadcast_switch_timer, _lcmusic_auracast_switch_handler, NULL);

	_lcmusic_restore_play_state();

	SYS_LOG_INF("lcmusic init ok\n");
	return 0;
}

static int _lcmusic_exit(void)
{
	if (!p_local_music)
		goto exit;

	lcmusic_thread_timer_exit(p_local_music);

	lcmusic_bp_info_save(p_local_music);

	lcmusic_stop_play(p_local_music, false);

	thread_timer_stop(&p_local_music->broadcast_switch_timer);

	lcmusic_exit_iterator();

	if (p_local_music->scan_stack)
	{
		mem_free(p_local_music->scan_stack);
		p_local_music->scan_stack = NULL;		
	}

	app_mem_free(p_local_music);

	p_local_music = NULL;

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

exit:
	SYS_LOG_INF("lcmusic exit ok\n");
	return 0;
}


/*/SD://cluster:2/864/12992420/aaaa.mp3*/
void lcmusic_get_song_name(char **song_name, uint16_t *str_len)
{
	uint16_t temp_len = 0;
	uint16_t len = 0;

	if (!p_local_music)
		return;

	len = strlen(p_local_music->cur_url);
	while (len) 
	{
		if (p_local_music->cur_url[--len] == '/') {
			*song_name = p_local_music->cur_url + len + 1;
			break;
		}
	}
	/*remove file format*/
	if (len) 
	{
		temp_len = strlen(*song_name);
		while (--temp_len) {
			if (*(*song_name + temp_len) == '.') {
				*str_len = temp_len;
				break;
			}
		}
	}

	SYS_LOG_INF("cur_url:%s, file_name:%s, strlen:%d\n", p_local_music->cur_url, *song_name, *str_len);
}

// 去掉这些API
#if 0
void lcmusic_start_player(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_PLAYING,
	};
	SYS_LOG_INF("music_state=%d\n", p_local_music->music_state);

	if (!p_local_music || p_local_music->music_state == LCMUSIC_MUSIC_STATE_PLAYING)
		return;

	send_async_msg(APP_ID_BTPLAYER, &msg);
}

void lcmusic_stop(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_PAUSE,
	};
	SYS_LOG_INF("music_state=%d\n", p_local_music->music_state);

	if (!p_local_music)
		return;
	send_async_msg(APP_ID_BTPLAYER, &msg);
}

void lcmusic_play_or_pause(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
	};

	if (!p_local_music)
		return;

	SYS_LOG_INF("music_state=%d\n", p_local_music->music_state);

	if (p_local_music->music_state == LCMUSIC_MUSIC_STATE_STOP) {
		msg.cmd = MSG_LCMPLAYER_PLAY_PLAYING;
	}
	else if (p_local_music->music_state == LCMUSIC_MUSIC_STATE_PLAYING) {
		msg.cmd = MSG_LCMPLAYER_PLAY_PAUSE;
	}
	else
		return;
	
	send_async_msg(APP_ID_BTPLAYER, &msg);
}
void lcmusic_restart_play(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_PLAYING,
	};

	if (!p_local_music || p_local_music->music_state == LCMUSIC_MUSIC_STATE_STOP)
		return;

	lcmusic_stop();
	send_async_msg(APP_ID_BTPLAYER, &msg);
	SYS_LOG_INF("\n");
}

void lcmusic_play_next(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_NEXT,
	};

	if (!p_local_music)
		return;

	send_async_msg(APP_ID_BTPLAYER, &msg);

	SYS_LOG_INF("play next\n");
}
void lcmusic_play_prev(void)
{
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_PREV,
	};

	if (!p_local_music)
		return;

	send_async_msg(APP_ID_BTPLAYER, &msg);

	SYS_LOG_INF("play prev\n");
}
void lcmusic_set_play_mode(void)
{
	if (!p_local_music)
		return;
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_SET_PLAY_MODE,
	};

	send_async_msg(APP_ID_BTPLAYER, &msg);

	SYS_LOG_INF("mode:%d\n", p_local_music->mplayer_mode);

}
uint8_t lcmusic_get_play_mode(void)
{
	SYS_LOG_INF("play mode:%d\n", p_local_music->lcmusic_play_mode);
	return p_local_music->lcmusic_play_mode;
}

/*移到media.c*/
void lcmusic_vol_adjust(bool is_add)
{
	if (!p_local_music)
		return;
	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_PLAY_VOLDOWN,
	};

	if (is_add)
		msg.cmd = MSG_LCMPLAYER_PLAY_VOLUP;

	send_async_msg(APP_ID_BTPLAYER, &msg);

	SYS_LOG_INF("mode:%d\n", is_add);
}

/* deprecated */
void lcmusic_vol_sync(int music_vol)
{
	if (!p_local_music)
		return;

	struct app_msg msg = {
		.type = MSG_INPUT_EVENT,
		.cmd = MSG_LCMPLAYER_VOL_SYNC_EVENT,
		.value = music_vol,
	};
	send_async_msg(APP_ID_BTPLAYER, &msg);
}

//#fixme
//not available yet
void lcmusic_seek(int seek_time, int cur_time, bool relative_seek)
{
	if(!p_local_music)
		return;

	struct app_msg msg = {
		.type = MSG_MEDIA_EVENT,
	};

	msg.cmd = MSG_LCMPLAYER_SEEK_TIME;
	msg.value = seek_time;
	
	send_async_msg(APP_ID_BTPLAYER, &msg);
}
#endif 

void lcmusic_get_song_bp(uint32_t *total_time, int *cur_time)
{
	if (!p_local_music)
		return;
	*total_time = p_local_music->music_bp_info.total_time;
	*cur_time = p_local_music->music_bp_info.bp_info.time_offset;
}

bool lcmusic_is_playing(void)
{
	if (p_local_music && p_local_music->music_state == LCMUSIC_MUSIC_STATE_PLAYING)
		return true;
	return false;
}

static int _lcmusic_proc_msg(struct app_msg *msg)
{
	switch (msg->type) 
	{
		case MSG_MEDIA_EVENT:
			lcmusic_media_event_proc(msg);
			break;
		case MSG_LCMUSIC_EVENT:	//仅用于LCMUSIC内部传递消息
			lcmusic_event_proc(msg);
			break;
		case MSG_TTS_EVENT:	/*#todo no tts to be processed here*/
			//lcmusic_tts_event_proc(msg);
			break;
		case MSG_BT_EVENT:
			lcmusic_bt_event_proc(msg);
			break;
		default:
			SYS_LOG_ERR("msg_type error: 0x%x!\n", msg->type);
			break;
	}
	
	return 0;
}

struct lcmusic_app_t *lcmusic_get_app(void)
{
	return p_local_music;
}

typedef struct state_map
{
	u32_t lcmusic_play_state;
	u32_t main_ui_state;
}state_map_t;

static const state_map_t lcmusic_map[] = {
	{LCMUSIC_MUSIC_STATE_NULL, BTPLAYER_STATE_NONE},
	{LCMUSIC_MUSIC_STATE_PLAYING, BTPLAYER_STATE_PLAYING},
	{LCMUSIC_MUSIC_STATE_STOP, BTPLAYER_STATE_PAUSED},
	{LCMUSIC_MUSIC_STATE_SEEKFW, BTPLAYER_STATE_SEEKFW_START},
	{LCMUSIC_MUSIC_STATE_SEEKBW, BTPLAYER_STATE_SEEKBW_START},
	{LCMUSIC_MUSIC_STATE_ERROR, BTPLAYER_STATE_ERROR},
	
	{0xffffffff, 0},
};

//#fixme
/*需要添加seek标志位*/
static u32_t _lcmusic_get_state(void)
{
	struct lcmusic_app_t *lcmusic_context = lcmusic_get_app();
	u32_t lcmusic_state = 0;
	
	int index=0;
	SYS_LOG_DBG("current music_state:0x%x\n",lcmusic_context->music_state);
	while(0xffffffff != lcmusic_map[index].lcmusic_play_state)
	{
		if(lcmusic_map[index].lcmusic_play_state & lcmusic_context->music_state)
		{
			lcmusic_state |= lcmusic_map[index].main_ui_state;
		}
		
		index++;
	}	
	return lcmusic_state;
}



BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_SDCARD_PLAYER, BTPLAYER_SDCARD_PLAYER_PRIORITY, _lcmusic_init, _lcmusic_exit, _lcmusic_proc_msg, _lcmusic_get_state);
BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_USB_PLAYER, BTPLAYER_USB_PLAYER_PRIORITY, _lcmusic_init, _lcmusic_exit, _lcmusic_proc_msg, _lcmusic_get_state);
#ifdef CONFIG_DISK_ACCESS_NOR
//BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_NOR_PLAYER, BTPLAYER_NOR_PLAYER_PRIORITY, _lcmusic_init, _lcmusic_exit, _lcmusic_proc_msg, _lcmusic_get_state);
#endif


