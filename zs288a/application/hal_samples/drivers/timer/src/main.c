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
#include <zephyr/drivers/timer/system_timer.h>
#include <zephyr/drivers/watchdog.h>

#include <stdbool.h>
#include <errno.h>
#include <soc_regs.h>
//#include <os_common_api.h>
#include <drivers/dev_acts.h>
#include <drivers/hrtimer.h>


LOG_MODULE_REGISTER(timer_sample_code, LOG_LEVEL_INF);


//#define SINGLE_TIMER_TEST
#define PERIOD_TIMER_TEST

#define OSTIMER_INQUIRY_MS    (1000)
#define OSTIMER_TOTAL_MS (8000)
#define HRTIMER_INQUIRY_MS    (500)
#define HRTIMER_TOTAL_MS (4000)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif


struct acts_timer_ctx {
	struct k_timer test_os_timer;
	struct hrtimer test_hrtimer;

	bool os_timer_test_finish;
	bool hr_timer_test_finish;
	uint32_t test_start_stamp;
};

static struct acts_timer_ctx timer_sample_context;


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


static void ostimer_handler(struct k_timer *ttimer)
{
	uint32_t elapsed;

	elapsed = k_uptime_get_32() - timer_sample_context.test_start_stamp;

    if (elapsed > OSTIMER_TOTAL_MS) {
		timer_sample_context.os_timer_test_finish = true;
		LOG_INF("ostimer quit!\n");
    } else {
		LOG_INF("ostimer handle!");
#ifdef SINGLE_TIMER_TEST		
        k_timer_start(ttimer, K_MSEC(OSTIMER_INQUIRY_MS), K_MSEC(0));
#endif
    }
}


static void timer_handler(struct hrtimer *timer, void *expiry_fn_arg)
{
	uint32_t elapsed;

	elapsed = k_uptime_get_32() - timer_sample_context.test_start_stamp;

    if (elapsed > HRTIMER_TOTAL_MS) {
		timer_sample_context.hr_timer_test_finish = true;
		LOG_INF("hrtimer quit!\n");
    } else {
		LOG_INF("hrtimer handle!");
#ifdef SINGLE_TIMER_TEST		
		hrtimer_start(timer, HRTIMER_INQUIRY_MS*1000, 0);
#endif
    }
}


int main(void)
{
	LOG_INF("Timer Sample run start!");

	memset(&timer_sample_context, 0, sizeof(struct acts_timer_ctx));

	k_timer_init(&timer_sample_context.test_os_timer, ostimer_handler, NULL);

	timer_sample_context.test_start_stamp = k_uptime_get_32();
	if(!timer_sample_context.os_timer_test_finish) {
#ifdef SINGLE_TIMER_TEST		
		k_timer_start(&timer_sample_context.test_os_timer, K_MSEC(OSTIMER_INQUIRY_MS), K_MSEC(0));
#endif

#ifdef PERIOD_TIMER_TEST
		k_timer_start(&timer_sample_context.test_os_timer, K_MSEC(OSTIMER_INQUIRY_MS), K_MSEC(OSTIMER_INQUIRY_MS));
#endif
	}

	while(!timer_sample_context.os_timer_test_finish) {
		sys_write32(sys_read32(WD_CTL) | (1<<0), WD_CTL); //clear wdg, wait os timer test finish
		k_sleep(K_MSEC(100));
	}
	
	k_timer_stop(&timer_sample_context.test_os_timer);
		
	LOG_INF("test hrtimer!");
	hrtimer_init(&timer_sample_context.test_hrtimer, timer_handler, NULL);
	timer_sample_context.test_start_stamp = k_uptime_get_32();
	if(!timer_sample_context.hr_timer_test_finish) {
#ifdef SINGLE_TIMER_TEST		
		hrtimer_start(&timer_sample_context.test_hrtimer,  HRTIMER_INQUIRY_MS*1000, 0);
#endif

#ifdef PERIOD_TIMER_TEST
		hrtimer_start(&timer_sample_context.test_hrtimer,  HRTIMER_INQUIRY_MS*1000,   HRTIMER_INQUIRY_MS*1000);
#endif
	}

	while(!timer_sample_context.hr_timer_test_finish) {
		sys_write32(sys_read32(WD_CTL) | (1<<0), WD_CTL); //clear wdg, wait hr timer test finish
		k_sleep(K_MSEC(100));
	}
	
	hrtimer_stop(&timer_sample_context.test_hrtimer);		

	LOG_INF("Timer Sample run finish!");

	sample_system_reboot();

	return 0;
}

