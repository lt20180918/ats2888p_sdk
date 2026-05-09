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
#include <soc.h>

#include "charger.h"
#include "soc_pmu.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(charger_drv, CONFIG_LOG_DEFAULT_LEVEL);

#define I2C0NODE  DT_NODELABEL(i2c0)
#define I2C1NODE  DT_NODELABEL(i2c1)
#define I2C2NODE  DT_NODELABEL(i2c2)
#define I2C3NODE  DT_NODELABEL(i2c3)
#define I2C4NODE  DT_NODELABEL(i2c4)
#define I2C5NODE  DT_NODELABEL(i2c5)

charger_phy_t charger_phy;

#if DT_NODE_HAS_STATUS(CHARGER, okay)
int stop_charge(const struct device *dev)
{
    return ext_charger_disable();
}

int start_charge(const struct device *dev)
{
    return ext_charger_enable();
}

void clear_irq_pending(const struct device *dev)
{
    charger_phy_t *charger = &charger_phy;

    if (charger->irq_pending_bitmap) {
        ext_charger_clear_irq_pending(charger->irq_pending_bitmap);
        charger->irq_pending_bitmap = 0;
    }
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
        val->intval = ext_charger_check_enable();
        return 0;
    case PHY_PROP_CHARGE_CC_CURRENT:
        val->intval = charge_get_cc_current_level(ext_charger_get_cc_current());
        return 0;
    case PHY_PROP_CHARGE_STOP_CURRENT:
        val->intval = (int)(charge_get_cc_current_level(ext_charger_get_cc_current()) * \
                charge_get_stop_current_percent(charger->configs.cfg_charge.Charge_Stop_Current) / 100);
        return 0;
    case PHY_PROP_ERR_STATUS:
        val->intval = ext_charger_get_errno();
        return 0;
    case PHY_PROP_NORMAL_STATUS1:
        val->intval = ext_charger_dump_info1();
        //LOG_INF("Therm:%d, Pre-ch:%d, CC:%d, CV:%d", 
        //	(val->intval&0x80)>>7,
        //	(val->intval&0x40)>>6,
        //	(val->intval&0x20)>>5,
        //	(val->intval&0x10)>>4);
        //LOG_INF("Finish:%d, VLIM:%d, ILIM:%d, PPMG:%d", 
        //    (val->intval&0x08)>>3,
        //    (val->intval&0x04)>>2,
        //    (val->intval&0x02)>>1,
        //    (val->intval&0x01)>>0);
        return 0;
    case PHY_PROP_NORMAL_STATUS2:
        val->intval = ext_charger_dump_info2();
        //LOG_INF("PG:%d, OV:%d, CHRG:%d, IC_OT:%d", 
        //	(val->intval&0x80)>>7,
        //	(val->intval&0x40)>>6,
        //	(val->intval&0x20)>>5,
        //	(val->intval&0x10)>>4);
        //LOG_INF("BATOT:%d, BATUT:%d, SAFT_EXP:%d, PRET_EXP:%d", 
        //    (val->intval&0x08)>>3,
        //    (val->intval&0x04)>>2,
        //    (val->intval&0x02)>>1,
        //    (val->intval&0x01)>>0);
        return 0;
    case PHY_PROP_CHARGER_NAME:
        val->strval = "CW6305";
        return 0;
    default:
        return -EINVAL;
    }
}

static void charger_set_property(const struct device *dev,
                       enum power_phy_property psp,
                       union power_phy_propval *val)
{
    charger_phy_t *charger = &charger_phy;

    switch (psp) {
        case PHY_PROP_FEATURE:
            charger->configs.cfg_features = val->intval;
            LOG_INF("set new power supply feature:0x%x", val->intval);
            break;
        case PHY_PROP_CHARGE_CC_CURRENT:
            ext_charger_set_cc_current(charge_get_cc_current_ma(val->intval));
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

static int charger_init(const struct device *dev)
{
    charger_phy_t *charger = &charger_phy;

    charger->dev = (struct device *)dev;

    int i2c_bus = PROP(i2c_bus);
    switch (i2c_bus) {
    case 0:
        #if DT_NODE_HAS_STATUS(I2C0NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C0NODE);
        #else
        LOG_ERR("can not access i2c0 dev\n");
        #endif
        break;
    case 1:
        #if DT_NODE_HAS_STATUS(I2C1NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C1NODE);
        #else
        LOG_ERR("can not access i2c1 dev\n");
        #endif
        break;
    case 2:
        #if DT_NODE_HAS_STATUS(I2C2NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C2NODE);
        #else
        LOG_ERR("can not access i2c2 dev\n");
        #endif
        break;
    case 3:
        #if DT_NODE_HAS_STATUS(I2C3NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C3NODE);
        #else
        LOG_ERR("can not access i2c3 dev\n");
        #endif
        break;
    case 4:
        #if DT_NODE_HAS_STATUS(I2C4NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C4NODE);
        #else
        LOG_ERR("can not access i2c4 dev\n");
        #endif
        break;
    case 5:
        #if DT_NODE_HAS_STATUS(I2C5NODE, okay)
        charger->i2c_dev = (struct device *)DEVICE_DT_GET_OR_NULL(I2C5NODE);
        #else
        LOG_ERR("can not access i2c5 dev\n");
        #endif
        break;
    default:
        break;
    }

    if (!charger->i2c_dev) {
        LOG_ERR("can not access EXT charger i2c device\n");
        return -ENODEV;
    }
    charger->i2c_addr = DT_PROP_OR(CHARGER, i2c_addr, 0xb);

    charger->dc5v_current_state = DC5V_OUT;
    if (ext_charger_get_config(charger->dev)) {
        return -EINVAL;
    }
    /* init the extern charger regs, detect dc5v in vbus init, charger is not start here! */
    if (ext_charger_init()) {
        return -EIO;
    }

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
};

DEVICE_DT_DEFINE(CHARGER, &charger_init, NULL,
		    NULL, &charger_cdata, POST_KERNEL,
		    CONFIG_CHARGER_INIT_PRIORITY, &charger_driver_api);
#endif
