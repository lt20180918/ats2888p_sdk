/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <mem_manager.h>
#include <msg_manager.h>
#include <fw_version.h>
#include <drivers/dvfs.h>
#include "ui_event.h"
#include <stream.h>
#include <thread_timer.h>
#include <property_manager.h>
#include <sys_manager.h>
#include <app_manager.h>
#include <srv_manager.h>
#include <bt_manager.h>
#include <bt_player.h>
#include <tts_manager.h>
#include "tool_app.h"
#include <soc_pm.h>
#include "main.h"
#ifdef CONFIG_OTA_APP
#include "ota_app.h"
#endif
#include "app_defines.h"
#include <sys_monitor.h>
#include <drivers/mpu_acts.h>
#include "karaoke.h"
#include "hbwz_ui/hbwz_ui_port.h"

static main_context_t main_context = {0}; 

main_context_t *get_main_context(void)
{
    return &main_context;
}

#ifdef CONFIG_MEDIA_TEST_AUTO_SWITCH
/*switch interval: SWITCH_TIME_INTERVAL * 0.1s */
#define SWITCH_TIME_INTERVAL 100

static void _auto_switch_app(void)
{
	static int switch_time_count = 0;
	static int play_start_count = 0;

	static struct app_msg msg = {0};

	if (main_context.autotest_flag == 0) {
		return;
	}

	msg.type = MSG_KEY_FUNCTION;
	msg.cmd = KEYFUNC_ACTIVE_DEVICE_SWITCH;

	switch_time_count++;
	
	if(SWITCH_TIME_INTERVAL == switch_time_count)
	{
		play_start_count = 0;
		switch_time_count = 0;
		send_async_msg(APP_ID_MAIN, &msg);
		return;
	}

	if(BTPLAYER_STATE_PLAYING & btplayer_get_state())
	{
		play_start_count++;
		if(15 == play_start_count)
		{
			play_start_count = 0;
			switch_time_count = 0;
			send_async_msg(APP_ID_MAIN, &msg);
			return;
		}
	}
}
#endif

void main_msg_proc(void *parama1, void *parama2, void *parama3)
{
	struct app_msg msg = { 0 };
	int result = 0;
	int ignore_callback = 0;
	
	main_context.next_scene = SCENE_NORMAL;
	
	if (receive_msg(&msg, -1)) {  //thread_timer_next_timeout()

		SYS_LOG_INF("type %d, cmd %d, value 0x%x\n", msg.type, msg.cmd, msg.value);
		switch (msg.type) {
		case MSG_SYS_EVENT: 
			system_event_process(&msg);
			break;

		case MSG_TWS_EVENT:
			tws_event_process(&msg);
			break;
				
		case MSG_UI_EVENT:
            #ifdef CONFIG_SEG_LED
			if(tws_sync_control(&msg)) {
				ui_event_process(&msg);
			}
            #endif
			break;

		case MSG_TTS_EVENT:
			if(tws_sync_control(&msg)) {
				tts_event_process(&msg);  
			}
			break;

		/* key value resolution */
		case MSG_INPUT_EVENT:		//from sys_event_report_input  original value + type
			if(tws_sync_control(&msg)) {
				input_event_process(&msg);
			}
			break;
		
		case MSG_HOTPLUG_EVENT:
			if(tws_sync_control(&msg)) {
				hotplug_event_process(&msg);
			}
			else {
				hotplug_event_process_in_silence(&msg);
			}
			break;

		case MSG_POWER_OFF:
			//Do read system power off after tws sync finish.
			main_context.next_scene = SCENE_POWER_OFF;
			break;
		
		case MSG_REBOOT:
			system_power_reboot(msg.cmd);
			break;

		case MSG_ENTER_OTA:
			main_context.next_scene = SCENE_OTA;
			break;
			
		case MSG_START_APP:
			SYS_LOG_INF("start %s\n", (char *)msg.ptr);
			app_manager_active_app((char *)msg.ptr);
			break;

		case MSG_EXIT_APP:
			SYS_LOG_INF("exit %s\n", (char *)msg.ptr);
			app_manager_exit_app((char *)msg.ptr);
			break;

		case MSG_SUSPEND_APP:
			SYS_LOG_INF("main suspended\n");
			main_context.suspend_record.suspended = 1;
			break;

		case MSG_RESUME_APP:
			if(strlen(main_context.suspend_record.tts_name)) {
				tts_event_notify(TTS_EVENT_START_PLAY_TTS, main_context.suspend_record.tts_name, false);
				memset(main_context.suspend_record.tts_name, 0, 14);
			}
			main_context.suspend_record.suspended = 0;
			
			SYS_LOG_INF("main resumed\n");
			break;
			
		default:
			SYS_LOG_WRN("main: unknow msg event: %d\n", msg.type);
			ignore_callback = 1; /*FIXME, to avoid crash??*/
			break;
		}

		if (msg.callback && !ignore_callback)
			msg.callback(&msg, result, NULL);
	}

	thread_timer_handle_expired();
}

static bool _poweroff_msg_filter(struct app_msg *msg)
{
	bool pass_msg = true;
	switch(msg->type)
	{
		case MSG_UI_EVENT:
		{
			if(SEGLED_EVENT_CLEAR_SCREEN != msg->cmd)
				pass_msg = false;
			break;
		}
		case MSG_INPUT_EVENT:
		{
			pass_msg = false;
			if(INPUT_EVENT_KEY == msg->cmd) {
				uint16_t key_code = msg->value & 0xffff;
				if(KEY_POWER == key_code) {
					pass_msg = true;
				}
			}
			break;
		}
		case MSG_TTS_EVENT:
		{
			pass_msg = false;
			if(!strcmp("no_pwr.act", msg->ptr) || !strcmp("pwr_off.act",msg->ptr))
				pass_msg = true;
			break;
		}
		default:
			break;
	}

	return pass_msg;
}

/*关机充电消息循环*/
static void _power_off_charge()
{
	struct app_msg msg = {0};
	bool ignore_callback = 0;
	int result = 0;
	
	static int filter_counter = 0;
	if(SCENE_NORMAL == main_context.last_scene){
		filter_counter = os_uptime_get_32();
	}
	
	main_context.next_scene = SCENE_POWER_OFF;
	
	if (receive_msg(&msg, -1)) 
	{
		SYS_LOG_INF("type %d, cmd %d, value 0x%x\n", msg.type, msg.cmd, msg.value);
		if(!_poweroff_msg_filter(&msg)) {
			return;
		}
	
		switch (msg.type) {
			case MSG_POWER_OFF:
			{	/* for bug solution */
				if(os_uptime_get_32() - filter_counter > 1500) {
					system_power_reboot(0);
				}
				break;
			}

			case MSG_UI_EVENT:
			{
				if(SEGLED_EVENT_CLEAR_SCREEN == msg.cmd){
                    #ifdef CONFIG_SEG_LED
					ui_event_process(&msg); 
                    #endif
				} 
				break;
			}

			case MSG_INPUT_EVENT:
				input_event_process(&msg);
				break;
		
			case MSG_SYS_EVENT:
			{
				system_event_process_poweroff_charging(&msg);
				break;
			}

			case MSG_TTS_EVENT:
			{
				if(!strcmp("no_pwr.act", msg.ptr) || !strcmp("pwr_off.act",msg.ptr))
					tts_event_process(&msg);
				break;
			}

			default:
				ignore_callback = 1;
				break;
		}

		if (msg.callback && !ignore_callback)
			msg.callback(&msg, result, NULL);
	}
	
}

static int _main_work_handle(void)
{
	int allow_property_flush_req = 1;
	
	btplayer_state_e bt_player_media_state = btplayer_get_state();
	const static uint32_t btplayer_busy_state = 
	(
		BTPLAYER_STATE_PLAYING | BTPLAYER_STATE_REC_START | BTPLAYER_STATE_LIVE_START | 
		BTPLAYER_STATE_CALL_INCOMING | BTPLAYER_STATE_CALL_OUTGOING | BTPLAYER_STATE_CALL_ONGOING |
		BTPLAYER_STATE_CALL_3WAYHOLD | BTPLAYER_STATE_CALL_3WAYIN | BTPLAYER_STATE_CALL_3WAYOUT
	);
	bool is_busy = btplayer_busy_state & bt_player_media_state;
	static bool app_wakelock_locked = false;

	if(sys_wakelock_check_lock_count(STANDBY_NORMAL) > 0) {
		allow_property_flush_req = 0;
	}

	if (allow_property_flush_req) {
		property_flush_req(NULL);
		property_flush_req_deal();
	}
	
	if(!app_wakelock_locked && is_busy)
	{
		SYS_LOG_INF("btplayer media state: %d\n", bt_player_media_state);
		SYS_LOG_INF("media open, lock wakelock\n");
	
		sys_wakelock_lock(STANDBY_NORMAL);
		app_wakelock_locked = true;
		
		SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	}
	else if(app_wakelock_locked && !is_busy)
	{
		SYS_LOG_INF("btplayer media state: %d\n", bt_player_media_state);
		SYS_LOG_INF("media idle, unlock wakelock\n");
		
		sys_wakelock_unlock(STANDBY_NORMAL);
		app_wakelock_locked = false;
		
		SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	}

#ifdef CONFIG_SEG_LED
	ui_monitor_handle();
#endif

#ifdef CONFIG_MEDIA_TEST_AUTO_SWITCH
	_auto_switch_app();
#endif

	return 0;
}

/*-------------------------scene-----------------------------*/
static void _scene_normal(void)
{
	main_msg_proc(NULL, NULL, NULL);
}

static void _scene_power_on(void)
{
	system_init();
    hbwz_ui_init();

#ifdef CONFIG_AUDIO_WEAVER
	tool_init(0); // 0-uart, 1-stub
#endif
	sys_monitor_add_work(_main_work_handle);
}

static void _scene_power_off(void)
{
	if(SCENE_POWER_OFF != main_context.last_scene)
	{
		sys_wakelock_lock(STANDBY_NORMAL);
		ui_event_notify(SEGLED_EVENT_CLEAR_SCREEN, 0);
		btplayer_deinit();
		
		if(SCENE_NORMAL == main_context.last_scene){
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "pwr_off.act", false);  /*插DC5V触发开机进关机充电，不播关机TTS*/
		}
	}
#ifdef CONFIG_POWER
	SYS_LOG_INF("dc5v status: %d\n", power_manager_get_dc5v_status());
	SYS_LOG_INF("is bat full: %d\n", power_manager_is_bat_full());
#endif		
	_power_off_charge();
}

static void _scene_ota(void)
{
	SYS_LOG_INF("Enter OTA SCENE");

#ifdef CONFIG_OTA_APP
	if(ota_is_in_process()) {
		SYS_LOG_INF("OTA is already running, not allowed to OTA again\r\n");
		return;
	}

	#ifdef CONFIG_TTS_MANAGER
	int timeout = 0;
	while((tts_player_is_playing() == true) && (timeout++ < 50)) {
		os_sleep(100);
		printk("ota enter: currently playing tts, has been waiting for %d ms\n", timeout * 100);
	}
	if((timeout >= 50) && (tts_player_is_playing() == true)) {
		tts_player_stop();
		printk("ota enter: tts is playing abort to stop\n");
	}
	timeout = 0;
	#endif

	int current_battery_vol = power_manager_get_battery_vol();
	SYS_LOG_INF("Current battery voltage: %d uV\n", current_battery_vol);
	if((current_battery_vol < OTA_BATTERY_LOW_VOLTAGE) && (power_manager_get_dc5v_status() == 0)) {
		SYS_LOG_INF("Battery is %d below 30%%, exit OTA scene", current_battery_vol);
		main_context.next_scene = SCENE_NORMAL;
		return;
	}

	ota_set_process(true);

	SYS_LOG_INF("btplayer_tws_control:BTPLAYER_TWS_CTL_PAIR_STOP");
	btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_STOP, 0);
	btplayer_usb_ctrl(false);

	extern int hotplug_usb_deinit(void);
	hotplug_usb_deinit();

	btplayer_media_close();
	os_sleep(200);
	btplayer_mode_e mode = btplayer_get_mode();
	btplayer_set_mode(BTPLAYER_MODE_NONE);
	os_sleep(50);
	SYS_LOG_INF("enter ota with get btplayer mode: %d", mode);

	ota_app_main();


#ifndef CONFIG_OTA_FAIL_REBOOT
	#ifdef CONFIG_BT_MANAGER
	if(bt_manager_hfp_get_status() != BT_CALL_STATUS_NONE) {
		mode = BTPLAYER_MODE_BR_CALL;
	}
	#endif

	btplayer_media_open();
	os_sleep(200);
	ota_set_process(false);
	
	SYS_LOG_INF("exit ota with set btplayer mode: %d", mode);
	btplayer_set_mode(mode);
	os_sleep(50);	
	#ifdef CONFIG_TTS_MANAGER
	timeout = 0;
	while((tts_player_is_playing() == true) && (timeout++ < 50)) {
		os_sleep(100);
		printk("ota abnormal exit: the tts was playing, has been waiting for %d ms\n", timeout * 100);
	}
	if((timeout >= 50) && (tts_player_is_playing() == true)) {
		tts_player_stop();
		printk("ota abnormal exit: tts is playing abort to stop\n");
	}
	#endif
#endif
#endif

	SYS_LOG_INF("Exit OTA SCENE");
	main_context.next_scene = SCENE_NORMAL;
}

#ifdef CONFIG_BQB_STANDALONE
static void _scene_enter_bqb(void)
{
	printk("Enter BQB\n");
	mem_manager_init();
	property_manager_init();
	msg_manager_init();
	srv_manager_init();
	app_manager_init();

	extern int _bt_manager_parameters_setting_part1(void);
	_bt_manager_parameters_setting_part1();	
	bt_manager_init(NULL);

	while(1){

		os_sleep(10);
	}
}
#endif


/*--------------------------main-----------------------------*/
int main(void)
{
	printk("Fireware Build time: %s %s", __DATE__, __TIME__);

	main_context.next_scene = SCENE_POWER_ON;
	scene_e cur_scene = SCENE_NONE;

#ifdef CONFIG_BQB_STANDALONE	
	_scene_enter_bqb();
#endif
	
	while (1) {
		SYS_LOG_INF("last scene: %d, next scene: %d\n", main_context.last_scene, main_context.next_scene);
		cur_scene = main_context.next_scene;
		switch(main_context.next_scene)
		{
			case SCENE_POWER_ON:
			{
				_scene_power_on();
				break;
			}

			case SCENE_POWER_OFF:
			{
				_scene_power_off();
				break;
			}

			case SCENE_NORMAL:
			{
				_scene_normal();
				break;
			}

			case SCENE_OTA:
			{
				_scene_ota();
				break;
			}

			default:
				break;
		}
		
		main_context.last_scene = cur_scene;
	}

	return 0; 
}


extern char z_main_stack[CONFIG_MAIN_STACK_SIZE];
APP_DEFINE(main, z_main_stack, CONFIG_MAIN_STACK_SIZE,
	   APP_PRIORITY, NULL, NULL, NULL, NULL);
