/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <zephyr/drivers/watchdog.h>
#include <stdbool.h>
#include <drivers/nvram_config.h>

#define NVRAM_GET_MAX_LEN (64)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif


const char user_nvram_sample_name[12] = "USER_SAMPLE";
const char user_nvram_sample_data1[12] = "user_data_1";
const char user_nvram_sample_data2[12] = "user_data_2";

const char factory_nvram_sample_name[15] = "FACTORY_SAMPLE";
const char factory_nvram_sample_data1[15] = "factory_data_1";
const char factory_nvram_sample_data2[15] = "factory_data_2";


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
	char buff[NVRAM_GET_MAX_LEN];
	
	nvram_config_set(user_nvram_sample_name, user_nvram_sample_data1, \
		sizeof(user_nvram_sample_data1));

	nvram_config_get(user_nvram_sample_name, buff, NVRAM_GET_MAX_LEN);

	printk("user nvram first: %s\n", buff);

	nvram_config_set(user_nvram_sample_name, user_nvram_sample_data2, \
		sizeof(user_nvram_sample_data2));

	nvram_config_get(user_nvram_sample_name, buff, NVRAM_GET_MAX_LEN);	

	printk("user nvram second: %s\n", buff);

	nvram_config_set_factory(factory_nvram_sample_name, factory_nvram_sample_data1, \
		sizeof(factory_nvram_sample_data1));

	nvram_config_get_factory(factory_nvram_sample_name, buff, NVRAM_GET_MAX_LEN);

	printk("factory nvram first: %s\n", buff);

	nvram_config_set_factory(factory_nvram_sample_name, factory_nvram_sample_data2, \
		sizeof(factory_nvram_sample_data2));

	nvram_config_get_factory(factory_nvram_sample_name, buff, NVRAM_GET_MAX_LEN);

	printk("factory nvram second: %s\n", buff);	

	printk("clear all user nvram!\n");
	nvram_config_clear_all();
	if (nvram_config_get(user_nvram_sample_name, buff, NVRAM_GET_MAX_LEN) < 0) {
		printk("not get item(%s) after clear!\n", user_nvram_sample_name);
	}

	nvram_config_set(user_nvram_sample_name, user_nvram_sample_data1, \
		sizeof(user_nvram_sample_data1));

	nvram_config_get(user_nvram_sample_name, buff, NVRAM_GET_MAX_LEN);

	printk("user nvram rewrite: %s\n", buff);

	sample_system_reboot();

	return 0;
}

