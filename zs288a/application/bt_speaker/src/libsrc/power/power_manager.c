/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file power manager interface
 */
#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "power"
#endif

#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <sys_monitor.h>
#include <sys_event.h>
#include <property_manager.h>
#include <sys_standby.h>
#include <soc_pm.h>
#include <wakelock.h>

#ifndef CONFIG_SIMULATOR
#include <drivers/power_supply.h>
#endif

#ifdef CONFIG_BLUETOOTH
#include <bt_manager.h>
#endif

#include <stdlib.h>
#include <stdio.h>

//#define DDDBUG

#ifdef DDDBUG
#define POWER_DEBUG(fmt, ...) 	printk(fmt, ##__VA_ARGS__)
#else
#define POWER_DEBUG(fmt, ...)
#endif

#define POWER_SUPPLY_NODE  DT_NODELABEL(powerservice)

#define DEFAULT_BOOT_POWER_LEVEL		6400000			/*6.4v*/
#define DEFAULT_CRITICAL_POWER_LEVEL	6400000			/*6.4v*/
#define DEFAULT_LOW_POWER_LEVEL			6800000			/*6.8v*/

#define DEFAULT_REPORT_PERIODS	(60*1000)		/*60s*/

#define LOW_LEVEL DT_PROP_OR(POWER_SUPPLY_NODE, low_power_level, DEFAULT_LOW_POWER_LEVEL)
#define BOOT_LEVEL DT_PROP_OR(POWER_SUPPLY_NODE, boot_power_level, DEFAULT_BOOT_POWER_LEVEL)
#define CRITICAL_LEVEL DT_PROP_OR(POWER_SUPPLY_NODE, critical_power_level, DEFAULT_CRITICAL_POWER_LEVEL)
#define REPORT_PERIODS DT_PROP_OR(POWER_SUPPLY_NODE, report_periods, DEFAULT_REPORT_PERIODS)

struct power_manager_info {
	struct device *power_dev;
	int critical_power_level;
	int low_power_level;
	int boot_power_level;
	int bat_full_charge_capacity;
	int host_cur_bat_voltage;
	int host_bat_level;
	int slave_cur_bat_voltage;
	int slave_bat_level;
	uint32_t report_timestamp;
	uint32_t report_period;
	int bat_level_change_flag;
	uint32_t charge_full_flag;
	uint32_t wakelock_flag;
};

struct power_manager_info *power_manager = NULL;

static int _get_power_supply_info(int property)
{
	union power_supply_propval val;
	int ret;

	if (!power_manager || !power_manager->power_dev) {
		SYS_LOG_ERR("dev not found\n");
		return -ENODEV;
	}

	ret = power_supply_get_property(power_manager->power_dev, property, &val);
	if (ret != 0) {
		SYS_LOG_ERR("get property err %d\n", ret);
		return -ENODEV;
	}

	return val.intval;
}

static int set_system_bat_info(int property, union power_supply_propval *val)
{
	if (!power_manager || !power_manager->power_dev) {
		SYS_LOG_ERR("dev not found\n");
		return -ENODEV;
	}

	power_supply_set_property(power_manager->power_dev, property, val);

	return 0;
}

int power_manager_get_battery_capacity(void)
{
#ifdef CONFIG_TWS
	int report_cap = _get_power_supply_info(POWER_SUPPLY_PROP_CAPACITY); FUEL_GAUGE_FULL_CHARGE_CAPACITY
	if (bt_manager_tws_get_dev_role() == BTSRV_TWS_MASTER) {
		if (report_cap < power_manager->slave_bat_level)
			report_cap = power_manager->slave_bat_level;		
	}
	return report_cap;
#else
	return _get_power_supply_info(POWER_SUPPLY_PROP_CAPACITY);
#endif
}

int power_manager_get_battery_capacity_local(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_CAPACITY);
}

int power_manager_get_charge_status(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_STATUS);
}

int power_manager_get_battery_vol(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_VOLTAGE_NOW);
}

int power_manager_get_dc5v_status(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_DC5V);
}

int power_manager_get_dc5v_status_chargebox(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_DC5V_STATUS);
}

int power_manager_get_dc5v_voltage(void)
{
	return _get_power_supply_info(POWER_SUPPLY_PROP_DC5V_VOLTAGE);
}

int power_manager_set_dc5v_pulldown(void)
{	
	return set_system_bat_info(POWER_SUPPLY_SET_DC5V_PULLDOWM, NULL);
}

int power_manager_wake_charger_box(void)
{
	int ret;
	union power_supply_propval val;

	ret = set_system_bat_info(POWER_SUPPLY_WAKE_CHARGER_BOX, &val);
	if (ret < 0)
	{
		return ret;
	}
	return val.intval;
}

int power_manager_set_slave_battery_state(int capacity, int vol)
{
	power_manager->slave_cur_bat_voltage = vol;
	power_manager->slave_bat_level = capacity;
	power_manager->bat_level_change_flag = 1;
	SYS_LOG_INF("vol %dmv cap %d\n", vol, capacity);
	return 0;
}

bool poewr_manager_is_low_power(void)
{
	int state = _get_power_supply_info(POWER_SUPPLY_PROP_STATUS);
	if(state == POWER_SUPPLY_STATUS_BAT_LOWPOWER)
		return true;
	return false;
}

bool power_manager_is_no_power(void)
{
	if (power_manager_get_dc5v_status())
		return false;

	if (power_manager_get_battery_vol() <= power_manager->critical_power_level) {
		SYS_LOG_INF("%d %d too low", power_manager_get_battery_vol(), power_manager_get_battery_capacity_local());
		return true;
	}

	return false;
}

bool power_manager_is_bat_full(void)
{
	int state = _get_power_supply_info(POWER_SUPPLY_PROP_STATUS);
	if(state == POWER_SUPPLY_STATUS_FULL)
		return true;
	return false;
}

bool power_manager_is_bat_exist(void)
{
	int state = _get_power_supply_info(POWER_SUPPLY_PROP_STATUS);
	if(state == POWER_SUPPLY_STATUS_BAT_NOTEXIST)
		return false;
	return true;
}

int power_manager_set_before_poweroff(void)
{
	if (!power_manager || !power_manager->power_dev) {
		SYS_LOG_ERR("dev not found\n");
		return -ENODEV;
	}

	power_supply_set_property(power_manager->power_dev, POWER_SUPPLY_SET_BEFORE_ENTER_S4, NULL);

	return 0;
}

int power_manager_sync_slave_battery_state(void)
{
	uint32_t send_value;

#ifdef CONFIG_BT_TWS_US281B
	send_value = power_manager->host_bat_level / 10;
#else
	send_value = (power_manager->host_bat_level << 24) | power_manager->host_cur_bat_voltage;
#endif

#ifdef CONFIG_TWS
	//TODO:
	//bt_manager_tws_send_event(TWS_BATTERY_EVENT, send_value);
#endif

	return 0;
}

static int _power_manager_work_handle(void)
{
	if (!power_manager)
		return -ESRCH;
	
	struct app_msg  msg = {0};
	msg.type = MSG_SYS_EVENT;

	if (power_manager->bat_level_change_flag)  /*电量发生改变*/
	{		
		power_manager->bat_level_change_flag = 0;
#ifdef CONFIG_BT_MANAGER
#ifdef CONFIG_BT_HFP_HF
	#ifdef CONFIG_TWS
		if (bt_manager_tws_get_dev_role() == BTSRV_TWS_SLAVE) {
			power_manager_sync_slave_battery_state();
		} 
		else if (bt_manager_tws_get_dev_role() == BTSRV_TWS_MASTER) 
		{
			int report_cap = power_manager->host_bat_level;

			if (report_cap < power_manager->slave_bat_level)
				report_cap = power_manager->slave_bat_level;
		
			bt_manager_hfp_battery_report(report_cap);
		}
		else {
			bt_manager_hfp_battery_report(power_manager->host_bat_level);
		}
	#else
		bt_manager_hfp_battery_report(power_manager->host_bat_level);
	#endif
#endif
#endif
	}

	/*电池充满*/
	if (power_manager->charge_full_flag) 
	{
		power_manager->charge_full_flag = 0;
		msg.cmd = SYS_EVENT_CHARGE_FULL;
		send_async_msg("main", &msg);
	}
	
	/*DC5V插入检测*/
	if (power_manager_get_dc5v_status()) {
		if(power_manager->wakelock_flag == 0) {
			sys_wakelock_lock(STANDBY_NORMAL);
			power_manager->wakelock_flag = 1;
			SYS_LOG_INF("dc5v in, lock wakelock.\n");
			SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
		}
		
		return 0;	/*已接入电源，不需要再做低电检测*/
	}
	
	/*DC5V拔出检测*/
	else 
	{
		if(power_manager->wakelock_flag != 0) {
			sys_wakelock_unlock(STANDBY_NORMAL);
			power_manager->wakelock_flag = 0;
			SYS_LOG_INF("dc5v out, unlock wakelock.\n");
			SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
		}		
	}
	
	/*极低电压，关机*/
	if (power_manager->host_cur_bat_voltage <= power_manager->critical_power_level) 
	{
		SYS_LOG_INF("BATTERY CRITICAL\ncur_vol: %d, critical_power_vol: %d\n", power_manager->host_cur_bat_voltage, power_manager->critical_power_level);
		
		msg.cmd = SYS_EVENT_BATTERY_CRITICAL;
		send_async_msg("main", &msg);
		return 0;
	}
	
	/*低电压，电池电量不足*/
	else if ((power_manager->host_cur_bat_voltage <= power_manager->low_power_level)
		&& ((os_uptime_get_32() - power_manager->report_timestamp) >= power_manager->report_period
			|| !power_manager->report_timestamp))
	{
		SYS_LOG_INF("BATTERY LOW\ncur_vol: %d, low_power_vol: %d\n", power_manager->host_cur_bat_voltage, power_manager->low_power_level);
		msg.cmd = SYS_EVENT_BATTERY_LOW;
	#ifdef CONFIG_TWS
		if (bt_manager_tws_get_dev_role() != BTSRV_TWS_SLAVE) {
			send_async_msg("main", &msg);
		}
	#else
		send_async_msg("main", &msg);
	#endif
		power_manager->report_timestamp = os_uptime_get_32();
	}
	return 0;
}

/*当驱动进入mini charge时，这个注册的函数只会收到BAT_CHG_EVENT_DC5V_OUT和BAT_CHG_EVENT_EXIT_MINI_CHARGE*/
static void _power_supply_report(bat_charge_event_t event, bat_charge_event_para_t *para)
{
	if (!power_manager) {
		return;
	}
	SYS_LOG_INF("event %d\n", event);
	
	struct app_msg msg = {0};
	msg.type = MSG_SYS_EVENT;
	bool send_msg = false;
	
	switch (event) 
	{
		case BAT_CHG_EVENT_DC5V_IN:
			msg.cmd = SYS_EVENT_DC5V_IN;
			send_msg = true;
			break;
		case BAT_CHG_EVENT_DC5V_OUT:
			msg.cmd = SYS_EVENT_DC5V_OUT;
			send_msg = true;
			break;
		case BAT_CHG_EVENT_CHARGE_START:
			break;
		case BAT_CHG_EVENT_CHARGE_FULL:
			power_manager->charge_full_flag = 1;
			break;

		case BAT_CHG_EVENT_VOLTAGE_CHANGE:
			POWER_DEBUG("voltage change %u uV\n", para->voltage_val);
			power_manager->host_cur_bat_voltage = para->voltage_val;
			break;

		case BAT_CHG_EVENT_CAP_CHANGE:
			POWER_DEBUG("bat level change %u%% \n", para->cap);
			power_manager->bat_level_change_flag = 1;
			power_manager->host_bat_level = para->cap;
			break;

		case BAT_CHG_EVENT_EXIT_MINI_CHARGE:
			msg.cmd = SYS_EVENT_EXIT_MINI_CHARGE;
			send_msg = true;
			break;

		default:
			break;
	}

	if(send_msg){
		send_async_msg("main", &msg);
	}
}



int power_manager_save_last_voltage(bool is_clear)
{
	char temp[6];
	uint16_t bat_vol_saved = power_manager_get_battery_vol()/1000;

	if(is_clear) {
		bat_vol_saved = 0;
	}

	snprintf(temp, sizeof(temp), "%d", bat_vol_saved);

	SYS_LOG_INF("last vol_s: %s", temp);

#ifdef CONFIG_PROPERTY
	property_set(CFG_BAT_LAST_VOLTAGE, temp, strlen(temp) + 1);	
	property_flush(CFG_BAT_LAST_VOLTAGE);	
	return 0;
#else
	return 0;
#endif
}

static int power_supply_set_init_vol(void)
{
	if (!power_manager || !power_manager->power_dev) {
		SYS_LOG_ERR("dev not found\n");
		return -ENODEV;
	}

	SYS_LOG_INF("%s: %d", __func__, __LINE__);


#ifdef CONFIG_PROPERTY
	{
		char temp[8];
		uint16_t bat_vol_saved = 0;
		union power_supply_propval val;
		
		memset(temp, 0, sizeof(temp));
		
		int ret = property_get(CFG_BAT_LAST_VOLTAGE, temp, sizeof(temp));
		
		if (ret >= 0) {
			bat_vol_saved = atoi(temp);
			SYS_LOG_INF("%s, bat_vol: %dmv\n", __func__, bat_vol_saved);
		}

		if ((bat_vol_saved > 1000) && (bat_vol_saved < 5000)) {
			val.intval = bat_vol_saved;
			power_supply_set_property(power_manager->power_dev, POWER_SUPPLY_SET_INIT_VOL, &val);
	
			SYS_LOG_INF("bat init vol from nvram: %dmv\n", bat_vol_saved);
	
			power_manager_save_last_voltage(1);
		}	
	}
#endif
	return 0;
}

int power_manager_set_param(int low_power_level, int no_power_level, uint32_t reoprt_period)
{
	if(!power_manager)
		return -1;
	
	if(low_power_level > 0){
		power_manager->low_power_level = low_power_level;
	}

	if(no_power_level > 0){
		power_manager->critical_power_level = no_power_level;
	}

	if(reoprt_period > 0){
		power_manager->report_period = reoprt_period;
	}

	return 0;
}

static struct power_manager_info global_power_manager = {0};

int power_manager_init(void)
{
	power_manager = &global_power_manager;

	memset(power_manager, 0, sizeof(struct power_manager_info));
	power_manager->power_dev = (struct device *)DEVICE_DT_GET_OR_NULL(POWER_SUPPLY_NODE);
	if (!power_manager->power_dev || !device_is_ready(power_manager->power_dev)) 
	{
		SYS_LOG_ERR("dev not ready\n");
		return -ENODEV;
	}

	power_manager->low_power_level = LOW_LEVEL;
	power_manager->critical_power_level = CRITICAL_LEVEL;
	power_manager->boot_power_level = BOOT_LEVEL;
	power_manager->report_period = REPORT_PERIODS;

	if(power_manager->low_power_level <= 0 || power_manager->critical_power_level <= 0 || power_manager->report_period <= 0){
		SYS_LOG_ERR("power manager init failed: invalid parameters \n");
		return -1;
	}

	/*低电不开机*/
	if ((power_manager_get_battery_vol() <= power_manager->boot_power_level) && (!power_manager_get_dc5v_status())) 
	{
		SYS_LOG_INF("battery critical, dc5v not pluged in ,shundown: %uuV\n", power_manager_get_battery_vol());
		sys_pm_poweroff();
		return -1;
	}

	power_supply_register_notify(power_manager->power_dev, _power_supply_report);

	power_supply_set_init_vol();

	power_supply_enable(power_manager->power_dev);

	power_manager->host_cur_bat_voltage = power_manager_get_battery_vol();
	power_manager->host_bat_level = power_manager_get_battery_capacity_local();
	
	power_manager->slave_cur_bat_voltage = 4200000;
	power_manager->slave_bat_level = 100;
	power_manager->report_timestamp = 0;

	sys_monitor_add_work(_power_manager_work_handle);

	POWER_DEBUG("low_power_level: %d\n", power_manager->low_power_level);
	POWER_DEBUG("critical_power_level: %d\n", power_manager->critical_power_level);
	POWER_DEBUG("report_period: %d\n", power_manager->report_period);
	POWER_DEBUG("host_cur_bat_voltage: %d\n", power_manager->host_cur_bat_voltage);
	POWER_DEBUG("host_bat_level: %u%%\n", power_manager->host_bat_level);

	return 0;
}

void power_manager_deinit(void)
{
	power_supply_disable(power_manager->power_dev);
}
