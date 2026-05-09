#include <os_common_api.h>
#include <string.h>
#include <key_hal.h>
#include <mem_manager.h>
#include <input_ana_rotary.h>

#define ANAROTARY_NODE_NAME "anarotary@0"

struct input_ana_rotary_info 
{
	struct input_value reported_value[INPUT_ROTARY_ANA_NUM];

 	uint16_t report_rotary_val;
 	uint16_t report_key_code;
 	uint32_t report_key_type;
	
	event_trigger event_cb;
	struct k_work_delayable rotary_work;
	struct key_handle * knob_handle;
};


struct input_ana_rotary_info ana_rotary_info = {0};

/*分别记录之前传上来的各个旋钮的rotary value，只对应用层上报发生改变了的值*/
/*用code字段标记旋钮，以便应用层能够区分上来的值是哪个旋钮*/
static void _rotary_event_handle(struct device *dev, struct input_value *val)
{
	if (ana_rotary_info.event_cb)
	{
		for(int i=0; i < INPUT_ROTARY_ANA_NUM; i++)
		{
			if (val[i].keypad.type != EV_ANA_ROTARY) {
				continue;
			}

			if(ana_rotary_info.reported_value[i].keypad.code == val[i].keypad.code)
			{
				//由电压映射得到的档位            0~15
				//只上报发生了改变的值
				if(ana_rotary_info.reported_value[i].keypad.value != val[i].keypad.value)
				{
					ana_rotary_info.event_cb(val[i].keypad.code, val[i].keypad.value);
					printk("report analog rotary(%d), value: %d\n", val[i].keypad.code, val[i].keypad.value);
					
					ana_rotary_info.reported_value[i].keypad.value = val[i].keypad.value;
				}
			}
		}
	}
	else
	{
		printk("err: ana_rotary_info has no event_cb\n");
		return;
	}
}


int input_ana_rotary_init(event_trigger event_cb)
{
	uint32_t anarotary_code_array[] = ANAROTARY_CODE_ARRAY;

	memset(&ana_rotary_info, 0, sizeof(ana_rotary_info));
	
	if ((ana_rotary_info.knob_handle = (struct key_handle*)key_device_open(&_rotary_event_handle, ANAROTARY_NODE_NAME)) == NULL) {
		printk("analog rotary init failed\n");
		return -ENXIO;
	}

	for(int i=0; i<INPUT_ROTARY_ANA_NUM; i++){
		ana_rotary_info.reported_value[i].keypad.code = anarotary_code_array[i];
		ana_rotary_info.reported_value[i].keypad.value = -1;
	}

	for(int i=0; i<INPUT_ROTARY_ANA_NUM; i++){
		if(0 == ana_rotary_info.reported_value[i].keypad.code){
			SYS_LOG_ERR("analog rotary init failed: incomplete param\n");
			return -EINVAL;
		}
	}

	ana_rotary_info.event_cb = event_cb;
	printk("analog rotary init finished\n");
	return 0;
}

int input_ana_rotary_deinit(void)
{
	if(ana_rotary_info.knob_handle){
		key_device_close(ana_rotary_info.knob_handle);
		ana_rotary_info.knob_handle = NULL;
		return 0;
	}
	
	return -ENXIO;
}




