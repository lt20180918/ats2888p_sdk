#include <os_common_api.h>
#include <string.h>
#include <key_hal.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <input_dig_rotary.h>

struct input_dig_rotary_info 
{
	uint16_t report_key_code;
	uint32_t report_key_value;
	uint32_t input_value;
	
	event_trigger event_cb;
	struct k_work_delayable rotary_work;
	struct key_handle * knob_handle;
};


struct input_dig_rotary_info dig_rotary_info = {0};

static void _rotarykey_delay_release(struct k_work *work)
{
	dig_rotary_info.report_key_value = DIG_KNOB_RELEASE;
	dig_rotary_info.input_value = DIG_KNOB_NULL;		// released

	if (dig_rotary_info.event_cb) {
		dig_rotary_info.event_cb(dig_rotary_info.report_key_code, dig_rotary_info.report_key_value);
		//printk("_rotarykey_delay_release\n");
	}
	else
	{
		printk("err: dig_rotary_info has no event_cb\n");
	}
	return ;
}

static void _rotary_event_handle(struct device *dev, struct input_value *val)
{
	u32_t  last_input_value = DIG_KNOB_NULL;
	if (val->keypad.type != EV_DIG_ROTARY) {
		return ;
	}

	// markdown last rotarykey direction
	/*_rotarykey_delay_release会清除dig_rotary_info->press_type， 只有同一方向继续转动，且触发间隔小于700ms才能进入这里*/
	if (dig_rotary_info.input_value == DIG_KNOB_INCREASE \
	||  dig_rotary_info.input_value == DIG_KNOB_DECREASE) {
		last_input_value = dig_rotary_info.input_value;
	}

	if (KEY_VOLUMEUP == val->keypad.value) {
		dig_rotary_info.input_value = DIG_KNOB_INCREASE;
		dig_rotary_info.report_key_value = DIG_KNOB_INCREASE;
	}
	else if (KEY_VOLUMEDOWN == val->keypad.value) {
		dig_rotary_info.input_value = DIG_KNOB_DECREASE;
		dig_rotary_info.report_key_value = DIG_KNOB_DECREASE;
	}
	else {
		dig_rotary_info.input_value = DIG_KNOB_NULL;
		dig_rotary_info.report_key_value = DIG_KNOB_NULL;
		return ;
	}

	if (dig_rotary_info.event_cb) {
		dig_rotary_info.event_cb(dig_rotary_info.report_key_code, dig_rotary_info.report_key_value);
		printk("report knob code: 0x%x, type: 0x%x\n", dig_rotary_info.report_key_code, dig_rotary_info.report_key_value);
	}
	else
	{
		printk("err: dig_rotary_info has no event_cb\n");
		return;
	}

	/*每次上报完之后都要执行一个release操作，要么是立即执行，要么延后执行*/
	/*700ms内执行了反向旋转的操作，则立即上报一个release*/
	// opposite direction: do release first
	if (last_input_value != DIG_KNOB_NULL && last_input_value != dig_rotary_info.input_value) {
		os_delayed_work_cancel(&dig_rotary_info.rotary_work);
		_rotarykey_delay_release(NULL);
	}
	else{
		// cancel submited work and resubmit: release rotarykey a few moment later
		os_delayed_work_submit(&dig_rotary_info.rotary_work, 700);
	}
}


int input_dig_rotary_init(event_trigger event_cb)
{
	memset(&dig_rotary_info, 0, sizeof(dig_rotary_info));
	
	if((dig_rotary_info.knob_handle = (struct key_handle*)key_device_open(&_rotary_event_handle, "digrotary")) == NULL) {
		printk("digital rotary init failed\n");
		return -ENXIO;
	}
	dig_rotary_info.report_key_code = KEY_ROTARYKEY;
	
	os_delayed_work_init(&dig_rotary_info.rotary_work, _rotarykey_delay_release);

	dig_rotary_info.event_cb = event_cb;
	printk("%s, init finished\n", __func__);
	return 0;
}

int input_dig_rotary_deinit(void)
{
	if(dig_rotary_info.knob_handle){
		key_device_close(dig_rotary_info.knob_handle);
		dig_rotary_info.knob_handle = NULL;
		return 0;
	}
	
	return -ENXIO;
}




