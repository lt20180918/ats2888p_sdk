/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file power supply device driver interface
 */

#ifndef __INCLUDE_POWER_PHY_H__
#define __INCLUDE_POWER_PHY_H__

#include <stdint.h>
#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

/** power physical property enum */
enum power_phy_property {
	/** get power supply status */
	PHY_PROP_STATUS = 0,
	/** get current dc5v plug in or out status */
	PHY_PROP_DC5V,
	/** get charger enable or not */
	PHY_PROP_CHARGE,
	/** get charger cc current */
	PHY_PROP_CHARGE_CC_CURRENT,
	/** get charger auto stop current */
	PHY_PROP_CHARGE_STOP_CURRENT,
	/** get current dc5v voltage */
	PHY_PROP_ERR_STATUS,
	/** get charger normal status1 */
	PHY_PROP_NORMAL_STATUS1,
	/** get charger normal status2 */
	PHY_PROP_NORMAL_STATUS2,
	/** get charger name */
	PHY_PROP_CHARGER_NAME,

	/** set power supply feature */
	PHY_PROP_FEATURE,
	/** set system consume current */
	PHY_CONSUME_MA,
};

/** battery charge event enum */
typedef enum
{
	/** dc5v plug in event */
	PHY_EVENT_DC5V_IN = 1,
	/** dc5v plug out event */
	PHY_EVENT_DC5V_OUT,
	/** charger other event */
	PHY_EVENT_OTHERS,

	/** battery voltage changed */
	PHY_EVENT_VOLTAGE_CHANGE,
	/** battery capacity changed */
	PHY_EVENT_CAP_CHANGE,		

	/** battery start measure */
	PHY_EVENT_BATTERY_START_MEASURE,		
	/** battery stop measure */
	PHY_EVENT_BATTERY_STOP_MEASURE,		
} power_phy_event_t;

/** battery event param */
typedef union {
		uint32_t voltage;    /**< Battery voltage value*/  
		uint32_t capacity;            /**< Battery capacity percent*/
} power_phy_event_para_t;

typedef void (*power_phy_callback_t)(power_phy_event_t event, power_phy_event_para_t *para);

/** power supply property value */
union power_phy_propval {
	/** property value */
	int intval;
	/** property string */
	const char *strval;
};

/** power slave driver api */
struct power_phy_driver_api {
	/**< get property from power supply driver */
	int (*get_property)(const struct device *dev, enum power_phy_property psp,
				union power_phy_propval *val);
	/**< set property to power supply driver */
	void (*set_property)(const struct device *dev, enum power_phy_property psp,
				union power_phy_propval *val);
	/**< register notify callback to power supply driver */
	void (*register_notify)(const struct device *dev, power_phy_callback_t cb);
	/**< start charge */
	int (*start_charge)(const struct device *dev);
	/**< stop charge */
	int (*stop_charge)(const struct device *dev);
	/**< clear charger irq_pending */
    void (*clear_irq_pending)(const struct device *dev);
};

/**
 * @brief get property from power phy driver
 *
 * This routine calls to get information from power phy driver
 *
 * @param dev pointer to the power phy device.
 * @param psp the property need to get from driver
 * @param val pointer to the inf getting from driver
 *
 * @return 0 : succsess.  others: fail
 */

static inline int power_phy_get_property(const struct device *dev, enum power_phy_property psp,
				union power_phy_propval *val)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return -ENODEV;
	}

	api = dev->api;
	if (api->get_property == NULL) {
		return -ENOSYS;
	}

	return api->get_property(dev, psp, val);
}

/**
 * @brief set property to power phy driver
 *
 * This routine calls to set property to power phy driver
 *
 * @param dev pointer to the power phy device.
 * @param psp the property need to set
 * @param val pointer to the property value which need to set
 * 
 */

static inline void power_phy_set_property(const struct device *dev, enum power_phy_property psp,
				union power_phy_propval *val)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return;
	}

	api = dev->api;
	if (api->set_property == NULL) {
		return;
	}
	api->set_property(dev, psp, val);
}

/**
 * @brief register notify callback to power phy driver
 *
 * This routine calls to set callback to driver
 *
 * @param dev pointer to the power phy device.
 * @param cb  pointer to power_phy_callback_t callback function.
 */

static inline void power_phy_register_notify(const struct device *dev, power_phy_callback_t cb)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return;
	}

	api = dev->api;
	if (api->register_notify == NULL) {
		return;
	}
	api->register_notify(dev, cb);
}

/**
 * @brief power phy start charge
 *
 * This routine calls to start charge.
 *
 * @param dev pointer to the charger device.
 */

static inline int power_phy_start_charge(const struct device *dev)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return -ENODEV;
	}

	api = dev->api;
	if (api->start_charge == NULL) {
		return -ENOSYS;
	}
	return api->start_charge(dev);
}

/**
 * @brief power phy stop charge
 *
 * This routine calls to stop charge.
 *
 * @param dev pointer to the charger device.
 *
 */

static inline int power_phy_stop_charge(const struct device *dev)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return -ENODEV;
	}

	api = dev->api;
	if (api->stop_charge == NULL) {
		return -ENOSYS;
	}
	return api->stop_charge(dev);
}

/**
 * @brief power phy irq pending.
 *
 * This routine calls to clear charger irq pending.
 *
 * @param dev pointer to the charger device.
 *
 */

static inline void power_phy_clear_irq_pending(const struct device *dev)
{
	const struct power_phy_driver_api *api;

	if (dev == NULL) {
		return;
	}

	api = dev->api;
	if (api->clear_irq_pending == NULL) {
		return;
	}
	api->clear_irq_pending(dev);
}

/**
 * @} end defgroup power_phy_apis
 */

#ifdef __cplusplus
}
#endif

#endif  /* __INCLUDE_POWER_PHY_H__ */
