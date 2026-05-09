#ifndef UI_EVENT_PROCESS_H
#define UI_EVENT_PROCESS_H

#include <zephyr/sys/util.h>
#include <soc.h>
#include <drivers/seg_led_display.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <bt_player.h>
#include "../main.h"
#include <drivers/led.h>

#define LED0NODE	DT_NODELABEL(led0)
#define LED1NODE	DT_NODELABEL(led1)

#define SEGLED_MEDIA_ICON_MARK 0x80000000
#define SEGLED_MODE_ICON_MARK 0


typedef enum
{
	SEGLED_EVENT_CLEAR_SCREEN = 0,
	SEGLED_EVENT_DISPLAY_NUMBER,
	SEGLED_EVENT_DISPLAY_STRING,
	SEGLED_EVENT_DISPLAY_ICON,
	SEGLED_EVENT_REFRESH_ONOFF,
	SEGLED_EVENT_UPDATE_SEG_MAP,
	SEGLED_EVENT_MAX,
}segled_event_e;

typedef enum
{
	LED_EVENT_OFF = SEGLED_EVENT_MAX+1,
	LED_EVENT_ON,
	LED_EVENT_BREATH,
	LED_EVENT_FIXED,
	LED_EVENT_MAX,
}led_event_e;

typedef enum
{
	LED_DEV0 = 0,
	LED_DEV1,
	SEGLED_DEV,
}ui_dev_e;

typedef enum
{
	LED_STATE_OFF = 0,
	LED_STATE_ON,
	LED_STATE_FLASH,
	LED_STATE_BREATH,
}led_state_e;



void ui_process_init(void);
void ui_monitor_handle(void);




#endif