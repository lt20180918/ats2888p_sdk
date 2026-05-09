/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file input manager interface
 */

#include <os_common_api.h>
#include <string.h>
#include <key_hal.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <input_keypad.h>

#define KEY_VALUE(event) ((event) & 0x0000FFFF)
#define KEY_TYPE(event)  ((event) & 0xFFFF0000)
//#define KEY_EVENT(value, type) ((value) | (type))



struct input_keypad_info
{
#ifndef CONFIG_SIMULATOR
    struct k_work_delayable report_work;
    struct k_work_delayable hold_key_work;
#else
    os_work_delayable report_work;
    os_work_delayable hold_key_work;
#endif
    event_trigger event_cb;
	key_is_support_hold is_support_hold;
    uint32_t press_type;
    uint16_t press_code;
    uint16_t report_press_code;
    uint32_t report_key_value;
    uint32_t last_report_key_value;
    uint32_t callback_key_value;
    int64_t report_stamp;
    uint32_t press_timer;
    uint16_t click_num: 4;
	uint16_t long_press_reported:1;
	uint16_t super_long_press_reported:1;
	uint16_t super_long_press_6s_reported:1;
	uint16_t super_long_press_10s_reported:1;
    void *onoff_handle;
    void *adckey_handle;
    void *gpiokey_handle;
    uint16_t long_press_time;
    uint16_t super_long_press_time;
    uint16_t super_long_press_6s_time;
    uint16_t super_long_press_10s_time;

    uint16_t quickly_click_duration;
    uint16_t key_event_cancel_duration;
    uint8_t hold_press_interval_time;

    bool input_keypad_lock;
};

static struct input_keypad_info input_keypad;
static struct input_keypad_info *keypad;

bool input_keypad_lock(void)
{
    unsigned int key;
    printk("%s\n", __func__);
    key = os_irq_lock();
    keypad->input_keypad_lock = true;
    os_irq_unlock(key);
    return true;
}

bool input_keypad_unlock(void)
{
    unsigned int key;
    printk("%s\n", __func__);

    key = os_irq_lock();
    keypad->input_keypad_lock = false;
    os_irq_unlock(key);
    return true;
}

bool input_keypad_islock(void)
{
    bool result = false;
    unsigned int key;

    key = os_irq_lock();
    result = keypad->input_keypad_lock;
    os_irq_unlock(key);
    return result;
}


void report_key_event_work_handle(struct k_work *work)
{
    struct input_keypad_info *input = CONTAINER_OF((struct k_work_delayable *)work, struct input_keypad_info, report_work);
    uint16_t key_code = keypad->last_report_key_value & (~KEY_TYPE_ALL);
    uint32_t key_type = keypad->last_report_key_value & KEY_TYPE_ALL;


    if (keypad->press_type != KEY_TYPE_SHORT_DOWN)
    {
        input->click_num = 0;
    }

    if (keypad->event_cb)
    {
        keypad->event_cb(key_code, key_type);
    }
}

static void keypad_scan_callback(struct device *dev, struct input_value *val)
{
    static uint8_t last_value = KEY_VALUE_UP;
    bool need_report = false;
    //int32_t time_ms;

    if (val->keypad.type != EV_KEY)
    {
        SYS_LOG_ERR("input type %d not support\n", val->keypad.type);
        return;
    }

    if (last_value != val->keypad.value)
    {
        last_value = val->keypad.value;
    }

    //SYS_LOG_INF("type: %d, code:%d, value:%d\n", val->keypad.type, val->keypad.code, val->keypad.value);
    printk("type: %d, code:%d, value:%d\n", val->keypad.type, val->keypad.code, val->keypad.value);

    switch (val->keypad.value)
    {
    case KEY_VALUE_UP:
        {
            keypad->press_code = val->keypad.code;
            keypad->report_press_code = keypad->press_code;
            keypad->press_code = 0;

            if (keypad->press_type == KEY_TYPE_LONG_DOWN
                || keypad->press_type == KEY_TYPE_LONG)
            {
                keypad->press_type = KEY_TYPE_LONG_UP;
            }
            else if (keypad->press_type == KEY_TYPE_LONG6S)
            {
                keypad->press_type = KEY_TYPE_LONG6S_UP;
            }
            else if (keypad->press_type == KEY_TYPE_LONG10S)
            {
                keypad->press_type = KEY_TYPE_LONG10S_UP;
            }
            else
            {
#ifdef CONFIG_INPUT_MUTIPLE_CLICK
                if (keypad->last_report_key_value == (keypad->press_type | keypad->report_press_code))
                {
                    if (keypad->click_num)
                    {
                        os_delayed_work_cancel(&keypad->report_work);
                    }
                    keypad->click_num++;

                    keypad->report_stamp = k_uptime_get();
                }
                else
                {
                    if (keypad->click_num)
                    {
                        os_delayed_work_cancel(&keypad->report_work);
                    }
                    keypad->click_num = 1;
                    keypad->report_stamp = k_uptime_get();
                }

                switch (keypad->click_num)
                {
                case 1:
                    keypad->press_type = KEY_TYPE_SHORT_UP;
                    break;
                case 2:
                    keypad->press_type = KEY_TYPE_DOUBLE_CLICK;
                    break;
                case 3:
                    keypad->press_type = KEY_TYPE_TRIPLE_CLICK;
                    break;
                case 4:
                    keypad->press_type = KEY_TYPE_QUAD_CLICK;
                    break;
                case 5:
                    keypad->press_type = KEY_TYPE_QUINT_CLICK;
                    break;
                default:
                    keypad->press_type = KEY_TYPE_SHORT_UP;
                    break;

                }
#else
                keypad->press_type = KEY_TYPE_SHORT_UP;
#endif
            }
            keypad->press_timer = 0;
            //keypad->press_timer = k_cyc_to_us_near32(k_cycle_get_32()) / 1000;
            need_report = true;
            break;
        }
    case KEY_VALUE_DOWN:
        {
            if (val->keypad.code != (keypad->press_code & 0xff)
                && val->keypad.code != ((keypad->press_code >> 8) & 0xff))
            {

                keypad->press_code = val->keypad.code;
                if (keypad->report_press_code != keypad->press_code)
                {
                    keypad->click_num = 0;
                }
                keypad->press_timer = 0;
                //keypad->press_timer = k_cyc_to_us_near32(k_cycle_get_32()) / 1000;
#if 0
                keypad->filter_itself = false;
#endif
                keypad->report_press_code = keypad->press_code;
                keypad->press_type = KEY_TYPE_SHORT_DOWN;
				keypad->long_press_reported = 0;
				keypad->super_long_press_reported = 0;
				keypad->super_long_press_6s_reported = 0;
				keypad->super_long_press_10s_reported = 0;
                need_report = true;
            }
            else
            {
                keypad->press_timer++;
				if (keypad->press_timer >= keypad->super_long_press_10s_time && keypad->super_long_press_10s_time) {
					if (keypad->press_type != KEY_TYPE_LONG10S && !keypad->super_long_press_10s_reported)
					{
						keypad->report_press_code = keypad->press_code;
						keypad->press_type = KEY_TYPE_LONG10S;
						need_report = true;
						keypad->super_long_press_10s_reported = 1;
					}
				}
				else if (keypad->press_timer >= keypad->super_long_press_6s_time && keypad->super_long_press_6s_time) {
                    if (keypad->press_type != KEY_TYPE_LONG6S && !keypad->super_long_press_6s_reported)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG6S;
                        need_report = true;
						keypad->super_long_press_6s_reported = 1;
                    }
				}
                else if (keypad->press_timer >= keypad->super_long_press_time)
                {
                    if (keypad->press_type != KEY_TYPE_LONG && !keypad->super_long_press_reported)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG;
                        need_report = true;
						keypad->super_long_press_reported = 1;
                    }
                }
                else if (keypad->press_timer >= keypad->long_press_time)
                {
                    if (keypad->press_type != KEY_TYPE_LONG_DOWN && !keypad->long_press_reported)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG_DOWN;
                        need_report = true;
						keypad->long_press_reported = 1;
                    }
                }
                else
                {}


				if(keypad->is_support_hold && keypad->is_support_hold(keypad->press_code)
						&& keypad->hold_press_interval_time)
				{
					if(keypad->press_timer > keypad->super_long_press_time)
					{
						uint32_t diff_time = keypad->press_timer - keypad->super_long_press_time;
						int32_t press_hold_timer = diff_time - 2 * keypad->hold_press_interval_time;
						if(press_hold_timer > 0){
							if((press_hold_timer % keypad->hold_press_interval_time) == (keypad->hold_press_interval_time -1))
							{
								keypad->report_press_code = keypad->press_code;
								keypad->press_type = KEY_TYPE_HOLD;
								need_report = true;
							}
						}
					}
				}

#if 0
                time_ms = (k_cyc_to_us_near32(k_cycle_get_32()) / 1000) - keypad->press_timer;
                if (time_ms >= keypad->super_long_press_6s_time)
                {
                    if (keypad->press_type != KEY_TYPE_LONG6S)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG6S;
                        need_report = true;
                    }
                }
                else if (time_ms >= keypad->super_long_press_time)
                {
                    if (keypad->press_type != KEY_TYPE_LONG)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG;
                        need_report = true;
                    }
                }
                else if (time_ms >= keypad->long_press_time)
                {
                    if (keypad->press_type != KEY_TYPE_LONG_DOWN)
                    {
                        keypad->report_press_code = keypad->press_code;
                        keypad->press_type = KEY_TYPE_LONG_DOWN;
                        need_report = true;
                    }
                }
                else
                {}
#endif
            }
            break;
        }
    default:
        break;
    }

    if (val->keypad.value == KEY_VALUE_DOWN && keypad->click_num)
    {
        os_delayed_work_cancel(&keypad->report_work);
        os_delayed_work_submit(&keypad->report_work, keypad->quickly_click_duration + keypad->key_event_cancel_duration);
    }

    if (need_report)
    {
        keypad->report_key_value = keypad->press_type
            | keypad->report_press_code;
        keypad->last_report_key_value = keypad->report_key_value;
#if 0
        if (keypad->event_cb)
        {
            keypad->event_cb(keypad->last_report_key_value, EV_KEY);
        }
#endif

        if (input_keypad_islock())
        {
            SYS_LOG_INF("input manager locked");
            keypad->click_num = 0;
            return;
        }

#ifdef CONFIG_INPUT_MUTIPLE_CLICK
        keypad->report_stamp = k_uptime_get();
        if ((keypad->press_type == KEY_TYPE_SHORT_DOWN) || (keypad->press_type == KEY_TYPE_LONG_DOWN) ||
            (keypad->press_type == KEY_TYPE_LONG) || (keypad->press_type == KEY_TYPE_LONG6S))
        {
            os_delayed_work_submit(&keypad->report_work, 0);
        }
        else
        {
            os_delayed_work_submit(&keypad->report_work, keypad->quickly_click_duration + keypad->key_event_cancel_duration);
        }
#else
        os_delayed_work_submit(&keypad->report_work, 0);
#endif
    }

}

int input_keypad_init(input_key_param_t *param, event_trigger event_cb)
{
    keypad = &input_keypad;
    memset(keypad, 0, sizeof(struct input_keypad_info));
    keypad->event_cb = event_cb;

    os_delayed_work_init(&keypad->report_work, report_key_event_work_handle);

    keypad->adckey_handle = key_device_open(&keypad_scan_callback, DEVICE_DT_NAME(ADCKEYNODE));
    if (!keypad->adckey_handle)
    {
        SYS_LOG_WRN("adckey devices open failed");
    }

//	if (!key_device_open(&keypad_scan_callback, TAP_KEY_DEVICE_NAME)) {
//		SYS_LOG_ERR("tapkey devices open failed");
//	}

    keypad->onoff_handle = key_device_open(&keypad_scan_callback, DEVICE_DT_NAME(ONOFFKEYNODE));
    if (!keypad->onoff_handle)
    {
        SYS_LOG_WRN("onoffkey devices open failed");
    }

#if 0 //EVB sub no support gpio key
    keypad->gpiokey_handle = key_device_open(&keypad_scan_callback, GPIO_KEY_DEVICE_NAME);
    if (!keypad->gpiokey_handle)
    {
        SYS_LOG_WRN("gpiokey devices open failed");
    }
#endif
    keypad->long_press_time = param->long_press_time;
    keypad->super_long_press_time = param->super_long_press_time;
    keypad->super_long_press_6s_time = param->super_long_press_6s_time;
    keypad->super_long_press_10s_time = param->super_long_press_10s_time;
	keypad->hold_press_interval_time = param->hold_press_interval_time;

    keypad->quickly_click_duration = param->quickly_click_duration;
    keypad->key_event_cancel_duration = param->key_event_cancel_duration;

    return 0;
}

int input_keypad_onoff_inquiry_enable(bool enable)
{
    if (!keypad)
        return -1;

    void *handle;

    handle = keypad->onoff_handle;

    if (!handle)
        return -1;

    keypad->press_type = 0;
    keypad->press_code = 0;
    keypad->report_press_code = 0;
    keypad->report_key_value = 0;
    keypad->callback_key_value = 0;

    keypad->press_timer = 0;
    keypad->click_num = 0;

    if (enable)
    {
        key_device_abort_cb(handle);
    }
    else
    {
        key_device_enable_cb(handle);
    }

    return 0;
}


int input_keypad_onoff_inquiry(void)
{

    if (!keypad)
        return -1;

    void *handle;

    handle = keypad->onoff_handle;

    if (!handle)
        return -1;

    struct input_value val = { 0 };

    key_device_inquiry(handle, &val);

    if (val.keypad.code == KEY_POWER)
    {
        return val.keypad.value;
    }

    return KEY_VALUE_UP;
}

int input_keypad_register_is_support_hold(key_is_support_hold is_support_hold)
{
	if (!keypad){
		return -1;
	}

	keypad->is_support_hold = is_support_hold;

	return 0;
}

