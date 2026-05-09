/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <zephyr/logging/log.h>
#include <zephyr/sys/byteorder.h>
#include "sensor_common.h"
#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
#  include "i2c_gpio.h"
#endif

LOG_MODULE_REGISTER(sensor_common, LOG_LEVEL_INF);

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define SENSOR_I2C_RETRY_CNT   10
#define SENSOR_I2C_RETRY_DELAY 2

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static inline bool _sensor_bus_is_ready_dt(const struct sensor_dt_spec *spec)
{
	return device_is_ready(spec->bus);
}

static inline bool _sensor_i2c_gpio_ready_dt(const struct sensor_dt_spec *spec)
{
#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	if (gpio_is_ready_dt(&spec->i2c_scl_gpio) && gpio_is_ready_dt(&spec->i2c_sda_gpio)) {
		return true;
	}
#endif

	return false;
}

static inline void _sensor_i2c_retry_delay(void)
{
#if SENSOR_I2C_RETRY_DELAY > 0
	if (soc_in_sleep_mode()) {
		soc_udelay(SENSOR_I2C_RETRY_DELAY * 1000);
	} else {
		k_msleep(SENSOR_I2C_RETRY_DELAY);
	}
#endif
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int sensor_io_init_dt(const struct sensor_dt_spec *spec,
		struct gpio_callback *int_gpio_cb, gpio_callback_handler_t handler)
{
	if (!_sensor_bus_is_ready_dt(spec) && !_sensor_i2c_gpio_ready_dt(spec)) {
		LOG_ERR("Bus not ready");
		return -ENODEV;
	}

#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	if (_sensor_i2c_gpio_ready_dt(spec)) {
		i2c_gpio_init(&spec->i2c_scl_gpio, &spec->i2c_sda_gpio);
	}
#endif

	if (spec->int_gpio.port) {
		if (!gpio_is_ready_dt(&spec->int_gpio)) {
			LOG_ERR("Interrupt GPIO device not ready");
			return -ENODEV;
		}

		gpio_pin_configure_dt(&spec->int_gpio, GPIO_INPUT);
		gpio_init_callback(int_gpio_cb, handler, BIT(spec->int_gpio.pin));
	}

	if (spec->power_gpio.port) {
		if (!gpio_is_ready_dt(&spec->power_gpio)) {
			LOG_ERR("Power GPIO device not ready");
			return -ENODEV;
		}

		gpio_pin_configure_dt(&spec->power_gpio, GPIO_OUTPUT_INACTIVE);
	}

	if (spec->reset_gpio.port) {
		if (!gpio_is_ready_dt(&spec->reset_gpio)) {
			LOG_ERR("Reset GPIO device not ready");
			return -ENODEV;
		}

		gpio_pin_configure_dt(&spec->reset_gpio, GPIO_OUTPUT_ACTIVE);
	}

	return 0;
}

int sensor_io_sleep_dt(const struct sensor_dt_spec *spec)
{
	if (gpio_is_ready_dt(&spec->int_gpio)) {
		gpio_pin_configure(spec->int_gpio.port, spec->int_gpio.pin, GPIO_DISCONNECTED);
	}

	if (gpio_is_ready_dt(&spec->power_gpio)) {
		gpio_pin_configure(spec->power_gpio.port, spec->power_gpio.pin, GPIO_DISCONNECTED);
	}

	if (gpio_is_ready_dt(&spec->reset_gpio)) {
		gpio_pin_configure(spec->reset_gpio.port, spec->reset_gpio.pin, GPIO_DISCONNECTED);
	}

#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	if (gpio_is_ready_dt(&spec->i2c_scl_gpio)) {
		gpio_pin_configure(spec->i2c_scl_gpio.port, spec->i2c_scl_gpio.pin, GPIO_DISCONNECTED);
	}

	if (gpio_is_ready_dt(&spec->i2c_sda_gpio)) {
		gpio_pin_configure(spec->i2c_sda_gpio.port, spec->i2c_sda_gpio.pin, GPIO_DISCONNECTED);
	}
#endif /* CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR */

	return 0;
}

void sensor_set_power_dt(const struct sensor_dt_spec *spec, bool is_on)
{
	bool share_int_reset_pin = (spec->reset_gpio.port &&
			spec->int_gpio.port == spec->reset_gpio.port &&
			spec->int_gpio.pin == spec->reset_gpio.pin);

	if (share_int_reset_pin)
		gpio_pin_configure_dt(&spec->reset_gpio, GPIO_OUTPUT_ACTIVE);

	if (is_on) {
		if (spec->power_gpio.port)
			gpio_pin_set_dt(&spec->power_gpio, 1);

		if (spec->reset_gpio.port) {
			if (!share_int_reset_pin)
				gpio_pin_set_dt(&spec->reset_gpio, 1);

			if (spec->tw_reset > 0)
				k_msleep(spec->tw_reset);

			gpio_pin_set_dt(&spec->reset_gpio, 0);

			if (spec->tc_reset > 0)
				k_msleep(spec->tc_reset); /* wait fw */
		}

		if (share_int_reset_pin)
			gpio_pin_configure_dt(&spec->int_gpio, GPIO_INPUT);
	} else {
		if (spec->power_gpio.port)
			gpio_pin_set_dt(&spec->power_gpio, 0);

		if (spec->reset_gpio.port && !share_int_reset_pin)
			gpio_pin_set_dt(&spec->reset_gpio, 1);
	}
}

void sensor_set_irq_dt(const struct sensor_dt_spec *spec, struct gpio_callback *int_gpio_cb, bool enabled)
{
	if (!gpio_is_ready_dt(&spec->int_gpio))
		return;

	if (enabled) {
		gpio_pin_interrupt_configure_dt(&spec->int_gpio, spec->int_flag);
		gpio_add_callback_dt(&spec->int_gpio, int_gpio_cb);
	} else {
		gpio_remove_callback_dt(&spec->int_gpio, int_gpio_cb);
		gpio_pin_interrupt_configure_dt(&spec->int_gpio, GPIO_INT_DISABLE);
	}
}

/****************************************************************************
 * IO Functions
 ****************************************************************************/

int sensor_i2c_read_dt(const struct sensor_dt_spec *spec, uint16_t reg,
		uint8_t reglen, void *buf, uint16_t num_bytes)
{
	int retrycnt = SENSOR_I2C_RETRY_CNT;
	int ret = -1;

	reg = sys_cpu_to_le16(reg);

#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	if (_sensor_i2c_gpio_ready_dt(spec)) {
		if (spec->i2c_read_restart) {
			for (; retrycnt > 0; retrycnt--) {
				ret = i2c_gpio_write_read(spec->addr, &reg, reglen, buf, num_bytes);
				if (ret) {
					_sensor_i2c_retry_delay();
				} else {
					break;
				}
			}
		} else {
			for (; retrycnt > 0; retrycnt--) {
				ret = i2c_gpio_write(spec->addr, &reg, reglen);
				if (ret) {
					_sensor_i2c_retry_delay();
					continue;
				}

				ret = i2c_gpio_read(spec->addr, buf, num_bytes);
				if (ret) {
					_sensor_i2c_retry_delay();
				} else {
					break;
				}
			}
		}

		return ret;
	}
#endif /* CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR */

	if (spec->i2c_read_restart) {
		for (; retrycnt > 0; retrycnt--) {
			ret = i2c_write_read(spec->bus, spec->addr, &reg, reglen, buf, num_bytes);
			if (ret) {
				_sensor_i2c_retry_delay();
			} else {
				break;
			}
		}
	} else {
		for (; retrycnt > 0; retrycnt--) {
			ret = i2c_write(spec->bus, (uint8_t *)&reg, reglen, spec->addr);
			if (ret) {
				_sensor_i2c_retry_delay();
				continue;
			}

			ret = i2c_read(spec->bus, buf, num_bytes, spec->addr);
			if (ret) {
				_sensor_i2c_retry_delay();
			} else {
				break;
			}
		}
	}

	if (ret) {
		LOG_ERR("i2c rd reg %04x, len %u (err=%d)", reg, num_bytes, ret);
	}

	return ret;
}

int sensor_i2c_write_dt(const struct sensor_dt_spec *spec, uint16_t reg,
		uint8_t reglen, const void *buf, uint16_t num_bytes)
{
	int retrycnt = SENSOR_I2C_RETRY_CNT;
	int ret = 0;

#ifdef CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR
	if (_sensor_i2c_gpio_ready_dt(spec)) {
		const void *bufs[2];
		uint32_t size[2];
		int idx = (reglen > 0) ? 0 : 1;

		if (reglen > 0) {
			reg = sys_cpu_to_le16(reg);
			bufs[0] = (uint8_t *)&reg;
			size[0] = reglen;
		}

		bufs[1] = buf;
		size[1] = num_bytes;

		for (; retrycnt > 0; retrycnt--) {
			ret = i2c_gpio_write2(spec->addr, &bufs[idx], &size[idx], 2 - idx);
			if (ret) {
				_sensor_i2c_retry_delay();
			} else {
				break;
			}
		}

		return ret;
	}
#endif /* CONFIG_SENSOR_DRV_I2C_GPIO_SIMULATOR */

	struct i2c_msg msg[2];
	int idx = (reglen > 0) ? 0 : 1;

	if (reglen > 0) {
		reg = sys_cpu_to_le16(reg);
		msg[0].buf = (uint8_t *)&reg;
		msg[0].len = reglen;
		msg[0].flags = I2C_MSG_WRITE;
	}

	msg[1].buf = (uint8_t *)buf;
	msg[1].len = num_bytes;
	msg[1].flags = I2C_MSG_WRITE | I2C_MSG_STOP;

	for (; retrycnt > 0; retrycnt--) {
		ret = i2c_transfer(spec->bus, &msg[idx], 2 - idx, spec->addr);
		if (ret) {
			_sensor_i2c_retry_delay();
		} else {
			break;
		}
	}

	if (ret) {
		LOG_ERR("i2c wr reg %04x, len %u (err=%d)", reg, num_bytes, ret);
	}

	return ret;
}

/****************************************************************************
 * Common Functions
 ****************************************************************************/

void sensor_drv_enable(const struct device *dev)
{
	struct sensor_drv_common *data = dev->data;
	unsigned key = irq_lock();

	if (data->enable_cnt++ == 0) {
		sensor_set_irq_dt(dev->config, &data->int_gpio_cb, true);
	}

	irq_unlock(key);

	LOG_INF("sensor %s enabled %d", dev->name, data->enable_cnt);
}

void sensor_drv_disable(const struct device *dev)
{
	struct sensor_drv_common *data = dev->data;
	unsigned key = irq_lock();

	if (--data->enable_cnt == 0) {
		sensor_set_irq_dt(dev->config, &data->int_gpio_cb, false);
	}

	irq_unlock(key);

	LOG_INF("sensor %s disabled %d", dev->name, data->enable_cnt);
}

void sensor_drv_register_notify(const struct device *dev, input_notify_t notify)
{
	struct sensor_drv_common *data = dev->data;
	data->notify_cb = notify;
}

void sensor_drv_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct sensor_drv_common *data = dev->data;
	data->notify_cb = NULL;
}

int sensor_i2c_async_dummy_cb(void *cb_data, struct i2c_msg *msgs,
		uint8_t num_msgs, bool is_err)
{
	if (is_err) {
		LOG_ERR("i2c async rw failed (data=%p)\n", cb_data);
	}

	return 0;
}

/****************************************************************************
 * Sensor work queue
 ****************************************************************************/

#ifdef CONFIG_SENSOR_DRV_WORKQUEUE
static K_KERNEL_STACK_DEFINE(sensor_work_q_stack,
			CONFIG_SENSOR_DRV_WORKQUEUE_STACK_SIZE);

struct k_work_q sensor_work_q;

static int sensor_work_q_init(void)
{
	struct k_work_queue_config cfg = {
		.name = "sensor_workq",
	};

	k_work_queue_start(&sensor_work_q, sensor_work_q_stack,
			K_KERNEL_STACK_SIZEOF(sensor_work_q_stack),
			CONFIG_SENSOR_DRV_WORKQUEUE_PRIORITY, &cfg);
	return 0;
}

SYS_INIT(sensor_work_q_init, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);

#endif /* CONFIG_SENSOR_DRV_WORKQUEUE */
