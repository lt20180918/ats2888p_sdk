#include <zephyr/sys/util.h>
#include <soc.h>
#include <mem_manager.h>
#include <msg_manager.h>

#include "dipsw_process.h"
#include "rotary_dig_process.h"



struct {
	digknob_func_map_t* map;
	int map_size;
}func_map = {0};



static void _dipsw_function_process(uint32_t dipsw_value)
{
	int i;

	for(i=0; i < func_map.map_size; i++)
	{
		if(dipsw_value == func_map.map[i].dipsw_value)
		{
			SYS_LOG_INF("dipsw_value: 0x%x, function matched\n", dipsw_value);
			set_dig_knob_func(func_map.map[i].func);
			break;
		}
	}

	if(func_map.map_size == i)
	{
		SYS_LOG_INF("dipsw_value no match function: 0x%x\n", dipsw_value);
		set_dig_knob_func(NULL);
	}
}

/*为旋钮指定功能*/
int dipsw_value_map(u16_t dipsw_code, u32_t dipsw_value)
{
	dipsw_value = dipsw_value >> 16;
	SYS_LOG_INF("dipsw_code:%d  dipsw_value:0x%x\n",dipsw_code, dipsw_value); 

	if(KEY_DIPSWITCH != dipsw_code)
	{
		SYS_LOG_INF("invalid dipsw_code\n");
		return -EINVAL;
	}

	_dipsw_function_process(dipsw_value);

	return 0; 
}


static void _system_dipsw_event_cb(u16_t key_code, u32_t key_value)
{	
	if(msg_manager_get_free_msg_num() < 10) {
		SYS_LOG_INF("no enough msg, drop dipswitch event\n");
		return;
	}

	struct app_msg  msg = {0};
	msg.type   = MSG_INPUT_EVENT;
	msg.cmd = INPUT_EVENT_DIPSWITCH;
	msg.value  = key_code | (key_value<<16);
	send_async_msg("main", &msg);
}

void dipsw_init(void)
{
	input_dipsw_init(_system_dipsw_event_cb);

	func_map.map = get_knob_func_map(&func_map.map_size);
	if(!func_map.map)
		SYS_LOG_ERR("no digital knob funcmap\n");
}

