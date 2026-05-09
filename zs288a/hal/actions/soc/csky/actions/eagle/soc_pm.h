/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file reboot configuration macros for Actions SoC
 */

#ifndef	_ACTIONS_SOC_PM_H_
#define	_ACTIONS_SOC_PM_H_

#include <drivers/pmio_acts.h>

//reboot type, mask is 0xf00, low byte for details
//reboot reason, mask is 0xff, low byte for details
#define REBOOT_TYPE_NORMAL			0x000
#define REBOOT_TYPE_GOTO_ADFU		0x100
#define REBOOT_TYPE_GOTO_SYSTEM		0x200
#define REBOOT_TYPE_GOTO_RECOVERY	0x300
#define REBOOT_TYPE_GOTO_BTSYS		0x400
#define REBOOT_TYPE_GOTO_WIFISYS	0x500
#define REBOOT_TYPE_GOTO_SWJTAG		0x600
#define REBOOT_TYPE_GOTO_OTA		0x700


union sys_pm_wakeup_src {
	uint32_t data;
	struct {
		uint32_t long_onoff : 1; /* ONOFF key long pressed wakeup */
		uint32_t short_onoff : 1; /* ONOFF key short pressed wakeup */
		uint32_t dc5vin : 1; /*dc5v in wakeup*/
		uint32_t dc5vout : 1; /*dc5v out wakeup*/
		uint32_t dc5vcmp : 1; /*dc5v cmp voltage*/
		uint32_t remote : 1; /* remote wakeup */
		uint32_t remote2 : 1; /* remote2 wakeup */
		uint32_t wio : 1; /* WIO wakeup */
		uint32_t wio0lv : 1; /* WIO0lv wakeup */
		uint32_t bat : 1; /* battery plug in wakeup */
		uint32_t alarm : 1; /* RTC alarm wakeup */
		uint32_t watchdog : 1; 	/* watchdog reboot */
		uint32_t onoff_reset : 1; /* long onff reset */
	} t;
};

struct sys_pm_backup_time {
	uint32_t rtc_time_sec;
	uint32_t rtc_time_msec;
	uint32_t counter8hz_cycles;
	uint32_t user_alarm_cycles;
	uint32_t rc32k_freq;
	uint8_t is_backup_time_valid;
	uint8_t is_user_alarm_on;
	uint8_t is_user_cur_use;
	uint8_t is_use_alarm_cal;
};

typedef enum {
	VBUS_LOW  = 0,
	VBUS_HIGH = 1,
} vbus_status_t;

enum {
	VBUS_CONN_DC5V = 0,
	VBUS_CONN_GPIO = 1,
};

int soc_get_vbus_status(vbus_status_t *status);
void sys_pm_reboot(int type);
int sys_pm_get_reboot_reason(uint16_t *reboot_type, uint8_t *reason);
int sys_pm_get_wakeup_source(union sys_pm_wakeup_src *src);
void sys_pm_set_dc5v_low_wakeup(int enable, int threshold);
int sys_pm_get_dc5v_low_threshold(uint8_t *volt);
void sys_pm_set_bat_low_wakeup(int enable, int threshold);
int sys_pm_get_bat_low_threshold(uint8_t *volt);
void sys_pm_set_onoff_wakeup(int enable);
void sys_pm_poweroff(void);

/*soc_sleep.c*/
void soc_enter_deep_sleep(void);
void soc_enter_light_sleep(void);
void soc_udelay(uint32_t us);

/*soc_pm.c*/
void sys_pm_enter_deep_sleep(void);
void sys_pm_enter_light_sleep(void);


#endif /* _ACTIONS_SOC_PM_H_	*/
