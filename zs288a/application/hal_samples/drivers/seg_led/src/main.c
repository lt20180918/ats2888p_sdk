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
#include <zephyr/drivers/watchdog.h>
#include <stdbool.h>
#include <drivers/seg_led_display.h>
#include <soc_regs.h>

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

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
	int result;
	const struct device *segled_dev = device_get_binding(DEVICE_DT_NAME(SEGLEDNODE));
	
	if (!segled_dev) {
        printk("Failed to get the SEGLED device\n");
        return -ENXIO;
    }

	//display 2 at number position 1
	result = segled_display_number(segled_dev, 1, 2, true);
	k_sleep(K_MSEC(2000));

	//display 5 at number position 3
	result = segled_display_number(segled_dev, 3, 5, true);
	k_sleep(K_MSEC(2000));	

	//hide 2 at number position 1
	result = segled_display_number(segled_dev, 1, 2, false);
	k_sleep(K_MSEC(2000));		

	//clear all 
	result = segled_clear_screen(segled_dev, LED_CLEAR_ALL);	
	k_sleep(K_MSEC(2000));			

	//display number string
	result = segled_display_number_string(segled_dev, 0, "FEEF", true);
	k_sleep(K_MSEC(2000));			

	//display play icon
	result = segled_display_icon(segled_dev, 0, true);
	//display usb icon
	result = segled_display_icon(segled_dev, 2, true);	
	//display aux icon
	result = segled_display_icon(segled_dev, 5, true);	

	//refresh
	segled_refresh_onoff(segled_dev, false);
	k_sleep(K_MSEC(2000));		
	segled_refresh_onoff(segled_dev, true);
	k_sleep(K_MSEC(2000));	

	printk("clear screen!\n");
	result = segled_clear_screen(segled_dev, LED_CLEAR_ALL);	

	printk("SEG_LED Sample Run finish!\n");

	sample_system_reboot();
	
	return 0;
}

