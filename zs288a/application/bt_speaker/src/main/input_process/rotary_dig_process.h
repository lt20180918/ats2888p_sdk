#ifndef ROTARY_DIG_PROCESS_H
#define ROTARY_DIG_PROCESS_H

#include <zephyr/sys/util.h>
#include <soc.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <sys_monitor.h>
#include <app_defines.h>
#include <tts_manager.h>

#include "../main.h"
#include <bt_manager.h>
#include <bt_player.h>

#include <input_dig_rotary.h>
#include <input_dipsw.h>


typedef void (*knob_proc_func)(u32_t knob_value);

typedef struct
{	
	u32_t dipsw_value;
	knob_proc_func func;		
}digknob_func_map_t;


digknob_func_map_t* get_knob_func_map(int* map_size);
void set_dig_knob_func(knob_proc_func new_func);
int dig_knob_value_map(u16_t knob_code, u32_t knob_type);

void dig_knob_init(void);



#endif
