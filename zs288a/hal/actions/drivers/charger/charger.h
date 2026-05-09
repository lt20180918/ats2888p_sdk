/*
 * Copyright (c) 2021  Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __CHARGER_H__
#define __CHARGER_H__

#include <soc.h>
#include <drivers/i2c.h>
#include <drivers/power_phy.h>
#include <zephyr/drivers/gpio.h>

#include "cw6305.h"

#define CHARGER  DT_NODELABEL(charger)
#define PROP(prop)	DT_PROP_OR(CHARGER, prop, 0)

enum CFG_TYPE_BOOL
{
    YES = 1,
    NO  = 0,
};

enum CFG_TYPE_SYS_SUPPORT_FEATURES
{
    SYS_ENABLE_SOFT_WATCHDOG          = (1 << 0),
    SYS_FORCE_CHARGE_WHEN_DC5V_IN     = (1 << 1),
};

enum NTC_THERMISTOR
{
	NTC_THERMISTOR_10K = 0,
	NTC_THERMISTOR_100K = 1,
};

enum NTC_PULLUP_SEL
{
	NTC_PULLUP_INTERNAL = 0,
	NTC_PULLUP_EXTERNAL = 1,
};

typedef struct
{
    uint16_t Charge_Current;
    uint16_t Charge_Voltage;

    uint16_t Charge_Stop_Current;

    uint16_t Precharge_Stop_Voltage;
	uint16_t Precharge_Current;

	bool NTC_Func_Enable;
	uint8_t NTC_Thermistor;
	uint8_t NTC_Ext_PullUp;
} CFG_Struct_Charge;

/* config charger param */
#define BAT_CHARGE_CFG_DEFAULT { \
				CHARGE_CURRENT_450_MA, CHARGE_VOLTAGE_4_40_V, \
				CHARGE_STOP_CURRENT_2DOT5_PERCENT, \
				PRECHARGE_STOP_3_0_V, PRECHARGE_CURRENT_10_PERCENT, \
				NO, NTC_THERMISTOR_10K, NTC_PULLUP_INTERNAL}

/* battery gpio config for extern charger */
struct charger_gpio_config {
	struct gpio_dt_spec isr_cfg;
	struct gpio_dt_spec enable_cfg;
};

/**
**	Config for extern charger
**/
typedef struct {
	CFG_Struct_Charge cfg_charge;	/* battery charge configuration */
	uint16_t cfg_features;					/* CFG_TYPE_SYS_SUPPORT_FEATURES*/
} charge_configs_t;

typedef struct {
	const struct device *dev;                    //extern charger device
	const struct device *i2c_dev;                     //i2c device for extern charger
	const struct device *isr_gpio_dev;                //isr gpio device 
	struct gpio_callback ext_charger_gpio_cb;         //isr gpio cb
	power_phy_callback_t callback;
	charge_configs_t configs;
	uint8_t charger_debug_open       : 1;
	uint8_t is_charge_finished       : 1;
	uint8_t safety_timer_expired     : 1;
	uint8_t prechg_timer_expired     : 1;
	uint8_t dc5v_current_state;
	uint8_t charge_current_state;                    //charging, discharge, invalid.
	uint8_t irq_pending_bitmap;
    uint16_t i2c_addr;
} charger_phy_t;

#endif /* _CHARGER_H__ */
