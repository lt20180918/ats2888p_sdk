/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <os_common_api.h>
#include <app_manager.h>
#include <app_defines.h>
#include <msg_manager.h>
#include <power_manager.h>
#include <wakelock.h>
#include <zephyr/sys/sem.h>
#ifdef CONFIG_UI_MANAGER
#include <ui_manager.h>
#include <ui_mem.h>
#endif
#include <property_manager.h>
#include <esd_manager.h>
#include <tts_manager.h>
#include <string.h>

#include "main.h"
#include <sys_event.h>
#include <mem_manager.h>
#include <sys_monitor.h>
#include <srv_manager.h>
#include <sys_standby.h>
#ifdef CONFIG_RES_MANAGER
#include <res_manager_api.h>
#endif
#ifndef CONFIG_SIMULATOR
#include <zephyr/kernel.h>
#include <zephyr/pm/pm.h>
#include <zephyr/device.h>
#include <drivers/hrtimer.h>
#include <soc.h>
#endif
//#include <input_dev.h>
#include <audio_hal.h>
#include <bt_player.h>

#ifdef CONFIG_BLUETOOTH
#include "bt_manager.h"
#endif

#include <watchdog_hal.h>

#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#endif

enum {
	WAKELOCK_STATE_NUM = STANDBY_S3,
};

typedef struct 
{
	wakelock_state_t 	standby[WAKELOCK_STATE_NUM];
	os_sem 				deep_sleep_wakeup_sem;
	bool 				slept_flag;
	struct hrtimer 		auto_powerdown_timer;
	uint8_t				auto_powerdonw_activation;
	uint8_t     		auto_powerdown_flag;		
	int					auto_powerdown_period;		/*ms*/
	
	uint32_t			exit_normal_timestamp;		
	uint32_t			exit_s1_timestamp;
	uint32_t			exit_s2_timestamp;
	
}app_wakelock_t;

static app_wakelock_t app_wakelock_ctx = {0};

static void _sys_wakelock_notify_callback(struct app_msg *msg, int result, void *reply)
{
	os_sem *callback_sem = msg->ptr;

	if (callback_sem) {
		os_sem_give(callback_sem);
	}
}

static void _sys_wakelock_sync_notify(char *app_name, int msg_type)
{
	if(!app_name)
		return;
	
	struct app_msg msg = {0};

	os_sem callback_sem;
	os_sem_init(&callback_sem, 0, 1);
	msg.type = msg_type;
	msg.callback = _sys_wakelock_notify_callback;
	msg.ptr = &callback_sem;

	if (!send_async_msg(app_name, &msg)) {
		SYS_LOG_ERR("wakelock sync notify failed\n");
		return;
	}
	
	if(os_sem_take(&callback_sem, 100000))
		SYS_LOG_ERR("_sys_wakelock_sync_notify timeout to %s\n", app_name);
}

static void _sys_wakelock_async_notify(char *app_name, int msg_type)
{
	if(!app_name)
		return;
	
	struct app_msg msg = {0};

	msg.type = msg_type;
	if (!send_async_msg(app_name, &msg)) {
		SYS_LOG_ERR("wakelock sync notify failed\n");
		return;
	}
}

/*since timer compensation, slept_flag is needed to assist wakeup_sem to judge if entering sleep succeed*/
static void _sys_wakelock_enter_sleep(enum pm_state state)
{
	app_wakelock_ctx.slept_flag = true;
	SYS_LOG_INF("enter sleep!\n");
}
static void _sys_wakelock_exit_sleep(enum pm_state state)
{
	SYS_LOG_INF("exit sleep! \n");
	printk("before wakeup, sem count: %d\n",os_sem_count_get(&app_wakelock_ctx.deep_sleep_wakeup_sem));
	os_sem_give(&app_wakelock_ctx.deep_sleep_wakeup_sem);
}
#ifndef CONFIG_SIMULATOR
	static struct pm_notifier notifier = {
		.state_entry = _sys_wakelock_enter_sleep,
		.state_exit = _sys_wakelock_exit_sleep,
	};
#endif

static void _wakelock_auto_powerdown_timer_handler(struct hrtimer *ttimer, void *expiry_fn_arg)
{
	printk("auto power off\n");
	app_wakelock_ctx.auto_powerdown_flag = true;
}

static void _sys_wakelock_enter_normal(wakelock_state_t *last_state)
{
	SYS_LOG_INF("wakelock enter normal state\n");

	switch(last_state->lock_state)
	{
		case STANDBY_S1:	/*在S1已经做过RESUME*/
		{
#ifndef CONFIG_SIMULATOR
			//pm_late_resume();
#endif
			break;
		}

		case STANDBY_S2:
		case STANDBY_S3:
		{
			SYS_LOG_INF("start resume\n");
			_sys_wakelock_async_notify(APP_ID_MAIN, MSG_RESUME_APP); 	
			_sys_wakelock_async_notify(APP_ID_BTPLAYER, MSG_RESUME_APP);
			SYS_LOG_INF("all resumed\n");

			if(app_wakelock_ctx.auto_powerdown_flag)
			{
				SYS_LOG_INF("STATE_NORMAL waked up by hrtimer\n");
			
				struct app_msg msg = {0};
				msg.type = MSG_POWER_OFF;
				msg.value = 1;
				send_async_msg("main", &msg);
				sys_wakelock_lock(STANDBY_S1);  /*避免进休眠时间太短导致影响关机流程*/
			}

			break;
		}

		default:
			break;
	}
}

static void _sys_wakelock_exit_normal(wakelock_state_t *tar_state)
{
	SYS_LOG_INF("wakelock exit normal state\n");
	app_wakelock_ctx.exit_normal_timestamp = os_uptime_get_32();
}

static void _sys_wakelock_enter_s1(wakelock_state_t *last_state)
{
	SYS_LOG_INF("wakelock enter S1 state\n");
	switch(last_state->lock_state)
	{
		case STANDBY_NORMAL:
		{
			#ifndef CONFIG_SIMULATOR
			//pm_early_suspend();
			#endif

			break;
		}
		case STANDBY_S2:
		case STANDBY_S3:
		{
			SYS_LOG_INF("start resume\n");
			_sys_wakelock_async_notify(APP_ID_MAIN, MSG_RESUME_APP); 	
			_sys_wakelock_async_notify(APP_ID_BTPLAYER, MSG_RESUME_APP);
			SYS_LOG_INF("all resumed\n");

			//msg_manager_unlock();
		
			if(app_wakelock_ctx.auto_powerdown_flag){
				/*判断是否需要发关机msg*/
				struct app_msg msg = {0};
				msg.type = MSG_POWER_OFF;
				msg.value = 1;
				send_async_msg("main", &msg);
				sys_wakelock_lock(STANDBY_S1);  /*避免进休眠时间太短导致影响关机流程*/
			}
			else{
				sys_wakelock_lock(STANDBY_NORMAL);
				sys_wakelock_unlock(STANDBY_NORMAL);
			}
			break;
		}
		
		default:
			break;
	}
}

static void _sys_wakelock_exit_s1(wakelock_state_t *tar_state)
{
	SYS_LOG_INF("wakelock exit S1 state\n");
	switch(tar_state->lock_state)
	{
		case STANDBY_NORMAL:
		{
			break;
		}
		case STANDBY_S2:
		{
			_sys_wakelock_sync_notify(APP_ID_MAIN, MSG_SUSPEND_APP);
			_sys_wakelock_sync_notify(APP_ID_BTPLAYER, MSG_SUSPEND_APP);
			//msg_manager_lock();
			
			app_wakelock_ctx.exit_s1_timestamp = os_uptime_get_32();
			break;
		}
		default:
			break;
	}
}

static void _sys_wakelock_enter_s2(wakelock_state_t *last_state)
{
	SYS_LOG_INF("wakelock enter S2 state\n");
	switch(last_state->lock_state)
	{
		case STANDBY_S1:
		{
			break;
		}

		case STANDBY_S3:
		{
			sys_wakelock_lock(STANDBY_S1);
			sys_wakelock_unlock(STANDBY_S1);
			break;
		}
		
		default:
			break;
	}
}

static void _sys_wakelock_exit_s2(wakelock_state_t *tar_state)
{
	SYS_LOG_INF("wakelock exit S2 state\n");
	switch(tar_state->lock_state)
	{
		case STANDBY_S1:
			break;
			
		case STANDBY_S3:
			app_wakelock_ctx.exit_s2_timestamp = os_uptime_get_32();
			break;

		default:
			break;
	}
}

static void _sys_wakelock_enter_s3(wakelock_state_t *last_state)
{
	SYS_LOG_INF("wakelock enter S3 state\n");
	SYS_LOG_INF("cur_time:%d\n",os_uptime_get_32());
	SYS_LOG_INF("S1 time:%d\n",app_wakelock_ctx.exit_normal_timestamp);

	tts_manager_lock();
	btplayer_media_close();

	int poweroff_time = app_wakelock_ctx.auto_powerdown_period - (os_uptime_get_32() - app_wakelock_ctx.exit_normal_timestamp);
	if(poweroff_time <= 0)
		poweroff_time = 1;	/* 0? */

	if(app_wakelock_ctx.auto_powerdonw_activation){
		SYS_LOG_INF("hrtimer set period: %d\n",poweroff_time);
		hrtimer_start(&app_wakelock_ctx.auto_powerdown_timer, poweroff_time*1000, 0);  	/*us*/
	}

	os_sem_reset(&app_wakelock_ctx.deep_sleep_wakeup_sem);
	update_hotplug_event_filter();

	sys_pm_enter_deep_sleep();
	printk("before sleep, sem count: %d\n",os_sem_count_get(&app_wakelock_ctx.deep_sleep_wakeup_sem));
	if(-EAGAIN == os_sem_take(&app_wakelock_ctx.deep_sleep_wakeup_sem, 10*1000) &&
		!app_wakelock_ctx.slept_flag)
	{
		SYS_LOG_INF("system failed to enter sleep\n");
	}

	//msg_manager_unlock();

	SYS_LOG_INF("wake source: %d\n",sys_s3_wksrc_get());

	if(app_wakelock_ctx.auto_powerdonw_activation){
		hrtimer_stop(&app_wakelock_ctx.auto_powerdown_timer);
	}
	update_hotplug_event_filter();
	btplayer_media_open();
	tts_manager_unlock();
	
	sys_wakelock_lock(STANDBY_S2);
	sys_wakelock_unlock(STANDBY_S2);
	
}

static void _sys_wakelock_exit_s3(wakelock_state_t *tar_state)
{
	SYS_LOG_INF("wakelock exit S3 state\n");
}

/*现在可以在回调中调用wakelock_lock/unlock*/
/*deepsleep如果是定时唤醒，则唤醒之后必须自行加锁才能返回S2，并进一步返回S1进行关机*/
static void _wakelock_callback(wakelock_state_t *cur_state, wakelock_state_t *tar_state)
{
	//TODO:
	//return;
	
	switch(cur_state->lock_state)
	{
		case STANDBY_NORMAL:
			_sys_wakelock_exit_normal(tar_state);
			break;
			
		case STANDBY_S1:
			_sys_wakelock_exit_s1(tar_state);
			break;
			
		case STANDBY_S2:
			_sys_wakelock_exit_s2(tar_state);
			break;
			
		case STANDBY_S3:
			_sys_wakelock_exit_s3(tar_state);
			break;
			
		default:
			break;
	}

	switch(tar_state->lock_state)
	{
		case STANDBY_NORMAL:
			_sys_wakelock_enter_normal(cur_state);
			break;
		case STANDBY_S1:
			_sys_wakelock_enter_s1(cur_state);
			break;
		case STANDBY_S2:
			_sys_wakelock_enter_s2(cur_state);
			break;
		case STANDBY_S3:
			_sys_wakelock_enter_s3(cur_state);
			break;
		default:
			break;
	}
}

void wakelock_init(void)
{
	int s3_ramain_time = 0;				/*unused*/
	int s2_ramain_time = property_get_int("WAKELOCK_REMAIN_S2", 10) * 1000;
	int s1_ramain_time = property_get_int("WAKELOCK_REMAIN_S1", 10) * 1000;
	int normal_ramain_time = property_get_int("WAKELOCK_REMAIN_NORMAL", 10) * 1000;
	
	int power_down_period = property_get_int("WAKELOCK_POWER_OFF", 120) * 1000 - normal_ramain_time;

	app_wakelock_ctx.standby[0].level = 0;
	app_wakelock_ctx.standby[0].lock_state = STANDBY_S3; 
	app_wakelock_ctx.standby[0].remain_time = s3_ramain_time; 				/*unused*/

	app_wakelock_ctx.standby[1].level = 1;
	app_wakelock_ctx.standby[1].lock_state = STANDBY_S2;
	app_wakelock_ctx.standby[1].remain_time = s2_ramain_time;

	app_wakelock_ctx.standby[2].level = 2;
	app_wakelock_ctx.standby[2].lock_state = STANDBY_S1;
	app_wakelock_ctx.standby[2].remain_time = s1_ramain_time;
	
	app_wakelock_ctx.standby[3].level = 3;
	app_wakelock_ctx.standby[3].lock_state = STANDBY_NORMAL;
	app_wakelock_ctx.standby[3].remain_time = normal_ramain_time;
	
	app_wakelock_ctx.auto_powerdown_flag = false;
	app_wakelock_ctx.auto_powerdonw_activation = true;
	app_wakelock_ctx.auto_powerdown_period = power_down_period;
	
	os_sem_init(&app_wakelock_ctx.deep_sleep_wakeup_sem, 0, 1);
	hrtimer_init(&app_wakelock_ctx.auto_powerdown_timer, _wakelock_auto_powerdown_timer_handler, NULL);
#ifndef CONFIG_SIMULATOR
	pm_notifier_register(&notifier);
#endif
	
	sys_wakelock_init(app_wakelock_ctx.standby, WAKELOCK_STATE_NUM, _wakelock_callback);
}


void wakelock_deinit(void)
{
	sys_wakelock_deinit();
}

/*reset sleep count down*/
void wakelock_reset_counter(void)
{
	sys_wakelock_lock(STANDBY_NORMAL);
	sys_wakelock_unlock(STANDBY_NORMAL);
}

void wakelock_change_remain_time(int index, int new_time)
{
	app_wakelock_ctx.standby[index].remain_time = new_time;
}

void wakelock_set_auto_powerdown(bool activate)
{
	if(activate)
	{
		app_wakelock_ctx.auto_powerdonw_activation = true;
	}
	else
	{
		app_wakelock_ctx.auto_powerdonw_activation = false;
	}
}
