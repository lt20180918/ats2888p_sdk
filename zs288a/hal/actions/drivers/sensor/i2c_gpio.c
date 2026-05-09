/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/****************************************************************************
 * Included Files
 ****************************************************************************/
#include <zephyr/kernel.h>
#include "i2c_gpio.h"

/*****************************************************************************
* Macro using #define
*****************************************************************************/

/*
 * Indexes into delay table for each part of I2C timing waveform we are
 * interested in. In practice, for Standard and Fast modes, there are only two
 * different numerical values (T_LOW and T_HIGH) so we alias the others to
 * these. (Actually, we're simplifying a little, T_SU_STA could be T_HIGH on
 * Fast mode)
 */
#define T_LOW		0
#define T_HIGH		1
#define T_SU_STA	T_LOW
#define T_HD_STA	T_HIGH
#define T_SU_STP	T_HIGH
#define T_BUF		T_LOW

#define NS_TO_SYS_CLOCK_HW_CYCLES(ns) \
	((uint64_t)sys_clock_hw_cycles_per_sec() * (ns) / NSEC_PER_SEC + 1)

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct i2c_gpio_dev {
	const struct gpio_dt_spec *scl_gpio;
	const struct gpio_dt_spec *sda_gpio;
	uint32_t delays[2];
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

/*****************************************************************************
* Private variables
*****************************************************************************/

static struct i2c_gpio_dev i2c_ctx = {
	.scl_gpio = NULL,
	.sda_gpio = NULL,
	.delays = {
		[T_LOW] = NS_TO_SYS_CLOCK_HW_CYCLES(5000),
		[T_HIGH] = NS_TO_SYS_CLOCK_HW_CYCLES(5000),
	},
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static inline void _i2c_scl_set(int state)
{
	gpio_pin_set_raw(i2c_ctx.scl_gpio->port, i2c_ctx.scl_gpio->pin, state);
}

static inline void _i2c_sda_set(int state)
{
	gpio_pin_set_raw(i2c_ctx.sda_gpio->port, i2c_ctx.sda_gpio->pin, state);
}

static inline int _i2c_sda_get(void)
{
	return gpio_pin_get_raw(i2c_ctx.sda_gpio->port, i2c_ctx.sda_gpio->pin);
}

static inline void _i2c_sda_input(void)
{
	gpio_pin_configure(i2c_ctx.sda_gpio->port, i2c_ctx.sda_gpio->pin,
			GPIO_INPUT | GPIO_PULL_UP);
}

static inline void _i2c_sda_output(int state)
{
	gpio_pin_configure(i2c_ctx.sda_gpio->port, i2c_ctx.sda_gpio->pin,
			(state ? GPIO_OUTPUT_HIGH : GPIO_OUTPUT_LOW) | GPIO_OPEN_DRAIN);
}

static inline void _i2c_delay(int state)
{
	uint32_t cycles_to_wait = i2c_ctx.delays[state];
	uint32_t start = k_cycle_get_32();

	/* Wait until the given number of cycles have passed */
	while (k_cycle_get_32() - start < cycles_to_wait) {
	}
}

static void _i2c_start(void)
{
	_i2c_sda_set(1);
	_i2c_scl_set(1);
	_i2c_delay(T_SU_STA);

	_i2c_sda_set(0);
	_i2c_delay(T_HD_STA);

	_i2c_scl_set(0);
	_i2c_delay(T_LOW);
}

static void _i2c_repeated_start(void)
{
	_i2c_sda_output(1);
	_i2c_scl_set(1);
	_i2c_delay(T_HIGH);

	_i2c_delay(T_SU_STA);

	_i2c_sda_set(0);
	_i2c_delay(T_HD_STA);

	_i2c_scl_set(0);
	_i2c_delay(T_LOW);
}

static void _i2c_stop(void)
{
	_i2c_sda_output(0);
	_i2c_delay(T_LOW);

	_i2c_scl_set(1);
	_i2c_delay(T_HIGH);

	_i2c_delay(T_SU_STP);
	_i2c_sda_set(1);
	_i2c_delay(T_BUF); /* In case we start again too soon */

	/* FIXME: 40 us at least between stop and next start signal */
	//k_busy_wait(I2C_DELAY * 20);
}

static void _i2c_write_byte(uint8_t byte)
{
	int i;

	for (i = 0; i < 8; i++) {
		if (i == 0) {
			_i2c_sda_output((byte & 0x80) ? 1 : 0);
		} else {
			_i2c_sda_set((byte & 0x80) ? 1 : 0);
		}

		/* SDA hold time is zero, so no need for a delay here */
		_i2c_delay(T_HD_STA);

		_i2c_scl_set(1);
		_i2c_delay(T_HIGH);
		_i2c_scl_set(0);
		_i2c_delay(T_LOW);

		if (i == 7) {
			_i2c_sda_input();
		}

		byte <<= 1;
	}
}

static uint8_t _i2c_read_byte(void)
{
	uint8_t byte = 0;
	int i;

	/* SDA hold time is zero, so no need for a delay here */
	_i2c_sda_input();

	for (i = 0; i < 8; i++) {
		_i2c_scl_set(1);
		_i2c_delay(T_HIGH);

		if (_i2c_sda_get()) {
			byte |= 0x1;
		}

		byte <<= 1;

		_i2c_scl_set(0);
		_i2c_delay(T_LOW);
	}

	return byte;
}

static int _i2c_wait_ack(void)
{
	int ret;

	/* SDA hold time is zero, so no need for a delay here */
	_i2c_sda_input();
	_i2c_delay(T_HD_STA);

	_i2c_scl_set(1);
	_i2c_delay(T_HIGH);

	ret = _i2c_sda_get();

	_i2c_scl_set(0);
	_i2c_delay(T_LOW);

	return ret;
}

static void _i2c_ack(void)
{
	/* SDA hold time is zero, so no need for a delay here */
	_i2c_sda_output(0);
	_i2c_delay(T_HD_STA);

	_i2c_scl_set(1);
	_i2c_delay(T_HIGH);

	_i2c_scl_set(0);
	_i2c_delay(T_LOW);

	_i2c_sda_set(1);
}

static void _i2c_nack(void)
{
	/* SDA hold time is zero, so no need for a delay here */
	_i2c_sda_output(1);
	_i2c_delay(T_HD_STA);

	_i2c_scl_set(1);
	_i2c_delay(T_HIGH);

	_i2c_scl_set(0);
	_i2c_delay(T_LOW);
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int i2c_gpio_init(const struct gpio_dt_spec *scl_gpio, const struct gpio_dt_spec *sda_gpio)
{
	if (!gpio_is_ready_dt(scl_gpio) || !gpio_is_ready_dt(sda_gpio))
		return -ENODEV;

	i2c_ctx.scl_gpio = scl_gpio;
	i2c_ctx.sda_gpio = sda_gpio;

	gpio_pin_configure(i2c_ctx.scl_gpio->port, i2c_ctx.scl_gpio->pin,
			GPIO_OUTPUT_HIGH | GPIO_OPEN_DRAIN);
	gpio_pin_configure(i2c_ctx.sda_gpio->port, i2c_ctx.sda_gpio->pin,
			GPIO_OUTPUT_HIGH | GPIO_OPEN_DRAIN);
	return 0;
}

int i2c_gpio_read(uint8_t addr, void *buf, uint32_t num_bytes)
{
	uint8_t *buf8 = buf;
	uint32_t i = 0;
	int ret = 0;

	_i2c_start();

	_i2c_write_byte((addr << 1) | 1);
	if (_i2c_wait_ack()) {
		printk("no ack 1\n");
		ret = -1;
		goto out_exit;
	}

	for (i = 0; i < (num_bytes - 1); i++){
		*buf8++ = _i2c_read_byte();
		_i2c_ack();
	}

	*buf8 = _i2c_read_byte();
	_i2c_nack();

out_exit:
	_i2c_stop();
	return ret;
}

int i2c_gpio_write_read(uint8_t addr, const void *write_buf, size_t num_write,
				void *read_buf, size_t num_read)
{
	uint8_t *buf8 = (uint8_t *)write_buf;
	uint32_t i = 0;
	int ret = 0;

	_i2c_start();
	_i2c_write_byte((addr << 1) | 0);

	if (_i2c_wait_ack()) {
		printk("no ack 1\n");
		ret = -1;
		goto out_exit;
	}

	for (i = 0; i < num_write; i++) {
		_i2c_write_byte(buf8[i]);
		if (_i2c_wait_ack()) {
			printk("no ack 2\n");
			ret = -2;
			goto out_exit;
		}
	}

	_i2c_repeated_start();

	_i2c_write_byte((addr << 1) | 1);
	if (_i2c_wait_ack()) {
		printk("no ack 1\n");
		ret = -3;
		goto out_exit;
	}

	buf8 = (uint8_t *)read_buf;

	for (i = 0; i < (num_read - 1); i++) {
		*buf8++ = _i2c_read_byte();
		_i2c_ack();
	}

	*buf8 = _i2c_read_byte();
	_i2c_nack();

out_exit:
	_i2c_stop();
	return ret;
}

int i2c_gpio_write2(uint8_t addr, const void * const buf[], uint32_t buf_size[], uint32_t num_bufs)
{
	uint32_t i = 0;
	uint32_t j = 0;
	int ret = 0;

	_i2c_start();
	_i2c_write_byte((addr << 1) | 0);

	if (_i2c_wait_ack()) {
		printk("no ack 1\n");
		ret = -1;
		goto out_exit;
	}

	for (j = 0; j < num_bufs; j++) {
		const uint8_t *buf8 = buf[j];
		uint32_t num_bytes = buf_size[j];

		for (i = 0; i < num_bytes; i++) {
			_i2c_write_byte(buf8[i]);
			if (_i2c_wait_ack()) {
				printk("no ack 2\n");
				ret = -2;
				goto out_exit;
			}
		}
	}

out_exit:
	_i2c_stop();
	return ret;
}
