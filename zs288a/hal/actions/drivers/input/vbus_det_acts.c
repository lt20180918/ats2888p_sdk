/*
 * Copyright (c) 2024 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief VBUS driver for Actions SoC
 */

/*****************************************************************************
* Included header files
*****************************************************************************/
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/irq.h>
#include <zephyr/drivers/gpio.h>
#include <drivers/input/input_dev.h>
#include <drivers/pmu.h>
#include <soc.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(vbus_det, LOG_LEVEL_INF);

#define VBUSDETNODE      DT_NODELABEL(vbus)

#if DT_NODE_EXISTS(VBUSDETNODE)

struct vbus_det_data {
	const struct device *dev;
	input_notify_t notify;
	struct gpio_callback vbus_det_irq_cb;
	struct k_work_delayable check_vbus_work;
	uint8_t	waitto_check_flag;
};

struct vbus_det_config {
	struct gpio_dt_spec vbus_gpio_int;
};

#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
static void check_vbus_work_handle(struct k_work *work)
{
	struct vbus_det_data *det_data =
	             CONTAINER_OF((struct k_work_delayable *)work,
	             struct vbus_det_data,
	             check_vbus_work);
	const struct device *dev = det_data->dev;
	const struct vbus_det_config *det_cfg = dev->config;
	struct input_value val = {0};
	int flag, check_again = 0;
	int vbus_value;

	flag = irq_lock();
	det_data->waitto_check_flag = 0;
	irq_unlock(flag);

	vbus_value = gpio_pin_get_dt(&det_cfg->vbus_gpio_int);
	val.vbus.state = vbus_value;
	LOG_INF("vbus value = %d", val.vbus.state);

	if (det_data->notify != NULL) {
		det_data->notify((struct device *)dev, &val);
	}

	flag = irq_lock();
	if (det_data->waitto_check_flag) {
		check_again = 1;
	}
	irq_unlock(flag);

	if (check_again) {
		k_work_reschedule(&det_data->check_vbus_work, K_MSEC(10));
	}
}

static void _vbus_det_irq_callback(const struct device *port,
                                        struct gpio_callback *cb,
                                        gpio_port_pins_t pins)
{
	struct vbus_det_data *det_data =
		CONTAINER_OF(cb, struct vbus_det_data, vbus_det_irq_cb);

	LOG_DBG("vbus gpio callback");
	det_data->waitto_check_flag = 1;
	k_work_reschedule(&det_data->check_vbus_work, K_MSEC(10));
}
#else
static void vbus_det_dev_inquiry(const struct device *dev, struct input_value *val);

static void check_vbus_work_handle(struct k_work *work)
{
	struct vbus_det_data *det_data =
	             CONTAINER_OF((struct k_work_delayable *)work,
	             struct vbus_det_data,
	             check_vbus_work);
	const struct device *dev = det_data->dev;
	struct input_value val = {0};

	vbus_det_dev_inquiry(dev, &val);

	LOG_DBG("vbus work callback, state=%d\n", val.vbus.state);
	if (det_data->notify != NULL) {
		det_data->notify((struct device *)dev, &val);
	}
}

static void _vbus_det_irq_callback(void *cb_data, int state)
{
	const struct device *dev = (const struct device *)cb_data;
	struct vbus_det_data *det_data = dev->data;

	LOG_DBG("vbus pmu callback, state=%d\n", state);

	k_work_reschedule(&det_data->check_vbus_work, K_NO_WAIT);
}
#endif

#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
static void _gpio_det_irq_set_enabled(const struct device *dev, bool enabled)
{
	const struct vbus_det_config *det_cfg = dev->config;
	unsigned key = irq_lock();

	if (enabled) {
		gpio_pin_interrupt_configure(det_cfg->vbus_gpio_int.port, det_cfg->vbus_gpio_int.pin, GPIO_INT_EDGE_BOTH);
	} else {
		gpio_pin_interrupt_configure(det_cfg->vbus_gpio_int.port, det_cfg->vbus_gpio_int.pin, GPIO_INT_DISABLE);
	}
	irq_unlock(key);
	return;
}
#endif

/*****************************************************************************
* device API implemention
*****************************************************************************/

static void vbus_det_dev_enable(const struct device *dev)
{
#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
	_gpio_det_irq_set_enabled(dev, true);
#endif
}

static void vbus_det_dev_disable(const struct device *dev)
{
#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
	_gpio_det_irq_set_enabled(dev, false);
#endif
}

static void vbus_det_dev_inquiry(const struct device *dev, struct input_value *val)
{
#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
	const struct vbus_det_config *det_cfg = dev->config;
	val->vbus.state = gpio_pin_get_dt(&det_cfg->vbus_gpio_int);
#else
	const struct device *pmvdd_dev = device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));
	val->vbus.state = pmuvdd_get_dc5v_status(pmvdd_dev);
#endif
	LOG_DBG("vbus_det_dev_inquiry: 0x%x\n", val->vbus.state);
}

static void vbus_det_dev_register_notify(const struct device *dev, input_notify_t notify)
{
	struct vbus_det_data *det_data = dev->data;
	det_data->notify = notify;
}

static void vbus_det_dev_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct vbus_det_data *det_data = dev->data;
	det_data->notify = NULL;
}

static void vbus_det_dev_get_capabilities(const struct device *dev, struct input_capabilities *capabilities)
{
	if (DT_NODE_HAS_STATUS(VBUSDETNODE, okay)
		&& DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)) {
		capabilities->vbus.value = VBUS_CONN_GPIO;
	} else {
		capabilities->vbus.value = VBUS_CONN_DC5V;
	}
}

static int vbus_det_dev_init(const struct device *dev)
{
#if DT_NODE_EXISTS(VBUSDETNODE)
	struct vbus_det_data *det_data = dev->data;

#if DT_NODE_HAS_STATUS(VBUSDETNODE, okay) && DT_NODE_HAS_PROP(VBUSDETNODE, vbus_det_gpios)
	const struct vbus_det_config *det_cfg = dev->config;
	int err;
	if (det_cfg->vbus_gpio_int.port != NULL)
	{
		if(!gpio_is_ready_dt(&det_cfg->vbus_gpio_int))
		{
			LOG_ERR("can not access vbus gpio port %s\n", det_cfg->vbus_gpio_int.port->name);
			return -ENODEV;
		}
		err = gpio_pin_configure_dt(&det_cfg->vbus_gpio_int, GPIO_INPUT);
		err = err || gpio_pin_interrupt_configure_dt(&det_cfg->vbus_gpio_int, GPIO_INT_EDGE_BOTH);
		if(err != 0)
		{
		 	LOG_ERR("Couldn't configure int_cfg pin; (%d)", err);
		 	return err;
		}

		gpio_init_callback(&det_data->vbus_det_irq_cb, _vbus_det_irq_callback, BIT(det_cfg->vbus_gpio_int.pin));
		err = gpio_add_callback(det_cfg->vbus_gpio_int.port, &det_data->vbus_det_irq_cb);
		if(err != 0){
			LOG_ERR("vbus gpio add callback failed\n");
			return err;
		}
	} else {
		return -EIO;
	}
	k_work_init_delayable(&det_data->check_vbus_work, check_vbus_work_handle);
	k_work_reschedule(&det_data->check_vbus_work, K_MSEC(100));
#else
	/* register PMU DC5V_IN as vbus det */
	struct detect_param_t detect_param = {PMU_DETECT_DEV_DC5V, _vbus_det_irq_callback, (void *)dev};
	if (soc_pmu_register_notify(&detect_param)) {
		LOG_ERR("failed to register pmu notify");
		return -ENXIO;
	}
	k_work_init_delayable(&det_data->check_vbus_work, check_vbus_work_handle);
#endif

	det_data->dev = dev;

	LOG_INF("vbus det dev init ok\n");
#endif

	return 0;
}

static struct vbus_det_data vbus_det_data;

static const struct vbus_det_config vbus_det_config = {
	.vbus_gpio_int = GPIO_DT_SPEC_GET_OR(VBUSDETNODE, vbus_det_gpios, 0),
};

static const struct input_dev_driver_api vbus_det_driver_api = {
	.enable = vbus_det_dev_enable,
	.disable = vbus_det_dev_disable,
	.inquiry = vbus_det_dev_inquiry,
	.register_notify = vbus_det_dev_register_notify,
	.unregister_notify = vbus_det_dev_unregister_notify,
	.get_capabilities = vbus_det_dev_get_capabilities,
};

DEVICE_DT_DEFINE(VBUSDETNODE, vbus_det_dev_init,
	 NULL, &vbus_det_data, &vbus_det_config, POST_KERNEL,
	 50, &vbus_det_driver_api);
#endif