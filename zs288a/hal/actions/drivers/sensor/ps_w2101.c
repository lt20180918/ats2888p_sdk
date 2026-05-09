/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ALS Sensor driver for Actions SoC
 */

/*****************************************************************************
* Included header files
*****************************************************************************/

#include <zephyr/logging/log.h>
#include "sensor_common.h"

LOG_MODULE_REGISTER(ps_w2101, LOG_LEVEL_INF);

#define DT_DRV_SENSOR   DT_NODELABEL(ps_w2101)
#define DRV_SENSOR_DEV  DEVICE_DT_GET(DT_DRV_SENSOR)
#define DRV_SENSOR_SPEC (DRV_SENSOR_DEV->config)

/*****************************************************************************
* Macro using #define
*****************************************************************************/

#define CONFIG_SENSOR_PROC_USE_WORKQ  0

/*****************************************************************************
 * W2101 register
 *****************************************************************************/

//Define which IC slave address to R/W
#define FORWARD
//#define BACKWARD

#define W2101_FORWARD_SLAVE_ADDR         0x28
#define W2101_BACKWARD_SLAVE_ADDR         0x29
#ifdef FORWARD
#define SLAVE_ADDR W2101_FORWARD_SLAVE_ADDR
#elif defined BACKWARD
#define SLAVE_ADDR W2101_BACKWARD_SLAVE_ADDR
#endif

//register address
#define W2101_REG_STATE            0x00
#define W2101_REG_WAIT_H           0x02
#define W2101_REG_WAIT_L           0x03
#define W2101_REG_PRST             0x04
#define W2101_REG_IT               0x05
#define W2101_REG_SEG              0x07
#define W2101_REG_IT_CAP           0x09
#define W2101_REG_GAIN             0x0A
#define W2101_REG_IRDR             0x0B
#define W2101_REG_CALC1            0x10
#define W2101_REG_CALC2            0x11
#define W2101_REG_CALC3            0x12
#define W2101_REG_INTCFG1          0x13
#define W2101_REG_INTCFG2          0x15
#define W2101_REG_INTFLG           0x16
#define W2101_REG_THDH1            0x17
#define W2101_REG_THDH2            0x18
#define W2101_REG_THDL1            0x19
#define W2101_REG_THDL2            0x1A
#define W2101_REG_CHIPID           0x3E
#define W2101_REG_OFSH             0x5E
#define W2101_REG_OFSL             0x5F
#define W2101_REG_DATAH            0x60
#define W2101_REG_DATAL            0x61
#define W2101_REG_SWRST            0x80
#define W2101_REG_I2C_WDT          0x81

/*W2101_STATE_VALUE*/
#define W2101_EN_PS                0x01
#define W2101_DIS_PD               0x00
#define W2101_NEAR_PD              0x10
#define W2101_FAR_PD               0x20
#define W2101_BOTH_PD              0x31

/*W2101_IT_VALUE*/
#define W2101_IT_3US                  0x01
#define W2101_IT_6US                  0x02
#define W2101_IT_12US                 0x04
#define W2101_IT_24US                 0x08

/*W2101_REG_SEG VALUE*/
#define W2101_SEG_PSMODE_DISABLE      0x00
#define W2101_SEG_PSMODE_SEG          0x01
#define W2101_SEG_PSMODE_ALTER_SEG    0x10

/*W2101_REG_IT_CAP_VALUE*/
#define W2101_REG_IT_CAP_150TF        0x00
#define W2101_REG_IT_CAP_300TF        0x01
#define W2101_REG_IT_CAP_600TF        0x10

/*W2101_REG_CALC1 VALUE*/
#define W2101_REG_CALC1_DISABLE       0x00
#define W2101_REG_CALC1_LOCAL_AVG     0x01
#define W2101_REG_CALC1_GLOBAL_AVG    0x02

/*W2101_REG_CALC2 VALUE*/
#define W2101_REG_CALC2_LOCAL_DIV_1   0x00
#define W2101_REG_CALC2_LOCAL_DIV_2   0x01
#define W2101_REG_CALC2_LOCAL_DIV_4   0x02
#define W2101_REG_CALC2_LOCAL_DIV_8   0x03
#define W2101_REG_CALC2_LOCAL_DIV_16  0x04
#define W2101_REG_CALC2_LOCAL_DIV_32  0x05
#define W2101_REG_CALC2_LOCAL_DIV_64  0x06
#define W2101_REG_CALC2_LOCAL_DIV_128 0x07

#define W2101_REG_CALC2_LOCAL_SUM_1   0x00
#define W2101_REG_CALC2_LOCAL_SUM_2   0x10
#define W2101_REG_CALC2_LOCAL_SUM_4   0x20
#define W2101_REG_CALC2_LOCAL_SUM_8   0x30
#define W2101_REG_CALC2_LOCAL_SUM_16  0x40
#define W2101_REG_CALC2_LOCAL_SUM_32  0x50
#define W2101_REG_CALC2_LOCAL_SUM_64  0x60
#define W2101_REG_CALC2_LOCAL_SUM_128 0x70

/*W2101_REG_CALC3 VALUE*/
#define W2101_REG_CALC3_GLOBAL_DIV_1  0x00
#define W2101_REG_CALC3_GLOBAL_DIV_2  0x01
#define W2101_REG_CALC3_GLOBAL_DIV_4  0x02
#define W2101_REG_CALC3_GLOBAL_DIV_8  0x03

/*W2101_GAIN_VALUE, squre of 2 = 2^ W2101_GAIN_x */
#define W2101_GAIN_1X                  0x0
#define W2101_GAIN_2X                  0x1
#define W2101_GAIN_4X                  0x2
#define W2101_GAIN_8X                  0x3
#define W2101_GAIN_16X                 0x4
#define W2101_GAIN_32X                 0x5
#define W2101_GAIN_64X                 0x6
#define W2101_GAIN_128X                0x7
#define W2101_GAIN_256X                0x8
#define W2101_GAIN_512X                0x9
#define W2101_GAIN_1024X               0xA
#define W2101_GAIN_2048X               0xB

/*W2101_REG_INTCFG1 value*/
#define W2101_EN_SAI                    0x1

/*W2101_REG_INTCFG2 value*/
#define W2101_EN_PS_INT                 0x1
#define W2101_EN_PS_DR_INT              0x4
#define W2101_EN_INVALID_PS_INT         0x8
#define W2101_PS_MAPPING_INT            0x10
#define W2101_PS_MAPPING_OUT_WINDOW_INT 0x20

/* W2101_REG_SWRST ,any value*/
#define W2101_SWRST_VAL           0xB6

/* W2101_REG_WDT */
#define W2101_I2C_WDT_EN          0x01

/* REG_CHIPID */
#define W2101_ID                  0x54

/*****************************************************************************
* Private constant and macro definitions using #define
*****************************************************************************/

/****************************************************************************
 * Private Types
 ****************************************************************************/

typedef struct stkw2101_register_table {
	uint8_t address;
	uint8_t value;
} stkw2101_register_table;

struct sensor_w2101_data {
	struct sensor_drv_common common;
	struct k_work init_work;
#if CONFIG_SENSOR_PROC_USE_WORKQ
	struct k_work proc_work;
#endif
	uint8_t ps_flag;
	uint8_t data_l;
	uint8_t data_h;
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

void ps_init(void);
uint8_t ps_get_ChipID(bool isAlt);
uint8_t ps_flag(void);
void ps_get_data(uint16_t *ps_data);
void ps_enable(void);
void ps_reset_Seg(void);
void ps_clear_interrupt(void);

/*****************************************************************************
* Private variables
*****************************************************************************/

static const stkw2101_register_table stkw2101_default_register_table[] = {
	//set Wait = 49.92ms, wait register value multiple 0.768ms
	{W2101_REG_WAIT_H, 0x00},
	{W2101_REG_WAIT_L, 0x41},

	//set IT = 6us, IT register value  mutiple 3us
	{W2101_REG_IT, W2101_IT_6US},

	//set to segment_A mode and 8 cycles
	{W2101_REG_SEG, W2101_SEG_PSMODE_ALTER_SEG|0x7},
	//total IT = 6us * 8 = 48us

	//Integration capacitor setting
	{W2101_REG_IT_CAP, W2101_REG_IT_CAP_300TF},

	//set Gain = 16X
	{W2101_REG_GAIN, W2101_GAIN_16X},

	//set IRDR = 10.9mA , IRDR= (W2101_REG_IRDR + 1) * 1.5625mA
	{W2101_REG_IRDR, 0x06},

	//set global AVG
	{W2101_REG_CALC1, W2101_REG_CALC1_GLOBAL_AVG},
	{W2101_REG_CALC3, W2101_REG_CALC3_GLOBAL_DIV_8},

	//Threshold
	//Near threshold =0x1838
	{W2101_REG_THDH1, 0x18},
	{W2101_REG_THDH2, 0x38},

	//Far threshold =0x1770
	{W2101_REG_THDL1, 0x17},
	{W2101_REG_THDL2, 0x70},

#ifdef EN_SAI
	//Remember clear interrupt flag when interrupt after sleep
	{W2101_REG_INTCFG1, W2101_EN_SAI},
#endif

	//Enable intterupt & mapping to interrupt
	{W2101_REG_INTCFG2, W2101_EN_PS_INT | W2101_PS_MAPPING_INT},

	//Watchdog , avoid i2c lock
	{W2101_REG_I2C_WDT, W2101_I2C_WDT_EN},
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/*****************************************************************************
* IO read/write
*****************************************************************************/

static int STK_readRegister(uint8_t regAddr, uint8_t *regData, bool isAlt)
{
	assert(isAlt == false);

	int ret = sensor_i2c_reg8_read_byte_dt(DRV_SENSOR_SPEC, regAddr, regData);
	return ret ? false : true;

/*
	bool status;
	if (isAlt) {
		status = stk_oper.STK_I2CRead(W2101_BACKWARD_SLAVE_ADDR << 1, regAddr, regData, 1);
	} else {
		status = stk_oper.STK_I2CRead(SLAVE_ADDR << 1, regAddr, regData, 1);
	}

	return status;
*/
}

static bool STK_writeRegister(uint8_t regAddr, uint8_t regData, bool isAlt)
{
	assert(isAlt == false);

	int ret = sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, regAddr, regData);
	return ret ? false : true;

/*
	bool status;
	if (isAlt) {
		status = stk_oper.STK_I2CWrite(W2101_BACKWARD_SLAVE_ADDR << 1, regAddr, &regData, 1);
	} else {
		status = stk_oper.STK_I2CWrite(SLAVE_ADDR << 1, regAddr, &regData, 1);
	}

	return status;
*/
}

/*****************************************************************************
* interrupt callback
*****************************************************************************/

#if !CONFIG_SENSOR_PROC_USE_WORKQ
static int _i2c_async_read_event_cb(void *cb_data, struct i2c_msg *msgs,
					uint8_t num_msgs, bool is_err)
{
	const struct device *dev = cb_data;
	struct sensor_w2101_data *data = dev->data;
	struct input_value val;

	if (is_err) {
		LOG_ERR("i2c read err\n");
		goto fail_exit;
	}

	/* Object near/far flag: 0 obj in near state; 1 obj in far state */
	val.sensor.event  = (data->ps_flag & BIT(1)) ? 1 : 0;
	val.sensor.param = (data->data_h << 8) | data->data_l;

	LOG_INF("ps %u-%u\n", val.sensor.event, val.sensor.param);

	if (data->common.notify_cb) {
		data->common.notify_cb((struct device *)dev, &val);
	}

fail_exit:
	return 0;
}
#endif /* !CONFIG_SENSOR_PROC_USE_WORKQ */

static void _sensor_w2101_gpio_handler(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	const struct device *dev = DRV_SENSOR_DEV;
	struct sensor_w2101_data *data = dev->data;

#if CONFIG_SENSOR_PROC_USE_WORKQ
	k_work_submit_to_queue(sensor_work_q_get(), &data->proc_work);
#else
	static uint8_t reg_l = W2101_REG_DATAL;
	static uint8_t reg_h = W2101_REG_DATAH;
	static uint8_t intflg[2] = { W2101_REG_INTFLG, 0 };

	int ret;

	/* read intflag */
	ret = sensor_i2c_write_async_dt(DRV_SENSOR_SPEC, &intflg[0], 1,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	ret = sensor_i2c_read_async_dt(DRV_SENSOR_SPEC, &data->ps_flag, 1,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	/* read data high byte */
	ret = sensor_i2c_write_async_dt(DRV_SENSOR_SPEC, &reg_h, 1,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	ret = sensor_i2c_read_async_dt(DRV_SENSOR_SPEC, &data->data_h, 1,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	/* read data low byte */
	ret = sensor_i2c_write_async_dt(DRV_SENSOR_SPEC, &reg_l, 1,
				sensor_i2c_async_dummy_cb, (void *)dev);
	if (ret)
		goto out_exit;

	ret = sensor_i2c_read_async_dt(DRV_SENSOR_SPEC, &data->data_l, 1,
				_i2c_async_read_event_cb, (void *)dev);
	if (ret)
		goto out_exit;

	/* clear interrupt */
	sensor_i2c_write_async_dt(DRV_SENSOR_SPEC, intflg, 2,
			sensor_i2c_async_dummy_cb, (void *)dev);

out_exit:
	return;
#endif /* CONFIG_SENSOR_PROC_USE_WORKQ */
}

/*****************************************************************************
* init sequence functions
*****************************************************************************/

void ps_init(void)
{
	uint8_t reg_count, reg_index;
	uint8_t addr, data;

	STK_writeRegister(W2101_REG_SWRST, W2101_SWRST_VAL, false);

	k_msleep(30);

	reg_count = sizeof(stkw2101_default_register_table) / sizeof(stkw2101_register_table);
	for (reg_index = 0; reg_index < reg_count; reg_index++) {
		addr = stkw2101_default_register_table[reg_index].address;
		data = stkw2101_default_register_table[reg_index].value;
		STK_writeRegister(addr, data, false);
	}
}

//Assume the SDA&SCL is forward connection
uint8_t ps_get_ChipID(bool isAlt)
{
	uint8_t regData = 0;
	STK_readRegister(W2101_REG_CHIPID, &regData, isAlt);
	return regData;
}

uint8_t ps_flag(void)
{
	uint8_t regData = 0;
	STK_readRegister(W2101_REG_INTFLG, &regData, false);
	return regData;
}

void ps_enable(void)
{
	STK_writeRegister(W2101_REG_STATE, W2101_EN_PS | W2101_FAR_PD, false);
}

void ps_reset_Seg(void)
{
	uint8_t regData = 0;

	STK_readRegister(W2101_REG_SEG, &regData, false);
	STK_writeRegister(W2101_REG_SEG, regData, false);

	STK_readRegister(W2101_REG_IT_CAP, &regData, false);
	STK_writeRegister(W2101_REG_IT_CAP, regData, false);
}

void ps_get_data(uint16_t *ps_data)
{
	uint8_t dataL = 0;
	uint8_t dataH = 0;

	STK_readRegister(W2101_REG_DATAH, &dataH, false);
	STK_readRegister(W2101_REG_DATAL, &dataL, false);

	*ps_data = dataH << 8 | dataL;
}

void ps_clear_interrupt(void)
{
	uint8_t regData = 0;
	STK_readRegister(W2101_REG_INTFLG, &regData, false);
	STK_writeRegister(W2101_REG_INTFLG, regData & ~(0x001), false);
}

static void _sensor_init_work_handler(struct k_work *work)
{
	sensor_set_power_dt(DRV_SENSOR_SPEC, true);

	ps_init();
	ps_enable();

	sensor_drv_enable(DRV_SENSOR_DEV);
}

#if CONFIG_SENSOR_PROC_USE_WORKQ
static void _sensor_proc_work_handler(struct k_work *work)
{
	const struct device *dev = DRV_SENSOR_DEV;
	struct sensor_w2101_data *data = dev->data;
	struct input_value val;

	STK_readRegister(W2101_REG_INTFLG, &data->ps_flag, false);
	STK_readRegister(W2101_REG_DATAH, &data->data_h, false);
	STK_readRegister(W2101_REG_DATAL, &data->data_l, false);
	STK_writeRegister(W2101_REG_INTFLG, data->ps_flag & ~(0x001), false);

	/* Object near/far flag: 0 obj in near state; 1 obj in far state */
	val.sensor.event  = (data->ps_flag & BIT(1)) ? 1 : 0;
	val.sensor.param = (data->data_h << 8) | data->data_l;

	LOG_INF("ps %u-%u\n", val.sensor.event, val.sensor.param);

	if (data->common.notify_cb) {
		data->common.notify_cb((struct device *)dev, &val);
	}
}
#endif /* CONFIG_SENSOR_PROC_USE_WORKQ */

/*****************************************************************************
* device API implemention
*****************************************************************************/

static int _sensor_w2101_init(const struct device *dev)
{
	struct sensor_w2101_data *data = dev->data;

	if (sensor_io_init_dt(dev->config, &data->common.int_gpio_cb, _sensor_w2101_gpio_handler))
		return -ENODEV;

#if CONFIG_SENSOR_PROC_USE_WORKQ
	k_work_init(&data->proc_work, _sensor_proc_work_handler);
#endif

	k_work_init(&data->init_work, _sensor_init_work_handler);
	k_work_submit_to_queue(sensor_work_q_get(), &data->init_work);
	return 0;
}

#ifdef CONFIG_PM_DEVICE
static int _sensor_w2101_pm_action(const struct device *dev, enum pm_device_action action)
{
	struct sensor_w2101_data *data = dev->data;
	int ret = 0;

	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		if (sensor_drv_get_enable_cnt(dev) <= 1) {
			sensor_drv_disable(dev);
			sensor_io_sleep_dt(dev->config);
		} else {
			ret = -1;
		}
		break;
	case PM_DEVICE_ACTION_RESUME:
		sensor_io_init_dt(dev->config, &data->common.int_gpio_cb, _sensor_w2101_gpio_handler);
		k_work_submit_to_queue(sensor_work_q_get(), &data->init_work);
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		break;
	default:
		break;
	}

	return ret;
}
#endif /* CONFIG_PM_DEVICE */

static const struct input_dev_driver_api sensor_w2101_api = {
	.enable = sensor_drv_enable,
	.disable = sensor_drv_disable,
	.register_notify = sensor_drv_register_notify,
	.unregister_notify = sensor_drv_unregister_notify,
};

static struct sensor_w2101_data sensor_w2101_data;
static struct sensor_dt_spec sensor_w2101_config =
		SENSOR_DT_SPEC_GET_INTF(DT_DRV_SENSOR, GPIO_INT_EDGE_BOTH);

#if DT_NODE_HAS_STATUS(DT_DRV_SENSOR, okay)
PM_DEVICE_DT_DEFINE(DT_DRV_SENSOR, _sensor_w2101_pm_action);
DEVICE_DT_DEFINE(DT_DRV_SENSOR, &_sensor_w2101_init, PM_DEVICE_DT_GET(DT_DRV_SENSOR),
		&sensor_w2101_data, &sensor_w2101_config, POST_KERNEL, 60, &sensor_w2101_api);
#endif
