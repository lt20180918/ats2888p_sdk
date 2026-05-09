/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <mem_manager.h>
#include <msg_manager.h>
#include <hotplug_manager.h>
//#include <sys_manager.h>
#include <soc_pm.h>
#include <app_manager.h>
#ifdef CONFIG_USB_MASS_STORAGE
#ifdef CONFIG_FS_MANAGER
#include <fs_manager.h>
#endif
#include <usb/class/usb_msc.h>
#endif
#include <bt_manager.h>
#include "ui_event.h"
#include "app_defines.h"
#include "main.h"
#include <property_manager.h>
#include <bt_player.h>
#ifdef CONFIG_TOOLL
#include "tool_app.h"
#endif
#ifdef CONFIG_OTA
#include "ota_app.h"
#endif

extern int tws_get_current_mode(void);

/* delayed detection of some devices is inevitable, 
  add filter to make sure correct response */
static uint32_t hotplug_filter_counter = 0;
void update_hotplug_event_filter(void)
{
	SYS_LOG_INF("hotplug filter counter updated\n");
	hotplug_filter_counter = os_uptime_get_32();
}

int hotplug_get_usb_device_state(void)
{
	main_context_t *main_context = get_main_context();
	return main_context->hotplug_record.usb_device_state;
}

void hotplug_event_process(struct app_msg *msg)
{
	
	if(0 == hotplug_filter_counter) {
		hotplug_filter_counter = os_uptime_get_32();
	}

	wakelock_reset_counter();

	SYS_LOG_INF("type %d, state %d\n", msg->cmd, msg->value);
	main_context_t *main_context = get_main_context();
	//SYS_LOG_INF("btplayer cur mode: %d, media state: %d\n", btplayer_get_mode(), btplayer_get_state());
	
	switch (msg->cmd) 
	{
		case HOTPLUG_AUX:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value)
			{
				main_context->hotplug_record.linein_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_LINE_IN);
			}
			else if (HOTPLUG_IN == msg->value) 
			{
				SYS_LOG_INF("linein plug in\n");
				main_context->hotplug_record.linein_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_LINE_IN);

				if(BTPLAYER_MODE_LINE_IN != btplayer_get_mode() 
					&& BTPLAYER_MODE_TWS_BMR != btplayer_get_mode() 
					/* && BTPLAYER_MODE_AURACAST_BMR != btplayer_get_mode() */)
				{
					btplayer_set_mode(BTPLAYER_MODE_LINE_IN);
					if(BTPLAYER_STATE_STOPPED & btplayer_get_state())
					{
						btplayer_start();
					}
				}
			}
			else if (HOTPLUG_OUT == msg->value) 
			{
				SYS_LOG_INF("linein plug out\n");
				main_context->hotplug_record.linein_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_LINE_IN);

				if(BTPLAYER_MODE_LINE_IN == btplayer_get_mode())
				{
					btplayer_mode_scroll();
				}
			}
			break;
		}

		case HOTPLUG_EARPHONE:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value)
			{

			}
			else if (HOTPLUG_IN == msg->value) 
			{
				SYS_LOG_INF("earphone plug in\n");
			}
			else if (HOTPLUG_OUT == msg->value) 
			{
				SYS_LOG_INF("earphone plug out\n");
			}
			break;
		}

		case HOTPLUG_USB_DEVICE:		//usound
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value)
			{
				main_context->hotplug_record.usb_device_state = 1;
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				btplayer_usb_ctrl(true);	//usb enumerate
				mode_list_insert_mode(BTPLAYER_MODE_USOUND);
			}
			else if(HOTPLUG_IN == msg->value)
			{
				SYS_LOG_INF("usb_device plug in cur mode:%d auracast state:%d\n", tws_get_current_mode(), auracast_get_state());
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				main_context->hotplug_record.usb_device_state = 1;
				btplayer_usb_ctrl(true);	//usb enumerateq
#ifdef CONFIG_SUPPORT_UAC_MIX
				if(tws_get_current_mode() != 0 || auracast_get_state() != 0)	// tws mode: usound;  single mode: usound mix(live)
#endif
				{
					mode_list_insert_mode(BTPLAYER_MODE_USOUND);
					if((os_uptime_get_32() - hotplug_filter_counter > 2000) && BTPLAYER_MODE_USOUND != btplayer_get_mode())
					{
						btplayer_set_mode(BTPLAYER_MODE_USOUND);
						//btplayer_restart_cur_mode();
					}
				}

			#ifdef CONFIG_TOOL_STUB
				tool_init(1); // 0-uart, 1-stub
			#endif
			}
			else if(HOTPLUG_OUT == msg->value)
			{
				SYS_LOG_INF("usb_device plug out\n");
                sys_wakelock_unlock(STANDBY_NORMAL);
                SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				main_context->hotplug_record.usb_device_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_USOUND);
				
			#ifdef CONFIG_TOOLL
				tool_deinit(); /*即使tool未初始化也不影响*/
			#endif
				
				/*usound无法检测当前播放状态*/
				if(BTPLAYER_MODE_USOUND == btplayer_get_mode())
				{
					btplayer_mode_scroll();
				}
				btplayer_usb_ctrl(false);
			}
			break;
		}

		case HOTPLUG_SDCARD:			//lcmusic SDCARD
		{		
			if(HOTPLUG_IN_AT_BOOT == msg->value)
			{
				SYS_LOG_INF("sd_card plug in at boot\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_SDCARD) == true) {
					SYS_LOG_INF("sdcard check ota file is exist, start ota at boot\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("sdcard check ota file is not exist at boot\n");
				}
				#endif

				main_context->hotplug_record.sd_card_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_SDCARD_PLAYER);
			}
			else if(HOTPLUG_IN == msg->value)
			{
				SYS_LOG_INF("sd_card plug in\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_SDCARD) == true) {
					SYS_LOG_INF("sdcard check ota file is exist, start ota\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("sdcard check ota file is not exist\n");
				}
				#endif

				main_context->hotplug_record.sd_card_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_SDCARD_PLAYER);

				if(os_uptime_get_32() - hotplug_filter_counter > 500)
				{
                    if(BTPLAYER_MODE_TWS_BMR != btplayer_get_mode())
					{
						btplayer_set_mode(BTPLAYER_MODE_SDCARD_PLAYER);
						if((BTPLAYER_STATE_STOPPED & btplayer_get_state())|| 
                            (BTPLAYER_STATE_PAUSED & btplayer_get_state()))
                        {
							btplayer_start();
                        }
					}
				}
			}
			else if(HOTPLUG_OUT == msg->value)
			{
				SYS_LOG_INF("sd_card plug out\n");
				main_context->hotplug_record.sd_card_state = 0;
				btplayer_check_disk("/SD:");
				mode_list_remove_mode(BTPLAYER_MODE_SDCARD_PLAYER);

                if(BTPLAYER_MODE_SDCARD_PLAYER == btplayer_get_mode() || BTPLAYER_MODE_RECORD == btplayer_get_mode())
                {
                    //if(os_uptime_get_32() - hotplug_filter_counter > 1000) {
                    btplayer_mode_scroll();
                    //}
                }
			}
			break;
		}

		case HOTPLUG_USB_HOST:			//lcmusic USB
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value)
			{
				SYS_LOG_INF("usb_host plug in at boot\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_UDISK) == true) {
					SYS_LOG_INF("udisk check ota file is exist, start ota at boot\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("udisk check ota file is not exist at boot\n");
				}
				#endif

				main_context->hotplug_record.usb_host_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_USB_PLAYER);
			}
			else if(HOTPLUG_IN == msg->value)
			{
				SYS_LOG_INF("usb_host plug in\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_UDISK) == true) {
					SYS_LOG_INF("udisk check ota file is exist, start ota\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("udisk check ota file is not exist\n");
				}
				#endif

				main_context->hotplug_record.usb_host_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_USB_PLAYER);

				if(os_uptime_get_32() - hotplug_filter_counter > 4000)
				{
					if(BTPLAYER_MODE_TWS_BMR != btplayer_get_mode())
					{
						btplayer_set_mode(BTPLAYER_MODE_USB_PLAYER);
						if((BTPLAYER_STATE_STOPPED & btplayer_get_state()) ||
                            (BTPLAYER_STATE_PAUSED & btplayer_get_state()))
                        {
							btplayer_start();
                        }
					}
				}
			}
			else if(HOTPLUG_OUT == msg->value)
			{
				SYS_LOG_INF("usb_host plug out\n");
				main_context->hotplug_record.usb_host_state = 0;
				btplayer_check_disk("/USB:");
				mode_list_remove_mode(BTPLAYER_MODE_USB_PLAYER);

				if(BTPLAYER_MODE_USB_PLAYER == btplayer_get_mode() || BTPLAYER_MODE_RECORD == btplayer_get_mode())
				{
					if(os_uptime_get_32() - hotplug_filter_counter > 1000) {
						btplayer_mode_scroll();
					}
				}
			}
			
			break;
		}

		case HOTPLUG_GUITAR:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value || HOTPLUG_IN == msg->value)
			{
				btplayer_karaoke_guitar_state_change(true);
				main_context->hotplug_record.guitar_state = 1;
				
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				SYS_LOG_INF("guitar plug in\n");
			}
			else if(HOTPLUG_OUT_AT_BOOT == msg->value || HOTPLUG_OUT == msg->value)
			{
				btplayer_karaoke_guitar_state_change(false);
				main_context->hotplug_record.guitar_state = 0;
				SYS_LOG_INF("guitar plug out\n");
				if(HOTPLUG_OUT == msg->value)
				{
					sys_wakelock_unlock(STANDBY_NORMAL);
					SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				}
			}
			break;
		}

		case HOTPLUG_MIC:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value || HOTPLUG_IN == msg->value)
			{
				btplayer_karaoke_mic_state_change(true);
				main_context->hotplug_record.mic_state = 1;
				
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				SYS_LOG_INF("mic plug in\n");
			}
			else if(HOTPLUG_OUT_AT_BOOT == msg->value || HOTPLUG_OUT == msg->value)
			{
				btplayer_karaoke_mic_state_change(false);
				main_context->hotplug_record.mic_state = 0;
				SYS_LOG_INF("mic plug out\n");
				if(HOTPLUG_OUT == msg->value)
				{
					sys_wakelock_unlock(STANDBY_NORMAL);
					SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				}
			}
			break;
		}
		default:
			SYS_LOG_WRN("invalid hotplug device type: %d!\n", msg->cmd);
			break;
	}
}

/* no mode switch operation will be executed here */
/* this function is for situations like tws secondary */
/* no filter adopted here, since sleep may not available in these situations */
void hotplug_event_process_in_silence(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, state %d\n", msg->cmd, msg->value);
	main_context_t *main_context = get_main_context();
	
	switch (msg->cmd) 
	{
		case HOTPLUG_AUX:
		{
			if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {
				SYS_LOG_INF("linein plug in\n");
				main_context->hotplug_record.linein_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_LINE_IN);
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				SYS_LOG_INF("linein plug out\n");
				main_context->hotplug_record.linein_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_LINE_IN);
			}
			break;
		}
		case HOTPLUG_EARPHONE:
		{
			if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {
				SYS_LOG_INF("earphone plug in\n");
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				SYS_LOG_INF("earphone plug out\n");
			}
			break;
		}
		case HOTPLUG_SDCARD:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value || HOTPLUG_IN == msg->value)
			{
				SYS_LOG_INF("sd_card plug in at tws silence\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_SDCARD) == true) {
					SYS_LOG_INF("sdcard check ota file is exist, start ota at tws silence\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("sdcard check ota file is not exist at tws silence\n");
				}
				#endif

				main_context->hotplug_record.sd_card_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_SDCARD_PLAYER);
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				SYS_LOG_INF("sdcard plug out\n");
				main_context->hotplug_record.sd_card_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_SDCARD_PLAYER);
				btplayer_check_disk("/SD:");
			}
			break;
		}
		case HOTPLUG_USB_HOST:
		{
			if(HOTPLUG_IN_AT_BOOT == msg->value || HOTPLUG_IN == msg->value)
			{
				SYS_LOG_INF("usb host plug in at tws silence\n");

				#ifdef CONFIG_OTA_BACKEND_DISK
				/* Check if the Ota upgrade file exists */
				if(check_ota_file_exist(OTA_FILE_IN_UDISK) == true) {
					SYS_LOG_INF("udisk check ota file is exist, start ota at tws silence\n");
					ota_enter(OTA_TYPE_DISK);
					break;
				} else {
					SYS_LOG_INF("udisk check ota file is not exist at tws silence\n");
				}
				#endif

				main_context->hotplug_record.usb_host_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_USB_PLAYER);
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				SYS_LOG_INF("usb host plug out\n");
				main_context->hotplug_record.usb_host_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_USB_PLAYER);
				btplayer_check_disk("/USB:");
			}
			break;
		}
		case HOTPLUG_USB_DEVICE:
		{
			if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {
				SYS_LOG_INF("usb device plug in\n");

				sys_wakelock_lock(STANDBY_NORMAL);
                SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				btplayer_usb_ctrl(true);	//usb enumerateq
			
				main_context->hotplug_record.usb_device_state = 1;
				mode_list_insert_mode(BTPLAYER_MODE_USOUND);
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				SYS_LOG_INF("usb device plug out\n");

				sys_wakelock_unlock(STANDBY_NORMAL);
                SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				btplayer_usb_ctrl(false);
			
				main_context->hotplug_record.usb_device_state = 0;
				mode_list_remove_mode(BTPLAYER_MODE_USOUND);
			}
			break;
		}
		case HOTPLUG_GUITAR:
		{
			if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {
				
				SYS_LOG_INF("guitar plug in\n");
				btplayer_karaoke_guitar_state_change(true);
				main_context->hotplug_record.guitar_state = 1;
				
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				
				btplayer_karaoke_guitar_state_change(false);
				main_context->hotplug_record.guitar_state = 0;
				
				if(HOTPLUG_OUT == msg->value) {
					SYS_LOG_INF("guitar plug out\n");
					sys_wakelock_unlock(STANDBY_NORMAL);
					SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				}
			}
			break;
		}
		case HOTPLUG_MIC:
		{
			if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {

				SYS_LOG_INF("mic plug in\n");
				btplayer_karaoke_mic_state_change(true);
				main_context->hotplug_record.mic_state = 1;
				
				sys_wakelock_lock(STANDBY_NORMAL);
				SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
			}
			else if(HOTPLUG_OUT == msg->value || HOTPLUG_OUT_AT_BOOT == msg->value) {
				
				btplayer_karaoke_mic_state_change(false);
				main_context->hotplug_record.mic_state = 0;
				
				if(HOTPLUG_OUT == msg->value) {
					SYS_LOG_INF("mic plug out\n");
					sys_wakelock_unlock(STANDBY_NORMAL);
					SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
				}
			}
			break;
		}
		case HOTPLUG_CHARGER:
		{
			
			break;
		}
		default:
			break;


	}
}

