/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system power off
 */

#include <os_common_api.h>
#include <app_manager.h>
#include <msg_manager.h>
#include <power_manager.h>
#include <property_manager.h>
#include <esd_manager.h>
#include <tts_manager.h>
#include <string.h>
#include <sys_manager.h>
#include <sys_monitor.h>
#include <audio_hal.h>
#include <sys_event.h>
#include <ui_event.h>

#include <input_keypad.h>
#include <tts_manager.h>
#include <bt_manager.h>
#include <bt_player.h>
#include "main.h"

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "sys_monitor"
#endif
#ifndef CONFIG_SIMULATOR
#include <soc.h>
#endif

#include "main.h"


#define DEBUG 1
#if DEBUG
#define p_debug(...)  	\
		do {	\
            if (time_count%100) \
                break;            \
			printk(__VA_ARGS__);	\
		} while (0)
#else
#define p_debug(...)  	
#endif


static void system_deinit(void)
{
	sys_monitor_stop();

	tts_manager_deinit();
}

int system_check_onnff_key_state(void)
{

	int state = KEY_VALUE_UP;
#ifdef CONFIG_INPUT_DEV
	if (!input_keypad_onoff_inquiry_enable(true))
	{
		state = input_keypad_onoff_inquiry();
		input_keypad_onoff_inquiry_enable(false);
	}
#endif
	return state;
}

void system_power_off(void)
{	
	SYS_LOG_INF("poweroff start");
#ifdef CONFIG_INPUT_DEV
	input_keypad_lock();
#endif
	app_manager_active_app(APP_ID_ILLEGAL);
#ifdef CONFIG_POWER
	power_manager_deinit();
#endif
	sys_monitor_stop();
	
	property_flush(NULL);
	
	system_deinit();

	wakelock_deinit();
	
	hal_aout_close_pa();

	btplayer_deinit();	/*multiple invokeing is ok*/
	
	SYS_LOG_INF("wait onoff up start");

    while(1){
        if(system_check_onnff_key_state() == KEY_VALUE_UP){
            break;
        }
        os_sleep(10);
    }
    
	SYS_LOG_INF("wait onoff up end");
	sys_pm_poweroff();
}

void system_power_reboot(int reason)
{
	SYS_LOG_INF("reboot start");
#ifdef CONFIG_INPUT_DEV
	input_keypad_lock();
#endif
	tts_manager_lock();
	
	app_manager_active_app(APP_ID_ILLEGAL);
#ifdef CONFIG_BT_MANAGER
	bt_manager_deinit();
#endif
	sys_monitor_stop();

	property_flush(NULL);

	system_deinit();
	SYS_LOG_INF("reboot end");

	sys_pm_reboot(REBOOT_TYPE_NORMAL);
}

int system_restore_factory_config(void)
{
	property_flush(NULL);
	return 0;
}



/*
void system_power_get_reboot_reason(uint16_t *reboot_type, uint8_t *reason)
{
#ifndef CONFIG_SIMULATOR
	union sys_pm_wakeup_src src = {0};

	if (!sys_pm_get_wakeup_source(&src)) {
		if (src.t.alarm) {
			*reboot_type = REBOOT_TYPE_ALARM;
			*reason = 0;
			goto exit;
		}

		if (src.t.watchdog) {
			if (!sys_pm_get_reboot_reason(reboot_type, reason)) {
				*reboot_type = REBOOT_TYPE_SF_RESET;
				goto exit;
			}
			*reboot_type = REBOOT_TYPE_WATCHDOG;
			*reason = 0;
			goto exit;
		}

		if (src.t.long_onoff || src.t.short_onoff) {
			*reboot_type = REBOOT_TYPE_ONOFF_RESET;
			*reason = 0;
			goto exit;
		}
	}

	//sys_pm_clear_wakeup_pending();

exit:
	SYS_LOG_ERR(" reboot_type: 0x%x, reason %d \n", *reboot_type, *reason);
#endif
	return;
}
*/

