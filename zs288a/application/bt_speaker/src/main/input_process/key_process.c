/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/util.h>
#include <soc.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <input_keypad.h>
#include <tts_manager.h>

#include "input_event_process.h"

static void _key_enter_to_adfu_check(void)
{
   struct input_value val = {0};

	val.keypad.value = 0;
	val.keypad.code  = KEY_MENU;
	input_dev_inquiry(DEVICE_DT_GET(DT_NODELABEL(adckey)), &val);
	if (val.keypad.value) {
		sys_pm_reboot(REBOOT_TYPE_GOTO_ADFU);
	}
}


/*---------------------------------input manager initialize-------------------------------------*/
#ifdef CONFIG_INPUT_DEV
static void _system_key_event_cb(u16_t key_code, u32_t key_type)
{
	/*filter onoff key for power on */
	if ((key_code == KEY_POWER)
	    && (k_uptime_get() < 1800)) {
		return;
	}

	if(msg_manager_get_free_msg_num() < 10) {
		SYS_LOG_INF("no enough msg, drop key event\n");
		return;
	}

	struct app_msg  msg = {0};
	msg.type   = MSG_INPUT_EVENT;
	msg.cmd = INPUT_EVENT_KEY;
	msg.value  = key_type | key_code;
	send_async_msg("main", &msg);
}
#endif

#define LONG_PRESS_TIMER 10			/* time = interval*10 = 40*10 = 400ms */
#define SUPER_LONG_PRESS_TIMER             50   /* time */
#define SUPER_LONG_PRESS_6S_TIMER         150   /* time */

//#define LONG_PRESS_TIMER 10 * 40
//#define SUPER_LONG_PRESS_TIMER             50 * 40   /* time */
//#define SUPER_LONG_PRESS_6S_TIMER         150 * 40  /* time */
#define QUICKLY_CLICK_DURATION 300 /* ms */
#define KEY_EVENT_CANCEL_DURATION 50 /* ms */

void key_init(void)
{
	input_key_param_t key_param;

    _key_enter_to_adfu_check();


	key_param.long_press_time = LONG_PRESS_TIMER;
	key_param.super_long_press_time = SUPER_LONG_PRESS_TIMER;
	key_param.super_long_press_6s_time = SUPER_LONG_PRESS_6S_TIMER;
    
	key_param.quickly_click_duration = QUICKLY_CLICK_DURATION; 
	key_param.key_event_cancel_duration = KEY_EVENT_CANCEL_DURATION;
#ifdef CONFIG_INPUT_DEV
	input_keypad_init(&key_param, _system_key_event_cb);
	/** input init is locked ,so we must unlock*/
	input_keypad_unlock();
#endif
}

static int _key_menu_process(u32_t key_type)
{	
	int ret = KEYFUNC_ERROR;
	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:		
		{
			SYS_LOG_INF("KEYFUNC_ACTIVE_DEV_SWITCH\n");
			ret = KEYFUNC_ACTIVE_DEVICE_SWITCH;
			break;
		}
		case KEY_TYPE_LONG_DOWN:		
		{
			ret = KEYFUNC_VOCAL_REMOVE;
			break;
		}

		default: 
			break;
	}
	
	return ret;
}

static int _key_adfu_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;
	
	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			ret = KEYFUNC_ADFU;
			break;
		}
		default:
			break;
	}
	
	return ret;
}

static int _key_power_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_POWER_OFF;
		#ifdef CONFIG_BT_MANAGER
			if(BTPLAYER_MODE_BR_CALL == btplayer_get_mode())
			{
				ret = KEYFUNC_REJECT_CALL;					
			}
		#endif
			break;
		}
		case KEY_TYPE_SHORT_UP:
		{
			switch(btplayer_get_mode())
			{
				case BTPLAYER_MODE_BR_CALL:
				{
					switch(btplayer_get_state())
					{
						case BTPLAYER_STATE_CALL_3WAYIN:
						{
							ret = KEYFUNC_HOLD_CALL_ACTIVE_3WAY;  /*保持第一个，接听新来电*/  				/*多次按键会在两个通话之间切换*/
							break;
						}
	
						case BTPLAYER_STATE_CALL_3WAYHOLD:
						{
							ret = KEYFUNC_HANGUP_CALL_ACTIVE_3WAY;  /*挂断第一个电话，接听新来电*/
							break;
						}
						
						case BTPLAYER_STATE_CALL_INCOMING:
						{
							ret = KEYFUNC_ACCEPT_CALL;
							break;
						}
						case BTPLAYER_STATE_CALL_ONGOING:
						case BTPLAYER_STATE_CALL_OUTGOING:
						{
							ret = KEYFUNC_HANGUP_CALL;
							break;
						}

						default:
							break;
					}
					break;
				}
				default:
					break;
			}
			break;
		}
		
		default:
			break;
	}
	
	return ret;
}

static int _key_play_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			btplayer_state_e media_state = btplayer_get_state();
			SYS_LOG_INF("APP_STATE: 0x%x\n", media_state);
			if(BTPLAYER_STATE_PLAYING & media_state)
				ret = KEYFUNC_MEDIA_PAUSE;
			else if(BTPLAYER_STATE_PAUSED & media_state)
				ret = KEYFUNC_MEDIA_PLAY;
			else
			{
				SYS_LOG_ERR("INVALID PLAY STATE: %d\n",media_state);
			}
		
			break;
		}
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_EQ_SWITCH;
			break;
		}
		default:
			break;
	}

	return ret;
}

static int _key_pair_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			ret = KEYFUNC_ENTER_PAIRING_MODE;
			break;
		}
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_CLEAR_PAIR_LIST;
			break;
		}
		default:
			break;
	}

	return ret;
}

static int _key_tws_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			ret = KEYFUNC_TWS_SEARCH;
			break;
		}
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_CLEAR_TWS_PAIR_INFO;
			break;
		}
		default:
			break;
	}

	return ret;
}

static int _key_auracast_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			ret = KEYFUNC_AURACAST_SWITCH;
			break;
		}

		default:
			break;
	}

	return ret;
}

static int _key_prevsong_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
			ret = KEYFUNC_PLAY_PREVIOUS_SONG;
			break;

		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_SEEKBW_START;
			break;
		}
		case KEY_TYPE_LONG_UP:
		{
			ret = KEYFUNC_SEEKBW_STOP;
			break;
		}
		
		default:
			break;
	}	

	return ret;
}

static int _key_nextsong_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
			ret = KEYFUNC_PLAY_NEXT_SONG;
			break;
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_SEEKFW_START;
			break;
		}
		case KEY_TYPE_LONG_UP:
		{
			ret = KEYFUNC_SEEKFW_STOP;
			break;
		}

		default:
			break;
	}

	return ret;
}

static int _key_rec_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			ret = KEYFUNC_REC_CONTROL;
			break;
		}
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_REC_PLAY_CONTROL;
			//ret = KEYFUNC_DELETE_LAST_REC_FILE;
			break;
		}
		default:
			break;
	}

	return ret;
}

static int _key_live_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
		{
			
			break;
		}
		case KEY_TYPE_LONG_DOWN:
		{
			ret = KEYFUNC_MIC_FIRST;
			break;
		}
		default:
			break;
	}

	return ret;
}

int key_f2_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;

	switch(key_type)
	{
		case KEY_TYPE_SHORT_UP:
			ret = KEYFUNC_EQ_SWITCH;
			break;	
		default:
			break;
	}

	return ret;
}

int key_f3_process(u32_t key_type)
{
	int ret = KEYFUNC_ERROR;
	SYS_LOG_INF("key_f3_process \n");
	
	return ret;
}


int key_value_map(u16_t key_code, u32_t key_type)
{
	SYS_LOG_INF("key_code:0x%x  key_type:0x%x\n",key_code, key_type); 
	
	int ret = -1;
	uint32_t keyfunc = KEYFUNC_ERROR;
	
	switch(key_code)
	{
		case KEY_MENU: //aka: KEY_MODE
		{
			keyfunc = _key_menu_process(key_type);
			break;
		}

		case KEY_PAIR:		//47
		{
			keyfunc = _key_pair_process(key_type);
			break;
		}

		case KEY_TWS:		//48
		{
			keyfunc = _key_tws_process(key_type);
			break;
		}

		case KEY_ACAST:		//49
		{
			keyfunc = _key_auracast_process(key_type);
			break;
		}

		case KEY_PREVIOUSSONG:	//2
		{
			keyfunc = _key_prevsong_process(key_type);
			break;
		}

		case KEY_NEXTSONG:		//3
		{
			keyfunc = _key_nextsong_process(key_type);
			break;
		}

		case KEY_POWER:			//1
		{
			keyfunc = _key_power_process(key_type);
			break;
		}

		case KEY_PLAY:		//51
		{
			keyfunc = _key_play_process(key_type);
			break;
		}

		case KEY_REC:		//50
		{
			keyfunc = _key_rec_process(key_type);
			break;
		}

		case KEY_LIVE:		//9
		{
			keyfunc = _key_live_process(key_type);
			break;
		}

		case KEY_ADFU:		//?
		{
			keyfunc = _key_adfu_process(key_type);
			
			break;
		}
		
		case KEY_F2: 
		{
			keyfunc = key_f2_process(key_type);
			break;
		}

		case KEY_F3: 
		{
			keyfunc = key_f3_process(key_type);
			break;
		}

		default:
		{
			SYS_LOG_ERR("unknow key code %d\n", key_code);
			return 0;
		}
	}

	if(KEYFUNC_ERROR != keyfunc)
	{
		key_function_process(keyfunc);
		ret = 0;
	}
	
	return ret; 
}

