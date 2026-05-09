/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "rotary_dig_process.h"

struct
{
	uint32_t svol_max 	: 1;
	uint32_t svol_min 	: 1;
	uint32_t mvol_max 	: 1;
	uint32_t mvol_min 	: 1;
	uint32_t gvol_max 	: 1;
	uint32_t gvol_min 	: 1;
	uint32_t mrvb_max 	: 1;
	uint32_t mrvb_min 	: 1;
	uint32_t micbl_max 	: 1;
	uint32_t micbl_min 	: 1;
	uint32_t micbh_max 	: 1;
	uint32_t micbh_min 	: 1;

	uint8_t cur_digknob_func;

	knob_proc_func digital_knobfunc_proc;
	
}knob_proc_context = {0};

static main_context_t *main_context = NULL;

static void _digital_knob_svol_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			if(!main_context->system_status.volume_boundary_reached)
			{
				btplayer_adjust_vol(1);
				SYS_LOG_INF("system volume up\n");
			}
			break;
		}

		case DIG_KNOB_DECREASE:
		{
			if(!main_context->system_status.volume_boundary_reached)
			{
				SYS_LOG_INF("system volume down\n");
				btplayer_adjust_vol(-1);
			}
			break;
		}

		case DIG_KNOB_RELEASE:
		{
			main_context->system_status.volume_boundary_reached = false;
			SYS_LOG_INF("knob release\n");
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static void _digital_knob_mvol_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			btplayer_karaoke_mic_adjust_vol(1);
			SYS_LOG_INF("mic volume up\n");
			break;
		}

		case DIG_KNOB_DECREASE:
		{
			btplayer_karaoke_mic_adjust_vol(-1);
			SYS_LOG_INF("mic volume down\n");
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static void _digital_knob_gvol_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			btplayer_karaoke_guitar_adjust_vol(1);
			SYS_LOG_INF("guitar volume up\n");
			break;
		}

		case DIG_KNOB_DECREASE:
		{	
			SYS_LOG_INF("guitar volume down\n");
			btplayer_karaoke_guitar_adjust_vol(-1);
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static void _digital_knob_mrvb_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			btplayer_karaoke_set_mic_mix(1);
			SYS_LOG_INF("mrvb increase\n");
			break;
		}

		case DIG_KNOB_DECREASE:
		{
			btplayer_karaoke_set_mic_mix(-1);
			SYS_LOG_INF("mrvb decrease\n");
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static void _digital_knob_micbl_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			btplayer_karaoke_set_mic_bass(1);
			SYS_LOG_INF("micbl increase\n");
			break;
		}

		case DIG_KNOB_DECREASE:
		{
			btplayer_karaoke_set_mic_bass(-1);
			SYS_LOG_INF("micbl decrease\n");
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static void _digital_knob_micbh_process(u32_t knob_value)
{
	switch(knob_value)
	{
		case DIG_KNOB_INCREASE:
		{
			btplayer_karaoke_set_mic_trible(1);
			SYS_LOG_INF("micbh increase\n");
			break;
		}

		case DIG_KNOB_DECREASE:
		{
			btplayer_karaoke_set_mic_trible(-1);
			SYS_LOG_INF("micbh decrease\n");
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid knob_value: %d\n", knob_value);
			break;
		}
	}
}

static digknob_func_map_t func_map[] = 
{
	{DIPSW_SYSTEM_VOL, _digital_knob_svol_process},
	{DIPSW_MIC_VOL, 	_digital_knob_mvol_process},
	{DIPSW_GUITAR_VOL, _digital_knob_gvol_process},
	{DIPSW_MIC_RVB, 	_digital_knob_mrvb_process},
	{DIPSW_MIC_BL, 	_digital_knob_micbl_process},
	{DIPSW_MIC_HL, 	_digital_knob_micbh_process},
};

digknob_func_map_t* get_knob_func_map(int *map_size)
{
	if(map_size)
		*map_size = ARRAY_SIZE(func_map);
	
	return func_map;
}

void set_dig_knob_func(knob_proc_func new_func)
{
	knob_proc_context.digital_knobfunc_proc = new_func;
}

int dig_knob_value_map(u16_t knob_code, u32_t knob_value)
{
	knob_value = knob_value >> 16;
	
	SYS_LOG_INF("knob_code:0x%x  knob_value:0x%x\n",knob_code, knob_value); 
	
	if(KEY_ROTARYKEY != knob_code)
	{
		SYS_LOG_INF("invalid knob code\n");
		return -EINVAL;
	}

	if(knob_proc_context.digital_knobfunc_proc){
		knob_proc_context.digital_knobfunc_proc(knob_value);
	}
	else
		SYS_LOG_INF("no digital_knobfunc_proc\n");

	return 0;
}


#ifdef CONFIG_INPUT_DEV 
static void _system_knob_event_cb(u16_t key_code, u32_t key_value)
{	
	if(msg_manager_get_free_msg_num() < 10) {
		SYS_LOG_INF("no enough msg, drop digital rotary event\n");
		return;
	}

	struct app_msg  msg = {0};
	msg.type   = MSG_INPUT_EVENT;
	msg.cmd = INPUT_EVENT_DIG_ROTARY_KNOB;
	msg.value  = key_code | (key_value<<16);
	send_async_msg("main", &msg);
}

#endif

void dig_knob_init(void)
{
	input_dig_rotary_init(_system_knob_event_cb);
	main_context = get_main_context();
}



