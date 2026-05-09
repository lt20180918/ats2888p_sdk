/*
 * Copyright (c) 2023 Alvaro Garcia Gomez <maxpowel@gmail.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <drivers/fuel_gauge.h>
#include <drivers/nvram_config.h>

#define BATTERYNODE	DT_NODELABEL(battery)

#define CFG_BAT_LAST_VOLTAGE                        "BAT_LAST_VOL"

void fuel_gauge_report(power_phy_event_t event, power_phy_event_para_t *para)
{
	printk("event %d\n", event);
	switch (event) {
	case PHY_EVENT_BATTERY_START_MEASURE:
		printk("event: fuel_gauge start measure.\n");
		break;
	case PHY_EVENT_BATTERY_STOP_MEASURE:
		printk("event: fuel_gauge stop measure.\n");
		break;
	case PHY_EVENT_VOLTAGE_CHANGE:
		printk("voltage change %u mv\n", para->voltage/1000);
		break;
	case PHY_EVENT_CAP_CHANGE:
		printk("battery cap %u%%\n", para->capacity);
		break;
	default:
		break;
	}
}

uint16_t get_init_vol(void)
{
    char temp[8];
    uint16_t bat_vol_saved = 0;
    memset(temp, 0, sizeof(temp));

    int ret = nvram_config_get(CFG_BAT_LAST_VOLTAGE, temp, sizeof(temp));
    if (ret >= 0) {
    	bat_vol_saved = atoi(temp);
    	printk("%s, bat_vol: %dmv\n", __func__, bat_vol_saved);
    }

    if ((bat_vol_saved > 1000) && (bat_vol_saved < 5000)) {
    	printk("bat init vol from nvram: %dmv\n", bat_vol_saved);
        return bat_vol_saved;
    }

	return 0;
}

int main(void)
{
	const struct device *dev = DEVICE_DT_GET_OR_NULL(BATTERYNODE);
	int ret = 0;

	if (dev == NULL) {
		printk("\nError: no device found.\n");
		return 0;
	}

	if (!device_is_ready(dev)) {
		printk("\nError: Device \"%s\" is not ready; "
		       "check the driver initialization logs for errors.\n",
		       dev->name);
		return 0;
	}

	fuel_gauge_register_notify(dev, fuel_gauge_report);

	printk("Found device \"%s\", getting fuel gauge data\n", dev->name);

	if (dev == NULL) {
		return 0;
	}

	struct fuel_gauge_set_property set_props[] = {
		{
			.property_type = FUEL_GAUGE_INIT_VOLT,
			.value.init_volt = get_init_vol(),
		},
		{
			.property_type = FUEL_GAUGE_MEASURE_INTERVAL,
			.value.measure_interval = 60,
		},
	};
	fuel_gauge_set_prop(dev, set_props, ARRAY_SIZE(set_props));

	while (1) {

		struct fuel_gauge_get_property props[] = {
			{
				.property_type = FUEL_GAUGE_FULL_CHARGE_CAPACITY,
			},
			{
				.property_type = FUEL_GAUGE_VOLTAGE,
			},
			{
				.property_type = FUEL_GAUGE_ABSOLUTE_STATE_OF_CHARGE,
			},
			{
				.property_type = FUEL_GAUGE_MEASURE_INTERVAL,
			},
		};

		ret = fuel_gauge_get_prop(dev, props, ARRAY_SIZE(props));
		if (ret < 0) {
			printk("Error: cannot get properties\n");
		} else {
			if (ret != 0) {
				printk("Warning: Some properties failed\n");
			}

			if (props[0].status == 0) {
				printk("Full charge capacity %d mah\n", props[0].value.full_charge_capacity / 1000);
			} else {
				printk(
				"Property FUEL_GAUGE_FULL_CHARGE_CAPACITY failed with error %d\n",
				props[0].status
				);
			}

			if (props[1].status == 0) {
				printk("Voltage %d mv\n", props[1].value.voltage / 1000);
			} else {
				printk(
				"Property FUEL_GAUGE_VOLTAGE failed with error %d\n",
				props[1].status
				);
			}

			if (props[2].status == 0) {
				printk("Charge %d%%\n", props[2].value.absolute_state_of_charge);
			} else {
				printk(
				"Property FUEL_GAUGE_ABSOLUTE_STATE_OF_CHARGE failed with error %d\n",
				props[2].status
				);
			}

			if (props[3].status == 0) {
				printk("Charge measure interval %d s.\n", props[3].value.measure_interval);
			} else {
				printk(
				"Property FUEL_GAUGE_MEASURE_INTERVAL failed with error %d\n",
				props[3].status
				);
			}
		}

		k_sleep(K_MSEC(5000));
	}

	return 0;
}
