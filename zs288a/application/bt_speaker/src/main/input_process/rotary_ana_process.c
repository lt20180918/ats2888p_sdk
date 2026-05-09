#include "rotary_ana_process.h"

int ana_knob_value_map(uint16_t key_code, uint32_t key_value)
{
	key_value = key_value >> 16;
	
	switch(key_code)
	{
		case ROTARY_ANA_CODE0:
		{
			//btplayer_set_vol(key_value);
			SYS_LOG_INF("ROTARY_ANA_CODE0 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE1:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE1 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE2:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE2 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE3:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE3 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE4:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE4 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE5:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE5 value: %d\n", key_value);
			break;
		}
		case ROTARY_ANA_CODE6:
		{
			SYS_LOG_INF("ROTARY_ANA_CODE6 value: %d\n", key_value);
			break;
		}
		default:
		{
			SYS_LOG_INF("invalide ROTARY_ANA_CODE: %d\n", key_code);
			break;
		}
	}
	return 0;
}





#ifdef CONFIG_INPUT_DEV 
static void _system_ana_rotary_event_cb(u16_t key_code, u32_t key_value)
{		
	if(msg_manager_get_free_msg_num() < 10) {
		SYS_LOG_INF("no enough msg, drop analog rotary event\n");
		return;
	}

	struct app_msg  msg = {0};
	msg.type   = MSG_INPUT_EVENT;
	msg.cmd = INPUT_EVENT_ANA_ROTARY_KNOB;
	msg.value  = key_code | (key_value << 16);
	send_async_msg("main", &msg);
}

#endif

void ana_knob_init(void)
{
	input_ana_rotary_init(_system_ana_rotary_event_cb);
}

