/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT awinic_aw883xx

/*****************************************************************************
* Included header files
*****************************************************************************/

#include <assert.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <zephyr/drivers/gpio.h>
#include <drivers/i2c.h>
#include <drivers/audio/audio_pa.h>
#include <drivers/nvram_config.h>
#include "aw883xx_init.h"
#include "aw883xx.h"
#include "aw_params.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(pa_awinic, LOG_LEVEL_INF);

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define _I2STX(x) i2stx##x
#define I2STX(x) _I2STX(x)
#define I2S_BUS  I2STX(DT_INST_PROP(0, i2s_busid))
#define I2S_MODE DT_PROP_OR(I2S_BUS, format, 1)
#if I2S_MODE != 1
#  error "Must use Philip standard mode"
#endif

#define I2S_BCLK_WIDTH DT_PROP_OR(I2S_BUS, bclk_width, 0) /* 0: 32, 1: 16 */

/****************************************************************************
 * Private Types
 ****************************************************************************/

struct pa_config {
	const struct device *i2c_dev;
	struct gpio_dt_spec power_gpio;
	struct gpio_dt_spec reset_gpios[DT_INST_PROP_LEN(0, reset_gpios)];
};

struct pa_data {
	uint8_t sample_rate;
	int8_t  open_cnt;
	int8_t  start_cnt;
	uint8_t inited : 1;
	uint8_t cali_update : 1;
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

extern int aw883xx_pid_2066_dev_init(void *aw883xx_val);

static int _i2c_read_func(uint16_t dev_addr, uint8_t reg_addr,
				uint8_t *pdata, uint16_t len);
static int _i2c_write_func(uint16_t dev_addr, uint8_t reg_addr,
				uint8_t *pdata, uint16_t len);
static void _reset_gpio_ctl(bool state);
#if DT_INST_PROP_LEN(0, reset_gpios) > 1
static void _reset_gpio_ctl2(bool state);
#endif

static int _aw883xx_dev_stop(const struct device *dev);

/*****************************************************************************
* Private variables
*****************************************************************************/

static struct aw_init_info aw_init_info[] = {
	{
		.dev = AW_DEV_0,
		.i2c_addr = DT_INST_PROP_BY_IDX(0, i2c_addr, 0),//0x34,
		.re_min = 2000,        /*awinic:If the re_min(ohms) and re_max(ohms) are not set, the default value is used*/
		.re_max = 39000,
		.mix_chip_count = AW_DEV0_MIX_CHIP_NUM,
		.prof_info = g_dev0_prof_info,
		.i2c_read_func = _i2c_read_func,
		.i2c_write_func = _i2c_write_func,
		.reset_gpio_ctl = _reset_gpio_ctl,
		.dev_init_ops = { aw883xx_pid_2066_dev_init },
	},

#if DT_INST_PROP_LEN(0, i2c_addr) > 1
	{
		.dev = AW_DEV_1,
		.i2c_addr = DT_INST_PROP_BY_IDX(0, i2c_addr, 1),
		.re_min = 2000,
		.re_max = 39000,
		.mix_chip_count = AW_DEV1_MIX_CHIP_NUM,
		.prof_info = g_dev1_prof_info,
		.i2c_read_func = _i2c_read_func,
		.i2c_write_func = _i2c_write_func,
		.reset_gpio_ctl = (DT_INST_PROP_LEN(0, reset_gpios) > 1) ? _reset_gpio_ctl2 : NULL,
		.dev_init_ops = { aw883xx_pid_2066_dev_init },
	},
#endif
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

static int _i2c_read_func(uint16_t dev_addr, uint8_t reg_addr,
				uint8_t *pdata, uint16_t len)
{
	const struct device * dev = DEVICE_DT_INST_GET(0);
	const struct pa_config *config = dev->config;

	return i2c_write_read(config->i2c_dev, dev_addr, &reg_addr, 1, pdata, len);
}

static int _i2c_write_func(uint16_t dev_addr, uint8_t reg_addr,
				uint8_t *pdata, uint16_t len)
{
	const struct device * dev = DEVICE_DT_INST_GET(0);
	const struct pa_config *config = dev->config;
	struct i2c_msg msg[2];

	msg[0].buf = (uint8_t *)&reg_addr;
	msg[0].len = 1;
	msg[0].flags = I2C_MSG_WRITE;

	msg[1].buf = (uint8_t *)pdata;
	msg[1].len = len;
	msg[1].flags = I2C_MSG_WRITE | I2C_MSG_STOP;

	return i2c_transfer(config->i2c_dev, msg, 2, dev_addr);
}

static void _reset_gpio_ctl(bool state)
{
	const struct device * dev = DEVICE_DT_INST_GET(0);
	const struct pa_config *config = dev->config;

	gpio_pin_set_dt(&config->reset_gpios[0], state);
}

#if DT_INST_PROP_LEN(0, reset_gpios) > 1
static void _reset_gpio_ctl2(bool state)
{
	const struct device * dev = DEVICE_DT_INST_GET(0);
	const struct pa_config *config = dev->config;

	gpio_pin_set_dt(&config->reset_gpios[1], state);
}
#endif

static void _update_sample_rate(struct pa_data *data, aw_dev_index_t id,
		const struct audio_pa_param *param)
{
	if (data->sample_rate != param->sample_rate) {
		data->sample_rate = param->sample_rate;

		uint8_t i2sctrl1[2] = { 0 }; /* big endian */
		_i2c_read_func(aw_init_info[id].i2c_addr, 0x06, i2sctrl1, 2);

		i2sctrl1[1] &= ~0xf;
		if (param->sample_rate == 96) {
			i2sctrl1[1] |= 0x9;
		} else { /* param->sample_rate == 48 */
			i2sctrl1[1] |= 0x8;
		}

		_i2c_write_func(aw_init_info[id].i2c_addr, 0x06, i2sctrl1, 2);
		LOG_INF("aw883xx sample_rate %u, i2sctrl1 0x%02x%02x",
				data->sample_rate, i2sctrl1[0], i2sctrl1[1]);
	}
}

static void _update_cali(struct pa_data *data)
{
#if defined(AW_CALIB) && defined(CONFIG_NVRAM_CONFIG)
	if (data->cali_update) {
		uint32_t re[ARRAY_SIZE(aw_init_info)] = { 0 };

		for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
			char buf[32];
			snprintf(buf, sizeof(buf), CFG_AUDIO_PA_CALI_RE, re[i]);
			if (nvram_config_get(buf, &re[i], sizeof(re[i])))
				return;
		}

		aw883xx_cali_re_store(AW_DEV_0, NOT_SINGLE, re);

		data->cali_update = 0;
	}
#endif
}

static int _aw883xx_dev_open(const struct device *dev, const struct audio_pa_param *param)
{
	struct pa_data *data = dev->data;
	const char *prof_name = (param->scene == AUDIO_PA_SCENE_RECEIVER) ? "Receiver" : "Music";

	if (!data->inited) {
		for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
			int ret = aw883xx_smartpa_init(&aw_init_info[i]);
			if (ret) {
				LOG_ERR("aw883xx init failed (err=%d)", ret);
				return ret;
			}

			/* configure I2S */
			uint8_t i2sctrl1[2] = { 0 }; /* big endian */
			_i2c_read_func(aw_init_info[i].i2c_addr, 0x06, i2sctrl1, 2);

			/* bit width */
			i2sctrl1[1] &= ~(0x3 << 6);
			if (I2S_BCLK_WIDTH == 0) {
				i2sctrl1[1] |= 0x3 << 6;
			}

			/* channel config */
			i2sctrl1[0] &= ~(0x3 << 2);
			if (ARRAY_SIZE(aw_init_info) == 2) {
				i2sctrl1[0] |= (i == 0) ? (0x1 << 2) : (0x2 << 2);
			} else {
				i2sctrl1[0] |= (0x3 << 2); /* mono */
			}

			_i2c_write_func(aw_init_info[i].i2c_addr, 0x06, i2sctrl1, 2);
		}

		data->inited = 1;
		data->cali_update = 1;
		data->sample_rate = 0;
	}

	if (data->open_cnt++ == 0) {
		_update_cali(data);

		for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
			_update_sample_rate(data, AW_DEV_0 + i, param);
			aw883xx_set_profile_byname(AW_DEV_0 + i, (char *)prof_name);
		}
	}

	LOG_INF("aw883xx PA open %d\n", data->open_cnt);
	return 0;
}

static int _aw883xx_dev_close(const struct device *dev)
{
	struct pa_data *data = dev->data;

	--data->open_cnt;

	assert(data->open_cnt >= 0);
	assert(data->open_cnt >= data->start_cnt);

	LOG_INF("aw883xx PA closed %d\n", data->open_cnt);
	return 0;
}

static int _aw883xx_dev_start(const struct device *dev)
{
	struct pa_data *data = dev->data;
	if (data->open_cnt <= 0)
		return -EPERM;

	if (data->start_cnt++ == 0) {
		/* Must afer I2S start */
		for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
			aw883xx_ctrl_state(AW_DEV_0 + i, AW_START);
		}
	}

	LOG_INF("aw883xx PA started %d", data->start_cnt);
	return 0;
}

static int _aw883xx_dev_stop(const struct device *dev)
{
	struct pa_data *data = dev->data;

	assert(data->start_cnt > 0);

	if (--data->start_cnt == 0) {
		/* Must before I2S stop */
		for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
			aw883xx_ctrl_state(AW_DEV_0 + i, AW_STOP);
		}
	}

	LOG_INF("aw883xx PA stopped %d", data->start_cnt);
	return 0;
}

#ifdef AW_CALIB
static int _aw883xx_dev_calibrate(const struct device *dev)
{
	struct pa_data *data = dev->data;
	uint32_t re[ARRAY_SIZE(aw_init_info)];
	uint32_t f0[ARRAY_SIZE(aw_init_info)];
	int ret;

	if (data->start_cnt <= 0)
		return -EPERM;

	ret = aw883xx_cali_re_f0(AW_DEV_0, NOT_SINGLE, re, f0);
	if (ret)
		return ret;

	for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
#ifdef CONFIG_NVRAM_CONFIG
		char buf[32];
		snprintf(buf, sizeof(buf), CFG_AUDIO_PA_CALI_RE, re[i]);
		nvram_config_set(buf, &re[i], sizeof(re[i]));

		snprintf(buf, sizeof(buf), CFG_AUDIO_PA_CALI_F0, f0[i]);
		nvram_config_set(buf, &f0[i], sizeof(f0[i]));
#endif

		LOG_INF("aw883xx-%d cali re: %d, f0: %d", i, re[i], f0[i]);
	}

	data->cali_update = 1;
	return 0;
}
#endif /* AW_CALIB */

#ifdef AW_VOLUME
static int _aw883xx_dev_set_volume(const struct device *dev, int volume)
{
	struct pa_data *data = dev->data;
	uint32_t volume32 = -volume;

	if (data->open_cnt <= 0)
		return -EPERM;

	for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
		int ret = aw883xx_set_volume(AW_DEV_0 + i, volume32);
		if (ret)
			return ret;
	}

	return 0;
}

static int _aw883xx_dev_get_volume(const struct device *dev, int *volume)
{
	struct pa_data *data = dev->data;
	uint32_t volume32 = 0;

	if (data->open_cnt <= 0)
		return -EPERM;

	aw883xx_get_volume(AW_DEV_0, &volume32);
	*volume = -((int)volume32);
	return 0;
}
#endif /* AW_VOLUME */

#ifdef AW_FADE
static int _aw883xx_dev_set_fade(const struct device *dev,
		enum audio_pa_fade_dir dir, uint32_t time, uint32_t step)
{
	struct pa_data *data = dev->data;
	if (data->open_cnt <= 0)
		return -EPERM;

	for (int i = 0; i < ARRAY_SIZE(aw_init_info); i++) {
		int ret = aw883xx_set_fade_time(AW_DEV_0 + i, time);
		if (ret)
			return ret;

		if (step > 0)
			aw883xx_set_fade_step(AW_DEV_0 + i, step);
	}

	return 0;
}
#endif /* AW_FADE */

static int _aw883xx_dev_init(const struct device *dev)
{
	const struct pa_config *config = dev->config;

	if (!device_is_ready(config->i2c_dev)) {
		LOG_ERR("I2C dev not ready");
		return -ENODEV;
	}

	if (!device_is_ready(DEVICE_DT_GET(DT_NODELABEL(I2S_BUS)))) {
		LOG_ERR("I2S dev not ready");
		return -ENODEV;
	}

	for (int i = 0; i < ARRAY_SIZE(config->reset_gpios); i++) {
		if (!gpio_is_ready_dt(&config->reset_gpios[i])) {
			LOG_ERR("GPIO dev not ready");
			return -ENODEV;
		}

		gpio_pin_configure_dt(&config->reset_gpios[i], GPIO_OUTPUT_LOW);
	}

	if (gpio_is_ready_dt(&config->power_gpio)) {
		gpio_pin_configure_dt(&config->power_gpio, GPIO_OUTPUT_HIGH);
	}

	LOG_INF("aw883xx PA init done\n");
	return 0;
}

#ifdef CONFIG_PM_DEVICE

static int _aw883xx_pm_action(const struct device *dev, enum pm_device_action action)
{
	const struct pa_config *config = dev->config;
	struct pa_data *data = dev->data;
	int ret = 0;

	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		if (data->open_cnt > 0) {
			ret = -EBUSY;
		} else {
			for (int i = 0; i < ARRAY_SIZE(config->reset_gpios); i++) {
				gpio_pin_configure_dt(&config->reset_gpios[i], GPIO_DISCONNECTED);
			}

			if (gpio_is_ready_dt(&config->power_gpio)) {
				gpio_pin_configure_dt(&config->power_gpio, GPIO_DISCONNECTED);
			}

			data->inited = 0;
		}
		break;

	case PM_DEVICE_ACTION_RESUME:
		for (int i = 0; i < ARRAY_SIZE(config->reset_gpios); i++) {
			gpio_pin_configure_dt(&config->reset_gpios[i], GPIO_OUTPUT_LOW);
		}

		if (gpio_is_ready_dt(&config->power_gpio)) {
			gpio_pin_configure_dt(&config->power_gpio, GPIO_OUTPUT_HIGH);
		}
		break;

	case PM_DEVICE_ACTION_TURN_OFF:
	default:
		break;
	}

	return ret;
}
#endif /* CONFIG_PM_DEVICE */

/**********************
 *  DEVICE DEFINITION
 **********************/

static const struct audio_pa_driver_api pa_driver_api = {
	.open = _aw883xx_dev_open,
	.close = _aw883xx_dev_close,
	.start = _aw883xx_dev_start,
	.stop = _aw883xx_dev_stop,
#ifdef AW_CALIB
	.calibrate = _aw883xx_dev_calibrate,
#endif
#ifdef AW_VOLUME
	.set_volume = _aw883xx_dev_set_volume,
	.get_volume = _aw883xx_dev_get_volume,
#endif
#ifdef AW_FADE
	.set_fade = _aw883xx_dev_set_fade,
#endif
};

static const struct pa_config pa_config = {
	.i2c_dev = DEVICE_DT_GET(DT_INST_PHANDLE(0, i2c_bus)),
	.power_gpio = GPIO_DT_SPEC_INST_GET_OR(0, power_gpios, {}),
	.reset_gpios = {
		DT_FOREACH_PROP_ELEM_SEP(DT_DRV_INST(0), reset_gpios, GPIO_DT_SPEC_GET_BY_IDX, (,))
	},
};

static struct pa_data pa_data;

#if DT_NODE_HAS_STATUS(DT_DRV_INST(0), okay)
PM_DEVICE_DT_INST_DEFINE(0, _aw883xx_pm_action);
DEVICE_DT_INST_DEFINE(0, &_aw883xx_dev_init, PM_DEVICE_DT_INST_GET(0),
		&pa_data, &pa_config, POST_KERNEL, 70, &pa_driver_api);
#endif
