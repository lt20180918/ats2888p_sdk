/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_utils.h>

#include <stdbool.h>
#include <errno.h>
#include <soc_regs.h>
#include <soc_gpio.h>
#include <drivers/dev_acts.h>

LOG_MODULE_REGISTER(gpio_sample_code, LOG_LEVEL_INF);

#define GPIONODE(idx)	DT_NODELABEL(gpio##idx)

#define TEST_GPIO_INT_EDGE_RISE
//#define TEST_GPIO_INT_EDGE_FALL
//#define TEST_GPIO_INT_LEVEL_HIGH
//#define TEST_GPIO_INT_LEVEL_LOW


struct _pin {
	uint32_t	pin;
	uint32_t pin_base;
	const struct device *gpio_dev;
};

struct _pin output_pins[] = {
	{
		.pin = GPIO_18,
		.pin_base = GPIO_0,
		.gpio_dev = DEVICE_DT_GET(GPIONODE(0)),
	},
	{
		.pin = GPIO_59,
		.pin_base = GPIO_32,
		.gpio_dev = DEVICE_DT_GET(GPIONODE(1)),
	},
};

struct _pin intr_pin = {
	.pin = GPIO_63,
	.pin_base = GPIO_32,
	.gpio_dev = DEVICE_DT_GET(GPIONODE(1)),
};

static struct gpio_callback gpio_cb;

K_SEM_DEFINE(counter_sem, 0, 1);

#define NUM_PINS	ARRAY_SIZE(output_pins)
#define MASK		(BIT(NUM_PINS) - 1)

void button_cb(const struct device *gpiodev, struct gpio_callback *cb,
	       uint32_t pin)
{
	LOG_INF("gpio irq cb!");
	gpio_remove_callback(intr_pin.gpio_dev, &gpio_cb);	
	k_sem_give(&counter_sem);
}

int get_gpio_dev(struct _pin *pin)
{
	if (!device_is_ready(pin->gpio_dev)) {
		LOG_ERR("ERROR: GPIO device is not ready for %s\n", pin->gpio_dev->name);
		return -1;
	}

	return 0;
}

int main(void)
{
	uint32_t val;
	int i, ret;

	for (i = 0; i < NUM_PINS; i++) {
		if (get_gpio_dev(&output_pins[i]) != 0) {
			return 0;
		}
	}

	if (get_gpio_dev(&intr_pin) != 0) {
		return 0;
	}

	//disable EJTAG
	sys_write32(sys_read32(JTAG_CTL) & ~(1<<4), JTAG_CTL);

	/* Set pins to output */
	for (i = 0; i < NUM_PINS; i++) {
		ret = gpio_pin_configure(output_pins[i].gpio_dev,
					 output_pins[i].pin - output_pins[i].pin_base,
					 GPIO_OUTPUT_LOW);
		if (ret) {
			LOG_ERR("ERROR: cannot set pin %d to OUT (%d)\n",
			       output_pins[i].pin, ret);
			return 0;
		} else {
			LOG_INF("set pin %d to OUT ok!", output_pins[i].pin);
		}
	}

	/* Setup input pin */
#if defined (TEST_GPIO_INT_LEVEL_LOW)	|| defined (TEST_GPIO_INT_EDGE_FALL)
	LOG_INF("intr pin pull up!\n");
	ret = gpio_pin_configure(intr_pin.gpio_dev, intr_pin.pin - intr_pin.pin_base,
				 GPIO_INPUT | GPIO_PULL_UP);
#else
	LOG_INF("intr pin pull down!\n");
	ret = gpio_pin_configure(intr_pin.gpio_dev, intr_pin.pin - intr_pin.pin_base,
				 GPIO_INPUT | GPIO_PULL_DOWN);
#endif

	if (ret) {
		LOG_ERR("ERROR: cannot set pin %d to IN (%d)\n",
			       intr_pin.pin, ret);
			return 0;
	}


	/* Callback uses pin_mask, so need bit shifting */
	gpio_init_callback(&gpio_cb, button_cb, (1 << (intr_pin.pin - intr_pin.pin_base)));

#ifdef TEST_GPIO_INT_LEVEL_LOW	
	/* Setup input pin for interrupt */
	LOG_INF("GPIO low irq!\n");
	ret = gpio_pin_interrupt_configure(intr_pin.gpio_dev, intr_pin.pin-intr_pin.pin_base,
					   GPIO_INT_LEVEL_LOW);
#endif

#ifdef TEST_GPIO_INT_EDGE_FALL
	/* Setup input pin for interrupt */
	LOG_INF("GPIO fall irq!\n");
	ret = gpio_pin_interrupt_configure(intr_pin.gpio_dev, intr_pin.pin-intr_pin.pin_base,
					   GPIO_INT_EDGE_FALLING);
#endif

#ifdef TEST_GPIO_INT_LEVEL_HIGH	
	/* Setup input pin for interrupt */
	LOG_INF("GPIO high irq!\n");
	ret = gpio_pin_interrupt_configure(intr_pin.gpio_dev, intr_pin.pin-intr_pin.pin_base,
					   GPIO_INT_LEVEL_HIGH);
#endif
	
#ifdef TEST_GPIO_INT_EDGE_RISE
	/* Setup input pin for interrupt */
	LOG_INF("GPIO rise irq!\n");
	ret = gpio_pin_interrupt_configure(intr_pin.gpio_dev, intr_pin.pin-intr_pin.pin_base,
					   GPIO_INT_EDGE_RISING);
#endif

	if (ret) {
		LOG_ERR("ERROR: cannot config interrupt on pin %d (%d)\n",
			       intr_pin.pin, ret);
			return 0;
	}

	/* main loop */
	val = 0U;
	while (1) {
		LOG_INF("gpio val: 0x%x\n", val);

		for (i = 0; i < NUM_PINS; i++) {
			ret = gpio_pin_set(output_pins[i].gpio_dev,
					   output_pins[i].pin-output_pins[i].pin_base,
					   val);
			if (ret) {
				LOG_ERR("ERROR: cannot set pin %d value (%d)\n",
				       output_pins[i].pin, ret);
				return 0;
			}

			LOG_INF("GPIO_ODAT(%d): 0x%08x\n", output_pins[i].pin/32, sys_read32(GPION_ODAT(output_pins[i].pin)));
		}

		gpio_add_callback(intr_pin.gpio_dev, &gpio_cb);

		k_sleep(K_MSEC(100));
		
		k_sem_take(&counter_sem, K_FOREVER);
		val = 1-val;
	}

	return 0;
}


