#ifndef ROTARY_ANA_PROCESS_H
#define ROTARY_ANA_PROCESS_H

#include <zephyr/sys/util.h>
#include <soc.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <app_defines.h>
#include <tts_manager.h>

#include "../main.h"
#include <bt_manager.h>
#include <bt_player.h>

#include <input_ana_rotary.h>








int ana_knob_value_map(uint16_t key_code, uint32_t key_value);

void ana_knob_init(void);

















#endif
