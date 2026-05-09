
/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file power manager interface
 */

#ifndef __POWER_MANAGER_H__
#define __POWER_MANAGER_H__
//#include "power_supply.h"

/**
 * @defgroup power_manager_apis App power Manager APIs
 * @ingroup system_apis
 * @{
 */

/** battary state enum */
enum bat_state_e {
	/** no battery detacted*/
	BAT_STATUS_UNKNOWN = 0,
	/** battery charging */
	BAT_STATUS_CHARGING,
	/** battery charged full */
	BAT_STATUS_FULL,
	/** battery no charge */
	BAT_STATUS_NORMAL,
};

/**
 * @brief get system battery capacity
 *
 *
 * @return battery capacity , The unit is the percentage
 */
int power_manager_get_battery_capacity(void);


bool poewr_manager_is_low_power(void);

/**
 * @brief check if is no power
 *
 *
 */
bool power_manager_is_no_power(void);

/**
 * @brief check battry if is full
 *
 *
 */
bool power_manager_is_bat_full(void);

/**
 * @brief get local system battery capacity
 *
 *
 * @return battery capacity , The unit is the percentage
 */
int power_manager_get_battery_capacity_local(void);

/**
 * @brief check battry if is exit
 *
 *
 */
bool power_manager_is_bat_exist(void);

/**
 * @brief get system battery vol
 *
 *
 * @return battery vol , The unit is mv
 */
int power_manager_get_battery_vol(void);

/**
 * @brief get system charge status
 *
 *
 * @return charget status, POWER_SUPPLY_STATUS_DISCHARGE, POWER_SUPPLY_STATUS_CHARGING... see power_supply_status
 */

int power_manager_get_charge_status(void);


/**
 * @brief get system dc5v status
 *
 *
 * @return dc5v status, 1 dc5v exist  0 dc5v not exit.
 */

int power_manager_get_dc5v_status(void);

/**
 * @brief get system dc5v voltage
 *
 *
 * @return dc5v voltage.
 */
int power_manager_get_dc5v_voltage(void);

/**
 * @brief register system charge status changed callback
 *
 *
 */
int power_manager_init(void);
void power_manager_deinit(void);

int power_manager_set_param(int low_power_level, int no_power_level, uint32_t reoprt_period);
int power_manager_set_slave_battery_state(int capacity, int vol);
int power_manager_sync_slave_battery_state(void);
int power_manager_get_dc5v_status_chargebox(void);
int power_manager_set_dc5v_pulldown(void);
int power_manager_wake_charger_box(void);

int power_manager_set_before_poweroff(void);

int power_manager_save_last_voltage(bool is_clear);

/**
 * @} end defgroup power_manager_apis
 */

#endif