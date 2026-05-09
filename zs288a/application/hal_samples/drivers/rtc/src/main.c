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
#include <drivers/rtc.h>
#include <soc_regs.h>

#define SAMPLE_DATE_YEAR (2024)
#define SAMPLE_DATE_MONTH (5)
#define SAMPLE_DATE_DAY (29)
#define SAMPLE_DATE_HOUR (8)
#define SAMPLE_DATE_MIN (20)
#define SAMPLE_DATE_SEC (0)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

int period_alarm_cnt = 0;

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


static void show_rtc_time(struct rtc_time *tm)
{
	printk("rtc_time: %02d-%02d-%02d  %02d:%02d:%02d:%03d\n",
		1900 + tm->tm_year, tm->tm_mon + 1, tm->tm_mday,
		tm->tm_hour, tm->tm_min, tm->tm_sec, tm->tm_ms);
}


static void alarm_callback_fn(const void *cb_data)
{
	const struct device *dev_rtc = (const struct device *)cb_data;

	printk("alarm cb run!\n");

	rtc_set_alarm(dev_rtc, NULL, false);
	printk("disable alarm!\n");
}

static int rtc_alarm_test(const struct device *dev, struct rtc_time *tm)
{
	struct rtc_alarm_config config = {0};
	int ret = 0;

	config.alarm_time.tm_year = tm->tm_year;
	config.alarm_time.tm_mon = tm->tm_mon;/*don't need to -1*/
	config.alarm_time.tm_mday = tm->tm_mday;
	config.alarm_time.tm_hour = tm->tm_hour;
	config.alarm_time.tm_min = tm->tm_min;
	config.alarm_time.tm_sec = tm->tm_sec;
	config.cb_fn = alarm_callback_fn;
	config.cb_data = dev;

	printk("hour=%d,min=%d,sec=%d\n",
				config.alarm_time.tm_hour, config.alarm_time.tm_min, config.alarm_time.tm_sec);

	ret = rtc_set_alarm(dev, &config, true);
	if (ret) {
		printk("set alarm error ret=%d\n", ret);
		return -1;
	}

	return 0;
}


static void period_alarm_callback_fn(const void *cb_data)
{
	//const struct device *dev_rtc = (const struct device *)cb_data;

	printk("period alarm cb run!\n");

	period_alarm_cnt++;
	printk("period_alarm_cnt:%d\n", period_alarm_cnt);
}


static int rtc_period_alarm_test(const struct device *dev)
{
	struct rtc_alarm_period_config period_config = {0};
	int ret = 0;

	period_config.tm_msec = 0;
	period_config.tm_sec = 5;
	period_config.cb_fn = period_alarm_callback_fn;
	period_config.cb_data = dev;	

	printk("set period alarm!\n");
	ret = rtc_set_period_alarm(dev, &period_config, true);
	if (ret) {
		printk("set period alarm error ret=%d\n", ret);
		return -1;
	}

	return 0;
}

int main(void)
{
	bool alarm_wk_flag;
	uint32_t loop;
	int result;
	uint8_t last_sec = 0;
	const struct device *rtc_dev = device_get_binding(DEVICE_DT_NAME(RTCNODE));
	struct rtc_time tm = {0};
	struct rtc_alarm_status alarm_status;

	if (!rtc_dev) {
        printk("Failed to get the RTC device\n");
        return -ENXIO;
    }
	
	alarm_wk_flag = rtc_is_alarm_wakeup(rtc_dev);
	if(alarm_wk_flag) {
		printk("wakeup by alarm!\n");
	}

	printk("enable rtc!\n");
	rtc_enable(rtc_dev);

	tm.tm_year = SAMPLE_DATE_YEAR-1900;
	tm.tm_mon = SAMPLE_DATE_MONTH-1;
	tm.tm_mday = SAMPLE_DATE_DAY;
	tm.tm_hour = SAMPLE_DATE_HOUR;
	tm.tm_min = SAMPLE_DATE_MIN;
	tm.tm_sec = SAMPLE_DATE_SEC;
	if (rtc_set_time(rtc_dev, &tm)) {
		printk("Failed to set rtc time\n");
	} else {
		printk("rtc set time successfully\n");
	}

	for(loop=0; loop<3; loop++) {
		k_sleep(K_MSEC(2000));

    	rtc_get_time(rtc_dev, &tm);
    	show_rtc_time(&tm);	
	}

	tm.tm_sec +=10;
	if(tm.tm_sec >= 60) {
		tm.tm_min++;
		tm.tm_sec -= 60;
		if(tm.tm_min >= 60) {
			tm.tm_hour++;
			tm.tm_min -= 60;
		}
	}
	result = rtc_alarm_test(rtc_dev, &tm);
	if(result != 0) {
		printk("alarm test fail!\n");
		return -1;
	}

	while(1) {
		result = rtc_get_alarm(rtc_dev, &alarm_status);
		if(result != 0) {
			printk("get alarm status fail!\n");
			break;
		}

		rtc_get_time(rtc_dev, &tm);
		if(tm.tm_sec != last_sec) {
			printk("status:%d, alarm_h:%d, alarm_m:%d, alarm_s:%d, current_s:%d\n", 
				alarm_status.is_on, alarm_status.alarm_time.tm_hour,
				alarm_status.alarm_time.tm_min, alarm_status.alarm_time.tm_sec,
				tm.tm_sec);

			last_sec = tm.tm_sec;
		}

		if(!alarm_status.is_on) {
			break;
		}

		k_sleep(K_MSEC(100));
	}

	//period alarm
	result = rtc_period_alarm_test(rtc_dev);
	if(result != 0) {
		printk("period alarm test fail!\n");
		return -1;		
	}

	last_sec = 0;

	while(1) {
		result = rtc_get_alarm(rtc_dev, &alarm_status);
		if(result != 0) {
			printk("get alarm status fail!\n");
			break;
		}

		rtc_get_time(rtc_dev, &tm);
		if(tm.tm_sec != last_sec) {
			printk("status:%d, alarm_h:%d, alarm_m:%d, alarm_s:%d, current_s:%d\n", 
				alarm_status.is_on, alarm_status.alarm_time.tm_hour,
				alarm_status.alarm_time.tm_min, alarm_status.alarm_time.tm_sec,
				tm.tm_sec);

			last_sec = tm.tm_sec;
		}

		if(period_alarm_cnt>=3) {
			rtc_set_period_alarm(rtc_dev, NULL, false);
			printk("disable period alarm!\n");
		}

		if(!alarm_status.is_on) {
			//check close period alarm ok
			break;
		}

		k_sleep(K_MSEC(100));
	}	

	printk("disable rtc!\n");
	rtc_disable(rtc_dev);

	printk("RTC Sample Run finish!\n");

	sample_system_reboot();
	
	return 0;
}

