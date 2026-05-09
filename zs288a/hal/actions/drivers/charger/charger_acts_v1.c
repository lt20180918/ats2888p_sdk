/*
 * Copyright (c) 2021  Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions SoC battery and charger driver
 */

#include <stdlib.h>
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/input/input_dev.h>
#include <soc.h>

#include "charger.h"
#include "soc_pmu.h"

#include <zephyr/pm/device.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(charger_drv, CONFIG_LOG_DEFAULT_LEVEL);

#define VBUSDETNODE      DT_NODELABEL(vbus)

charger_phy_t charger_phy;

static u32_t irq_timer;

#define IRQ_DEBOUNCE_TIME 50

#define default_gpio_mode (0x0)
#define isr_gpio_mode (GPIO_PULL_UP | GPIO_INPUT)
#define charge_enable_gpio_mode (GPIO_PULL_DOWN | GPIO_OUTPUT)

typedef enum {
    CHARGE_STATE_INVALID   = 0xff,
    CHARGE_STATE_DISCHARGE = 0,
    CHARGE_STATE_CHARGING  = 1,
} charge_state_t;

#if DT_NODE_HAS_STATUS(CHARGER, okay)
int stop_charge(const struct device *dev)
{
    charger_phy_t *charger = &charger_phy;
    const struct charger_gpio_config *cfg = dev->config;
    int err;

    // Set the GPIO pin to high to stop charging
    err = gpio_pin_set_dt(&cfg->enable_cfg, 1);
    if (err < 0) {
        LOG_ERR("Failed to set GPIO high for stop charge; (%d)", err);
        return err;
    }

    if (charger->charge_current_state == CHARGE_STATE_CHARGING) {
        charger->charge_current_state = CHARGE_STATE_DISCHARGE;
    }
    LOG_INF("Charging stopped.");
    return 0;
}

int start_charge(const struct device *dev)
{
    charger_phy_t *charger = &charger_phy;
    const struct charger_gpio_config *cfg = dev->config;
    int err;

    // Set the GPIO pin to low to start charging
    err = gpio_pin_set_dt(&cfg->enable_cfg, 0);
    if (err < 0) {
        LOG_ERR("Failed to set GPIO low for start charge; (%d)", err);
        return err;
    }

    if (charger->charge_current_state == CHARGE_STATE_DISCHARGE) {
        charger->charge_current_state = CHARGE_STATE_CHARGING;
    }
    LOG_INF("Charging started.");
    return 0;
}

void clear_irq_pending(const struct device *dev)
{
    //TODO
}

uint8_t get_external_dc5v_state(void)
{
    charger_phy_t *charger = &charger_phy;
    return charger->dc5v_current_state;
}

static int charger_get_property(const struct device *dev,
                       enum power_phy_property psp,
                       union power_phy_propval *val)
{
    charger_phy_t *charger = &charger_phy;

    switch (psp) {
    case PHY_PROP_DC5V:
        val->intval = get_external_dc5v_state();
        return 0;
    case PHY_PROP_CHARGE:
        val->intval = charger->charge_current_state;
        return 0;
    case PHY_PROP_CHARGE_CC_CURRENT:
        val->intval = 1500;
        return 0;
    case PHY_PROP_CHARGE_STOP_CURRENT:
        val->intval = 0;
        return 0;
    case PHY_PROP_ERR_STATUS:
        val->intval = 0;
        return 0;
    case PHY_PROP_NORMAL_STATUS1:
        val->intval = 0;
        return 0;
    case PHY_PROP_NORMAL_STATUS2:
        val->intval = 0;
        return 0;
    case PHY_PROP_CHARGER_NAME:
        val->strval = "XA5919B";
        return 0;
    default:
        return -EINVAL;
    }
}

static void charger_set_property(const struct device *dev,
                       enum power_phy_property psp,
                       union power_phy_propval *val)
{
    //charger_phy_t *charger = &charger_phy;

    switch (psp) {
        case PHY_PROP_FEATURE:
            break;
        case PHY_PROP_CHARGE_CC_CURRENT:
            break;

        default:
            LOG_ERR("invalid psp cmd:%d", psp);
    }
}

static void charger_register_notify(const struct device *dev, power_phy_callback_t cb)
{
    int flag;
    charger_phy_t *charger = &charger_phy;

    flag = irq_lock();
    if ((charger->callback == NULL) && cb) {
        charger->callback = cb;
    } else {
        LOG_ERR("notify func already exist!\n");
    }
    irq_unlock(flag);
}

static void charger_irq_callback(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
    charger_phy_t *charger = &charger_phy;
    const struct device *dev = charger->dev;
    const struct charger_gpio_config *cfg = dev->config;

    static int last_pin_state = -1;
    static int state_sequence = 0;

    if (irq_timer == 0) {
        irq_timer = k_cycle_get_32();
    } else {
        if (k_cyc_to_ms_floor32(k_cycle_get_32() - irq_timer) < IRQ_DEBOUNCE_TIME) {
            // 50ms debounce time.
            return;
        } else {
            irq_timer = 0;
        }
    }

    // Check the GPIO pin state to determine charging status
    int pin_state = gpio_pin_get_dt(&cfg->isr_cfg);
    if (pin_state < 0) {
        LOG_ERR("Failed to read GPIO pin state; (%d)", pin_state);
        return;
    }

    if (last_pin_state != pin_state) {
        if (pin_state == 0 && last_pin_state == 1) {
            if (state_sequence == 1) {
                state_sequence = 2;
            } else if (state_sequence == 3) {
                //LOG_ERR("Detected abnormal state: high-low-high-low");
                charger->charge_current_state = CHARGE_STATE_INVALID;
                state_sequence = 0;
            } else {
                state_sequence = 0;
            }
        } else if (pin_state == 1 && last_pin_state == 0) {
            if (state_sequence == 0) {
                state_sequence = 1;
            } else if (state_sequence == 2) {
                //LOG_ERR("Detected abnormal state: low-high-low-high");
                charger->charge_current_state = CHARGE_STATE_INVALID;
                state_sequence = 0;
            } else if (state_sequence == 0) {
                state_sequence = 3;
            } else {
                state_sequence = 0;
            }
        }
        last_pin_state = pin_state;
    }

    if (pin_state) {
        // GPIO high, charging
        //LOG_INF("Charging in progress.");
        if (charger->dc5v_current_state) {
            charger->charge_current_state = CHARGE_STATE_CHARGING;
        } else {
            charger->charge_current_state = CHARGE_STATE_DISCHARGE;
        }
    } else {
        // GPIO low, stop charging
        //LOG_INF("Charging stopped.");
        charger->charge_current_state = CHARGE_STATE_DISCHARGE;
    }

    return;
}

static void charger_gpio_config(void)
{
    charger_phy_t *charger = &charger_phy;
    const struct device *dev = charger->dev;
    const struct charger_gpio_config *cfg = dev->config;
    int err;

    if (cfg->isr_cfg.port != NULL) {
        if (!gpio_is_ready_dt(&cfg->isr_cfg)) {
            LOG_ERR("can't access gpio port %s \n", cfg->isr_cfg.port->name);
            return;
        }
        err = gpio_pin_configure_dt(&cfg->isr_cfg, isr_gpio_mode);
        if (err < 0) {
            LOG_ERR("Couldn't configure isr_cfg pin; (%d)", err);
            return;
        }
    }

    if (cfg->enable_cfg.port != NULL) {
        if (!gpio_is_ready_dt(&cfg->enable_cfg)) {
            LOG_ERR("can't access gpio port %s \n", cfg->enable_cfg.port->name);
            return;
        }
        err = gpio_pin_configure_dt(&cfg->enable_cfg, charge_enable_gpio_mode);
        if (err < 0) {
            LOG_ERR("Couldn't configure enable_cfg pin; (%d)", err);
            return;
        }
    }

    gpio_pin_interrupt_configure_dt(&cfg->isr_cfg, GPIO_INT_EDGE_BOTH);
    gpio_init_callback(&charger->ext_charger_gpio_cb, charger_irq_callback, BIT(cfg->isr_cfg.pin));
    gpio_add_callback(cfg->isr_cfg.port, &charger->ext_charger_gpio_cb);
    irq_timer = 0;
}

static void charger_gpio_disconfig(void)
{
    charger_phy_t *charger = &charger_phy;
    const struct device *dev = charger->dev;
    const struct charger_gpio_config *cfg = dev->config;
    const struct gpio_dt_spec *spec;
    int err;

    if (cfg->isr_cfg.port != NULL) {
        spec = &cfg->isr_cfg;
        gpio_pin_interrupt_configure_dt(&cfg->isr_cfg, GPIO_INT_DISABLE);
        err = gpio_pin_configure(spec->port, spec->pin, default_gpio_mode);
        if (err < 0) {
            LOG_ERR("Couldn't configure isr_cfg pin; (%d)", err);
            return;
        }
    }

    if (cfg->enable_cfg.port != NULL) {
        spec = &cfg->enable_cfg;
        err = gpio_pin_configure(spec->port, spec->pin, default_gpio_mode);
        if (err < 0) {
            LOG_ERR("Couldn't configure enable_cfg pin; (%d)", err);
            return;
        }
    }
}


uint8_t charger_get_dc5v_input_stat(void)
{
#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
    vbus_status_t status = VBUS_LOW;
    soc_get_vbus_status(&status);
    if (status == VBUS_HIGH) {
        return DC5V_IN;
    }
#else
    if (soc_pmu_get_dc5v_status()) {
        return DC5V_IN;
    }
#endif
    return DC5V_OUT;
}

#ifdef CONFIG_PM_DEVICE
int charger_pm_control(const struct device *device, enum pm_device_action action)
{
	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
        charger_gpio_config();
		break;
	case PM_DEVICE_ACTION_SUSPEND:
        charger_gpio_disconfig();
		break;
	default:
		return -EINVAL;
	}
	return 0;
}
#else
#define charger_pm_control 	NULL
#endif


#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
static void charger_vbus_callback(struct device *dev, struct input_value *val)
{
    //LOG_DBG("VBUS notify vbus state:%d", val->vbus.state);
    charger_phy_t *charger = &charger_phy;
    const struct device *charger_dev = charger->dev;
    const struct charger_gpio_config *cfg = charger_dev->config;
    int pin_state = gpio_pin_get_dt(&cfg->isr_cfg);

    switch (val->vbus.state) {
    case 1:
        charger->dc5v_current_state = DC5V_IN;
        LOG_INF("irq: dc5v_in!");
        if (charger->callback)
            charger->callback(PHY_EVENT_DC5V_IN, NULL);
        break;
    case 0:
        charger->dc5v_current_state = DC5V_OUT;
        LOG_INF("irq: dc5v_out!");
        if (charger->callback)
            charger->callback(PHY_EVENT_DC5V_OUT, NULL);
        break;
    default:
        break;
    }

    if (charger->dc5v_current_state && pin_state) {
        charger->charge_current_state = CHARGE_STATE_CHARGING;
    } else {
        charger->charge_current_state = CHARGE_STATE_DISCHARGE;
    }
}
#else
static void charger_pmu_notify(void *cb_data, int state)
{
    //LOG_DBG("PMU notify state:%d", state);
    charger_phy_t *charger = &charger_phy;
    const struct device *charger_dev = charger->dev;
    const struct charger_gpio_config *cfg = charger_dev->config;
    int pin_state = gpio_pin_get_dt(&cfg->isr_cfg);

    switch (state) {
    case PMU_NOTIFY_STATE_IN:
        charger->dc5v_current_state = DC5V_IN;
        LOG_INF("irq: dc5v_in!");
        if (charger->callback)
            charger->callback(PHY_EVENT_DC5V_IN, NULL);
        break;
    case PMU_NOTIFY_STATE_OUT:
        charger->dc5v_current_state = DC5V_OUT;
        LOG_INF("irq: dc5v_in!");
        if (charger->callback)
            charger->callback(PHY_EVENT_DC5V_OUT, NULL);
        break;
    default:
        break;
    }

    if (charger->dc5v_current_state && pin_state) {
        charger->charge_current_state = CHARGE_STATE_CHARGING;
    } else {
        charger->charge_current_state = CHARGE_STATE_DISCHARGE;
    }
}
#endif

static int charger_init(const struct device *dev)
{
    charger_phy_t *charger = &charger_phy;
    charger->dev = (struct device *)dev;

    charger_gpio_config();
    charger->dc5v_current_state = DC5V_OUT;
    charger->charge_current_state = CHARGE_STATE_DISCHARGE;

    charger->dc5v_current_state = charger_get_dc5v_input_stat();
#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
    input_dev_register_notify((const struct device *)DEVICE_DT_GET(VBUSDETNODE), charger_vbus_callback);
#else
    struct detect_param_t detect_param = {PMU_DETECT_DEV_DC5V, charger_pmu_notify, (void *)dev};
    soc_pmu_register_notify(&detect_param);
#endif
    return 0;
}

static const struct power_phy_driver_api charger_driver_api = {
    .get_property = charger_get_property,
    .set_property = charger_set_property,
    .register_notify = charger_register_notify,
    .start_charge = start_charge,
    .stop_charge = stop_charge,
    .clear_irq_pending = clear_irq_pending,
};

static const struct charger_gpio_config charger_cdata = {
    .isr_cfg = GPIO_DT_SPEC_GET_OR(CHARGER, isr_gpios, 0),
    .enable_cfg = GPIO_DT_SPEC_GET_OR(CHARGER, charge_enable_gpios, 0),
};

PM_DEVICE_DT_DEFINE(CHARGER, charger_pm_control);
DEVICE_DT_DEFINE(CHARGER, &charger_init, PM_DEVICE_DT_GET(CHARGER),
		    NULL, &charger_cdata, POST_KERNEL,
		    CONFIG_CHARGER_INIT_PRIORITY, &charger_driver_api);
#endif
