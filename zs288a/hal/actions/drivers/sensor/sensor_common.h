/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 *
 * @brief Private common APIs for the Sensor drivers.
 */

#ifndef HAL_ACTIONS_DRIVERS_SENSOR_COMMON_H_
#define HAL_ACTIONS_DRIVERS_SENSOR_COMMON_H_

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <assert.h>
#include <drivers/input/sensor_drv.h>
#include <zephyr/pm/device.h>

#ifdef __cplusplus
extern "C"
{
#endif

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/****************************************************************************
 * Public Types
 ****************************************************************************/

/**
 * @brief Common sensor driver data structure.
 */
struct sensor_drv_common {
	struct gpio_callback int_gpio_cb;
	input_notify_t notify_cb;
	int8_t enable_cnt;
};

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/**
 * @brief Common implementation for sensor driver API enable().
 *
 * @param dev Pointer to the device structure for the driver instance.
 */
void sensor_drv_enable(const struct device *dev);

/**
 * @brief Common implementation for sensor driver API disable().
 *
 * @param dev Pointer to the device structure for the driver instance.
 */
void sensor_drv_disable(const struct device *dev);

/**
 * @brief Get sendor enable count.
 *
 * @param dev Pointer to the device structure for the driver instance.
 *
 * @retval enable count.
 */
static inline int sensor_drv_get_enable_cnt(const struct device *dev)
{
	const struct sensor_drv_common *data = dev->data;
	return data->enable_cnt;
}

/**
 * @brief Common implementation for sensor driver API register_notify().
 *
 * @param dev Pointer to the device structure for the driver instance.
 * @param notify Callback function to be called when a sensor event occurs.
 */
void sensor_drv_register_notify(const struct device *dev, input_notify_t notify);

/**
 * @brief Common implementation for sensor driver API unregister_notify().
 *
 * @param dev Pointer to the device structure for the driver instance.
 * @param notify Callback function to be called when a sensor event occurs.
 */
void sensor_drv_unregister_notify(const struct device *dev, input_notify_t notify);

/**
 * @brief Get sendor notify callback.
 *
 * @param dev Pointer to the device structure for the driver instance.
 *
 * @retval notify callback.
 */
static inline input_notify_t sensor_drv_get_notify_cb(const struct device *dev)
{
	const struct sensor_drv_common *data = dev->data;
	return data->notify_cb;
}

/**
 * @brief Common implementation for sensor I2C async dummy callback.
 *
 * @param cb_data Pointer to the callback data.
 * @param msgs Pointer to the structure containing the I2C messages.
 * @param num_msgs Number of I2C messages.
 * @param is_err Error flag indicating if an error occurred.
 *
 * @return 0 on success, or a negative error code on failure.
 */
int sensor_i2c_async_dummy_cb(void *cb_data, struct i2c_msg *msgs,
		uint8_t num_msgs, bool is_err);

/****************************************************************************
 * Inline Functions
 ****************************************************************************/

#ifdef __cplusplus
}
#endif
#endif /* HAL_ACTIONS_DRIVERS_SENSOR_COMMON_H_ */
