/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 *
 * @brief Public APIs for the Sensor drivers.
 */

#ifndef ACTIONS_INCLUDE_DRIVERS_INPUT_SENSOR_DRV_H_
#define ACTIONS_INCLUDE_DRIVERS_INPUT_SENSOR_DRV_H_

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <stdint.h>
#include <zephyr/drivers/gpio.h>
#include <drivers/i2c.h>
#include <drivers/input/input_dev.h>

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
 * @brief Container for sensor pin information specified in devicetree
 */
struct sensor_dt_spec {
	struct gpio_dt_spec int_gpio;
	struct gpio_dt_spec power_gpio;
	struct gpio_dt_spec reset_gpio;

	gpio_flags_t int_flag; /* Interrupt flags */

	uint8_t tw_reset; /* Reset pulse width in milliseconds */
	uint8_t tc_reset; /* Reset complete time in milliseconds */

	//struct i2c_dt_spec i2c;
	const struct device * bus;
	uint8_t addr;
	/* require restart bit during I2C read between slave address and the following data. */
	uint8_t i2c_read_restart;

#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	struct gpio_dt_spec i2c_scl_gpio;
	struct gpio_dt_spec i2c_sda_gpio;
#endif
};

/**
 * @brief Sensor GPIO (absolute) raw pin number
 *
 * @param node_id devicetree node identifier
 * @param prop GPIO property name
 * @param default_value Default value if property is not defined
 * @return pin number
 */
#define SENSOR_DT_GPIO_RAW_PIN_OR(node_id, prop, default_value) \
		COND_CODE_1(DT_NODE_HAS_PROP(node_id, prop), \
			(DT_PROP(DT_GPIO_CTLR_BY_IDX(node_id, prop, 0), group) * 32 + \
				DT_GPIO_PIN_BY_IDX(node_id, prop, 0)), \
			(default_value))

/**
 * @brief Static initializer for a @p sensor_dt_spec
 *
 * This returns a static initializer for a @p sensor_dt_spec structure given a
 * devicetree node identifier.
 *
 * @param node_id devicetree node identifier
 * @return static initializer for a struct sensor_dt_spec for the property
 */
#define SENSOR_DT_SPEC_GET(node_id) \
	{ \
		.int_gpio = GPIO_DT_SPEC_GET_OR(node_id, int_gpios, {}), \
		.power_gpio = GPIO_DT_SPEC_GET_OR(node_id, power_gpios, {}), \
		.reset_gpio = GPIO_DT_SPEC_GET_OR(node_id, reset_gpios, {}), \
		\
		.int_flag = GPIO_INT_EDGE_TO_ACTIVE, \
		\
		.tw_reset = DT_PROP_OR(node_id, reset_pulse_width, 0), \
		.tc_reset = DT_PROP_OR(node_id, reset_complete_time, 0), \
		\
		.bus = DEVICE_DT_GET_OR_NULL(DT_PHANDLE(node_id, bus)), \
		.addr = DT_PROP_OR(node_id, addr, 0), \
		.i2c_read_restart = DT_PROP_OR(node_id, i2c_read_restart, 0), \
		\
		IF_ENABLED(CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR, \
			(.i2c_scl_gpio = GPIO_DT_SPEC_GET_BY_IDX_OR(node_id, i2c_gpios, 0, {}), \
			 .i2c_sda_gpio = GPIO_DT_SPEC_GET_BY_IDX_OR(node_id, i2c_gpios, 1, {}),)) \
		\
	}

/**
 * @brief Static initializer for a @p sensor_dt_spec
 *
 * This returns a static initializer for a @p sensor_dt_spec structure given a
 * devicetree node identifier.
 *
 * @param node_id devicetree node identifier
 * @param int_flags Interrupt flags
 * @return static initializer for a struct sensor_dt_spec for the property
 */
#define SENSOR_DT_SPEC_GET_INTF(node_id, int_flags) \
	{ \
		.int_gpio = GPIO_DT_SPEC_GET_OR(node_id, int_gpios, {}), \
		.power_gpio = GPIO_DT_SPEC_GET_OR(node_id, power_gpios, {}), \
		.reset_gpio = GPIO_DT_SPEC_GET_OR(node_id, reset_gpios, {}), \
		\
		.int_flag = int_flags, \
		\
		.tw_reset = DT_PROP_OR(node_id, reset_pulse_width, 0), \
		.tc_reset = DT_PROP_OR(node_id, reset_complete_time, 0), \
		\
		.bus = DEVICE_DT_GET_OR_NULL(DT_PHANDLE(node_id, bus)), \
		.addr = DT_PROP_OR(node_id, addr, 0), \
		.i2c_read_restart = DT_PROP_OR(node_id, i2c_read_restart, 0), \
		\
		IF_ENABLED(CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR, \
			(.i2c_scl_gpio = GPIO_DT_SPEC_GET_BY_IDX_OR(node_id, i2c_gpios, 0, {}), \
			 .i2c_sda_gpio = GPIO_DT_SPEC_GET_BY_IDX_OR(node_id, i2c_gpios, 1, {}),)) \
		\
	}

/****************************************************************************
 * Public Function Prototypes
 ****************************************************************************/

/**
 * @brief Sensor IO initialization.
 *
 * @param spec Sensor specification from devicetree.
 * @param int_gpio_cb Pointer to the interrupt GPIO callback to be initialized.
 * @param handler Pointer to the interrupt handler.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int sensor_io_init_dt(const struct sensor_dt_spec *spec,
		struct gpio_callback *int_gpio_cb, gpio_callback_handler_t handler);

/**
 * @brief Sensor IO set sleep (Hi-Z) state.
 *
 * To recovery from sleep, sensor_io_init_dt() is required to be called again.
 *
 * @param spec Sensor specification from devicetree.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int sensor_io_sleep_dt(const struct sensor_dt_spec *spec);

/**
 * @brief Sensor power control.
 *
 * @param spec Sensor specification from devicetree.
 * @param is_on Power state to set.
 *
 * @return N/A
 */
void sensor_set_power_dt(const struct sensor_dt_spec *spec, bool is_on);

/**
 * @brief Sensor reset control.
 *
 * @param spec Sensor specification from devicetree.
 * @param int_gpio_cb Pointer to the interrupt GPIO callback.
 * @param enabled IRQ state to set.
 *
 * @return N/A
 */
void sensor_set_irq_dt(const struct sensor_dt_spec *spec,
		struct gpio_callback *int_gpio_cb, bool enabled);

/**
 * @brief Sensor I2C read.
 *
 * @param spec Sensor specification from devicetree.
 * @param reg Address of the internal register being updated.
 * @param reglen Address length of the internal register.
 * @param buf Memory pool that stores the retrieved data.
 * @param num_bytes Number of bytes to read.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int sensor_i2c_read_dt(const struct sensor_dt_spec *spec, uint16_t reg,
		uint8_t reglen, void *buf, uint16_t num_bytes);

/**
 * @brief Sensor I2C write.
 *
 * @param spec Sensor specification from devicetree.
 * @param reg Address of the internal register being updated.
 * @param reglen Address length of the internal register.
 * @param data Memory pool from which the data is transferred.
 * @param num_bytes Number of bytes to write.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
int sensor_i2c_write_dt(const struct sensor_dt_spec *spec, uint16_t reg,
		   uint8_t reglen, const void *buf, uint16_t num_bytes);

/****************************************************************************
 * Inline Functions
 ****************************************************************************/

/**
 * @brief Get the work queue for the sensor driver.
 *
 * @return Pointer to the work queue.
 */
static inline struct k_work_q * sensor_work_q_get(void)
{
#ifdef CONFIG_SENSOR_DRV_WORKQUEUE
	extern struct k_work_q sensor_work_q;
	return &sensor_work_q;
#else
	return &k_sys_work_q;
#endif
}

/**
 * @brief Sensor I2C asynchronous read.
 *
 * @param spec Sensor specification from devicetree.
 * @param buf Memory pool that stores the retrieved data.
 * @param num_bytes Number of bytes to read.
 * @param async_cb Callback func when read completed or failed.
 * @param cb_data Callaback data of the async_cb.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
static inline int sensor_i2c_read_async_dt(const struct sensor_dt_spec *spec,
		void *buf, uint16_t num_bytes, i2c_async_func_t async_cb, void *cb_data)
{
	return i2c_read_async(spec->bus, buf, num_bytes, spec->addr, async_cb, cb_data);
}

/**
 * @brief Sensor I2C asynchronous write.
 *
 * @param spec Sensor specification from devicetree.
 * @param buf Memory pool from which the data is transferred.
 * @param num_bytes Number of bytes to write.
 * @param async_cb Callback func when read completed or failed.
 * @param cb_data Callaback data of the async_cb.
 *
 * @return 0 if successful, otherwise a negative error code.
 */
static inline int sensor_i2c_write_async_dt(const struct sensor_dt_spec *spec,
		const void *buf, uint32_t num_bytes, i2c_async_func_t async_cb, void *cb_data)
{
	return i2c_write_async(spec->bus, buf, num_bytes, spec->addr, async_cb, cb_data);
}

static inline int sensor_i2c_reg8_read_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, void *data, uint16_t datalen)
{
	return sensor_i2c_read_dt(spec, reg, 1, data, datalen);
}

static inline int sensor_i2c_reg8_read_byte_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, uint8_t *value)
{
	return sensor_i2c_reg8_read_dt(spec, reg, value, 1);
}

static inline int sensor_i2c_reg8_write_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, const void *data, uint16_t datalen)
{
	return sensor_i2c_write_dt(spec, reg, 1, data, datalen);
}

static inline int sensor_i2c_reg8_write_empty_dt(const struct sensor_dt_spec *spec,
		uint8_t reg)
{
	return sensor_i2c_reg8_write_dt(spec, reg, NULL, 0);
}

static inline int sensor_i2c_reg8_write_byte_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, uint8_t value)
{
	return sensor_i2c_reg8_write_dt(spec, reg, &value, 1);
}

static inline int sensor_i2c_reg8_update_byte_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, uint8_t mask, uint8_t value)
{
	uint8_t old_value, new_value;
	int rc;

	rc = sensor_i2c_reg8_read_byte_dt(spec, reg, &old_value);
	if (rc != 0) {
		return rc;
	}

	new_value = (old_value & ~mask) | (value & mask);
	if (new_value == old_value) {
		return 0;
	}

	return sensor_i2c_reg8_write_byte_dt(spec, reg, new_value);
}

static inline int sensor_i2c_reg16_read_dt(const struct sensor_dt_spec *spec,
		uint16_t reg, void *data, uint16_t datalen)
{
	return sensor_i2c_read_dt(spec, reg, 2, data, datalen);
}

static inline int sensor_i2c_reg16_read_byte_dt(const struct sensor_dt_spec *spec,
		uint8_t reg, uint8_t *value)
{
	return sensor_i2c_reg16_read_dt(spec, reg, value, 1);
}

static inline int sensor_i2c_reg16_write_dt(const struct sensor_dt_spec *spec,
		uint16_t reg, const void *data, uint16_t datalen)
{
	return sensor_i2c_write_dt(spec, reg, 2, data, datalen);
}

static inline int sensor_i2c_reg16_write_empty_dt(const struct sensor_dt_spec *spec,
		uint16_t reg)
{
	return sensor_i2c_reg16_write_dt(spec, reg, NULL, 0);
}

static inline int sensor_i2c_reg16_write_byte_dt(const struct sensor_dt_spec *spec,
		uint16_t reg, uint8_t value)
{
	return sensor_i2c_reg16_write_dt(spec, reg, &value, 1);
}

static inline int sensor_i2c_reg16_update_byte_dt(const struct sensor_dt_spec *spec,
		uint16_t reg, uint8_t mask, uint8_t value)
{
	uint8_t old_value, new_value;
	int rc;

	rc = sensor_i2c_reg16_read_byte_dt(spec, reg, &old_value);
	if (rc != 0) {
		return rc;
	}

	new_value = (old_value & ~mask) | (value & mask);
	if (new_value == old_value) {
		return 0;
	}

	return sensor_i2c_reg16_write_byte_dt(spec, reg, new_value);
}

#ifdef __cplusplus
}
#endif
#endif /* ACTIONS_INCLUDE_DRIVERS_INPUT_SENSOR_DRV_H_ */
