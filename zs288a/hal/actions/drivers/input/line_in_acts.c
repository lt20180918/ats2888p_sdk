/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief line in driver for Actions SoC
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
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(linein, LOG_LEVEL_INF);

#define LINEINNODE  DT_NODELABEL(linein)
#define PROP(prop)  DT_PROP(LINEINNODE, prop)
#define POLL_INTERVAL_MS   PROP(poll_interval)
#define DET_STATUS_SWITCH   PROP(det_switch)

#define LINE_IN_INQUIRY_ENABLE

#if DT_NODE_HAS_STATUS(LINEINNODE, okay)

typedef enum {
  LINEIN_DET_STATUS_ON = 0,
  LINEIN_DET_STATUS_OFF = 1,
  LINEIN_DET_STATUS_NONE = 2,
} linein_det_status_t;

struct linein_data {
  input_notify_t notify;
  const struct device *int_gpio;
  struct gpio_callback int_gpio_cb;
  struct k_work_delayable timer;
  uint32_t poll_interval_ms;
  linein_det_status_t status;
};

struct linein_config {
  struct gpio_dt_spec int_cfg;
  struct gpio_dt_spec ctl_cfg;
};

struct device *linein_dev_g;
/*****************************************************************************
* interrupt callback
*****************************************************************************/
static void _linein_irq_callback(struct k_work *work)
{
  struct device *dev = linein_dev_g;
  const struct linein_config *lineincfg = dev->config;
  struct linein_data *linein = dev->data;
  struct input_value val = {0};
  int status = 0;
  status = gpio_pin_get_dt(&lineincfg->int_cfg);

  if(status == 0)
    linein->status = LINEIN_DET_STATUS_OFF;
  else
    linein->status = LINEIN_DET_STATUS_ON;
  if(DET_STATUS_SWITCH == 1)
  {
    if(status == 0)
      linein->status = LINEIN_DET_STATUS_ON;
    else
      linein->status = LINEIN_DET_STATUS_OFF;
  }
  val.linein.state = linein->status;
  if (linein->notify != NULL) {
    linein->notify(dev, &val);
  }
  LOG_DBG("line in status:%d\n", val.linein.state);
  #ifdef LINE_IN_INQUIRY_ENABLE
     k_work_reschedule(&linein->timer, K_MSEC(linein->poll_interval_ms));
  #endif
  return;
}

static void _linein_irq_set_enabled(const struct device *dev, bool enabled)
{
  const struct linein_config *linincfg = dev->config;
  unsigned key = irq_lock();

  if (enabled) {

      gpio_pin_interrupt_configure(linincfg->int_cfg.port,
          linincfg->int_cfg.pin, GPIO_INT_EDGE_TO_ACTIVE);
  } else {
      gpio_pin_interrupt_configure(linincfg->int_cfg.port,
          linincfg->int_cfg.pin, GPIO_INT_DISABLE);
  }
  irq_unlock(key);
  return;
}

/*****************************************************************************
* device API implemention
*****************************************************************************/

static void _linein_dev_enable(const struct device *dev)
{
  _linein_irq_set_enabled(dev, true);
}

static void _linein_dev_disable(const struct device *dev)
{
  _linein_irq_set_enabled(dev, false);
}

static void _linein_dev_inquiry(const struct device *dev, struct input_value *val)
{
  struct linein_data *linein = dev->data;
  val->linein.state = linein->status;
  LOG_DBG("linein_dev_inquiry:%d\n", linein->status);
}

static void _linein_dev_register_notify(const struct device *dev, input_notify_t notify)
{
  struct linein_data *linein = dev->data;
  linein->notify = notify;
}

static void _linein_dev_unregister_notify(const struct device *dev, input_notify_t notify)
{
  struct linein_data *linein = dev->data;
  linein->notify = NULL;
}

static int _linein_dev_init(const struct device *dev)
{
  const struct linein_config *linincfg = dev->config;
  struct linein_data *linein = dev->data;
  int err;
  linein_dev_g = (struct device *)dev;
  if (linincfg->int_cfg.port != NULL){
    if (!gpio_is_ready_dt(&linincfg->int_cfg )) {
      LOG_ERR("can not access gpio port %s\n", linincfg->int_cfg.port->name);
      return -ENODEV;
    }
    err = gpio_pin_configure_dt(&linincfg->int_cfg, GPIO_INPUT);
    if (err < 0) {
      LOG_ERR("Couldn't configure int_cfg pin; (%d)", err);
      return err;
    }
  }

  LOG_INF("name:%s,pin:%d\n",linincfg->int_cfg.port->name,linincfg->int_cfg.pin);
  gpio_pin_interrupt_configure_dt(&linincfg->int_cfg, GPIO_INT_EDGE_BOTH);
  #ifdef LINE_IN_INQUIRY_ENABLE
    linein->poll_interval_ms  = POLL_INTERVAL_MS;
    k_work_init_delayable(&linein->timer, _linein_irq_callback);
    k_work_reschedule(&linein->timer, K_MSEC(linein->poll_interval_ms));
  #else
  gpio_init_callback(&linein->int_gpio_cb, _linein_irq_callback, BIT(linincfg->int_cfg.pin));
  err = gpio_add_callback(linincfg->int_cfg.port, &linein->int_gpio_cb);
  if(err  < 0){
    LOG_ERR("gpio add callback failed\n");
    return err;
  }
  _linein_irq_set_enabled(dev, true);
  #endif
  LOG_INF("linein_dev_init==ok\n");
  return 0;
}

static struct linein_data linein_data;

static const struct linein_config linein_config = {
  .int_cfg =  GPIO_DT_SPEC_GET_OR(LINEINNODE, det_gpios, 0),
};

static const struct input_dev_driver_api linein_driver_api = {
  .enable = _linein_dev_enable,
  .disable = _linein_dev_disable,
  .inquiry = _linein_dev_inquiry,
  .register_notify = _linein_dev_register_notify,
  .unregister_notify = _linein_dev_unregister_notify,
};

DEVICE_DT_DEFINE(LINEINNODE, _linein_dev_init,
      NULL, &linein_data, &linein_config, POST_KERNEL,
      60, &linein_driver_api);
#endif
