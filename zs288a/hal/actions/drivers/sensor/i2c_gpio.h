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

#ifndef HAL_ACTIONS_DRIVERS_SENSOR_I2C_GPIO_H_
#define HAL_ACTIONS_DRIVERS_SENSOR_I2C_GPIO_H_

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <zephyr/drivers/gpio.h>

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

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/**
 * @brief I2C GPIO driver initialization.
 *
 * @param scl_gpio SCL GPIO specification from devicetree.
 * @param sda_gpio SDA GPIO specification from devicetree.
 *
 * @return 0 if successful, otherwise a negative error code.
 *
 * @note This function should be called before any other I2C GPIO driver APIs.
 *
 */
int i2c_gpio_init(const struct gpio_dt_spec *scl_gpio, const struct gpio_dt_spec *sda_gpio);

/**
 * @brief I2C read using GPIO simulating.
 *
 * @param addr Address to the target I2C device for writing.
 * @param buf Memory pool that stores the retrieved data.
 * @param num_bytes Number of bytes to read.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int i2c_gpio_read(uint8_t addr, void *buf, uint32_t num_bytes);

/**
 * @brief I2C read using GPIO simulating.
 *
 * @param addr Address of the I2C device
 * @param write_buf Pointer to the data to be written
 * @param num_write Number of bytes to write
 * @param read_buf Pointer to storage for read data
 * @param num_read Number of bytes to read
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int i2c_gpio_write_read(uint8_t addr, const void *write_buf, size_t num_write,
				void *read_buf, size_t num_read);

/**
 * @brief I2C write using GPIO simulating without stop bit.
 *
 * @param addr Address to the target I2C device for writing.
 * @param buf Memory pool array from which the data is transferred.
 * @param buf_size Number of bytes of each pool to write.
 * @param num_bufs  Number of memory pool
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int i2c_gpio_write2(uint8_t addr, const void * const buf[], uint32_t buf_size[], uint32_t num_bufs);

/**
 * @brief I2C write using GPIO simulating.
 *
 * @param addr Address to the target I2C device for writing.
 * @param buf Memory pool from which the data is transferred.
 * @param num_bytes Number of bytes to write.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
static inline int i2c_gpio_write(uint8_t addr, const void *buf, uint32_t num_bytes)
{
	return i2c_gpio_write2(addr, (const void **)&buf, &num_bytes, 1);
}

/****************************************************************************
 * Inline Functions
 ****************************************************************************/

#ifdef __cplusplus
}
#endif
#endif /* HAL_ACTIONS_DRIVERS_SENSOR_I2C_GPIO_H_ */
