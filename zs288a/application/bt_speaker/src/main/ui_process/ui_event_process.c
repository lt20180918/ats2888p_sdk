/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ui_event_process.h"

struct
{
	struct device* segled_dev;
	struct device* led0_dev;
	struct device* led1_dev;

	uint8_t led0_state;
	uint8_t led1_state;
}ui_context = {0};

void ui_event_notify(uint8_t cmd, uint32_t event)
{
	struct app_msg  msg = {0};

	msg.type = MSG_UI_EVENT;
	msg.cmd = cmd;
	msg.value = event;

	send_async_msg("main", &msg);
}

#ifdef CONFIG_SEG_LED

#if 0
//k1 5a PLAY
{ 0x02, 0x05 }, //k2 5b PAUSE
{ 0x05, 0x01 }, //k3 5c USB
{ 0x00, 0x04 }, //k4 5d SD
{ 0x02, 0x03 }, //k5 5e COL
{ 0x06, 0x02 }, //k6 5f AUX
{ 0x02, 0x06 }, //k7 5g FM
{ 0x06, 0x04 }  //k8 5h DOT

#endif

static void _segled_display_icon(uint32_t btplayer_event)
{
	if(btplayer_event & SEGLED_MEDIA_ICON_MARK)	/*btplayer media state*/
	{
		btplayer_event = btplayer_event & ~SEGLED_MEDIA_ICON_MARK;
		switch(btplayer_event)
		{
			case BTPLAYER_STATE_PLAYING:
			{
				segled_display_icon(ui_context.segled_dev, 1, false);
				segled_display_icon(ui_context.segled_dev, 0, true);
				SYS_LOG_INF("segled icon display media play\n");
				break;
			}
			case BTPLAYER_STATE_STOPPED:
			{
				segled_display_icon(ui_context.segled_dev, 0, false);
				segled_display_icon(ui_context.segled_dev, 1, true);
				SYS_LOG_INF("segled icon display media stop\n");
				break;
			}
			case BTPLAYER_STATE_PAUSED:
			{
				segled_display_icon(ui_context.segled_dev, 0, false);
				segled_display_icon(ui_context.segled_dev, 1, true);
				SYS_LOG_INF("segled icon display media pause\n");
				break;
			}
			default:
			{
				SYS_LOG_INF("invalid media state\n");
				break;
			}
		
		}

	}

	else	// btplayer_mode
	{
		switch(btplayer_event)
		{
			case BTPLAYER_MODE_LINE_IN:
			{
				segled_display_icon(ui_context.segled_dev, 5, true);
				SYS_LOG_INF("segled icon display BTPLAYER_MODE_LINE_IN\n");
				break;
			}
			case BTPLAYER_MODE_BR_MUSIC:
			{

				break;
			}
			case BTPLAYER_MODE_BR_CALL:
			{

				break;
			}
			case BTPLAYER_MODE_SDCARD_PLAYER:
			{
				segled_display_icon(ui_context.segled_dev, 3, true);
				SYS_LOG_INF("segled display BTPLAYER_MODE_SDCARD_PLAYER\n");
				break;
			}
			case BTPLAYER_MODE_USB_PLAYER:
			{
				segled_display_icon(ui_context.segled_dev, 2, true);
				SYS_LOG_INF("segled icon display BTPLAYER_MODE_USB_PLAYER\n");
				break;
			}
			case BTPLAYER_MODE_USOUND:
			{

				break;
			}
			case BTPLAYER_MODE_UDISK:
			{

				break;
			}
			case BTPLAYER_MODE_SPDIF:
			{

				break;
			}
			default:
			{
				SYS_LOG_INF("invalid btplayer_mode\n");
				break;
			}
		}
	}
}


static void _segled_display_string(uint32_t btplayer_mode)
{
	if(TWS_STATE_CONNECTED == tws_get_state()) {
		char suffix[] = "T";
		segled_display_number_string(ui_context.segled_dev, 3, suffix, true);
	}
	else if(AURACAST_STATE_ACTIVE == auracast_get_state()) {
		char suffix[] = "A";
		segled_display_number_string(ui_context.segled_dev, 3, suffix, true);
	}

	switch(btplayer_mode)
	{
		case BTPLAYER_MODE_LINE_IN:
		{
			char mode[] = "AUX";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_LINE_IN\n");
			break;
		}
		case BTPLAYER_MODE_BR_MUSIC:
		{
			char mode[] = "BT";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_BR_MUSIC\n");
			break;
		}
		case BTPLAYER_MODE_BR_CALL:
		{
			char mode[] = "CAL";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_BR_CALL\n");
			break;
		}
		case BTPLAYER_MODE_SDCARD_PLAYER:
		{
			char mode[] = "CRD";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_SDCARD_PLAYER\n");
			break;
		}
		case BTPLAYER_MODE_USB_PLAYER:
		{
			char mode[] = "USB";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_USB_PLAYER\n");
			break;
		}
		case BTPLAYER_MODE_USOUND:
		{
			char mode[] = "UAC";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_USOUND\n");
			break;
		}
		case BTPLAYER_MODE_UDISK:
		{
			char mode[] = "UDK";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_UDISK\n");
			break;
		}
		case BTPLAYER_MODE_RECORD:
		{
			char mode[] = "REC";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BTPLAYER_MODE_RECORD\n");
			break;
		}
		case BTPLAYER_MODE_TWS_BMR:
		case BTPLAYER_MODE_AURACAST_BMR:
		{
			char mode[] = "BMR";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display BMR\n");
			break;
		}
		case BTPLAYER_MODE_SPDIF:
		{
			char mode[] = "SPF";
			segled_display_number_string(ui_context.segled_dev, 0, mode, true);
			SYS_LOG_INF("segled display SPF\n");
			break;
		}
		default:
		{
			SYS_LOG_INF("invalid btplayer_mode\n");
			break;
		}
	}


}

void ui_event_process(struct app_msg *msg)
{
	if(!ui_context.segled_dev)
	{
		SYS_LOG_ERR("ui_process not init\n");
		return;
	}

	switch(msg->cmd)
	{
	
#ifdef CONFIG_SEGLED_ACTS_EAGLE
		case SEGLED_EVENT_CLEAR_SCREEN:
		{
			segled_clear_screen(ui_context.segled_dev, LED_CLEAR_ALL);   /*全屏清除*/
			break;
		}
		case SEGLED_EVENT_DISPLAY_NUMBER:
		{
			
			segled_display_number(ui_context.segled_dev, 0, 1, true);
			break;
		}
		case SEGLED_EVENT_DISPLAY_STRING:
		{
			segled_clear_screen(ui_context.segled_dev, LED_CLEAR_ALL);
			_segled_display_string(msg->value);
			break;
		}
		case SEGLED_EVENT_DISPLAY_ICON:
		{
			//segled_display_icon(ui_context.segled_dev, 0, false);
			_segled_display_icon(msg->value);
			break;
		}
		case SEGLED_EVENT_REFRESH_ONOFF:
		{
			segled_refresh_onoff(ui_context.segled_dev, true);
			break;
		}
		case SEGLED_EVENT_UPDATE_SEG_MAP:
		{
			//segled_update_seg_map();
			break;
		}
#endif
		
#ifdef CONFIG_ACT_LED
		case LED_EVENT_OFF:
		{
			if(LED_DEV0 == msg->value) {
				led_display(ui_context.led0_dev, LED_OP_OFF, NULL, NULL);
				ui_context.led0_state = LED_STATE_OFF;
			}
			else if(LED_DEV1 == msg->value) {
				led_display(ui_context.led1_dev, LED_OP_OFF, NULL, NULL);
				ui_context.led1_state = LED_STATE_OFF;
			}
			break;
		}
		case LED_EVENT_ON:
		{
			if(LED_DEV0 == msg->value) {
				led_display(ui_context.led0_dev, LED_OP_ON, NULL, NULL);
				ui_context.led0_state = LED_STATE_ON;
			}
			else if(LED_DEV1 == msg->value) {
				led_display(ui_context.led1_dev, LED_OP_ON, NULL, NULL);
				ui_context.led1_state = LED_STATE_ON;
			}
			break;
		}
		case LED_EVENT_FIXED:
		{
			printk("led flash\n");
			pwm_fixed_ctrl_t pwm_ctrl = {1000, 500};
			
			if(LED_DEV0 == msg->value) {
				led_display(ui_context.led0_dev, LED_OP_FIXED, &pwm_ctrl, NULL);
				ui_context.led0_state = LED_STATE_FLASH;
			}
			else if(LED_DEV1 == msg->value) {
				led_display(ui_context.led1_dev, LED_OP_FIXED, &pwm_ctrl, NULL);
				ui_context.led1_state = LED_STATE_FLASH;
			}
			break;
		}

#endif

		default:
			break;
	}
}

void ui_monitor_handle(void)
{
	struct app_msg msg = {0};
	msg.type = MSG_UI_EVENT;
	static int count = 0;
	count++;

	int btlink_state = btplayer_get_bt_link_status();
	
	/*bt link state check*/
	{	
		if(0 == count%500){
			SYS_LOG_INF(" btlink_state: 0x%x\n (br) led1 state: %d\n (tws) led0 state: %d\n", 
				btlink_state, ui_context.led1_state, ui_context.led0_state);
		}

		if(btlink_state & (BTPLAYER_LINK_PAIR_MODE | BTPLAYER_LINK_WAIT_CONNECT | BTPLAYER_LINK_RECONNECT)) {
			if(LED_STATE_FLASH != ui_context.led1_state) {
				msg.cmd = LED_EVENT_FIXED;
				msg.value = LED_DEV1;
				ui_event_process(&msg);
			}
		}
		else if(btlink_state & BTPLAYER_LINK_CONNECTED) {
			if(LED_STATE_ON != ui_context.led1_state) {
				msg.cmd = LED_EVENT_ON;
				msg.value = LED_DEV1;
				ui_event_process(&msg);
			}
		}
		else {
			if(LED_STATE_OFF != ui_context.led1_state) {
				msg.cmd = LED_EVENT_OFF;
				msg.value = LED_DEV1;
				ui_event_process(&msg);
			}
		}
	}

	/* tws state check */
	{
		if(btlink_state & BTPLAYER_LINK_TWS_PAIR_SERACH) {
			if(LED_STATE_FLASH != ui_context.led0_state) {
				msg.cmd = LED_EVENT_FIXED;
				msg.value = LED_DEV0;
				ui_event_process(&msg);
			}
		}
		else if(!(btlink_state & BTPLAYER_LINK_TWS_CONNECTED)) {
			if(LED_STATE_OFF != ui_context.led0_state) {
				msg.cmd = LED_EVENT_OFF;
				msg.value = LED_DEV0;
				ui_event_process(&msg);
			}
		}
	}
}

void ui_process_init(void)
{
	ui_context.segled_dev = (struct device*)DEVICE_DT_GET(SEGLEDNODE);
	ui_context.led0_dev = (struct device*)DEVICE_DT_GET_OR_NULL(LED0NODE);
	ui_context.led1_dev = (struct device*)DEVICE_DT_GET_OR_NULL(LED1NODE);
	if(!ui_context.segled_dev){
		SYS_LOG_ERR("no segled device\n");
	}

	_segled_display_string(BTPLAYER_MODE_BR_MUSIC);
}
#endif
