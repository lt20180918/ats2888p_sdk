/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief usound app main.
 */

#include "usound.h"
#include <stream.h>
#ifdef CONFIG_ESD_MANAGER
#include "esd_manager.h"
#endif

#ifdef CONFIG_PROPERTY
#include "property_manager.h"
#endif
#ifdef CONFIG_USB_UART_CONSOLE
#include <drivers/console/uart_usb.h>
#endif

#ifdef CONFIG_TOOL
#include "tool_app.h"
#endif

#ifdef CONFIG_LIVE_UPLOAD
#include "../live/live.h"
#endif

static usound_context_t *p_usound_context;


static void _usound_delay_resume(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	SYS_LOG_INF("playing %d\n", p_usound_context->playing);
#ifdef CONFIG_USOUND_SPEAKER
	if (!p_usound_context->playing) {
		//usb_hid_pause_play(); // media pause
	}
#endif
	usound_download_start_play();

}

static void _usound_restore_play_state(void)
{
	u8_t init_play_state = USOUND_STATUS_PLAYING; //USOUND_STATUS_PLAYING
#ifdef CONFIG_ESD_MANAGER
	if (esd_manager_check_esd()) {
		esd_manager_restore_scene(TAG_PLAY_STATE, &init_play_state, 1);
	}
#endif

	if (init_play_state == USOUND_STATUS_PLAYING) {
		if (thread_timer_is_running(&p_usound_context->monitor_timer)) {
			thread_timer_stop(&p_usound_context->monitor_timer);
		}
		thread_timer_init(&p_usound_context->monitor_timer, _usound_delay_resume, NULL);
		thread_timer_start(&p_usound_context->monitor_timer, 1000, 0);
	}else{
		if (auracast_bms_source_inited()) {
			btplayer_auracast_bms_to_bmr();
		}
	}

	SYS_LOG_INF("%d\n", init_play_state);
}

/*usb audio callback*/
static void _usb_audio_event_callback_handle(uac_event_e event, int param, u8_t chan_num)
{
	usound_context_t *usound = usound_get_context();
	struct app_msg msg = { 0 };

	switch (event)
	{
		case UAC_EVE_HOST_MUTE:
		{
			SYS_LOG_INF("Host Set Mute");
			audio_system_set_stream_mute(AUDIO_STREAM_USOUND, 1);
			break;
		}

		case UAC_EVE_HOST_UNMUTE:
		{
			SYS_LOG_INF("Host Set UnMute");
			audio_system_set_stream_mute(AUDIO_STREAM_USOUND, 0);
			break;
		}

		case UAC_EVE_HOST_VOL_CHANGE:
		{
			static int last_vol_db = 0xFF, try_num = 0;
			int volume_db = param;
			u8_t volume_level = audio_policy_get_volume_level_by_db(AUDIO_STREAM_USOUND, volume_db);
			if(abs(volume_db) >= abs(-600))
				volume_level = 0;
			SYS_LOG_INF("req type %d, volume_level(db): %d level %d volume_req_level %d \n", p_usound_context->volume_req_type, volume_db, volume_level, p_usound_context->volume_req_level);
			if (p_usound_context->volume_req_type) {
				if(p_usound_context->volume_req_type == USOUND_VOLUME_INC) {
					if(volume_db == 0) {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
						bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
						//fix pc dont display volume 100
						usb_hid_volume_up();
						usb_hid_volume_up();
						usb_hid_volume_up();
					}
					else if(p_usound_context->volume_req_level +1 > volume_level) {
						usb_hid_volume_up();
					}
					else if(p_usound_context->volume_req_level +1 == volume_level) {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
					}
					else {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
					}

					if(volume_level > p_usound_context->volume_req_level)
						volume_level = p_usound_context->volume_req_level;
					usound->current_volume_level = volume_level;
					system_volume_set(AUDIO_STREAM_USOUND, volume_level, false);
					app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));
				}
				else if(p_usound_context->volume_req_type == USOUND_VOLUME_DEC) {
					if(p_usound_context->volume_req_level < volume_level) {
						usb_hid_volume_down();
					}
					else if(p_usound_context->volume_req_level == volume_level) {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
					}
					else {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
					}
					if (volume_level == 0) {
						bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
					}
					usound->current_volume_level = volume_level;
					system_volume_set(AUDIO_STREAM_USOUND, volume_level, false);
					app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));
				}

				if(last_vol_db == volume_db) {	// avoid control volume forever.
					try_num ++;
					SYS_LOG_INF("volume is same! try %d", try_num);
					if(try_num > 5) {
						p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
					}
				}
				else {
					last_vol_db = volume_db;
					try_num = 0;
				}
			}
			else {
				system_volume_set(AUDIO_STREAM_USOUND, volume_level, true);
				app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));
				p_usound_context->current_volume_level = volume_level;
				p_usound_context->volume_req_type = USOUND_VOLUME_NONE;
			}
			break;
		}

		case UAC_EVE_STREAM_START:
		{
			SYS_LOG_INF("callback stream start\n");
			msg.type = MSG_USOUND_EVENT;
			msg.cmd = MSG_USOUND_STREAM_START;
			send_async_msg(APP_ID_BTPLAYER, &msg);
			break;
		}

		case UAC_EVE_STREAM_STOP:
		{
			SYS_LOG_INF("callback stream stop\n");
			msg.type = MSG_USOUND_EVENT;	/*merge to media_event?*/
			msg.cmd = MSG_USOUND_STREAM_STOP;
			send_async_msg(APP_ID_BTPLAYER, &msg);
			break;
		}

		case UAC_EVE_STREAM_PAUSE:
		{
			if(usound->rec_play_pause) {
				audio_record_pause(usound->audio_record);
				SYS_LOG_INF("usound record pause");
				usound->rec_play_pause = 0;
			}
			break;
		}

		case UAC_EVE_STREAM_RESUME:
		{
			if(!usound->rec_play_pause) {
				/**drop stream data before */
				audio_record_flush(usound->audio_record);

				SYS_LOG_INF("usound record resume %d %d", usound->sample_bits, param);
				if(usound->sample_bits == param) {
					audio_record_resume(usound->audio_record);
				}
				else {
					usound_upload_stop_play();
					usound_upload_start_play(param);
					usound->sample_bits = param;
				}

				usound->rec_play_pause = 1;
			}
			break;
		}

		default:
			break;
	}
}

static void _usound_auracast_switch_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	if (!p_usound_context) {
		return;
	}
	if(!p_usound_context->playing && auracast_bms_source_inited()){
		SYS_LOG_INF("notify usound stop\n");
		btplayer_auracast_bms_to_bmr();
	}
}

static int _usound_init(void)
{
//	if(HOTPLUG_IN != hotplug_manager_get_state(HOTPLUG_USB_DEVICE))
//		return -1;

	if (p_usound_context)
		return 0;

	p_usound_context = app_mem_malloc(sizeof(usound_context_t));
	if (!p_usound_context) {

		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
#ifndef CONFIG_LIVE_UPLOAD
    #ifdef CONFIG_DVFS
	dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "usound");
    #endif
#endif
#ifdef CONFIG_USB_UART_CONSOLE
	if (uart_usb_is_enabled()) {
		uart_usb_uninit();	//close usb uart
	}
#endif

	memset(p_usound_context, 0, sizeof(usound_context_t));
#ifdef CONFIG_LIVE_UPLOAD
	usound_bg_info_t *usound_bg_info = live_get_usound_bg_info();
	system_volume_set(AUDIO_STREAM_USOUND, usound_bg_info->volume_level, false);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));
#endif
	p_usound_context->current_volume_level = audio_system_get_stream_volume(AUDIO_STREAM_USOUND);
	SYS_LOG_INF("usound vol: %d", p_usound_context->current_volume_level);
	audio_system_set_stream_volume(AUDIO_STREAM_USOUND, p_usound_context->current_volume_level);
#ifndef CONFIG_LIVE_UPLOAD
	uac_hal_init(_usb_audio_event_callback_handle);
#else
	live_register_uac_cb(_usb_audio_event_callback_handle);
#endif
	_usound_restore_play_state();
#ifndef CONFIG_LIVE_UPLOAD
	usound_upload_start_play(32);
	audio_record_pause(p_usound_context->audio_record);
	p_usound_context->rec_play_pause = 0;
#endif
	thread_timer_init(&p_usound_context->broadcast_switch_timer, _usound_auracast_switch_handler, NULL);
	SYS_LOG_INF("init ok\n");
	return 0;
}

static int _usound_exit(void)
{
	if (!p_usound_context)
		goto exit;

	if (thread_timer_is_running(&p_usound_context->monitor_timer)) {
		thread_timer_stop(&p_usound_context->monitor_timer);
	}

	if (p_usound_context->playing) {
		//usb_hid_pause_play(); //media pause
	}
#ifndef CONFIG_LIVE_UPLOAD
	usound_upload_stop_play();
#endif
	usound_download_stop_play();
#ifndef CONFIG_LIVE_UPLOAD
	uac_hal_deinit();
#endif
	if (thread_timer_is_running(&p_usound_context->broadcast_switch_timer))
		thread_timer_stop(&p_usound_context->broadcast_switch_timer);

	app_mem_free(p_usound_context);

	p_usound_context = NULL;

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

#ifdef CONFIG_USB_UART_CONSOLE
	if (uart_usb_is_enabled()
	#ifdef CONFIG_USB_HOTPLUG
		&& hotplug_manager_get_state(HOTPLUG_USB_DEVICE) == HOTPLUG_IN
	#endif
		) {
		uart_usb_init();
	}
#endif
#ifndef CONFIG_LIVE_UPLOAD
    #ifdef CONFIG_DVFS
    dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "usound");
    #endif
#endif
exit:

	SYS_LOG_INF("exit ok\n");
	return 0;
}

static int _usound_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("msg type %d, cmd %d", msg->type, msg->cmd);
	if(!p_usound_context)
		return 0;
	
	switch (msg->type)
	{
		case MSG_MEDIA_EVENT:
			usound_media_event_proc(msg);
			break;

		case MSG_USOUND_EVENT:
			usound_event_proc(msg);
			break;

		case MSG_BT_EVENT:
			usound_bt_event_proc(msg);
			break;

		default:
			SYS_LOG_ERR("error: 0x%x!\n", msg->type);
			break;
	}
	
	return 0;
}

usound_context_t *usound_get_context(void)
{
	return p_usound_context;
}

static uint32_t _usound_get_state()
{
	usound_context_t *usound = usound_get_context();

	if (!usound)
		return BTPLAYER_STATE_NONE;

	if (usound->playing)
		return BTPLAYER_STATE_PLAYING;
	else
		return BTPLAYER_STATE_PAUSED;
}


BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_USOUND, BTPLAYER_USOUND_PRIORITY, _usound_init, _usound_exit,
		_usound_proc_msg, _usound_get_state);

