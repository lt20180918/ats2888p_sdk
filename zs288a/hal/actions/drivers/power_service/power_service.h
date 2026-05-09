/*
 * Copyright (c) 2021  Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __POWER_SERVICE_H__
#define __POWER_SERVICE_H__

#include <soc.h>
#include <drivers/power_phy.h>
#include <drivers/fuel_gauge.h>
#include <drivers/power_supply.h>

#define BAT_CHECK_EXIST_THRESHOLD                (1000)

#define BAT_CHARGE_DRIVER_TIMER_MS               (500)

#define BAT_VOLTAGE_RESERVE                      (0x1fff)
#define BAT_CAP_RESERVE                          (101)


/* excharger relative 0Dh, IC_STATUS */
#define REPORT_PRE_CHG                 BIT(6)
#define REPORT_CC_STAT                 BIT(5)
#define REPORT_CV_STAT                 BIT(4)
#define REPORT_CHG_FINISH              BIT(3)

/* excharger relative 0Eh, IC_STATUS II */
#define REPORT_CHRG_STAT               BIT(5)

/* enumation for DC5V state  */
typedef enum
{
	DC5V_STATE_INVALID = 0xff,	/* invalid state */
	DC5V_STATE_OUT     = 0,		/* DC5V plug out */
	DC5V_STATE_IN      = 1,		/* DC5V plug in */
} dc5v_state_t;

enum SERVICE_STATE {
	SERVICE_STATE_INIT = 0,   /* initial state */
	SERVICE_STATE_LOW,        /* low power state */
	SERVICE_STATE_NORMAL,     /* normal state */	
	SERVICE_STATE_PRECHARGE,  /* pre-charging state */
	SERVICE_STATE_CHARGE,     /* charging state */
	SERVICE_STATE_FULL,       /* full power state */
};

typedef struct {
	const struct device *charger;                    //ext charger device
	const struct device *battery;                     //battery

	struct k_work_delayable timer;
	struct k_work_delayable charger_event;
#ifdef CONFIG_MINI_CHARGER
	struct k_work_delayable minicharger_timer;
#endif

	bat_charge_callback_t callback;

	uint8_t inited                   : 1;
	uint8_t bat_exist_state          : 1;
	uint8_t charger_enabled          : 1;   
	uint8_t bat_volt_low             : 1;
	uint8_t bat_volt_low_ex          : 1;
	uint8_t bat_volt_too_low         : 1;
	uint8_t enabled                  : 1;
	uint8_t bat_lowpower             : 1;
	uint8_t bat_is_measuring         : 1;

	uint8_t dc5v_last_state;
	uint8_t dc5v_current_state;
	uint8_t service_last_state;
	uint8_t service_current_state;
	uint16_t vbat_volt;                                  /* vbat voltage, mv */
	uint16_t dc5v_volt;                                  /* dc5v voltage, mv */
	uint16_t bat_volt;                                  /* battery real voltage, mv */
	uint16_t bat_last_volt;                             /* record last battery voltage report */
	uint16_t bat_max_volt;                              /* battery max voltage, mv */
	uint16_t backup_measure_interval;                   /* backup last measure interval, s */
	uint8_t bat_last_cap;                                 /* record last battery capacity report */
	uint8_t bat_cap;
} power_service_t;
extern power_service_t *powsvc;

#endif /* __POWER_SERVICE_H__ */
