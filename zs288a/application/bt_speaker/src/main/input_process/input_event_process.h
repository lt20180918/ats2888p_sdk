#ifndef INPUT_EVENT_PROCESS_H
#define INPUT_EVENT_PROCESS_H

#include "key_process.h"
#include "dipsw_process.h"
#include "rotary_dig_process.h"
#include "rotary_ana_process.h"



typedef enum
{
	INPUT_EVENT_KEY = 0,
	INPUT_EVENT_DIG_ROTARY_KNOB,
	INPUT_EVENT_ANA_ROTARY_KNOB,
	INPUT_EVENT_DIPSWITCH,
}input_event_e;

void input_init(void);

#endif
