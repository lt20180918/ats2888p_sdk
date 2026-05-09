/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/watchdog.h>

#include <stdbool.h>
#include <errno.h>
#include <soc_regs.h>
#include <mem_manager.h>
#include <drivers/input/input_dev.h>

LOG_MODULE_REGISTER(input_sample_code, LOG_LEVEL_INF);

#define INPUT_SAMPLE_RUN_MS (30*1000)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif


/** key action type */
enum KEY_VALUE
{
	/** key press down */
    KEY_VALUE_DOWN      = 1,
	/** key press release */
	KEY_VALUE_UP       = 0,
};


typedef void (*input_notify_cb)(struct device *dev, struct input_value *val);

struct input_handle
{
	struct device *input_dev;
	input_notify_cb input_notify;
};


static void input_scan_callback(struct device *dev, struct input_value *val)
{
	static uint8_t last_value = KEY_VALUE_UP;

	if (val->keypad.type != EV_KEY) {
		LOG_ERR("input type %d not support\n", val->keypad.type);
		return;
	}

	if (last_value != val->keypad.value) {
		last_value = val->keypad.value;
		if(val->keypad.value == KEY_VALUE_UP) {
			LOG_INF("KEY UP, code:%d, value:%d\n", val->keypad.code, val->keypad.value);
		} else {
			LOG_INF("KEY DOWN, code:%d, value:%d\n", val->keypad.code, val->keypad.value);
		}
	}
}

void * input_device_open(input_notify_cb cb,char * dev_name)
{
	struct input_handle * handle = mem_malloc(sizeof(struct input_handle));
	if(handle == NULL) {
		LOG_ERR("input dev(%s) mem_malloc failed,  need %d  bytes ", dev_name, \
			(int)sizeof(struct input_handle));
		return NULL;
	}

	handle->input_dev = (struct device *)device_get_binding(dev_name);

	if (!handle->input_dev) {
		LOG_ERR("cannot found key dev %s\n",dev_name);
		mem_free(handle);
		return NULL;
	}

	input_dev_enable(handle->input_dev);

	input_dev_register_notify(handle->input_dev, cb);

	handle->input_notify = cb;

	return handle;
}


void input_device_close(void * handle)
{
	struct input_handle * key = (struct input_handle *)handle;

	input_dev_unregister_notify(key->input_dev, key->input_notify);

	input_dev_disable(key->input_dev);

	mem_free(key);
}


static void sample_system_reboot(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));

	if (!device_is_ready(wdt)) {
		printk("%s: device not ready.\n", wdt->name);
		return;
	}

	struct wdt_timeout_cfg wdt_config = {
		/* Reset SoC when watchdog timer expires. */
		.flags = WDT_FLAG_RESET_SOC,

		/* Expire watchdog after max window */
		.window.min = 0,
		.window.max = WDT_MAX_WINDOW,
	};

	/* Set up watchdog callback. */
	wdt_config.callback = NULL;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id == -ENOTSUP) {
		printk("Watchdog flag error!\n");
		return;
	}
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return;
	}	
	
	/* Waiting for the SoC reset. */
	printk("Waiting for reset...\n");
	while(1) {
		k_sleep(K_MSEC(100));
	};
}



int main(void)
{
	void *adckey_handle;
	void *onoffkey_handle;
	uint32_t timestamp;

	adckey_handle = input_device_open(&input_scan_callback, DEVICE_DT_NAME(ADCKEYNODE));
	if(!adckey_handle) {
		LOG_ERR("adckey device open fail!\n");
	}

	onoffkey_handle = input_device_open(&input_scan_callback, DEVICE_DT_NAME(ONOFFKEYNODE));
	if(!onoffkey_handle) {
		LOG_ERR("onoffkey device open fail!\n");
		if(!adckey_handle) {
			LOG_ERR("all device open error, return!\n");
			sample_system_reboot();
			return -1;
		}
	}

	timestamp = k_uptime_get_32();
	while(1) {
		if((k_uptime_get_32() - timestamp) > INPUT_SAMPLE_RUN_MS) {
			break;
		}

		k_sleep(K_MSEC(100));
	}
	
	if(adckey_handle) {
		input_device_close(adckey_handle);
		adckey_handle = NULL;
	}

	if(onoffkey_handle) {
		input_device_close(onoffkey_handle);
		onoffkey_handle = NULL;
	}	

	LOG_INF("Input Sample Run finish!\n");

	sample_system_reboot();

	return 0;
}


