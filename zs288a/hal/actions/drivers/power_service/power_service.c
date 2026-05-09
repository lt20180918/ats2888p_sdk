/*
 * Copyright (c) 2021  Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions power_service driver
 */

#include <stdlib.h>
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <soc.h>

#include "power_service.h"
#include <drivers/input/input_dev.h>
#include "soc_pm.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(power_service_drv, CONFIG_LOG_DEFAULT_LEVEL);

#define VBAT_THRESHOLD  (3100)   //mv
const struct device *pmvdd_dev;

#define PMUVDDNODE	DT_NODELABEL(pmuvdd)
#define VBUSDETNODE   DT_NODELABEL(vbus)
#define POWERSERVICE  DT_NODELABEL(powerservice)
#if DT_NODE_HAS_PROP(POWERSERVICE, power_mode)
#define POWER_MODE DT_PROP(POWERSERVICE, power_mode)
#endif
#define CHARGERNODE	DT_NODELABEL(charger)
#define BATTERYNODE	DT_NODELABEL(battery)
#define LOW_LEVEL DT_PROP_OR(POWERSERVICE, low_power_level, 3400000) / 1000
#define BOOT_LEVEL DT_PROP_OR(POWERSERVICE, boot_power_level, 3200000) / 1000
#define CRITICAL_LEVEL DT_PROP_OR(POWERSERVICE, critical_power_level, 3200000) / 1000
#define RECHARGE_LEVEL DT_PROP_OR(POWERSERVICE, recharge_level, 4275000) / 1000

#define SUPPORT_CHARGER1 "CW6305"
#define SUPPORT_CHARGER2 "XA5919B"

power_service_t power_service;
power_service_t *powsvc = &power_service;

#if DT_NODE_HAS_STATUS(POWERSERVICE, okay)
int get_charger_info(int property)
{
	int ret;
	union power_phy_propval val;

	if (!powsvc->charger) {
		LOG_ERR("charger dev not found\n");
		return DC5V_STATE_OUT;
	}

	ret = power_phy_get_property(powsvc->charger, property, &val);
	if (ret < 0) {
		LOG_ERR("get property err %d\n", ret);
		return DC5V_STATE_OUT;
	}

	return val.intval;
}

int set_charger_info(int property, union power_phy_propval *val)
{
	if (!powsvc->charger) {
		LOG_ERR("charger dev not found\n");
		return DC5V_STATE_OUT;
	}

	power_phy_set_property(powsvc->charger, property, val);
	return 0;
}

int get_dc5v_state(void)
{
	return powsvc->dc5v_current_state;
}

int get_charge_state(void)
{
	return get_charger_info(PHY_PROP_CHARGE);
}

int get_state_info1(void)
{
    if (powsvc->charger)
	    return get_charger_info(PHY_PROP_NORMAL_STATUS1);
    else
        return 0;
}

int get_state_info2(void)
{
    if (powsvc->charger)
	    return get_charger_info(PHY_PROP_NORMAL_STATUS2);
    else
        return 0;
}

int get_charge_cc_current(void)
{
    if (powsvc->charger)
	    return get_charger_info(PHY_PROP_CHARGE_CC_CURRENT);
    else
        return 0;
}

const char *get_charger_name(void)
{
	int ret;
	union power_phy_propval val;

	if (!powsvc->charger) {
		return NULL;
	}

	ret = power_phy_get_property(powsvc->charger, PHY_PROP_CHARGER_NAME, &val);
	if (ret < 0) {
		LOG_ERR("get property err %d\n", ret);
		return NULL;
	}

	return val.strval;
}

int set_charge_cc_current(int ma)
{
    union power_phy_propval val;
    val.intval = ma;
    if (powsvc->charger)
	    return set_charger_info(PHY_PROP_CHARGE_CC_CURRENT, &val);
    else
        return 0;
}

int battery_set_init_volt(uint16_t volt)
{
	if (!powsvc->battery) {
		return -ENODEV;
	}

	struct fuel_gauge_set_property set_prop[] = {
		{
			.property_type = FUEL_GAUGE_INIT_VOLT,
			.value.init_volt = volt,
		},
	};
	return fuel_gauge_set_prop(powsvc->battery, set_prop, ARRAY_SIZE(set_prop));
}

//mini charger: 10s; normal without charge: 60s; normal with charge: 300s; charging and capacity >= 90%: 60s.
int battery_set_measure_interval(uint16_t seconds)
{
	if (!powsvc->battery) {
		return -ENODEV;
	}

	struct fuel_gauge_set_property set_prop[] = {
		{
			.property_type = FUEL_GAUGE_MEASURE_INTERVAL,
			.value.measure_interval = seconds,
		},
	};
	return fuel_gauge_set_prop(powsvc->battery, set_prop, ARRAY_SIZE(set_prop));
}

int battery_get_measure_interval(uint16_t *seconds)
{
    int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}

	struct fuel_gauge_get_property props[] = {
		{
			.property_type = FUEL_GAUGE_MEASURE_INTERVAL,
		},
	};
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
        if (props[0].status == 0) {
            *seconds = props[0].value.measure_interval;
        }
    }

    return ret;
}

int battery_get_voltage(uint16_t *voltage)
{
	int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}
    struct fuel_gauge_get_property props[] = {
        {
        	.property_type = FUEL_GAUGE_VOLTAGE,
        },
    };
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
        if (props[0].status == 0) {
            *voltage = props[0].value.voltage / 1000;
        	//LOG_INF("battery voltage %d uv\n", props[0].value.voltage);
        }
    }

    return ret;
}

int vbat_get_voltage(uint16_t *voltage)
{
	int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}
    struct fuel_gauge_get_property props[] = {
        {
        	.property_type = FUEL_GAUGE_VBAT_VOLTAGE,
        },
    };
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
        if (props[0].status == 0) {
            *voltage = props[0].value.vbat_voltage / 1000;
        	//LOG_INF("vbat voltage %d mv\n", props[0].value.vbat_voltage);
        }
    }

    return ret;
}

int dc5v_get_voltage(uint16_t *voltage)
{
	int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}
    struct fuel_gauge_get_property props[] = {
        {
        	.property_type = FUEL_GAUGE_DC5V_VOLTAGE,
        },
    };
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
        if (props[0].status == 0) {
            *voltage = props[0].value.dc5v_voltage / 1000;
        	//LOG_INF("dc5v voltage %d mv\n", props[0].value.dc5v_voltage);
        }
    }

    return ret;
}

int battery_get_percent(uint8_t *percent)
{
	int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}
    struct fuel_gauge_get_property props[] = {
        {
        	.property_type = FUEL_GAUGE_ABSOLUTE_STATE_OF_CHARGE,
        },
    };
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
    	if (props[0].status == 0) {
            *percent = props[0].value.absolute_state_of_charge;
    		//LOG_INF("battery percent %d%%\n", props[0].value.absolute_state_of_charge);
    	}
    }

    return ret;
}

int battery_get_max_capacity(uint16_t *capacity)
{
	int ret = 0;

	if (!powsvc->battery) {
		return -ENODEV;
	}
    struct fuel_gauge_get_property props[] = {
        {
        	.property_type = FUEL_GAUGE_DESIGN_VOLTAGE,
        },
    };
    ret = fuel_gauge_get_prop(powsvc->battery, props, ARRAY_SIZE(props));
    if (ret == 0) {
    	if (props[0].status == 0) {
            *capacity = props[0].value.design_volt;
    		//LOG_INF("battery max capacity %d mv\n", props[0].value.design_volt);
    	}
    }

    return ret;
}

/* get the flag of whether battery is lowpower */
bool battery_is_lowpower(void)
{
    return powsvc->bat_lowpower;
}

/**
**	check if battery voltage is low power
**/
void service_check_voltage_low(uint32_t bat_volt)
{
    if (bat_volt <= CRITICAL_LEVEL) {
        if (!powsvc->bat_volt_too_low) {
            powsvc->bat_volt_low     = true;
            powsvc->bat_volt_low_ex  = true;
            powsvc->bat_volt_too_low = true;
            if (powsvc->callback) {
                powsvc->callback(BAT_CHG_EVENT_BATTERY_TOO_LOW, NULL);
            }
        }
    } else {
        powsvc->bat_volt_too_low = 0;
    }

    if (bat_volt <= BOOT_LEVEL) {
        if (!powsvc->bat_volt_low_ex) {
            powsvc->bat_volt_low    = true;
            powsvc->bat_volt_low_ex = true;

            if (powsvc->callback) {
                powsvc->callback(BAT_CHG_EVENT_BATTERY_LOW_EX, NULL);
            }
        }
    } else {
        /* lower voltage configuration may inexistence */
        powsvc->bat_volt_low_ex = 0;
    }

    if (bat_volt <= LOW_LEVEL) {
        if (!powsvc->bat_volt_low) {
            powsvc->bat_volt_low = true;
            if (powsvc->callback) {
                powsvc->callback(BAT_CHG_EVENT_BATTERY_LOW, NULL);
            }
        }
    } else {
        powsvc->bat_volt_low     = 0;
        powsvc->bat_volt_low_ex  = 0;
        powsvc->bat_volt_too_low = 0;
    }
}


void service_start_charge(void)
{
    if (powsvc->charger_enabled == 0 && powsvc->charger) {
        if (!powsvc->bat_is_measuring) {
	        power_phy_start_charge(powsvc->charger);
        }
        powsvc->charger_enabled = 1;
        if (powsvc->callback) {
        	powsvc->callback(BAT_CHG_EVENT_CHARGE_START, NULL);
        }
    }
}

void service_stop_charge(void)
{
    /* disable charger anyway */
    if (powsvc->charger_enabled && powsvc->charger) {
        power_phy_stop_charge(powsvc->charger);
        powsvc->charger_enabled = 0;
        if (powsvc->callback) {
        	powsvc->callback(BAT_CHG_EVENT_CHARGE_STOP, NULL);
        }
        service_check_voltage_low(powsvc->bat_volt);
    }
}

void charger_event_handler(struct k_work *work)
{
	power_phy_clear_irq_pending(powsvc->charger);

    if (powsvc->dc5v_current_state == DC5V_STATE_IN) {
        if (powsvc->callback) {
            powsvc->callback(BAT_CHG_EVENT_DC5V_IN, NULL);
        }
        if (powsvc->bat_cap >= 90) {
            battery_set_measure_interval(60);
        } else {
            battery_set_measure_interval(300);
        }
        service_start_charge();
        LOG_INF("start charge using current %dma.", get_charge_cc_current());
    } else {
        service_stop_charge();
        if (powsvc->callback) {
            powsvc->callback(BAT_CHG_EVENT_DC5V_OUT, NULL);
        }
        dc5v_get_voltage(&powsvc->dc5v_volt);
        LOG_INF("dc5v: %d mv", powsvc->dc5v_volt);
        battery_set_measure_interval(60);
    }
}

const char* get_bat_state_str(uint8_t state)
{
    static const char* const  str[] =
    {
        "INIT",
        "LOW",
        "NORMAL",
        "PRE-CHG",
        "CHGING",
        "FULL",
        "UNKNOWN"
    };

    if(state >= 6) {
        state = 6;
    }

    return str[state];
}

/* get DC5V stat format string */
const char* get_dc5v_state_str(uint8_t state)
{
    static const char* const  str[] =
    {
        "OUT",
        "IN",
        "UNKNOWN"
    };

    if(state >= 2) {
        state = 2;
    }

    return str[state];
}

uint32_t get_bat_voltage_mv(void)
{
    return powsvc->bat_volt;
}

uint32_t get_bat_percent(void)
{
    return powsvc->bat_cap;
}

void service_check_battery_exist(uint32_t bat_volt)
{
    if(powsvc->dc5v_current_state != DC5V_STATE_IN) {
        powsvc->bat_exist_state = 1;
    } else {
        if(bat_volt < BAT_CHECK_EXIST_THRESHOLD) {
            LOG_ERR("battery is not exist: %dmv\n", bat_volt);
            powsvc->bat_exist_state = 0;
        } else {
            powsvc->bat_exist_state = 1;
        }
    }
}

int ext_charger_get_state(void)
{
    int ret = SERVICE_STATE_NORMAL;

    const char *charger_name =  get_charger_name();
    if (charger_name == NULL) {
        return ret;
    }
    if (strcmp(charger_name, SUPPORT_CHARGER1) == 0) {
        uint8_t status1, status2;
        status1 = get_state_info1();
        status2 = get_state_info2();
        if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
            if ((status2 & REPORT_CHRG_STAT) == 0) {
                ret = SERVICE_STATE_NORMAL;
            } else {
                ret = -1;
            }
        } else {
            if (powsvc->bat_volt < BAT_CHECK_EXIST_THRESHOLD) {
                ret = SERVICE_STATE_LOW;
            } /*else if((status1 & REPORT_CHG_FINISH) != 0) {
                ret = SERVICE_STATE_FULL;
            } else if ((status1 & REPORT_PRE_CHG) != 0) {
                ret = SERVICE_STATE_PRECHARGE;
            } */else if ((status1 & REPORT_CV_STAT) != 0) {
                ret = SERVICE_STATE_CHARGE;
            } else if ((status1 & REPORT_CC_STAT) != 0) {
                ret = SERVICE_STATE_CHARGE;
            } else if ((status2 & REPORT_CHRG_STAT) != 0) {
                ret = SERVICE_STATE_CHARGE;
            } else {
                if ((status2 & REPORT_CHRG_STAT) == 0) {
                    ret = SERVICE_STATE_NORMAL;
                }
                if (powsvc->service_current_state != SERVICE_STATE_FULL) {
                    ret = SERVICE_STATE_NORMAL;
                } else {
                    ret = SERVICE_STATE_FULL;
                }
            }
        }
    } else if (strcmp(charger_name, SUPPORT_CHARGER2) == 0) {
        if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
            ret = SERVICE_STATE_NORMAL;
        } else {
            if (powsvc->bat_volt < BAT_CHECK_EXIST_THRESHOLD) {
                ret = SERVICE_STATE_LOW;
            } else if (get_charge_state() == 1) {
                ret = SERVICE_STATE_CHARGE;
            } else {
                if (powsvc->service_current_state != SERVICE_STATE_FULL) {
                    ret = SERVICE_STATE_NORMAL;
                } else {
                    ret = SERVICE_STATE_FULL;
                }
            }
        }
    }

    return ret;
}

/**
**	state timer handle, run each 500ms
**/
void service_state_machine_handler(struct k_work *work)
{
    int ret;
	if (powsvc->bat_is_measuring == 0) {
    	ret = ext_charger_get_state();
		if(ret >= 0) {
			powsvc->service_current_state = (uint8_t)ret;
		}
	}

    if ((powsvc->service_current_state == SERVICE_STATE_CHARGE) && (powsvc->bat_volt >= powsvc->bat_max_volt)) {
        //full
        powsvc->service_current_state = SERVICE_STATE_FULL;
    }

    if ((powsvc->service_current_state == SERVICE_STATE_FULL) && (powsvc->bat_volt <= RECHARGE_LEVEL)) {
        //recharge
        service_start_charge();
    }

	if (powsvc->service_last_state != powsvc->service_current_state) {
		LOG_INF("last state: %d <%s>; current state: %d <%s>", powsvc->service_last_state, get_bat_state_str(powsvc->service_last_state), \
			powsvc->service_current_state, get_bat_state_str(powsvc->service_current_state));

		powsvc->service_last_state = powsvc->service_current_state;

		if(powsvc->service_current_state == SERVICE_STATE_FULL) {
			//powsvc->is_charge_finished = 0;
            powsvc->bat_cap = 100;

			if (powsvc->callback) {
            	powsvc->callback(BAT_CHG_EVENT_CHARGE_FULL, NULL);
			}
            service_stop_charge();
		}
    }

    k_work_reschedule(&powsvc->timer, K_MSEC(BAT_CHARGE_DRIVER_TIMER_MS));
}

#ifdef CONFIG_MINI_CHARGER
void set_minicharger_flag_to_pstore(uint32_t flag)
{
	soc_pstore_set(SOC_PSTORE_TAG_CAPACITY, flag);
	soc_pstore_set(SOC_PSTORE_TAG_FLAG_CAP, 1);
}

/**
** minicharger timer handle, run each 500ms
**/
void minicharger_handler(struct k_work *work)
{
    if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
	    if (powsvc->callback) {
        	powsvc->callback(BAT_CHG_EVENT_DC5V_OUT, NULL);
        }
    }

    if (powsvc->bat_volt <= LOW_LEVEL) {
        k_work_reschedule(&powsvc->minicharger_timer, K_MSEC(BAT_CHARGE_DRIVER_TIMER_MS));
    } else {
        if (powsvc->bat_volt <= LOW_LEVEL) {
            k_work_reschedule(&powsvc->minicharger_timer, K_MSEC(BAT_CHARGE_DRIVER_TIMER_MS));
        } else {
            set_minicharger_flag_to_pstore((powsvc->bat_volt | (1<<31)));
        }
        LOG_INF("exit mini charge and reboot...\n");
        k_work_cancel_delayable(&powsvc->minicharger_timer);
	    if (powsvc->callback) {
        	powsvc->callback(BAT_CHG_EVENT_EXIT_MINI_CHARGE, NULL);
        }
    }
    return;
}
#endif

static void service_resume(struct device *dev)
{
    if (!powsvc->inited) {
        LOG_INF("dev not init!");
        return;
    }

    if (powsvc->enabled) {
        LOG_INF("already enabled!");
        return;
    }

    if (powsvc->dc5v_current_state == DC5V_STATE_IN) {
        service_start_charge();
#ifdef CONFIG_MINI_CHARGER
        if (powsvc->bat_volt <= LOW_LEVEL && powsvc->charger) {
            LOG_INF("enter  minicharger...\n");
            powsvc->bat_lowpower = 1;
            battery_set_measure_interval(6);
            k_work_init_delayable(&powsvc->minicharger_timer, minicharger_handler);
            k_work_reschedule(&powsvc->minicharger_timer, K_MSEC(BAT_CHARGE_DRIVER_TIMER_MS));
            return;
        }
#endif
    }

    LOG_INF("start: voltage=%dmv; capacity=%d%%; dc5v:%s.", \
            powsvc->bat_volt, powsvc->bat_cap, get_dc5v_state_str(powsvc->dc5v_current_state));

    powsvc->enabled = 1;

    if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
        battery_set_measure_interval(60);
        /* check if battery is low power when DC5V not plug-in */
        service_check_voltage_low(powsvc->bat_volt);
    } else {
        battery_set_measure_interval(300);
        /* check if battery is exist when DC5V in */
        service_check_battery_exist(powsvc->bat_volt);
    }

    LOG_INF("enter normal power service...\n");
    k_work_init_delayable(&powsvc->timer, service_state_machine_handler);
    k_work_reschedule(&powsvc->timer, K_MSEC(BAT_CHARGE_DRIVER_TIMER_MS / 10));
}

static void service_suspend(struct device *dev)
{
    if (!powsvc->inited || !powsvc->enabled) {
        return;
    }

    k_work_cancel_delayable(&powsvc->timer);

    powsvc->enabled = 0;
}

static int service_get_property(struct device *dev,
                       enum power_supply_property psp,
                       union power_supply_propval *val)
{
    switch (psp) {
    case POWER_SUPPLY_PROP_STATUS:
    {
        if (!powsvc->bat_exist_state) {
            val->intval = POWER_SUPPLY_STATUS_BAT_NOTEXIST;
        } else if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
            val->intval = POWER_SUPPLY_STATUS_DISCHARGE;
        } else if ((powsvc->service_current_state >= SERVICE_STATE_PRECHARGE)
            && (powsvc->service_current_state <= SERVICE_STATE_CHARGE)) {
            val->intval = POWER_SUPPLY_STATUS_CHARGING;
        } else if (powsvc->service_current_state == SERVICE_STATE_FULL) {
            val->intval = POWER_SUPPLY_STATUS_FULL;
        } else if(battery_is_lowpower() == true) {
            val->intval = POWER_SUPPLY_STATUS_BAT_LOWPOWER;
        } else {
            val->intval = POWER_SUPPLY_STATUS_DISCHARGE;
        }
        return 0;
    }
    case POWER_SUPPLY_PROP_ONLINE:
        val->intval = 1;
        return 0;
    case POWER_SUPPLY_PROP_VOLTAGE_NOW:
        val->intval = get_bat_voltage_mv() * 1000;
        return 0;
    case POWER_SUPPLY_PROP_CAPACITY:
        val->intval = get_bat_percent();
        return 0;
    case POWER_SUPPLY_PROP_DC5V:
        val->intval = get_dc5v_state();
        return 0;
    case POWER_SUPPLY_PROP_CC_CURRENT:
        val->intval = get_charge_cc_current();
        return 0;
    default:
        return -EINVAL;
    }
}

static void service_set_property(struct device *dev,
                       enum power_supply_property psp,
                       union power_supply_propval *val)
{
    switch (psp) {
        case POWER_SUPPLY_SET_PROP_FEATURE:
            //powsvc->configs.cfg_features = val->intval;
            LOG_INF("set new power supply feature:0x%x", val->intval);
            break;

		case POWER_SUPPLY_SET_INIT_VOL:
            battery_set_init_volt((uint16_t)val->intval);
			LOG_INF("set bat int voltage: %dmv", (uint16_t)val->intval);
			break;

		case POWER_SUPPLY_SET_CC_CURRENT:
            set_charge_cc_current(val->intval);
			LOG_INF("set cc current: %dma", val->intval);
			break;

		case POWER_SUPPLY_OPEN_CHARGER:
            if (powsvc->bat_cap >= 90) {
                battery_set_measure_interval(60);
            } else {
                battery_set_measure_interval(300);
            }
            service_start_charge();
            LOG_INF("start charge using current %dma.", get_charge_cc_current());
			break;

		case POWER_SUPPLY_CLOSE_CHARGER:
            service_stop_charge();
            battery_set_measure_interval(60);
			break;

        default:
            LOG_ERR("invalid psp cmd:%d", psp);
    }
}

static void service_register_notify(struct device *dev, bat_charge_callback_t cb)
{
    int flag;

    LOG_DBG("callback %p", cb);

    flag = irq_lock();
    if ((powsvc->callback == NULL) && cb) {
        powsvc->callback = cb;
    } else {
        LOG_ERR("notify func already exist!\n");
    }
    irq_unlock(flag);
}

void battery_report(power_phy_event_t event, power_phy_event_para_t *para)
{
    uint16_t interval = 0;
    battery_get_measure_interval(&interval);

	if (!powsvc->battery) {
		return;
	}

    bat_charge_event_para_t bat_para = {0};

	//LOG_INF("event %d\n", event);
	switch (event) {
	case PHY_EVENT_BATTERY_START_MEASURE:
		LOG_INF("event: fuel_gauge start measure.");
        if (powsvc->dc5v_current_state == DC5V_STATE_IN) {
            powsvc->bat_is_measuring = 1;
            /* stop charge anyway, don't need callback */
            if (powsvc->charger_enabled) {
                power_phy_stop_charge(powsvc->charger);
            }
        }
		break;
	case PHY_EVENT_BATTERY_STOP_MEASURE:
		LOG_INF("event: fuel_gauge stop measure.");
        if (powsvc->dc5v_current_state == DC5V_STATE_IN) {
            powsvc->bat_is_measuring = 0;
            /* start charge anyway, don't need callback */
            if (powsvc->charger_enabled) {
                power_phy_start_charge(powsvc->charger);
            }
        }
		break;
	case PHY_EVENT_VOLTAGE_CHANGE:
        powsvc->bat_volt = para->voltage / 1000;

        bool volt_update = (powsvc->dc5v_current_state == DC5V_STATE_IN) ?
                          (powsvc->bat_volt > powsvc->bat_last_volt) :
                          (powsvc->bat_volt < powsvc->bat_last_volt);

        if (volt_update) {
            if (powsvc->callback) {
                bat_para.voltage_val = para->voltage;
                powsvc->callback(BAT_CHG_EVENT_VOLTAGE_CHANGE, &bat_para);
            }

            powsvc->bat_last_volt = powsvc->bat_volt;

            if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
                /* check if battery is low power when DC5V not plug-in */
                service_check_voltage_low(powsvc->bat_volt);
            }
        }
		break;
	case PHY_EVENT_CAP_CHANGE:
        powsvc->bat_cap = para->capacity;
        bool cap_update = (powsvc->dc5v_current_state == DC5V_STATE_IN) ?
                         (powsvc->bat_cap > powsvc->bat_last_cap) :
                         (powsvc->bat_cap < powsvc->bat_last_cap);

        if (cap_update) {
            if (powsvc->callback) {
                bat_para.cap = para->capacity;
                powsvc->callback(BAT_CHG_EVENT_CAP_CHANGE, &bat_para);
            }
            if (powsvc->dc5v_current_state == DC5V_STATE_IN) {
                if (powsvc->bat_cap >= 90) {
                    battery_set_measure_interval(60);
                }
            }

            LOG_INF("state:%d <%s>, dc5v:%d <%s>, volt: %dmv, percent %d%%, chg_en:%d",
                powsvc->service_current_state,
                get_bat_state_str(powsvc->service_current_state),
                powsvc->dc5v_current_state,
                get_dc5v_state_str(powsvc->dc5v_current_state),
                powsvc->bat_volt,
                powsvc->bat_cap,
                get_charge_state());

            powsvc->bat_last_cap = powsvc->bat_cap;

            if (interval == 1 && powsvc->backup_measure_interval != 0) {
                battery_set_measure_interval(powsvc->backup_measure_interval);
                powsvc->backup_measure_interval = 0;
            }
        }
		break;
	default:
		break;
	}
}

void charger_report(power_phy_event_t event, power_phy_event_para_t *para)
{
	if (!powsvc->charger) {
		return;
	}

	switch (event) {
	case PHY_EVENT_DC5V_IN:
		//LOG_INF("event: DC5V in.\n");
        powsvc->dc5v_current_state = DC5V_STATE_IN;
        /* delay 100ms to enable charger */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

        //clear bat low status
        powsvc->bat_volt_low	 = 0;
        powsvc->bat_volt_low_ex  = 0;
        powsvc->bat_volt_too_low = 0;

		break;
	case PHY_EVENT_DC5V_OUT:
		//LOG_INF("event: DC5V out.\n");
        powsvc->dc5v_current_state = DC5V_STATE_OUT;
        /* delay 100ms to disable charger */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

		break;
	default:
		break;
	}
	//power_phy_clear_irq_pending(powsvc->charger);
}

uint8_t power_service_get_vbus_input_stat(void)
{
    vbus_status_t status;
    soc_get_vbus_status(&status);
    if (status == VBUS_HIGH) {
        return DC5V_STATE_IN;
    }

    return DC5V_STATE_OUT;
}

#if defined(CONFIG_INPUT_DEV) && DT_NODE_EXISTS(VBUSDETNODE)
static void power_service_vbus_callback(struct device *dev, struct input_value *val)
{
    struct input_capabilities cap = {0};
    input_dev_get_capabilities(dev, &cap);

    //LOG_DBG("VBUS notify vbus state:%d", val->vbus.state);
    switch (val->vbus.state) {
    case 1:
        powsvc->dc5v_current_state = DC5V_STATE_IN;
        /* delay 100ms to notify dc5v in */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

        //clear bat low status
        powsvc->bat_volt_low	 = 0;
        powsvc->bat_volt_low_ex  = 0;
        powsvc->bat_volt_too_low = 0;

#if DT_NODE_HAS_PROP(POWERSERVICE, power_mode)
        if (cap.vbus.value == VBUS_CONN_DC5V) {
            vbat_get_voltage(&powsvc->vbat_volt);
            if (powsvc->vbat_volt >= VBAT_THRESHOLD) {
                if (strcmp(POWER_MODE, "dcdc") == 0) {
                    //LOG_INF("set vc18 and vd12 to dcdc.\n");
                    pmuvdd_set_dcdc_mode(pmvdd_dev, true);
                } else if (strcmp(POWER_MODE, "ldo") == 0) {
                    //LOG_INF("set vc18 and vd12 to ldo.\n");
                    pmuvdd_set_dcdc_mode(pmvdd_dev, false);
                }
            } else {
                //LOG_INF("set vc18 and vd12 to ldo.\n");
                pmuvdd_set_dcdc_mode(pmvdd_dev, false);
            }
        }
#endif

        break;
    case 0:
        powsvc->dc5v_current_state = DC5V_STATE_OUT;
        /* delay 100ms to notify dc5v out */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

#if DT_NODE_HAS_PROP(POWERSERVICE, power_mode)
        //LOG_INF("set vc18 and vd12 to dcdc.\n");
        if (cap.vbus.value == VBUS_CONN_DC5V) {
            pmuvdd_set_dcdc_mode(pmvdd_dev, true);
        }
#endif

        break;
    default:
        break;
    }

    battery_get_measure_interval(&powsvc->backup_measure_interval);
    //active imidiately report voltage and cap.
    battery_set_measure_interval(1);
}
#else
static void power_service_pmu_notify(void *cb_data, int state)
{
    //LOG_DBG("PMU notify state:%d", state);

    switch (state) {
    case PMU_NOTIFY_STATE_IN:
        powsvc->dc5v_current_state = DC5V_STATE_IN;
        /* delay 100ms to notify dc5v in */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

        //clear bat low status
        powsvc->bat_volt_low	 = 0;
        powsvc->bat_volt_low_ex  = 0;
        powsvc->bat_volt_too_low = 0;

        break;
    case PMU_NOTIFY_STATE_OUT:
        powsvc->dc5v_current_state = DC5V_STATE_OUT;
        /* delay 100ms to notify dc5v out */
        k_work_reschedule(&powsvc->charger_event, K_MSEC(100));

        break;
    default:
        break;
    }

    battery_get_measure_interval(&powsvc->backup_measure_interval);
    //active imidiately report voltage and cap.
    battery_set_measure_interval(1);
}
#endif

static int power_service_init(const struct device *dev)
{
    if (powsvc->inited) {
        LOG_INF("already inited");
        return 0;
    }

    powsvc->battery = DEVICE_DT_GET_OR_NULL(BATTERYNODE);
    if (!powsvc->battery) {
        LOG_ERR("bat gauge dev not found\n");
        return -ENODEV;
    }
#if DT_NODE_HAS_PROP(POWERSERVICE, power_mode)
    if (strcmp(POWER_MODE, "dcdc") != 0 && strcmp(POWER_MODE, "ldo") != 0) {
        return -EINVAL;
    }
    pmvdd_dev = device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));
    vbat_get_voltage(&powsvc->vbat_volt);
    //LOG_INF("vbat: %d mv", powsvc->vbat_volt);
    if ((!soc_pmu_get_dc5v_status()) || \
        (soc_pmu_get_dc5v_status() && (powsvc->vbat_volt >= VBAT_THRESHOLD) && (strcmp(POWER_MODE, "dcdc") == 0))) {
        LOG_INF("set vc18 and vd12 to dcdc.\n");
        pmuvdd_set_dcdc_mode(pmvdd_dev, true);
    } else if (soc_pmu_get_dc5v_status() && (powsvc->vbat_volt >= VBAT_THRESHOLD) && (strcmp(POWER_MODE, "ldo") == 0)) {
        LOG_INF("set vc18 and vd12 to ldo.\n");
        pmuvdd_set_dcdc_mode(pmvdd_dev, false);
    }

    //enable dc5v det interrupt.
    pmuvdd_set_dc5v_irq(pmvdd_dev, true);
#endif

    k_work_init_delayable(&powsvc->charger_event, charger_event_handler);
	powsvc->charger = DEVICE_DT_GET_OR_NULL(CHARGERNODE);
    if (!powsvc->charger) {
        LOG_ERR("ext charger dev not found\n");
        powsvc->dc5v_current_state = power_service_get_vbus_input_stat();
#if defined(CONFIG_INPUT_DEV) && DT_NODE_EXISTS(VBUSDETNODE)
        input_dev_register_notify((const struct device *)DEVICE_DT_GET(VBUSDETNODE), power_service_vbus_callback);
#else
        struct detect_param_t detect_param = {PMU_DETECT_DEV_DC5V, power_service_pmu_notify, (void *)dev};
        if (soc_pmu_register_notify(&detect_param)) {
            LOG_ERR("failed to register pmu notify");
            return -ENXIO;
        }
#endif
    }

    if (!powsvc->charger && !powsvc->battery) {
        return -ENODEV;
    }

	fuel_gauge_register_notify(powsvc->battery, battery_report);
#ifdef CONFIG_CHARGER_DETECT_DC5V_INPUT
	power_phy_register_notify(powsvc->charger, charger_report);
#endif

    powsvc->bat_exist_state = 1;
    powsvc->bat_last_volt = BAT_VOLTAGE_RESERVE;
    powsvc->bat_last_cap = BAT_CAP_RESERVE;
    powsvc->dc5v_last_state = DC5V_STATE_INVALID;
    powsvc->service_last_state = SERVICE_STATE_INIT;

    battery_get_voltage(&powsvc->bat_volt);
    battery_get_percent(&powsvc->bat_cap);
    battery_get_max_capacity(&powsvc->bat_max_volt);
    //LOG_INF("bat_volt=%dmv.", powsvc->bat_volt);
    if (powsvc->charger) {
        powsvc->dc5v_current_state = get_charger_info(PHY_PROP_DC5V);
        if (powsvc->dc5v_current_state == DC5V_STATE_OUT) {
            //retry and get dc5v status.
            powsvc->dc5v_current_state = power_service_get_vbus_input_stat();
        }
    }
    powsvc->service_current_state = SERVICE_STATE_INIT;

    if (powsvc->dc5v_current_state != DC5V_STATE_IN) {
        LOG_INF("power on, no dc5v!");
        if (powsvc->bat_volt < BOOT_LEVEL) {
            //power off
            LOG_INF("bat too low, poweroff: %d, %d", BOOT_LEVEL, powsvc->bat_volt);
            //sys_pm_poweroff need do devices power off, many device is not init now
            while(1) {
                sys_pm_poweroff();
            }
        }
    } else {
        LOG_INF("power on, with dc5v!");
        //set lowpower, enter mini charger process.
        if (powsvc->bat_volt <= LOW_LEVEL) {
            powsvc->bat_lowpower = 1;
        }
    }

    powsvc->inited = 1;

    return 0;
}

static const struct power_supply_driver_api power_service_api = {
    .get_property = service_get_property,
    .set_property = service_set_property,
    .register_notify = service_register_notify,
    .enable = service_resume,
    .disable = service_suspend,
};

DEVICE_DT_DEFINE(POWERSERVICE, &power_service_init, NULL,
		    NULL, NULL, POST_KERNEL,
		    CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &power_service_api);
#endif
