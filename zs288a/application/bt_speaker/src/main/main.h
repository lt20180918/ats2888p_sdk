/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _MAIN_APP_H_
#define _MAIN_APP_H_
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <thread_timer.h>
#include <tts_manager.h>
#include <wakelock.h>
#include <sys_standby.h>
#include <power_manager.h>

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "main"
#ifdef SYS_LOG_LEVEL
#undef SYS_LOG_LEVEL
#endif
#include <zephyr/logging/log.h>
#include "input_process/input_event_process.h"
#include "ui_process/ui_event_process.h"
#include "tws_process/tws_event_process.h"
#include "auracast_process/auracast_event_process.h"
#include <app_msg.h>


typedef struct
{
    u8_t in_front_charge;
    u8_t in_test_mode;
    u8_t in_power_off_stage;
    u8_t in_power_off_charge;
    u8_t bat_is_too_low;
    u8_t bat_too_low_powoff;
    u8_t charge_state;
    u8_t charger_box_bat_level;
    u8_t charger_box_opened;
    u8_t in_charger_box;
    u8_t audio_media_mutex_stopped;
    u8_t in_ota_update;
    u8_t tws_remote_in_charger_box;
    u8_t chg_box_bat_low;
	u8_t volume_boundary_reached;

    u8_t disable_front_charge;
    u8_t disable_key_tone;
    u8_t disable_audio_tone;
    u8_t disable_audio_voice;

    u16_t reboot_type;
    u8_t reboot_reason;
    u8_t anc_mode;
} system_status_t;

typedef struct
{
	uint8_t linein_state	:1;
	uint8_t sd_card_state	:1;
	uint8_t usb_device_state:1;
	uint8_t usb_host_state	:1;
	uint8_t charger_state	:1;
	uint8_t guitar_state	:1;
	uint8_t mic_state		:1;
}hotplug_record_t;

typedef enum{
	SCENE_NONE = 0,
	SCENE_POWER_ON,
	SCENE_NORMAL,
	SCENE_POWER_OFF,
	SCENE_OTA,
	SCENE_IDLE,
	
	SCENE_MAX,
}scene_e;

typedef struct 
{
	uint8_t suspended;
	char tts_name[14];	
}suspend_record_t;

typedef struct main_context
{
    system_status_t system_status;
	hotplug_record_t hotplug_record;
	suspend_record_t suspend_record;
	uint8_t tws_mode;
	uint8_t btplayer_media_state;
	scene_e last_scene;
	scene_e next_scene;
} main_context_t;


main_context_t *get_main_context(void);


/** system initialization **/
void system_init(void);
void key_input_init(void);
void rotary_knob_init(void);
void system_audio_policy_init(void);
bool system_dc5v_uart_init(void);
void update_hotplug_event_filter(void);

void enter_poweroff_procedure(bool tws_trigger);
int launch_btplayer(void);

/** version dump **/
uint32_t libdisplay_version_dump(void);
uint32_t libota_version_dump(void);
uint32_t libmedia_version_dump(void);
uint32_t libbttrans_version_dump(void);
extern uint32_t libbtstack_version_dump(void);
extern uint32_t libbtservice_version_dump(void);



/** event process **/
int tts_event_notify(uint8_t msg_cmd, char *tts_name, bool is_num_string);
int tts_event_direct_notify(uint8_t msg_cmd, char *tts_name, bool is_num_string, bool block);
void ui_event_notify(uint8_t cmd, uint32_t event);

void input_event_process(struct app_msg *msg);
void system_event_process(struct app_msg *msg);
void system_event_process_poweroff_charging(struct app_msg *msg);
void ui_event_process(struct app_msg *msg);
void tts_event_process(struct app_msg *msg);
void hotplug_event_process(struct app_msg *msg);
void hotplug_event_process_in_silence(struct app_msg *msg);
void btplayer_mode_scroll(void);

int charger_mode_check(void);

void mode_list_insert_mode(int mode);
void mode_list_remove_mode(int mode);


#endif
