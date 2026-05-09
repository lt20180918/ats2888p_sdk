#include <os_common_api.h>
#include <string.h>
#include <key_hal.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <input_dipsw.h>

#define DIPSWITCH_NODE_NAME "dipswitch@0" //DT_PROP(DIPSWITCHNODE, label)

struct input_dipsw_info 
{
	uint16_t report_key_code;
	uint32_t report_key_value;
	event_trigger event_cb;

	struct key_handle * dipsw_handle;
};


struct input_dipsw_info dipsw_info = {0};

static void _dipswitch_event_handle(struct device *dev, struct input_value *val)
{
	if (val->keypad.type != EV_DIPSW) {
		return ;
	}
	printk("dipswitch_event_handle, type: %d, code: %d, value: %d\n", val->keypad.type, val->keypad.code, val->keypad.value);

	dipsw_info.report_key_code = val->keypad.code;
	dipsw_info.report_key_value = val->keypad.value;
	if (dipsw_info.event_cb) {
		dipsw_info.event_cb(dipsw_info.report_key_code, dipsw_info.report_key_value);
	}
}


int input_dipsw_init(event_trigger event_cb)
{
	if ((dipsw_info.dipsw_handle = (struct key_handle*)key_device_open(&_dipswitch_event_handle, DIPSWITCH_NODE_NAME)) == NULL) {
		printk("input_manager_init: dipswitch failed\n");
		return -ENXIO;
	}

	dipsw_info.event_cb = event_cb;
	//dipsw_info.report_key_type = KEY_DIPSWITCH;

	return 0;
}

int input_dipsw_deinit(void)
{
	if(dipsw_info.dipsw_handle){
		key_device_close(dipsw_info.dipsw_handle);
		dipsw_info.dipsw_handle = NULL;
		return 0;
	}
	
	return -ENXIO;
}

