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

#include <stdbool.h>
#include <errno.h>
#include <drivers/clock_control.h>
#include <zephyr/drivers/watchdog.h>
#include <soc_regs.h>
#include <drivers/dev_acts.h>

LOG_MODULE_REGISTER(clkctrl_sample_code, LOG_LEVEL_INF);

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

struct acts_clkctrl_info {
	struct device *dev;
	struct calibrate_param rc32k_cal;

};

static struct acts_clkctrl_info clkctrl_sample_context;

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
	uint32_t timestamp;
	uint32_t cpu_freq;
	uint8_t clk_id;

	LOG_INF("Clock Control Sample Run Start!");
	
	clkctrl_sample_context.dev = (struct device *)device_get_binding(DEVICE_DT_NAME(CMUNODE));
	if (!clkctrl_sample_context.dev) {
		LOG_ERR("cannot found Clock control Device!\n");
		return -ENODEV;
	}

	//calibration RC32K
	clock_control_calibrate_rc32k(clkctrl_sample_context.dev, &clkctrl_sample_context.rc32k_cal);

	//enable RC64M, and calibration RC64M
	clk_id = CLOCKSRC_ID_RC64M;
	clock_control_on(clkctrl_sample_context.dev, &clk_id);
	clock_control_calibrate_rc64m(clkctrl_sample_context.dev, NULL);

	//enable corepll, and get corepll freq
	clk_id = CLOCKSRC_ID_COREPLL;
	clock_control_on(clkctrl_sample_context.dev, &clk_id);
	clock_control_get_corepll(clkctrl_sample_context.dev);

#if defined CONFIG_SOC_FALCON
	//enable devpll, and get devpll freq
	clk_id = CLOCKSRC_ID_DEVPLL;
	clock_control_on(clkctrl_sample_context.dev, &clk_id);
	clock_control_get_devpll(clkctrl_sample_context.dev);	
#endif

	//delay 
	timestamp = k_cycle_get_32();
	clock_control_delay(clkctrl_sample_context.dev, 10000);
	LOG_INF("delay time is %d us!", k_cyc_to_us_floor32(k_cycle_get_32() - timestamp));

#if defined CONFIG_SOC_FALCON
	//get devpll status
	clk_id = CLOCKSRC_ID_DEVPLL;
	clock_control_get_status(clkctrl_sample_context.dev, &clk_id);
	clock_control_off(clkctrl_sample_context.dev, &clk_id);
	clock_control_get_status(clkctrl_sample_context.dev, &clk_id);
#endif

	//get device clock status
	clk_id = CLOCK_ID_LCD;
	clock_control_get_status(clkctrl_sample_context.dev, &clk_id);
	clock_control_on(clkctrl_sample_context.dev, &clk_id);
	clock_control_get_status(clkctrl_sample_context.dev, &clk_id);
	clock_control_off(clkctrl_sample_context.dev, &clk_id);

	//set cpu freq and get cpu freq
	clk_id = CLOCK_ID_CPU;
	cpu_freq=MHZ(120);
	clock_control_set_rate(clkctrl_sample_context.dev, &clk_id, &cpu_freq);
	cpu_freq=0;
	clock_control_get_rate(clkctrl_sample_context.dev, &clk_id, &cpu_freq);
	LOG_INF("curretn cpu freq is %dMhz", cpu_freq/MHZ(1));

	LOG_INF("Clock Control Sample Run Finish!");

	sample_system_reboot();
	
	return 0;
}

