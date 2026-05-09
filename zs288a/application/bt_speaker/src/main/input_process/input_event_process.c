#include "input_event_process.h"


void input_event_process(struct app_msg *msg)
{
	wakelock_reset_counter();

	uint16_t key_code = msg->value & 0xffff;
	uint32_t key_type = msg->value & 0xffff0000;
			
	switch(msg->cmd)
	{
		case INPUT_EVENT_KEY:
		{
			key_value_map(key_code, key_type);
			break;
		}
#ifdef  CONFIG_INPUT_DIPSW
		case INPUT_EVENT_DIPSWITCH:
		{
			dipsw_value_map(key_code, key_type);
			break;
		}
#endif
#ifdef  CONFIG_INPUT_DIG_ROTARY
		case INPUT_EVENT_DIG_ROTARY_KNOB:
		{
			dig_knob_value_map(key_code, key_type);
			break;
		}
#endif
#ifdef CONFIG_INPUT_ANA_ROTARY
		case INPUT_EVENT_ANA_ROTARY_KNOB:
		{
			ana_knob_value_map(key_code, key_type);
			break;
		}
#endif
		default:
			break;
	}
}



void input_init(void)
{
	key_init();
#ifdef  CONFIG_INPUT_DIG_ROTARY
	dig_knob_init();
#endif
#ifdef  CONFIG_INPUT_DIPSW
	dipsw_init();
#endif
#ifdef CONFIG_INPUT_ANA_ROTARY
	ana_knob_init();
#endif
}
