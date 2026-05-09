/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "live.h"
#include "bt_player_private.h"
#ifdef CONFIG_DVFS
#include "drivers/dvfs.h"
#endif
#include <sys_manager.h>
#include <soc_pm.h>

static u8_t tws_mode = 0;
static live_context_t *p_live_context = NULL;

live_context_t* live_get_context(void)
{
	return p_live_context;
}


static int _live_exit(void);

static void _live_usb_audio_event_callback_handle(uac_event_e event, int param, u8_t chan_num)
{
	live_context_t *live = live_get_context();
	u8_t transmit_to_uac = 0;
	struct app_msg msg = { 0 };

	switch (event) {
	case UAC_EVE_HOST_MUTE:
		{
			SYS_LOG_INF("Host Set Mute");
			live->usound_bg_info.mute = 1;
			transmit_to_uac = 1;
			break;
		}

	case UAC_EVE_HOST_UNMUTE:
		{
			SYS_LOG_INF("Host Set UnMute");
			live->usound_bg_info.mute = 0;
			transmit_to_uac = 1;
			break;
		}

	case UAC_EVE_HOST_VOL_CHANGE:
		{
			int volume_db = param;
			u8_t volume_level = audio_policy_get_volume_level_by_db(AUDIO_STREAM_USOUND, volume_db);
			if (abs(volume_db) >= abs(-600))
				volume_level = 0;
			SYS_LOG_INF("volume_level(db): %d level %d\n", volume_db, volume_level);

			system_volume_set(AUDIO_STREAM_USOUND_LIVE_DOWN, volume_level, true);
			live->current_volume_level = volume_level;
			live->volume_req_type = 0;

			live->usound_bg_info.volume_level = volume_level;
			transmit_to_uac = 1;
			break;
		}

	case UAC_EVE_STREAM_START:
		{
			SYS_LOG_INF("callback stream start\n");
#ifdef CONFIG_SUPPORT_UAC_MIX
			if (!tws_mode) {
				msg.type = MSG_LIVE_EVENT;
				msg.cmd = MSG_LIVE_STREAM_START;
				send_async_msg(APP_ID_BTPLAYER, &msg);
			}
			else
#endif
			{
				live->usound_bg_info.download_start = 1;
				transmit_to_uac = 1;
				bt_player_event_notify(BTPLAYER_EVENT_UAC_DOWNLOAD_STRAT, NULL, 0);
			}
			break;
		}

	case UAC_EVE_STREAM_STOP:
		{
			SYS_LOG_INF("callback stream stop\n");
#ifdef CONFIG_SUPPORT_UAC_MIX
			msg.type = MSG_LIVE_EVENT;
			msg.cmd = MSG_LIVE_STREAM_STOP;
			send_async_msg(APP_ID_BTPLAYER, &msg);

			if(tws_mode)
#endif
			{
				live->usound_bg_info.download_start = 0;
				transmit_to_uac = 1;
				bt_player_event_notify(BTPLAYER_EVENT_UAC_DOWNLOAD_STOP, NULL, 0);
			}
			break;
		}

	case UAC_EVE_STREAM_PAUSE:
		{
			if (live->rec_play_pause) {
				msg.type = MSG_LIVE_EVENT;
				msg.cmd = MSG_LIVE_UPLOAD_STOP;
				send_async_msg(APP_ID_BTPLAYER, &msg);
				SYS_LOG_INF("usound upload pause");
				live->rec_play_pause = 0;
			}
			break;
		}

	case UAC_EVE_STREAM_RESUME:
		{
			if (tws_mode) {
				SYS_LOG_INF("tws mode, not support upload");
				live->rec_play_pause = 1;
			}else if(!live->rec_play_pause) {
				/**drop stream data before */
				SYS_LOG_INF("usound upload resume param:%d\n", param);
				msg.type = MSG_LIVE_EVENT;
				msg.cmd = MSG_LIVE_UPLOAD_RESTART;
				send_async_msg(APP_ID_BTPLAYER, &msg);
				live->rec_play_pause = 1;
			}
			break;
		}

	case UAC_EVE_SWITCH_CDC_ENUM:
		{
			_live_exit();	// remove uac enum
			bt_player_event_notify(BTPLAYER_EVENT_READY_TO_INIT_TOOL_APP, NULL, 0);
			break;
		}

	case UAC_EVE_SWITCH_ADFU:
		{
//        		struct app_msg  msg = {0};
//        		msg.type = MSG_REBOOT;
//        		msg.cmd = REBOOT_REASON_FACTORY_RESTORE;
//        		send_async_msg("main", &msg);
			sys_pm_reboot(REBOOT_TYPE_GOTO_ADFU);
			break;
		}

	default:
		break;
	}

	if (transmit_to_uac) {
		if (btplayer_get_mode() == BTPLAYER_MODE_USOUND) {
			if (live->cb) {
				live->cb(event, param, chan_num);
			}
			return;
		}
	}
}

static int _live_init(void)
{
//	if (HOTPLUG_IN != hotplug_manager_get_state(HOTPLUG_USB_DEVICE))
//		return -1;

	if (p_live_context)
		return 0;

	p_live_context = app_mem_malloc(sizeof(live_context_t));
	if (!p_live_context) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
#ifdef CONFIG_DVFS
//	dvfs_set_level(DVFS_LEVEL_PERFORMANCE, "live");
#endif

#ifdef CONFIG_USB_UART_CONSOLE
	if (uart_usb_is_enabled()) {
		uart_usb_uninit();  //close usb uart
	}
#endif

	memset(p_live_context, 0, sizeof(live_context_t));

	p_live_context->current_volume_level = audio_system_get_stream_volume(AUDIO_STREAM_USOUND);
	SYS_LOG_INF("usound vol: %d", p_live_context->current_volume_level);
	audio_system_set_stream_volume(AUDIO_STREAM_USOUND, p_live_context->current_volume_level);
	p_live_context->usound_bg_info.volume_level = p_live_context->current_volume_level;

	uac_hal_init(_live_usb_audio_event_callback_handle);

	//_live_upload_start_play();
	p_live_context->rec_play_pause = 0;

	SYS_LOG_INF("init ok\n");
	return 0;
}

static int _live_exit(void)
{
	if (!p_live_context)
		goto exit;
#ifdef CONFIG_SUPPORT_UAC_MIX
	live_download_stop_play();
#endif
	live_upload_stop_play();

	uac_hal_deinit();

	app_mem_free(p_live_context);

	p_live_context = NULL;

#ifdef CONFIG_USB_UART_CONSOLE
	if (uart_usb_is_enabled()
#ifdef CONFIG_USB_HOTPLUG
	    && hotplug_manager_get_state(HOTPLUG_USB_DEVICE) == HOTPLUG_IN
#endif
	    ) {
		uart_usb_init();
	}
#endif

#ifdef CONFIG_DVFS
//	dvfs_unset_level(DVFS_LEVEL_PERFORMANCE, "live");
#endif

exit:

	SYS_LOG_INF("exit ok\n");
	return 0;
}

void live_msg_proc(struct app_msg *msg)
{
	SYS_LOG_INF("msg cmd =%d\n", msg->cmd);
	switch (msg->type) {
	case MSG_HOTPLUG_EVENT:
		if (msg->cmd == BTPLAYER_CMD_USB_INSERT) {
			if (live_get_context()) {
				SYS_LOG_WRN("already insert");
			} else {
				_live_init();
			}
		}else if(msg->cmd == BTPLAYER_CMD_USB_DRAWOUT){
			if (live_get_context()) {
				_live_exit();
			} else {
				SYS_LOG_WRN("already drawout");
			}
		}else{
			SYS_LOG_ERR("cmd:%d", msg->cmd);
		}
		break;

	case MSG_LIVE_EVENT:
		if (live_get_context() && !tws_mode) {
			live_event_proc(msg);
		}
		break;

	default:
		SYS_LOG_ERR("error: 0x%x!\n", msg->cmd);
		break;
	}

}

void live_enter_tws_mode(void)
{
	live_context_t *live = live_get_context();

	tws_mode = 1;

	SYS_LOG_INF("enter tws");
	if (!live){
		return;
	}

	live_upload_stop_play();
#ifdef CONFIG_SUPPORT_UAC_MIX
	live_download_stop_play();
#endif	
}

void live_exit_tws_mode(void)
{
	live_context_t *live = live_get_context();
	struct app_msg msg = {0};
	SYS_LOG_INF("exit tws");
	tws_mode = 0;

	if (!live) {
		return;
	}

	if (live->rec_play_pause) {
		msg.type = MSG_LIVE_EVENT;
		msg.cmd = MSG_LIVE_UPLOAD_RESTART;
		send_async_msg(APP_ID_BTPLAYER, &msg);
	}
}

void live_register_uac_cb(uac_event_cb_t cb)
{
	live_context_t *live = live_get_context();

	if (!live)
		return;

	live->cb = cb;
}

usound_bg_info_t * live_get_usound_bg_info(void)
{
	live_context_t *live = live_get_context();

	if (!live)
		return NULL;

	return &(live->usound_bg_info);
}

