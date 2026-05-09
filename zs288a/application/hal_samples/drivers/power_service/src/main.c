/*
 * Copyright (c) 2023 Alvaro Garcia Gomez <maxpowel@gmail.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <soc.h>
#include <stdlib.h>
#include <stdio.h>
#include <zephyr/shell/shell.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <drivers/power_supply.h>
#include <drivers/nvram_config.h>

#define POWERSERVICE  DT_NODELABEL(powerservice)
#define CHARGERNODE	DT_NODELABEL(charger)
#define HAS_PROP(prop) DT_NODE_HAS_PROP(POWERSERVICE, prop)

#define DEFAULT_NOPOWER_LEVEL	3200000
#define DEFAULT_LOWPOWER_LEVEL	3400000

#if HAS_PROP(low_power_capacity)
#define LOW_LEVEL DT_PROP(POWERSERVICE, low_power_capacity)
#else
#define LOW_LEVEL DT_PROP_OR(POWERSERVICE, low_power_level, DEFAULT_LOWPOWER_LEVEL) / 1000
#endif

#if HAS_PROP(critical_power_capacity)
#define NOPOWER_LEVEL DT_PROP(POWERSERVICE, critical_power_capacity)
#else
#define NOPOWER_LEVEL DT_PROP_OR(POWERSERVICE, critical_power_level, DEFAULT_NOPOWER_LEVEL) / 1000
#endif

#define CFG_BAT_LAST_VOLTAGE    "BAT_LAST_VOL"

struct power_manager_t {
	struct device *dev;
	bat_charge_callback_t cb;
	bat_charge_event_t event;
	bat_charge_event_para_t *para;
	int nopower_level;
	int lowpower_level;
	int current_vol;
	int current_cap;
	uint32_t charge_full_flag;
};

struct power_manager_t g_power_manager;
struct power_manager_t *power_manager = NULL;

bool check_bat_is_low_power(void);

int get_info(int property)
{
	int ret;
	union power_supply_propval val;

	if (!power_manager || !power_manager->dev) {
		printk("charger dev not found\n");
		return -ENODEV;
	}

	ret = power_supply_get_property(power_manager->dev, property, &val);
	if (ret < 0) {
		printk("get property err %d\n", ret);
		return -ENODEV;
	}

	return val.intval;
}

int set_info(int property, union power_supply_propval *val)
{
	if (!power_manager || !power_manager->dev) {
		printk("dev not found\n");
		return -ENODEV;
	}

	power_supply_set_property(power_manager->dev, property, val);

	return 0;
}

void power_supply_report(bat_charge_event_t event, bat_charge_event_para_t *para)
{
	if (!power_manager) {
		return;
	}
	//printk("event %d\n", event);
	switch (event) {
	case BAT_CHG_EVENT_DC5V_IN:
		printk("event: DC5V in.\n");
		break;
	case BAT_CHG_EVENT_DC5V_OUT:
		printk("event: DC5V out.\n");
		if (check_bat_is_low_power()) {
		    printk("DC5V out while in mini charger, power off!\n");
		    sys_pm_poweroff();
		}
		break;
	case BAT_CHG_EVENT_CHARGE_START:
		printk("event: charge start.\n");
		break;
	case BAT_CHG_EVENT_CHARGE_FULL:
		printk("event: charge full.\n");
		power_manager->charge_full_flag = 1;
		break;

	case BAT_CHG_EVENT_VOLTAGE_CHANGE:
		printk("voltage change %u mv\n", para->voltage_val/1000);
		power_manager->current_vol = para->voltage_val;
		if (power_manager->current_vol <= power_manager->nopower_level && !HAS_PROP(critical_power_capacity)) {
            printk("no power!!!\n");
        }
		if (power_manager->current_vol <= power_manager->lowpower_level && !HAS_PROP(low_power_capacity)) {
            printk("low power!!!\n");
        }
		break;

	case BAT_CHG_EVENT_CAP_CHANGE:
		printk("cap change %u\n", para->cap);
		power_manager->current_cap = para->cap;
		if (power_manager->current_cap <= power_manager->nopower_level && HAS_PROP(critical_power_capacity)) {
            printk("no power!!!\n");
        }
		if (power_manager->current_cap <= power_manager->lowpower_level && HAS_PROP(low_power_capacity)) {
            printk("low power!!!\n");
        }
		break;

    case BAT_CHG_EVENT_EXIT_MINI_CHARGE:
		printk("event: level mini charger.\n");
		sys_pm_reboot(0);
        break;

	default:
		break;
	}
}

int get_battery_vol(void)
{
	return get_info(POWER_SUPPLY_PROP_VOLTAGE_NOW);
}

int get_battery_capacity(void)
{
	return get_info(POWER_SUPPLY_PROP_CAPACITY);
}

int get_charge_status(void)
{
	return get_info(POWER_SUPPLY_PROP_STATUS);
}

int get_dc5v_status(void)
{
	return get_info(POWER_SUPPLY_PROP_DC5V);
}

int get_charge_current(void)
{
	return get_info(POWER_SUPPLY_PROP_CC_CURRENT);
}

int set_charge_current(int ma)
{
    union power_supply_propval val;
    val.intval = ma;
	return set_info(POWER_SUPPLY_SET_CC_CURRENT, &val);
}

bool check_bat_is_no_power(void)
{
	if (get_dc5v_status() == 1)
		return false;

	if ((get_battery_capacity() <= power_manager->nopower_level && HAS_PROP(critical_power_capacity)) || \
		(get_battery_vol() <= power_manager->nopower_level && !HAS_PROP(critical_power_capacity))) {
		printk("%d %d%% too low", get_battery_vol(), get_battery_capacity());
		return true;
	}

	return false;
}

bool check_bat_is_low_power(void)
{
	int state = get_charge_status();
	if(state == POWER_SUPPLY_STATUS_BAT_LOWPOWER)
		return true;
	return false;
}

bool check_bat_is_full(void)
{
	int state = get_charge_status();
	if(state == POWER_SUPPLY_STATUS_FULL)
		return true;
	return false;
}

bool check_bat_is_charging(void)
{
	int state = get_charge_status();
	if(state == POWER_SUPPLY_STATUS_CHARGING)
		return true;
	return false;
}

static int shell_check_power_status(const struct shell *shell, size_t argc, char **argv)
{
    printk("bat voltage now: %d mv.\n", get_battery_vol() / 1000);
    printk("bat capacity now: %d%%.\n", get_battery_capacity());
    printk("bat is %s.\n", check_bat_is_no_power()?"no power":\
            (check_bat_is_low_power()?"low power": \
            (check_bat_is_full()?"full power":"normal power")));
    printk("bat is %s.\n", check_bat_is_charging()?"charging":"dischargering");
    printk("dc5v is %s.\n", (get_dc5v_status() == 1)?"in":"out");

    return 0;
}

int change_charge_cc_current(int ma)
{
    if (check_bat_is_charging()) {
	    set_info(POWER_SUPPLY_CLOSE_CHARGER, 0);
    }
    set_charge_current(ma);
	set_info(POWER_SUPPLY_OPEN_CHARGER, 0);

    return 0;
}

static int shell_change_charge_current(const struct shell *shell, size_t argc, char **argv)
{
    //in uac mode, best cc current range is 30ma to 80ma.
    //to normal charge device, best cc current range is 200ma to 450ma.
    //while usb plug in, usb driver can divide usb income is normal charge device or not charge device.
	int ma;

    if (argc == 2) {
	    ma = strtoul(argv[1], NULL, 10);
    } else {
        printk("input param err!\n");
        return -1;
    }

    if ((ma > DT_PROP(CHARGERNODE, max_charge_current)) || (ma < 20) || (ma % 10 != 0)) {
        printk("param %dma err! charge cc current range from 20ma to %dma(align to 10ma).\n", ma, DT_PROP(CHARGERNODE, max_charge_current));
        return -1;
    } else {
        change_charge_cc_current(ma);
        //readback current and check.
        if (get_charge_current() == ma) {
            printk("set charge cc current %dma success!\n", ma);
        } else {
            printk("set err!cc current=%dma.\n", get_charge_current());
        }
    }

    return 0;
}

int power_manager_save_last_voltage(bool is_clear)
{
	char temp[6];
	uint16_t bat_vol_saved = get_battery_vol()/1000;

	if(is_clear) {
		bat_vol_saved = 0;
	}

	snprintf(temp, sizeof(temp), "%d", bat_vol_saved);

	printk("last vol_s: %s", temp);

	nvram_config_set(CFG_BAT_LAST_VOLTAGE, temp, strlen(temp) + 1);
	return 0;
}

int power_supply_set_init_vol(void)
{
	if (!power_manager || !power_manager->dev) {
		printk("dev not found\n");
		return -ENODEV;
	}

    char temp[8];
    uint16_t bat_vol_saved = 0;
    union power_supply_propval val;
    memset(temp, 0, sizeof(temp));

    int ret = nvram_config_get(CFG_BAT_LAST_VOLTAGE, temp, sizeof(temp));
    if (ret >= 0) {
    	bat_vol_saved = atoi(temp);
    	printk("%s, bat_vol: %dmv\n", __func__, bat_vol_saved);
    }

    if ((bat_vol_saved > 1000) && (bat_vol_saved < 5000)) {
    	val.intval = bat_vol_saved;
    	set_info(POWER_SUPPLY_SET_INIT_VOL, &val);
    	printk("bat init vol from nvram: %dmv\n", bat_vol_saved);
    	power_manager_save_last_voltage(1);
    }

	return 0;
}

int main(void)
{
	power_manager = &g_power_manager;
	memset(power_manager, 0, sizeof(struct power_manager_t));

	power_manager->dev = (struct device *)DEVICE_DT_GET_OR_NULL(POWERSERVICE);
	if (!power_manager->dev) {
		printk("power manager dev not found\n");
		return -ENODEV;
	}

	power_supply_register_notify(power_manager->dev, power_supply_report);
	power_supply_set_init_vol();
	power_supply_enable(power_manager->dev);

	power_manager->lowpower_level = LOW_LEVEL;
	power_manager->nopower_level = NOPOWER_LEVEL;
	power_manager->current_vol = get_battery_vol();
	power_manager->current_cap = get_battery_capacity();

    if (check_bat_is_low_power() && (get_dc5v_status() == 1)) {
#ifdef CONFIG_MINI_CHARGER
        //in mini charger, do some process, draw charger logo in user interface.
        printk("enter mini charger process ...\n");
#endif
    }

    //use the largest cc current to test the whole charge process(from bat percent 0% to 100%).
    //to normal charge device, best cc current range is 200ma to 450ma, actually current param should meet project needings and battery itself.
	change_charge_cc_current(DT_PROP(CHARGERNODE, max_charge_current));

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_power_manager,
    SHELL_CMD(check_power_status, NULL, "check bat vol, capacity, charger and dc5v status and etc.", shell_check_power_status),
    SHELL_CMD(change_charge_current, NULL, "change charge cc current(in uint ma, align to 10ma).", shell_change_charge_current),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(power_manager, &sub_power_manager, "charger test shell", NULL);
