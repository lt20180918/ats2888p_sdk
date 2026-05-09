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
#include <drivers/power_phy.h>

#define CHARGERNODE	DT_NODELABEL(charger)

static struct k_work  clear_work;
typedef struct {
	const struct device *dev;
	power_phy_callback_t cb;
	power_phy_event_t event;
	power_phy_event_para_t *para;
} power_charger_t;

power_charger_t power_charger;

int get_info(int property)
{
	int ret;
	union power_phy_propval val;

    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		printk("charger dev not found\n");
		return -ENODEV;
	}

	ret = power_phy_get_property(charger->dev, property, &val);
	if (ret < 0) {
		printk("get property err %d\n", ret);
		return -ENODEV;
	}

	return val.intval;
}

int set_info(int property, union power_phy_propval *val)
{
    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		printk("dev not found\n");
		return -ENODEV;
	}

	power_phy_set_property(charger->dev, property, val);

	return 0;
}

static void clear_irq_work(struct k_work *work)
{
    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		return;
	}

	power_phy_clear_irq_pending(charger->dev);
}

void power_charger_report(power_phy_event_t event, power_phy_event_para_t *para)
{
    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		return;
	}

	//printk("event %d\n", event);
	switch (event) {
	case PHY_EVENT_DC5V_IN:
		printk("event: DC5V in.\n");
		break;
	case PHY_EVENT_DC5V_OUT:
		printk("event: DC5V out.\n");
		break;

	default:
		break;
	}
    k_work_submit(&clear_work);
}

int get_dc5v_status(void)
{
	return get_info(PHY_PROP_DC5V);
}

int get_charge_status(void)
{
	return get_info(PHY_PROP_CHARGE);
}

int get_charge_cc_current(void)
{
	return get_info(PHY_PROP_CHARGE_CC_CURRENT);
}

int set_charge_cc_current(int ma)
{
    union power_phy_propval val;
    val.intval = ma;
	return set_info(PHY_PROP_CHARGE_CC_CURRENT, &val);
}

int change_charge_cc_current(int ma)
{
    power_charger_t *charger = &power_charger;
	power_phy_stop_charge(charger->dev);
    set_charge_cc_current(ma);
	power_phy_start_charge(charger->dev);

    return 0;
}

int get_charge_auto_stop_current(void)
{
	return get_info(PHY_PROP_CHARGE_STOP_CURRENT);
}

int get_charge_err_status(void)
{
	return get_info(PHY_PROP_ERR_STATUS);
}

int get_charger_normal_status1(void)
{
	return get_info(PHY_PROP_NORMAL_STATUS1);
}

int get_charger_normal_status2(void)
{
	return get_info(PHY_PROP_NORMAL_STATUS2);
}

static int shell_charge_start(const struct shell *shell, size_t argc, char **argv)
{
    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		printk("dev not found\n");
		return -ENODEV;
	}

	return power_phy_start_charge(charger->dev);
}

static int shell_charge_stop(const struct shell *shell, size_t argc, char **argv)
{
    power_charger_t *charger = &power_charger;
	if (!charger || !charger->dev) {
		printk("dev not found\n");
		return -ENODEV;
	}

	return power_phy_stop_charge(charger->dev);
}

static int shell_check_charger_status(const struct shell *shell, size_t argc, char **argv)
{
    printk("dc5v is %s.\n", (get_dc5v_status() == 1)?"in":"out");
    printk("charger is %s.\n", (get_charge_status() == 1)?"charging":"dischargering");
    if (get_charge_status()) {
        printk("charger set cc current %d ma.\n", get_charge_cc_current());
        printk("charger auto stop when current smaller than %d ma.\n", get_charge_auto_stop_current());
    }
    printk("charger err status = 0x%x.\n", get_charge_err_status());
    printk("charger normal status1 = 0x%x.\n", get_charger_normal_status1());
    printk("charger normal status2 = 0x%x.\n", get_charger_normal_status2());

    return 0;
}

static int shell_change_charge_cc_current(const struct shell *shell, size_t argc, char **argv)
{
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
        if (get_charge_cc_current() == ma) {
            printk("set charge cc current %dma success!\n", ma);
        } else {
            printk("set err!cc current=%dma.\n", get_charge_cc_current());
        }
    }

    return 0;
}

int main(void)
{
    power_charger_t *charger = &power_charger;
	memset(charger, 0, sizeof(power_charger_t));

	charger->dev = DEVICE_DT_GET_OR_NULL(CHARGERNODE);
	if (!charger->dev) {
		printk("charger dev not found\n");
		return -ENODEV;
	}

    k_work_init(&clear_work, clear_irq_work);
	power_phy_register_notify(charger->dev, power_charger_report);
	//power_phy_clear_irq_pending(charger->dev);
	power_phy_stop_charge(charger->dev);
	power_phy_start_charge(charger->dev);

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_charger,
    SHELL_CMD(charge_start, NULL, "start charge.", shell_charge_start),
    SHELL_CMD(charge_stop, NULL, "stop charge.", shell_charge_stop),
    SHELL_CMD(check_charger_status, NULL, "check dc5v status and charger status etc.", shell_check_charger_status),
    SHELL_CMD(change_charge_cc_current, NULL, "change charge cc current(in uint ma).", shell_change_charge_cc_current),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(charger, &sub_charger, "charger test shell", NULL);
