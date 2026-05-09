/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/sys/printk.h>
#include <stdbool.h>

#define WDT_IRQ_TEST_CNT 3

/*
 * To use this sample the devicetree's /aliases must have a 'watchdog0' property.
 */
#if DT_HAS_COMPAT_STATUS_OKAY(actions_acts_wdt)
#define WDT_MIN_WINDOW 0U
#define WDT_MAX_WINDOW 5000U
#define WDT_MAX_RESET_WINDOW 8000U
#endif

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

#ifndef WDT_MIN_WINDOW
#define WDT_MIN_WINDOW 0U
#endif

#ifndef WDG_FEED_INTERVAL
#define WDG_FEED_INTERVAL 50U
#endif

typedef enum {
	WDG_TEST_IRQ,
    WDG_TEST_RESET,
} wdg_test_mode_e;

#ifndef CONFIG_SOC_SERIES_EAGLE
volatile wdg_test_mode_e wdg_test_mode;
#else
uint8_t wdg_test_mode;
#endif

static void wdt_callback(const struct device *wdt_dev, int channel_id)
{
	static int handled_event;

	ARG_UNUSED(channel_id);

#ifndef CONFIG_SOC_SERIES_EAGLE
	if (handled_event < WDT_IRQ_TEST_CNT) {
		handled_event++;
		printk("WDT Callback run time:%d\n", handled_event);
		wdt_feed(wdt_dev, 0);
		return;
	}

	wdg_test_mode = WDG_TEST_RESET;
	wdt_feed(wdt_dev, 0);
#else
	handled_event++;
	printk("WDT Callback run time:%d\n", handled_event);
	if(wdg_test_mode != 2) {
		wdt_feed(wdt_dev, 0);
	}
#endif

	return;
}

int main(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));

	printk("Watchdog sample application\n");

	if (!device_is_ready(wdt)) {
		printk("%s: device not ready.\n", wdt->name);
		return 0;
	}

	struct wdt_timeout_cfg wdt_config = {
		/* Reset SoC when watchdog timer expires. */
		.flags = WDT_FLAG_RESET_SOC,

		/* Expire watchdog after max window */
		.window.min = WDT_MIN_WINDOW,
		.window.max = WDT_MAX_WINDOW,
	};

#ifndef CONFIG_SOC_SERIES_EAGLE
	//falcon
	printk("Watchdog IRQ Test!\n");

	wdg_test_mode = WDG_TEST_IRQ;

	/* Set up watchdog callback. */
	wdt_config.callback = wdt_callback;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return 0;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return 0;
	}

#if WDT_MIN_WINDOW != 0
	/* Wait opening window. */
	k_msleep(WDT_MIN_WINDOW);
#endif

	while(1) {
		if(wdg_test_mode == WDG_TEST_RESET) {
			break;
		}
		k_sleep(K_MSEC(100));
	}

	wdt_disable(wdt);

	printk("Watchdog Reset Test!\n");

	/* Set up watchdog callback. */
	wdt_config.callback = NULL;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id == -ENOTSUP) {
		printk("Watchdog flag error!\n");
		return 0;
	}
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return 0;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return 0;
	}	

	/* Waiting for the SoC reset. */
	printk("Waiting for reset...\n");
	while (1) {
		k_sleep(K_MSEC(100));
	}

#else
	//eagle
	wdg_test_mode = CONFIG_WDT_MODE_SELECT;

	if(wdg_test_mode == 0) {
		printk("Watchdog Reset Test!\n");

		/* Set up watchdog callback. */
		wdt_config.callback = NULL;

		wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
		if (wdt_channel_id == -ENOTSUP) {
			printk("Watchdog flag error!\n");
			return 0;
		}
		if (wdt_channel_id < 0) {
			printk("Watchdog install error\n");
			return 0;
		}

		err = wdt_setup(wdt, 0);
		if (err < 0) {
			printk("Watchdog setup error\n");
			return 0;
		}	

		/* Waiting for the SoC reset. */
		printk("Waiting for reset...\n");
		while (1) {
			k_sleep(K_MSEC(100));
		}				
	}else if (wdg_test_mode == 1) {
		printk("Watchdog IRQ Test!\n");

		/* Set up watchdog callback. */
		wdt_config.callback = wdt_callback;

		wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
		if (wdt_channel_id < 0) {
			printk("Watchdog install error\n");
			return 0;
		}

		err = wdt_setup(wdt, 0);
		if (err < 0) {
			printk("Watchdog setup error\n");
			return 0;
		}

		#if WDT_MIN_WINDOW != 0
		/* Wait opening window. */
		k_msleep(WDT_MIN_WINDOW);
		#endif

		while(1) {
			k_sleep(K_MSEC(100));
		}		
	}else {
		//irq and reset
		printk("Watchdog IRQ and Reset Test!\n");

		/* Set up watchdog callback. */
		wdt_config.callback = wdt_callback;

		wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
		if (wdt_channel_id < 0) {
			printk("Watchdog install error\n");
			return 0;
		}

		/* Set up for WRC. */
		wdt_config.callback = NULL;
		wdt_config.window.max = WDT_MAX_RESET_WINDOW;

		wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
		if (wdt_channel_id < 0) {
			printk("Watchdog install error\n");
			return 0;
		}		

		err = wdt_setup(wdt, 0);
		if (err < 0) {
			printk("Watchdog setup error\n");
			return 0;
		}

		#if WDT_MIN_WINDOW != 0
		/* Wait opening window. */
		k_msleep(WDT_MIN_WINDOW);
		#endif

		while(1) {
			k_sleep(K_MSEC(100));
		}			
	}
#endif
	
	return 0;
}
