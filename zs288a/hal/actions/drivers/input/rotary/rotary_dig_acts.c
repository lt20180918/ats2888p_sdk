/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Rotary_Encoder driver for Actions SoC.
 * ALPS EC11 and EC12 series, Two phase: A and B, 24 pulse
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include <drivers/input/input_dev.h>
#include <drivers/dev_acts.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_utils.h>

#define GPIOx_BASE 0xC0068000

#define JITTER_OVERTIME    (1*800)		//us

#define GPIONODE(idx)	DT_NODELABEL(gpio##idx)
#define PROP(prop)		DT_PROP(DIGROTARYNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(DIGROTARYNODE, prop)

#define GPIO_GROUP					PROP(pin_group)
#define ROTARY_PHASE_PIN_LEFT		PROP(pin_left_num)
#define ROTARY_PHASE_PIN_RIGHT		PROP(pin_right_num)
#define GPIO_DEV_NAME				DEVICE_DT_NAME(PMUADCNODE)

enum Rotary_Status_e {
	ROTATION_STOP = 0,
	ROTATION_CLOCKWISE = KEY_VOLUMEUP,
	ROTATION_ANTICLOCKWISE = KEY_VOLUMEDOWN,
};

struct rotarykey_data {
	uint8_t  rotary_status;  //Rotary_Status_e
	//uint8_t  reserved;

	uint8_t  report_rotation;
	int   phaseA_oldval;
	int   phaseB_oldval;
	int   phaseA_jittertime;
	int   phaseB_jittertime;

	struct device  *gpio_dev;
	struct gpio_callback  phaseA_cb;
	struct gpio_callback  phaseB_cb;

	input_notify_t notify;
	struct k_work_delayable notify_work;
};

struct rotarykey_config {
	char *gpio_dev_name;

	struct gpio_dt_spec left_gpio_int;
	struct gpio_dt_spec right_gpio_int;
};

static struct rotarykey_data   rotary_data;
static struct rotarykey_config  rotary_config = {
	.left_gpio_int = GPIO_DT_SPEC_GET_OR(DIGROTARYNODE, pin_left_gpios, {0}),
	.right_gpio_int = GPIO_DT_SPEC_GET_OR(DIGROTARYNODE, pin_right_gpios, {0}),
};



static inline int get_clock_us(void)
{
	return k_cycle_get_32() / 24;
}

static void _rotary_dig_report(struct k_work *work)
{
	if(ROTATION_STOP == rotary_data.report_rotation)
		return;
	
	struct input_value  val;

	val.keypad.type  = EV_DIG_ROTARY;
	val.keypad.code  = 0;
	val.keypad.value = rotary_data.report_rotation;
	if(rotary_data.notify)
		rotary_data.notify(NULL, &val);
	else
		printk("rotary->notify is NULL\n");

	rotary_data.report_rotation = ROTATION_STOP;
}

/* Asume that phaseA is on the left side and phaseB is on the right side.
 * When clockwise sliding, phaseA will be detected(1) earlier than phaseB, here is the waveform:
 *        ____      ____
 * A:  __|    |____|    |____
 *          ____      ____
 * B:  ____|    |____|    |__
 * 
 * Clockwise(CW)    AntiClockwise(ACW)
 *    A    B           A    B
 *    1    1           1    1
 *    0    1           1    0
 *    0    0           0    0
 *    1    0           0    1
 *    1    1           1    1
 * Get the Phase Polarity both A and B is rising edge or falling edge.
 * The Phase Polarity of CW and ACW are different whenever after 1-1 and 0-0.
 * 
 * Let's make A=1&&B=1 as start position, and the markdown the next cycle as A=val1&&B=val2,
 * and then take A=0&&B=0 as stop positon, check the markdowned values to judge CW or ACW sliding.
 **/
static void _gpio_irq_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{	
	struct rotarykey_data *dig_rotary_data = &rotary_data;
	int  phaseA_newval = 0, phaseB_newval = 0, curtime = 0;

	const struct rotarykey_config *dig_rotary_config = &rotary_config;

	phaseA_newval = gpio_pin_get(dig_rotary_config->left_gpio_int.port, dig_rotary_config->left_gpio_int.pin);
	phaseB_newval = gpio_pin_get(dig_rotary_config->right_gpio_int.port, dig_rotary_config->right_gpio_int.pin);

	// debounce: there might be jitters when sliding, leave a short time undetected
	curtime = get_clock_us();
	if (pins == BIT(dig_rotary_config->left_gpio_int.pin)) 
	{
		if (phaseA_newval == dig_rotary_data->phaseA_oldval) {
			return ;
		}
		if (dig_rotary_data->phaseA_jittertime < curtime && dig_rotary_data->phaseA_jittertime + JITTER_OVERTIME > curtime) {
			return ;
		}
		dig_rotary_data->phaseA_jittertime = get_clock_us();
	}
	else if (pins == BIT(dig_rotary_config->right_gpio_int.pin)) 
	{
		if (phaseB_newval == dig_rotary_data->phaseB_oldval) {
			return ;
		}
		if (dig_rotary_data->phaseB_jittertime < curtime && dig_rotary_data->phaseB_jittertime + JITTER_OVERTIME > curtime) {
			return ;
		}
		dig_rotary_data->phaseB_jittertime = get_clock_us();
	}

	// at start position
	if (phaseA_newval == 1 && phaseB_newval == 1) {
		dig_rotary_data->rotary_status = ROTATION_STOP;
	}
	// at stop position and stop position gone through, check the middle position
	else if (phaseA_newval == 0 && phaseB_newval == 0 && dig_rotary_data->rotary_status == ROTATION_STOP)
	{
		if (dig_rotary_data->phaseA_oldval == 0 && dig_rotary_data->phaseB_oldval == 1) {
				dig_rotary_data->rotary_status = ROTATION_CLOCKWISE;
				if(ROTATION_STOP == dig_rotary_data->report_rotation){
					dig_rotary_data->report_rotation = ROTATION_CLOCKWISE;
					printk("digital rotary report CLOCKWISE\n");
					k_work_reschedule(&dig_rotary_data->notify_work, K_NO_WAIT);
					//rotarykey_report(rotary, ROTATION_CLOCKWISE);
				}
		}
		else if (dig_rotary_data->phaseA_oldval == 1 && dig_rotary_data->phaseB_oldval == 0) {
				dig_rotary_data->rotary_status = ROTATION_ANTICLOCKWISE;
				if(ROTATION_STOP == dig_rotary_data->report_rotation){
					dig_rotary_data->report_rotation = ROTATION_ANTICLOCKWISE;
					printk("digital rotary report ANTICLOCKWISE\n");
					k_work_reschedule(&dig_rotary_data->notify_work, K_NO_WAIT);
					//rotarykey_report(rotary, ROTATION_ANTICLOCKWISE);
				}
		}
	}

	dig_rotary_data->phaseA_oldval = phaseA_newval;
	dig_rotary_data->phaseB_oldval = phaseB_newval;
}

static void _rotary_dig_enable(const struct device *dev)
{
	printk("enable rotary_knob\n");
	struct rotarykey_data *rotary_data = dev->data;

	const struct rotarykey_config *rotary_cfg = dev->config;
	unsigned key = irq_lock();

	gpio_add_callback(rotary_cfg->left_gpio_int.port, &rotary_data->phaseA_cb);
	gpio_add_callback(rotary_cfg->right_gpio_int.port, &rotary_data->phaseB_cb);

	gpio_pin_interrupt_configure(rotary_cfg->left_gpio_int.port, rotary_cfg->left_gpio_int.pin, GPIO_INT_EDGE_BOTH);
	gpio_pin_interrupt_configure(rotary_cfg->right_gpio_int.port, rotary_cfg->right_gpio_int.pin, GPIO_INT_EDGE_BOTH);

	irq_unlock(key);
}

static void _rotary_dig_disable(const struct device *dev)
{
	printk("disable rotary_knob\n");
	struct rotarykey_data *rotary_data = dev->data;

	const struct rotarykey_config *rotary_cfg = dev->config;
	unsigned key = irq_lock();

	gpio_remove_callback(rotary_cfg->left_gpio_int.port, &rotary_data->phaseA_cb);
	gpio_remove_callback(rotary_cfg->right_gpio_int.port, &rotary_data->phaseB_cb);

	gpio_pin_interrupt_configure(rotary_cfg->left_gpio_int.port, rotary_cfg->left_gpio_int.pin, GPIO_INT_DISABLE);
	gpio_pin_interrupt_configure(rotary_cfg->right_gpio_int.port, rotary_cfg->right_gpio_int.pin, GPIO_INT_DISABLE);

	irq_unlock(key);
}

static void _rotary_dig_register_notify(const struct device *dev, input_notify_t notify)
{
	struct rotarykey_data *rotary = dev->data;
	rotary->notify = notify;
}

static void _rotary_dig_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct rotarykey_data *rotary = dev->data;
	rotary->notify = NULL;
}

static int _rotary_dig_acts_init(const struct device *dev)
{
	struct rotarykey_data *rotary = dev->data;
	const struct rotarykey_config *cfg = dev->config;
	int ret = -1;
	
	if(cfg->left_gpio_int.port != NULL)
	{
		if(!gpio_is_ready_dt(&cfg->left_gpio_int))
		{
		 	printk("can not access gpio port %s\n", cfg->left_gpio_int.port->name);
		 	return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&cfg->left_gpio_int, GPIO_INPUT | GPIO_PULL_UP);
		if(ret != 0)
		{
		 	printk("Couldn't configure int_cfg pin; (%d) \n", ret);
		 	return ret;
		}
	}
	if(cfg->right_gpio_int.port != NULL)
	{
		if(!gpio_is_ready_dt(&cfg->right_gpio_int))
		{
		 	printk("can not access gpio port %s\n", cfg->right_gpio_int.port->name);
		 	return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&cfg->right_gpio_int, GPIO_INPUT | GPIO_PULL_UP);
		if(ret != 0)
		{
		 	printk("Couldn't configure int_cfg pin; (%d) \n", ret);
		 	return ret;
		}
	}
	gpio_init_callback(&rotary->phaseA_cb, _gpio_irq_callback, BIT(cfg->left_gpio_int.pin));
	gpio_init_callback(&rotary->phaseB_cb, _gpio_irq_callback, BIT(cfg->right_gpio_int.pin));

	k_work_init_delayable(&rotary->notify_work, _rotary_dig_report);

	rotary->rotary_status = ROTATION_STOP;
	rotary->report_rotation = ROTATION_STOP;
	rotary->phaseA_oldval = 0;
	rotary->phaseB_oldval = 0;
	rotary->phaseA_jittertime = 0;
	rotary->phaseB_jittertime = 0;

	printk("digital rotary driver init finished.\n");
	return 0;
}

static struct input_dev_driver_api  rotary_api = {
	.enable  = _rotary_dig_enable,
	.disable = _rotary_dig_disable,
	.register_notify   = _rotary_dig_register_notify,
	.unregister_notify = _rotary_dig_unregister_notify,
};


#if DT_NODE_HAS_STATUS(DIGROTARYNODE, okay)
DEVICE_DT_DEFINE(DIGROTARYNODE,
			&_rotary_dig_acts_init, NULL,
			&rotary_data, &rotary_config,
			PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
			&rotary_api);
#endif

