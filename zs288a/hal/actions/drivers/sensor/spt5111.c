/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Sensor driver for Actions SoC
 */

/*****************************************************************************
* Included header files
*****************************************************************************/

#include <zephyr/logging/log.h>
#include "sensor_common.h"

LOG_MODULE_REGISTER(weardet_spt5111, LOG_LEVEL_INF);

#define DT_DRV_SENSOR   DT_NODELABEL(weardet_spt5111)
#define DRV_SENSOR_DEV  DEVICE_DT_GET(DT_DRV_SENSOR)
#define DRV_SENSOR_SPEC (DRV_SENSOR_DEV->config)

/*****************************************************************************
* Macro using #define
*****************************************************************************/

#define SPT5111_DEV_ADDR    0x60
#define TOUCH_REG_BASE      0xF000

#define ADDR_EVENT          0
#define ADDR_RESERVE        1
#define ADDR_TYPE           2
#define ADDR_VERSION        3

#define ADDR_TEST_MODE      4
#define BIT_TEST_EN         0x01

#define ADDR_CTRL           5
#define BIT_RE_INIT         0x01
#define BIT_EEP_SAVE        0x02
#define BIT_EEP_CLEAR       0x80

#define ADDR_REF1_PRD_THL   6
#define ADDR_REF1_PRD_THH   7
#define ADDR_REF1_PRU_THL   8
#define ADDR_REF1_PRU_THH   9
#define ADDR_REF1_AGAIN     10

#define ADDR_EAR1_PRD_THL   11
#define ADDR_EAR1_PRD_THH   12
#define ADDR_EAR1_PRU_THL   13
#define ADDR_EAR1_PRU_THH   14
#define ADDR_EAR1_AGAIN     15

#define ADDR_REF2_PRD_THL   16
#define ADDR_REF2_PRD_THH   17
#define ADDR_REF2_PRU_THL   18
#define ADDR_REF2_PRU_THH   19
#define ADDR_REF2_AGAIN     20

#define ADDR_EAR2_PRD_THL   21
#define ADDR_EAR2_PRD_THH   22
#define ADDR_EAR2_PRU_THL   23
#define ADDR_EAR2_PRU_THH   24
#define ADDR_EAR2_AGAIN     25

#define ADDR_SLIDE1_PRD_THL 26
#define ADDR_SLIDE1_PRD_THH 27
#define ADDR_SLIDE1_PRU_THL 28
#define ADDR_SLIDE1_PRU_THH 29
#define ADDR_SLIDE1_AGAIN   30

#define ADDR_SLIDE2_PRD_THL 31
#define ADDR_SLIDE2_PRD_THH 32
#define ADDR_SLIDE2_PRU_THL 33
#define ADDR_SLIDE2_PRU_THH 34
#define ADDR_SLIDE2_AGAIN   35

#define ADDR_SLIDE3_PRD_THL 36
#define ADDR_SLIDE3_PRD_THH 37
#define ADDR_SLIDE3_PRU_THL 38
#define ADDR_SLIDE3_PRU_THH 39
#define ADDR_SLIDE3_AGAIN   40

#define ADDR_RESERVE_PRD_THL 41
#define ADDR_RESERVE_PRD_THH 42
#define ADDR_RESERVE_PRU_THL 43
#define ADDR_RESERVE_PRU_THH 44
#define ADDR_RESERVE_AGAIN   45

#define ADDR_REF1_PIN       46
#define ADDR_EAR1_PIN       47
#define ADDR_REF2_PIN       48
#define ADDR_EAR2_PIN       49
#define ADDR_SLIDE1_PIN     50
#define ADDR_SLIDE2_PIN     51
#define ADDR_SLIDE3_PIN     52
#define ADDR_RESERVE_PIN    53

#define ADDR_REF1_RATIO     54
#define ADDR_REF2_RATIO     55

#define ADDR_MUTI_PRD_THL   56
#define ADDR_MUTI_PRD_THH   57
#define ADDR_NOISE_BASE_L   58
#define ADDR_NOISE_BASE_H   59
#define ADDR_SLIDE_DISTANCE 60
#define ADDR_KEY_DEB        61
#define ADDR_KEY_RELEASE    62
#define ADDR_KEY_LONG_L     63
#define ADDR_KEY_LONG_H     64
#define ADDR_EAR_MODE_SET   65
#define ADDR_SCAN_FREQ_OFFSET 66

/*****************************************************************************
* Private constant and macro definitions using #define
*****************************************************************************/

//固件类型02, 版本号01
#define SPT5111_FIRMWARE_TYPE       0x02
#define SPT5111_FIRMWARE_VERSION    0x01

#define EAR_MODE_SINGLE  0  //单入耳配置选择，1选择单入耳配置 0 选择双入耳配置

/****************************************************************************
 * Private Types
 ****************************************************************************/

typedef enum {
    EVENT_NOKEY       = 0,
    EVENT_SINGLE      = 1,
    EVENT_DOUBLE      = 2,
    EVENT_TRIPLE      = 3,
    EVENT_QUAD        = 4,
    EVENT_PENTA       = 5,
    EVENT_LONG        = 6,

    EVENT_SLIDE_LEFT  = 7,
    EVENT_SLIDE_RIGHT = 8,
    EVENT_EAR_IN      = 9,
    EVENT_EAR_OUT     = 10,

    EVENT_PRESSDOWN   = 11,
    EVENT_PRESSUP     = 12,
} GESTURE_EVENT_ENUM;

struct sensor_spt5111_data {
	struct sensor_drv_common common;
	struct k_work work;
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

/****************************************************************************
 * Private Data
 ****************************************************************************/

#if (EAR_MODE_SINGLE == 1) //单入耳配置
//适配DEMO SINGLE_DIFF_EAR+4SNS_SLIDE_V1
static uint8_t spt5111_touch_params_T02V01[61]=
{
    //入耳阈值,模拟增益
    0x20, 0x4E, 0x50, 0x46, 3,//REF1通道 按下阈值20000,抬起阈值18000,模拟增益16倍
    0xDC, 0x05, 0xE8, 0x03, 3,//EAR1通道 按下阈值1500, 抬起阈值1000, 模拟增益16倍
    0x20, 0x4E, 0x50, 0x46, 0,//REF2通道 按下阈值20000,抬起阈值18000,模拟增益2倍
    0x20, 0x4E, 0x50, 0x46, 0,//EAR2通道 按下阈值20000,抬起阈值18000,模拟增益2倍

    //滑动阈值,模拟增益
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE1通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE2通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE3通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE4通道,按下阈值2000,抬起阈值1800, 模拟增益16倍

    //引脚绑定
    3, 0, 7, 7, 9, 12, 14, 2, //REF1绑定SNS3, EAR1绑定SNS0, REF2绑定SNS7, EAR2绑定SNS7, SLIDE1绑定SNS9, SLIDE2绑定SNS12, SLIDE3绑定SNS14, SLIDE4绑定SNS2

    //补偿比例
    2, 0,                     //REF1补偿比例为1, REF2补偿比例为0.5

    //多击/滑条算法参数设定
    0xAC, 0x0D,               //滑条总信号阈值3500
    0x2C, 0x01,               //滑条单通道底噪300
    33, 2, 45,                //滑动距离33, 按下消抖20ms, 双击间隔450ms //设置base10ms
    0xC8, 0x00,               //长按时间2s //设置base10ms
	0x01, 0x00,               //入耳模式为单入双出, 充放电频率偏移0
};

#else //双入耳配置

//适配DEMO DOUBLE_DIFF_EAR+4SNS_SLIDE_V1
static uint8_t spt5111_touch_params_T02V01[61]=
{
    //入耳阈值,模拟增益
    0x20, 0x4E, 0x50, 0x46, 3,//REF1通道 按下阈值20000,抬起阈值18000,模拟增益16倍
    0xDC, 0x05, 0xE8, 0x03, 3,//EAR1通道 按下阈值1500, 抬起阈值1000, 模拟增益16倍
    0x20, 0x4E, 0x50, 0x46, 3,//REF2通道 按下阈值20000,抬起阈值18000,模拟增益16倍
    0xDC, 0x05, 0xE8, 0x03, 3,//EAR2通道 按下阈值1500, 抬起阈值1000, 模拟增益16倍

    //滑动阈值,模拟增益
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE1通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE2通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE3通道,按下阈值2000,抬起阈值1800, 模拟增益16倍
    0xD0, 0x07, 0x08, 0x07, 3,//SLIDE4通道,按下阈值2000,抬起阈值1800, 模拟增益16倍

    //引脚绑定
    3, 0, 2, 1, 9, 12, 13, 14, //REF1绑定SNS3, EAR1绑定SNS0, REF2绑定SNS2, EAR2绑定SNS1, SLIDE1绑定SNS9, SLIDE2绑定SNS12, SLIDE3绑定SNS13, SLIDE4绑定SNS14

    //补偿比例
    2, 2,                     //REF1补偿比例为1, REF2补偿比例为1

    //多击/滑条算法参数设定
    0xAC, 0x0D,               //滑条总信号阈值3500
    0x2C, 0x01,               //滑条单通道底噪300
    33, 2, 45,                //滑动距离33, 按下消抖20ms, 双击间隔450ms //设置base10ms
    0xC8, 0x00,               //长按时间2s //设置base10ms
	0x01, 0x00,               //入耳模式为单入双出, 充放电频率偏移0
};

#endif /* EAR_MODE_SINGLE == 1 */

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/*****************************************************************************
* read touch point functions
*****************************************************************************/

static int _i2c_async_read_event_cb(void *cb_data, struct i2c_msg *msgs,
					uint8_t num_msgs, bool is_err)
{
	const struct device *dev = cb_data;
	struct sensor_spt5111_data *data = dev->data;
	struct input_value val;

	if (is_err) {
		LOG_ERR("i2c read err\n");
		goto fail_exit;
	}

	val.sensor.event  = *(uint8_t *)msgs->buf;
	LOG_INF("touch %u\n", val.sensor.event);

	if (data->common.notify_cb) {
		data->common.notify_cb((struct device *)dev, &val);
	}

fail_exit:
	return 0;
}

static void _weardet_read_event(const struct device *dev)
{
	static uint16_t reg_addr = TOUCH_REG_BASE + ADDR_EVENT;
	static uint8_t event = 0;
	int ret = 0;

	ret = sensor_i2c_write_async_dt(dev->config, &reg_addr, 2,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	ret = sensor_i2c_read_async_dt(dev->config, &event, sizeof(event),
				_i2c_async_read_event_cb, (void *)dev);
	if (ret)
		goto out_exit;

out_exit:
	return;
}

/*****************************************************************************
* init sequence functions
*****************************************************************************/

static int _weardet_init_touch(const struct device *dev)
{
    uint8_t reg_buffer[61];
    uint8_t ret = 0;

	if (sensor_i2c_reg16_read_dt(dev->config, (TOUCH_REG_BASE + ADDR_VERSION), &ret, 1))
		return -1;

	LOG_DBG("spt5111 firmware version: 0x%02x\n", ret);

	if (sensor_i2c_reg16_read_dt(dev->config, (TOUCH_REG_BASE + ADDR_TYPE), &ret, 1))
		return -1;

	LOG_DBG("spt5111 firmware type: 0x%02x\n", ret);

    if (ret != SPT5111_FIRMWARE_TYPE) {
        LOG_ERR("spt5111 firmware is not type T02\n");
        return - 1;
    }

	if (sensor_i2c_reg16_read_dt(dev->config, (TOUCH_REG_BASE + ADDR_REF1_PRD_THL), reg_buffer, 61))
		return -1;

    /* 对比I2C EEPROM中的配置与本地配置 */
    ret = memcmp(reg_buffer, spt5111_touch_params_T02V01, 61);
	if (ret) {
        sensor_i2c_reg16_write_dt(dev->config, (TOUCH_REG_BASE + ADDR_REF1_PRD_THL), spt5111_touch_params_T02V01, 61);
        ret = BIT_RE_INIT | BIT_EEP_SAVE; /* 触摸重新初始化,并将参数保存到EEPROM, 写EEPROM IC会暂停运行100ms以上 */
        k_msleep(150);
        sensor_i2c_reg16_write_dt(dev->config, (TOUCH_REG_BASE + ADDR_CTRL), &ret, 1);
        LOG_INF("spt5111 touch params update completed!\n");
	} else {
		LOG_INF("spt5111 touch params is already latest\n");
	}

	return 0;
}

static void _weardet_init_work_handler(struct k_work *work)
{
	sensor_set_power_dt(DRV_SENSOR_SPEC, true);

	if (_weardet_init_touch(DRV_SENSOR_DEV)) {
		LOG_ERR("spt5111 init failed\n");
		return;
	}

	sensor_drv_enable(DRV_SENSOR_DEV);
}

/*****************************************************************************
* interrupt callback
*****************************************************************************/

static void _sensor_spt5111_gpio_handler(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	_weardet_read_event(DRV_SENSOR_DEV);
}

/*****************************************************************************
* device API implemention
*****************************************************************************/

static int _sensor_spt5111_init(const struct device *dev)
{
	struct sensor_spt5111_data *data = dev->data;

	if (sensor_io_init_dt(dev->config, &data->common.int_gpio_cb, _sensor_spt5111_gpio_handler))
		return -ENODEV;

	k_work_init(&data->work, _weardet_init_work_handler);
	k_work_submit_to_queue(sensor_work_q_get(), &data->work);
	return 0;
}

#ifdef CONFIG_PM_DEVICE
static int _sensor_spt5111_pm_action(const struct device *dev, enum pm_device_action action)
{
	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		if (sensor_drv_get_enable_cnt(dev) > 0)
			sys_s3_wksrc_set(SLEEP_WK_SRC_GPIO);
		break;
	case PM_DEVICE_ACTION_RESUME:
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		break;
	default:
		break;
	}

	return 0;
}
#endif /* CONFIG_PM_DEVICE */

static const struct input_dev_driver_api sensor_spt5111_api = {
	.enable = sensor_drv_enable,
	.disable = sensor_drv_disable,
	.register_notify = sensor_drv_register_notify,
	.unregister_notify = sensor_drv_unregister_notify,
};

static struct sensor_spt5111_data sensor_spt5111_data;
static struct sensor_dt_spec sensor_spt5111_config = SENSOR_DT_SPEC_GET(DT_DRV_SENSOR);

#if DT_NODE_HAS_STATUS(DT_DRV_SENSOR, okay)
PM_DEVICE_DT_DEFINE(DT_DRV_SENSOR, _sensor_spt5111_pm_action);
DEVICE_DT_DEFINE(DT_DRV_SENSOR, &_sensor_spt5111_init, PM_DEVICE_DT_GET(DT_DRV_SENSOR),
		&sensor_spt5111_data, &sensor_spt5111_config, POST_KERNEL, 60, &sensor_spt5111_api);
#endif
