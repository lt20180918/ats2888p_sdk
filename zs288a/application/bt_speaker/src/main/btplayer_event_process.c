/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system app launcher
 */

#include <os_common_api.h>
#include <string.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <app_manager.h>
#include "app_defines.h"
#include <ui_event.h>
#include "main.h"
#ifdef CONFIG_OTA_APP
#include "ota_app.h"
#endif
#include <bt_player.h>
#include <tool_app.h>

static struct k_mutex mutex;
struct thread_timer ring_tone_timer;
static bool ring_tone_started =false;

#ifdef CONFIG_OTA_BACKEND_BLUETOOTH
extern int ota_app_init_bluetooth(void);
#endif

const static struct 
{
	btplayer_mode_e mode;
	uint8_t order;
}mode_switch_order_map[] = 
{
	{BTPLAYER_MODE_BR_MUSIC, 0},
	{BTPLAYER_MODE_LINE_IN, 1},
	{BTPLAYER_MODE_SPDIF, 2},
	{BTPLAYER_MODE_USB_PLAYER, 3},
	{BTPLAYER_MODE_SDCARD_PLAYER, 4},
	{BTPLAYER_MODE_USOUND, 5},
};

static int dynamic_mode_list[] = 
{
	BTPLAYER_MODE_BR_MUSIC,
	BTPLAYER_MODE_NONE,
	BTPLAYER_MODE_NONE,
	BTPLAYER_MODE_NONE,
	BTPLAYER_MODE_NONE,
	BTPLAYER_MODE_NONE,

	//outof specification range
	//BTPLAYER_MODE_LE_AUDIO,
};


void mode_list_insert_mode(int mode)
{
	int item_num = sizeof(mode_switch_order_map)/sizeof(mode_switch_order_map[0]);
	
	for(int i=0; i<item_num; i++)
	{
		if(mode == mode_switch_order_map[i].mode)
		{
			SYS_LOG_INF("activate mode: %d\n", mode);
			dynamic_mode_list[mode_switch_order_map[i].order] = mode;
			break;
		}
	}
}

void mode_list_remove_mode(int mode)
{
	if(BTPLAYER_MODE_BR_MUSIC == mode)
		return;

	int item_num = sizeof(mode_switch_order_map)/sizeof(mode_switch_order_map[0]);
	
	for(int i=0; i<item_num; i++)
	{
		if(mode == mode_switch_order_map[i].mode)
		{
			SYS_LOG_INF("deactivate mode: %d\n", mode);
			dynamic_mode_list[mode_switch_order_map[i].order] = BTPLAYER_MODE_NONE;
			break;
		}
	}
}

/*按顺序滚动切换到下一个应用*/
/* if scroll from a mode not in switch map, default to go bt_music */
/* cur mode is got from btplayer_get_mode, it is valid for sure */
void btplayer_mode_scroll(void)
{
	int mode_num = sizeof(dynamic_mode_list)/sizeof(dynamic_mode_list[0]);
	if(mode_num != sizeof(mode_switch_order_map)/sizeof(mode_switch_order_map[0])) {
		SYS_LOG_ERR("unmatched mode list\n");
		return;
	}
	int cur_mode = btplayer_get_mode();
	if(cur_mode >= BTPLAYER_MODE_MAX) {
		SYS_LOG_ERR("invalid mode: %d\n", cur_mode);
		return;
	}
	
	int new_mode_index = BTPLAYER_MODE_BR_MUSIC;
	for(int i=0; i<mode_num; i++) 
	{
		if(cur_mode == mode_switch_order_map[i].mode)
		{
			int index = mode_switch_order_map[i].order;
			SYS_LOG_INF("i == %d\n", i);
			for(int j=1; j<=mode_num; j++)
			{
				new_mode_index = (index+j)%mode_num;
				if(BTPLAYER_MODE_NONE != dynamic_mode_list[new_mode_index])
					break;
			}
			if(new_mode_index == index)
			{
				SYS_LOG_INF("no more mode available\n");
				return;
			}
			break;
		}
	}
	
	SYS_LOG_INF("new mode: %d", dynamic_mode_list[new_mode_index]);
	btplayer_set_mode(dynamic_mode_list[new_mode_index]);	
}

static void _ring_tone_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	SYS_LOG_INF("call ring tone\n");
	tts_event_notify(TTS_EVENT_START_PLAY_TTS, expiry_fn_arg, false);
}

static void _switch_mode_event_handle(btplayer_mode_e mode)
{
	char *p_tts = NULL;
			
	switch (mode)
	{
		case BTPLAYER_MODE_BR_MUSIC:
			p_tts = "bt_play.act";
			break;
		case BTPLAYER_MODE_LINE_IN:
			p_tts = "auxin.act";
			break;
		case BTPLAYER_MODE_LE_AUDIO:
			p_tts = "dongle.act";
			break;
		case BTPLAYER_MODE_USOUND:
			p_tts = "uac_play.act";
			break;
		case BTPLAYER_MODE_BR_CALL:
			break;
		case BTPLAYER_MODE_SDCARD_PLAYER:
            p_tts = "card_p.act";
			break;
		case BTPLAYER_MODE_USB_PLAYER:
            p_tts = "usbh_p.act";
			break;
		case BTPLAYER_MODE_SPDIF:
			p_tts = "spdif.act";
			break;

		default:
			break;
	}

	if(p_tts) {
		SYS_LOG_INF("mode tts: %s", p_tts);
		tts_event_notify(TTS_EVENT_START_PLAY_TTS, p_tts, false);
	}
	if(mode >= 0){
		ui_event_notify(SEGLED_EVENT_DISPLAY_STRING, mode);
		ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, mode);
	}
}

static void _btplayer_event_callback(btplayer_event_e event, void *param, int len, void *arg)
{
	struct app_msg  msg = {0};
	main_context_t *main_context = get_main_context();
	
	switch(event)
	{
		case BTPLAYER_EVENT_BT_READY:
		#ifdef CONFIG_OTA_BACKEND_BLUETOOTH
			ota_app_init_bluetooth();
		#endif
			break;

		case BTPLAYER_EVENT_BT_CONNECT:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "linked.act", false);
			break;
		}
		
		case BTPLAYER_EVENT_BT_DISCONNECT:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "unlinked.act", false);
			break;
		}

		case BTPLAYER_EVENT_POWEROFF_RESULT:
			msg.type = MSG_BT_POWEROFF_RESULT;
			msg.cmd = *((uint8_t *)param);
			send_async_msg("main", &msg);
			break;

		case BTPLAYER_EVENT_SWITCH_MODE:
			_switch_mode_event_handle(*((btplayer_mode_e *)param));
			break;

		case BTPLAYER_EVENT_NEW_MODE_IN:	// app decide whether to switch mode
		{
			btplayer_mode_e new_mode = *(btplayer_mode_e *)param;
			btplayer_mode_e cur_mode = btplayer_get_mode();
#ifdef CONFIG_OTA_APP			
			if(cur_mode != BTPLAYER_MODE_BR_CALL && new_mode != BTPLAYER_MODE_NONE 
				&& cur_mode != BTPLAYER_MODE_TWS_BMR 
				/* && cur_mode != BTPLAYER_MODE_AURACAST_BMR */ && !ota_is_in_process() ) 
			{
				btplayer_set_mode(new_mode);
			}
#else
			if(cur_mode != BTPLAYER_MODE_BR_CALL 
				&& cur_mode != BTPLAYER_MODE_TWS_BMR /* && cur_mode != BTPLAYER_MODE_AURACAST_BMR */
				&& new_mode != BTPLAYER_MODE_NONE) 
			{
				btplayer_set_mode(new_mode);
			}
#endif	
			else if(cur_mode == BTPLAYER_MODE_BR_CALL){	// switch last mode
				btplayer_set_mode(BTPLAYER_LAST_MODE);
			}
			else if(cur_mode == BTPLAYER_MODE_BR_MUSIC && new_mode == BTPLAYER_MODE_NONE){	//bt disconnected
				SYS_LOG_INF("new_mode: BTPLAYER_MODE_NONE\n");
				btplayer_mode_scroll();
			}
			break;
		}

		case BTPLAYER_EVENT_PHONE_SWITCH:
		{
			btplayer_phone_switch(*(u16_t*)param);
			break;
		}

		case BTPLAYER_EVENT_MEDIA_START:
		{
			main_context->btplayer_media_state = BTPLAYER_STATE_PLAYING;
			uint32_t event = BTPLAYER_STATE_PLAYING | SEGLED_MEDIA_ICON_MARK;
			ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, event);
			break;
		}

		case BTPLAYER_EVENT_MEDIA_PAUSE:
		{
			main_context->btplayer_media_state = BTPLAYER_STATE_STOPPED;
			uint32_t event = BTPLAYER_STATE_PAUSED | SEGLED_MEDIA_ICON_MARK;
			ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, event);
			break;
		}

		case BTPLAYER_EVENT_MEDIA_PREV:
			break;

		case BTPLAYER_EVENT_MEDIA_NEXT:
			break;

		case BTPLAYER_EVENT_MEDIA_NO_SOURCE:
		{
			SYS_LOG_INF("no media source file\n");
			//btplayer_mode_scroll();
			/*play tts to notify that no media source file available*/
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "no_music.act", false);
			break;
		}

		case BTPLAYER_EVENT_DISK_FULL:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "diskfull.act", false);
			break;
		}

		case BTPLAYER_EVENT_MIC_MUTE_ON:
			break;

		case BTPLAYER_EVENT_MIC_MUTE_OFF:
			break;

		case BTPLAYER_EVENT_VOLUME_MAX:			
		case BTPLAYER_EVENT_VOLUME_MIN:
		{
			if(!main_context->system_status.volume_boundary_reached){
				main_context->system_status.volume_boundary_reached = true;
				SYS_LOG_INF("now its time to play \"warning.pcm\"\n");
				//tts_event_notify(TTS_EVENT_START_PLAY_TIP, "warning.pcm", false);
			}	
			break;
		}
		case BTPLAYER_EVENT_CALL_INCOMING:
			break;

		case BTPLAYER_EVENT_CALL_PHONE_NUM:
		{
			break;
		}
			
			
		case BTPLAYER_EVENT_CALL_RING_START:
		{
			SYS_LOG_INF("BTPLAYER_EVENT_CALL_RING_START\n");
			if(false == ring_tone_started)
			{
				if(len <= 15)
				{
					char phone_num[16];
					memset(phone_num, 0, sizeof(phone_num));
					strncpy(phone_num, param, len);
					SYS_LOG_INF("phone_num[%d]: %s", len, phone_num);
					tts_event_notify(TTS_EVENT_START_PLAY_TTS, phone_num, true);
					thread_timer_init(&ring_tone_timer, _ring_tone_handle, "calling.mp3");
					thread_timer_start(&ring_tone_timer, 5000, 5000);
					ring_tone_started = true;
				}
				else
				{
					SYS_LOG_ERR("invalid phone number length\n");
				}
			}
			break;
		}

		case BTPLAYER_EVENT_CALL_RING_STOP:
		{	
			SYS_LOG_INF("BTPLAYER_EVENT_CALL_RING_STOP\n");
			if (ring_tone_started){
				thread_timer_stop(&ring_tone_timer);
				tts_event_notify(TTS_EVENT_STOP_PLAY_TTS, NULL, false);
				ring_tone_started = false;
			}
			break;
		}

		case BTPLAYER_EVENT_UAC_DOWNLOAD_STRAT:
		{
			if(btplayer_get_mode() != BTPLAYER_MODE_USOUND && 
				BTPLAYER_MODE_TWS_BMR != btplayer_get_mode() 
				/*&&BTPLAYER_MODE_AURACAST_BMR != btplayer_get_mode()*/)
			{
				btplayer_set_mode(BTPLAYER_MODE_USOUND);
			}
			break;
		}

		case BTPLAYER_EVENT_UAC_DOWNLOAD_STOP:
		{
			break;
		}

		case BTPLAYER_EVENT_PLAY_TOTAL_NUM:
		{	
			printk("total num:%d\n", (*(u16_t*)param));
			break;
		}

		case BTPLAYER_EVENT_PLAY_NUM:
		{
			printk("play num:%d\n", (*(u16_t*)param));
			break;
		}

		case BTPLAYER_EVENT_PLAY_TIME:
		{
			printk("play time:%d\n", (*(int*)param));
			break;
		}

		case BTPLAYER_EVENT_READY_TO_INIT_TOOL_APP:
		{
			mode_list_remove_mode(BTPLAYER_MODE_USOUND);
			if(BTPLAYER_MODE_USOUND == btplayer_get_mode())
			{
				btplayer_mode_scroll();
			}

			tool_init();
			break;
		}

		/* tws */
		case BTPLAYER_EVENT_TWS_MESSAGE:
		case BTPLAYER_EVENT_TWS_CONNECTED:
		case BTPLAYER_EVENT_TWS_RECONNECTED:
		case BTPLAYER_EVENT_TWS_DISCONNECTED:
		case BTPLAYER_EVENT_TWS_BMR_DISABLE:
		{
			tws_event_notify(event, param, len);
			break;
		}

		default:
			break;
	}	
}


int launch_btplayer(void)
{
	SYS_LOG_INF("to invoke btplayer_init\n");
	btplayer_init(_btplayer_event_callback, NULL);
	k_mutex_init(&mutex);

	//btplayer_set_mode(BTPLAYER_MODE_LINE_IN);
	mode_list_insert_mode(BTPLAYER_MODE_SPDIF);	//默认增加SPDIF应用;
	btplayer_set_mode(BTPLAYER_MODE_BR_MUSIC);

	return 0;
}


