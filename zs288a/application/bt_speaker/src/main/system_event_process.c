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
#include <app_defines.h>
#include <sys_manager.h>
#include <sys_event.h>
#include <tts_manager.h>
#include <ui_event.h>

#include "main.h"

static void _event_notify_cb(struct app_msg *msg, int result, void *not_used)
{
	if (msg && msg->ptr)
		app_mem_free(msg->ptr);
}

int sys_event_notify(uint8_t msg_cmd, char *ptr)
{
	struct app_msg  msg = {0};

	msg.type = MSG_SYS_EVENT;

	if(ptr)
	{
		msg.ptr = app_mem_malloc(strlen(ptr) + 1);
		if (!msg.ptr)
			return -ENOMEM;
		memset(msg.ptr, 0, strlen(ptr) + 1);
		memcpy(msg.ptr, ptr, strlen(ptr));
		msg.callback = _event_notify_cb;
	}
	
	msg.cmd = msg_cmd;

	return send_async_msg("main", &msg);
}

void system_event_process(struct app_msg *msg)
{
	main_context_t *main_context = get_main_context();

	switch(msg->cmd)
	{
		case SYS_EVENT_POWER_OFF:
		{	
			/* exit all background APPs */
			struct app_msg msg = {0};
			msg.type = MSG_EXIT_APP;
			//msg.cmd = ;  //#todo
			send_async_msg(APP_ID_MAIN, &msg);

			/* UI msg */
			ui_event_notify(UI_EVENT_POWER_OFF, 0);			
			break;
		}

		case SYS_EVENT_CHARGE_FULL:			/*电池已充满*/
		{
			//tts_event_notify(TTS_EVENT_START_PLAY_TTS, , false);
			break;
		}

		case SYS_EVENT_BATTERY_CRITICAL:	/*极低电压，关机*/		
		{
			if(!main_context->system_status.in_power_off_stage)
			{
				tts_event_notify(TTS_EVENT_START_PLAY_TTS, "no_pwr.act", false);
				main_context->next_scene = SCENE_POWER_OFF;
				//enter_poweroff_procedure(false);
			}
			break;
		}

		case SYS_EVENT_BATTERY_LOW:			/*低电压，低电量提醒*/		
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "pwr_low.act", false);
			break;
		}

		case SYS_EVENT_FACTORY_DEFAULT:
		{
			system_restore_factory_config();
			break;
		}

	
		default:
			break;
	}
}

void system_event_process_poweroff_charging(struct app_msg *msg)
{
	switch(msg->cmd)
	{
		case SYS_EVENT_DC5V_IN:
		{

			break;
		}

		case SYS_EVENT_DC5V_OUT:
		{
			SYS_LOG_INF("power off due to DC5V OUT\n");
			system_power_off();
			break;
		}
		case SYS_EVENT_CHARGE_FULL:
		{
			SYS_LOG_INF("power off due to BAT FULLY CHARGED\n");
			system_power_off();
			break;
		}
		case SYS_EVENT_CHECK_POWER_OFF_CONDITION:
		{
			btplayer_media_exit();		//power off tts already finished play
#ifdef CONFIG_POWER /*没电池，或dc5v拔出，或已充满*/
			if(!power_manager_get_dc5v_status() || power_manager_is_bat_full())
#endif					
			{
				system_power_off();
			}
			break;
		}

		default:
			break;
	}
}