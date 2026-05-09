/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief GPIO Keyboard driver for Actions SoC
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/irq.h>
#include <drivers/input/input_dev.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_utils.h>
#include <drivers/dev_acts.h>
#include <soc.h>
#include <soc_gpio.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(gpiokey, CONFIG_SYS_LOG_INPUT_DEV_LEVEL);

#define PROP(prop)	DT_PROP(GPIOKEYNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(GPIOKEYNODE, prop)

/* The time interval in millisecond to polling read the gpio key. */
#define POLL_INTERVAL_MS      PROP(poll_interval)

/* The stable counter of sample filter. */
#define FILTER_CNT            PROP(filter_dep)

#define KEYMAPSIZE            PROP(keymapsize)
#define KEYCODE_ARRAY         PROP(keycode_array)
#define PINNUM_ARRAY          PROP(pinnum_array)


/* The total time in millisecond to polling read the gpio key. */
#define CONFIG_GPIOKEY_POLL_TOTAL_MS              (1000)

/* The voltage level when gpio key is pressed */
#define CONFIG_GPIOKEY_PRESSED_VOLTAGE_LEVEL           (0)

/* The key code of GPIO KEY which defined by user */
#define CONFIG_GPIOKEY_USER_KEYCODE                    (9) /* KEY_TBD which reference to input_dev.h */

#if CONFIG_GPIOKEY_PRESSED_VOLTAGE_LEVEL
#define GPIOKEY_PIN_MODE_DEFAULT (GPIO_INPUT)
#else
#define GPIOKEY_PIN_MODE_DEFAULT (GPIO_INPUT | GPIO_PULL_UP)
#endif
#define GPIOKEY_PIN_MODE_IRQ     (GPIO_INPUT | GPIO_ACTIVE_LOW)

#define CONFIG_GPIO_PIN2NAME(x)     ((x) < 32) ? DEVICE_DT_NAME(DT_NODELABEL(gpio0)) : ((x) < 64) ? DEVICE_DT_NAME(DT_NODELABEL(gpio1)) :  \
                                    ((x) < 96) ? DEVICE_DT_NAME(DT_NODELABEL(gpio2))  : DEVICE_DT_NAME(DT_NODELABEL(gpio3))

struct acts_gpiokey_data {
	input_notify_t notify;
#ifdef GPIO_KEY_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif
	const struct device *this_dev;
	uint32_t time_wait;
	uint8_t scan_count;

};


struct acts_gpiokey_config {
    uint8_t key_cnt;
    const uint32_t *keycode_maps;
    const uint32_t *pinnum_maps;

 	uint16_t poll_interval_ms;
	uint32_t poll_total_ms;
	uint8_t sample_filter_cnt;
};

static struct acts_gpiokey_data gpiokey_acts_ddata;

uint32_t gpiokey_keycode_array[] = KEYCODE_ARRAY;
uint32_t gpiokey_pinnum_array[] =  PINNUM_ARRAY;

static const struct acts_gpiokey_config gpiokey_acts_cdata = {
	.key_cnt = KEYMAPSIZE,
    .keycode_maps = gpiokey_keycode_array,
    .pinnum_maps = gpiokey_pinnum_array,
    
	.poll_interval_ms = POLL_INTERVAL_MS,
	.poll_total_ms = CONFIG_GPIOKEY_POLL_TOTAL_MS,
	.sample_filter_cnt = FILTER_CNT,

    

};
struct gpio_status {
	const struct device *gpio_dev;
	uint8_t past_tatus;
	uint8_t curent_tatus;
};

static void gpiokey_acts_enable(const struct device *dev);
static void gpiokey_acts_disable(const struct device *dev);

struct gpio_status key_gpio_status[KEYMAPSIZE];
struct gpio_callback key_gpio_cb[KEYMAPSIZE];
uint8_t disable_cb;

static void KEY_IRQ_callback(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	for( int i = 0; i < gpiokey_acts_cdata.key_cnt; i++){
		gpio_pin_configure(key_gpio_status[i].gpio_dev, gpiokey_acts_cdata.pinnum_maps[i] % 32, GPIOKEY_PIN_MODE_DEFAULT);
	}
	gpiokey_acts_ddata.time_wait = k_uptime_get_32();

#ifdef GPIO_KEY_POLL_TIMER
	k_timer_start(&gpiokey_acts_ddata.timer, K_MSEC(gpiokey_acts_cdata.poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&gpiokey_acts_ddata.timer, K_MSEC(gpiokey_acts_cdata.poll_interval_ms));
#endif
}

#ifdef GPIO_KEY_POLL_TIMER
static void gpiokey_acts_poll(struct k_timer *timer)
#else
static void gpiokey_acts_poll(struct k_work *work)
#endif
{
#ifdef GPIO_KEY_POLL_TIMER
	const struct device *dev = k_timer_user_data_get(timer);
	struct acts_gpiokey_data *gpiokey = dev->data;
#else
	struct acts_gpiokey_data *gpiokey = CONTAINER_OF(work, struct acts_gpiokey_data, timer);
	const struct device *dev = gpiokey->this_dev;
#endif
	const struct acts_gpiokey_config *cfg = dev->config;
	uint8_t val;
	int i;
	for (i = 0; i < cfg->key_cnt; i++) {
        
		val = gpio_pin_get(key_gpio_status[i].gpio_dev, (cfg->pinnum_maps[i] % 32));
		if (val < 0) {
			//LOG_DBG("failed to get gpio:%d input state", cfg->pinnum_maps[i]);
			continue;
		}

		LOG_DBG("gpiokey pin:%d state:%d stable_state:%d\n",
				cfg->pinnum_maps[i], val, key_gpio_status[i].past_tatus);

		if (val != key_gpio_status[i].past_tatus) {//a key is pressed or released
			if (++gpiokey->scan_count == cfg->sample_filter_cnt) {
				gpiokey->time_wait = k_uptime_get_32();
				key_gpio_status[i].past_tatus = val;
				if(gpiokey->notify) {
					struct input_value val_notify = {0};
					val_notify.keypad.type = EV_KEY;
#ifdef CONFIG_GPIOKEY_USER_KEYCODE
					val_notify.keypad.code = CONFIG_GPIOKEY_USER_KEYCODE;
#else
					val_notify.keypad.code = KEY_NUM0 + i;
#endif

					if (CONFIG_GPIOKEY_PRESSED_VOLTAGE_LEVEL == val)
						val_notify.keypad.value = 1; /* key pressed */
					else
						val_notify.keypad.value = 0; /* key release */
					gpiokey->notify(NULL, &val_notify);
				}
				gpiokey->scan_count = 0;
			}
			goto out;
		}

		if (key_gpio_status[i].past_tatus == CONFIG_GPIOKEY_PRESSED_VOLTAGE_LEVEL) {
			if(gpiokey->notify) {
				struct input_value val_notify = {0};
				val_notify.keypad.type = EV_KEY;
#ifdef CONFIG_GPIOKEY_USER_KEYCODE
				val_notify.keypad.code = CONFIG_GPIOKEY_USER_KEYCODE;
#else
				val_notify.keypad.code = KEY_NUM0 + i;
#endif
				val_notify.keypad.value = 1;
				gpiokey->notify(NULL, &val_notify);
			}
		}
	}
out:
	if ((k_uptime_get_32() - gpiokey->time_wait) > cfg->poll_total_ms) {
		gpiokey_acts_disable(dev);
		gpiokey->scan_count = 0;
		for(i = 0; i < cfg->key_cnt; i++) {
			gpio_pin_configure(key_gpio_status[i].gpio_dev, (cfg->pinnum_maps[i] % 32), GPIOKEY_PIN_MODE_IRQ);
            gpio_pin_interrupt_configure(key_gpio_status[i].gpio_dev, (cfg->pinnum_maps[i] % 32), GPIO_INT_EDGE_TO_INACTIVE);
			gpio_init_callback(&key_gpio_cb[i], KEY_IRQ_callback, BIT(cfg->pinnum_maps[i] % 32));
			gpio_add_callback(key_gpio_status[i].gpio_dev, &key_gpio_cb[i]);
			gpio_pin_interrupt_configure(key_gpio_status[i].gpio_dev, (cfg->pinnum_maps[i] % 32), GPIO_INT_EDGE_BOTH);
		}
	} else {
#ifdef GPIO_KEY_POLL_TIMER
		k_timer_start(&gpiokey->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
		k_work_reschedule(&gpiokey->timer, K_MSEC(cfg->poll_interval_ms));
#endif
	}
}

static void gpiokey_acts_enable(const struct device *dev)
{
#if 1
	struct acts_gpiokey_data *gpiokey = dev->data;

	gpiokey->time_wait = k_uptime_get_32();

#ifdef GPIO_KEY_POLL_TIMER
	const struct acts_gpiokey_config *cfg = dev->config;
	k_timer_start(&gpiokey->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&gpiokey->timer, K_NO_WAIT);
#endif
#endif
	LOG_DBG("enable gpiokey");

}

static void gpiokey_acts_disable(const struct device *dev)
{
	struct acts_gpiokey_data *gpiokey = dev->data;

#ifdef GPIO_KEY_POLL_TIMER
	k_timer_stop(&gpiokey->timer);
#else
	k_work_cancel_delayable(&gpiokey->timer);
#endif

	LOG_DBG("disable gpiokey");

}

static void gpiokey_acts_register_notify(const struct device *dev, input_notify_t notify)
{
	struct acts_gpiokey_data *gpiokey = dev->data;

	LOG_DBG("register notify 0x%x", (uint32_t)notify);

	gpiokey->notify = notify;
}

static void gpiokey_acts_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct acts_gpiokey_data *gpiokey = dev->data;

	LOG_DBG("unregister notify 0x%x", (uint32_t)notify);

	gpiokey->notify = NULL;
}

const struct input_dev_driver_api gpiokey_acts_driver_api = {
	.enable = gpiokey_acts_enable,
	.disable = gpiokey_acts_disable,
	.register_notify = gpiokey_acts_register_notify,
	.unregister_notify = gpiokey_acts_unregister_notify,
};

int gpiokey_acts_init(const struct device *dev)
{
	const struct acts_gpiokey_config *cfg = dev->config;
	struct acts_gpiokey_data *gpiokey = dev->data;
	int val, i;

	for(i = 0; i < cfg->key_cnt; i++) {
        const struct device *gpio_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(gpiokey_pinnum_array[i]));
		if (!gpio_dev) {
			LOG_ERR("failed to bind GPIO:%d\n", cfg->pinnum_maps[i]);
			continue;
		}
        
		gpio_pin_configure(gpio_dev, (cfg->pinnum_maps[i] % 32), GPIOKEY_PIN_MODE_DEFAULT);
		val = gpio_pin_get(gpio_dev, (cfg->pinnum_maps[i] % 32));
		if (val < 0) {
			LOG_ERR("failed to get gpio:%d input state", cfg->pinnum_maps[i]);
			continue;
		}
		key_gpio_status[i].past_tatus = val;
		key_gpio_status[i].gpio_dev = gpio_dev;
	}
	gpiokey->this_dev = dev;
	gpiokey->scan_count = 0;

#ifdef GPIO_KEY_POLL_TIMER
	k_timer_init(&gpiokey->timer, gpiokey_acts_poll, NULL);
	k_timer_user_data_set(&gpiokey->timer, (void *)dev);
#else
	k_work_init_delayable(&gpiokey->timer, gpiokey_acts_poll);
#endif

	return 0;
}

#if DT_NODE_HAS_STATUS(GPIOKEYNODE, okay)
DEVICE_DT_DEFINE(GPIOKEYNODE,
			&gpiokey_acts_init, NULL,
		    &gpiokey_acts_ddata, &gpiokey_acts_cdata,
		    PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
		    &gpiokey_acts_driver_api);

#endif
