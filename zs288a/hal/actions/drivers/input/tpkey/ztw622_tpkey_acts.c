/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief TP Keyboard driver for Actions SoC
 */

/*****************************************************************************
* Included header files
*****************************************************************************/
#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <drivers/input/input_dev.h>
#include <zephyr/logging/log.h>
#include "../../drivers/display/panel/panel_common.h"

LOG_MODULE_REGISTER(tpkey, LOG_LEVEL_INF);

#define TPNODE  DT_NODELABEL(tp)
#define PROP(prop)	DT_PROP(TPNODE, prop)
#define CONFIG_TPKEY_SLAVE_ADDR PROP(i2c_addr)
#define CONFIG_I2C_BUS_NUM PROP(i2c_bus)
#if 0
ESD 有两种实现方式：
1. 用0x00F1 IC 定时主动拉中断，若超时没拉中断需要重新给IC 上下电或拉reset复位IC
2. 驱动定时读0x001C 寄存器，返回值若不对，需要重新给IC 上下电或拉reset复位IC
一般使用第二种方式
#endif

/*****************************************************************************
* Macro using #define
*****************************************************************************/
#ifndef CONFIG_MERGE_WORK_Q
#  define CONFIG_USED_TP_WORK_QUEUE 1
#endif

// #define CONFIG_TPKEY_SLAVE_ADDR (0x20)
#define CONFIG_TPKEY_ESD_CHECK_PERIOD 3000 /* ms */
#define CONFIG_TPKEY_DEBUG_REPORT_RATE 0

/*****************************************************************************
* Private constant and macro definitions using #define
*****************************************************************************/

#define MAX_SUPPORTED_FINGER_NUM 1 /* max 10 */

//#define TOUCH_POINT_FLAG
#ifdef TOUCH_POINT_FLAG
#define TOUCH_POINT_MODE 1
#else
#define TOUCH_POINT_MODE 0
#endif

#define TOUCH_SEC_MODE			48
#define TOUCH_REF_MODE			10
#define TOUCH_NORMAL_MODE		5
#define TOUCH_DELTA_MODE		3
#define TOUCH_DND_MODE			6
#define TOUCH_PDND_MODE			11

#define TOUCH_CHECK_SHORT_MODE	14
#define CHECK_SHORT_DATA_NUM    24

/*  Other Things */
#define INIT_RETRY_CNT			3
#define I2C_SUCCESS			0
#define I2C_FAIL			1

/*------------Link  modify IC flash size 20180523-------------------*/

/* chip code */
#define ZTW523_CHIP_CODE	0xE628
#define ZTW522_CHIP_CODE	0xE532
#define ZT7548_CHIP_CODE	0xE548
#define ZT7538_CHIP_CODE	0xE538
#define ZT7554_CHIP_CODE	0xE700
#define ZTW622_CHIP_CODE    0xE622
#define ZTW623_CHIP_CODE    0xE623

/*------------Link  modify IC flash size 20180523-------------------*/

/* Register Map*/
#define BT541_SWRESET_CMD		0x0000
#define BT541_WAKEUP_CMD		0x0001

#define BT541_IDLE_CMD			0x0005
#define BT541_SLEEP_CMD			0x0004

#define BT541_CLEAR_INT_STATUS_CMD	0x0003
#define BT541_CALIBRATE_CMD		0x0006
#define BT541_SAVE_STATUS_CMD		0x0007
#define BT541_SAVE_CALIBRATION_CMD	0x0008
#define BT541_RECALL_FACTORY_CMD	0x000f

#define BT541_THRESHOLD			0x0020

#define BT541_DEBUG_REG			0x0115 /* 0~7 */

#define BT541_TOUCH_MODE		0x0010
#define BT541_CHIP_REVISION		0x0011
#define BT541_FIRMWARE_VERSION		0x0012

#define ZINITIX_USB_DETECT	0x116

#define BT541_MINOR_FW_VERSION		0x0121

#define BT541_VENDOR_ID			0x001C
#define BT541_HW_ID			0x0014

#define BT541_DATA_VERSION_REG		0x0013
#define BT541_SUPPORTED_FINGER_NUM	0x0015
#define BT541_EEPROM_INFO		0x0018
#define BT541_INITIAL_TOUCH_MODE	0x0019

#define BT541_TOTAL_NUMBER_OF_X		0x0060
#define BT541_TOTAL_NUMBER_OF_Y		0x0061

#define BT541_DELAY_RAW_FOR_HOST	0x007f

#define BT541_BUTTON_SUPPORTED_NUM	0x00B0
#define BT541_BUTTON_SENSITIVITY	0x00B2
#define BT541_DUMMY_BUTTON_SENSITIVITY	0X00C8

#define BT541_X_RESOLUTION		0x00C0
#define BT541_Y_RESOLUTION		0x00C1

#define BT541_POINT_STATUS_REG		0x0080
#define BT541_ICON_STATUS_REG		0x00AA

#define BT541_AFE_FREQUENCY		0x0100
#define BT541_DND_N_COUNT		0x0122
#define BT541_DND_U_COUNT		0x0135

#define BT541_RAWDATA_REG		0x0200

#define BT541_EEPROM_INFO_REG		0x0018

#define BT541_INT_ENABLE_FLAG		0x00f0
#define BT541_PERIODICAL_INTERRUPT_INTERVAL	0x00f1

#define BT541_BTN_WIDTH			0x016d

#define BT541_CHECKSUM_RESULT		0x012c

#define BT541_INIT_FLASH		0x01d0
#define BT541_WRITE_FLASH		0x01d1
#define BT541_READ_FLASH		0x01d2

#define ZINITIX_INTERNAL_FLAG_02		0x011e
#define ZINITIX_INTERNAL_FLAG_03		0x011f

#define TRULY_MODULE_310               1
#define TRULY_MODULE_0A0               3
#define RAW_DATA_MAX                   42
#define TP_MAX_REABUFF                 40
#define MAX_COUNT_STATUS               0xFFFFF
#define DEFAULT_N_COUNT_BIT            0x0009
#define DEFAULT_U_COUNT_BIT            0x0029
#define RAW_DELY_TIME_MS               0x14
#define RESET_CMD                      0x0001
#define MAX_COUNT_STATUS               0xFFFFF
#define DEFAULT_N_COUNT_BIT            0x0009
#define DEFAULT_U_COUNT_BIT            0x0029
#define AFE_FREQUENCY_VAL_BIT          0x00F0
#define AFE_NO_FREQUENCY_BIT           0x0019
#define DELAY_RAWDATA_VAL_BIT          0x0064
#define RAW_DATA_MODE_BIT              0x00B
#define RESET_CMD_BIT                  0x0000
#define AFE_N_COU_BIT                  0x0122
#define AFE_U_COU_BIT                  0x0135
#define AFE_NOU_COU_BIT                0x0002
#define AFE_FREQUENCY_BIT              0x0100
#define DELAY_RAWDATA_BIT              0x007f
#define TOUCH_MODE_BIT                 0x0010
#define INT_CLEAR_BIT                  0x0003
#define POINT_MODE_BIT_BIT             0x0000
#define SOFT_RESET_BIT                 0x00F8
#define RAWDATA_REG_ADDR_BIT           0x0200

#define RAWDATA_LENG                   80
#define CMD_TIMES                      0xA
#define RAW_DATA_NUM                   40

#define CHIP_OFF_DELAY                 70      /* ms */
#define CHIP_ON_DELAY                  200     /* ms */
#define FIRMWARE_ON_DELAY              150     /* ms */

/* Interrupt & status register flag bit
-------------------------------------------------
*/
#define BIT_PT_CNT_CHANGE	0
#define BIT_DOWN		1
#define BIT_MOVE		2
#define BIT_UP			3
#define BIT_PALM		4
#define BIT_PALM_REJECT		5
#define RESERVED_0		6
#define RESERVED_1		7
#define BIT_WIDTH_CHANGE	8
#define BIT_PT_NO_CHANGE	9
#define BIT_REJECT		10
#define BIT_PT_EXIST		11
#define RESERVED_2		12
#define BIT_MUST_ZERO		13
#define BIT_DEBUG		14
#define BIT_ICON_EVENT		15

/* button */
#define BIT_O_ICON0_DOWN	0
#define BIT_O_ICON1_DOWN	1
#define BIT_O_ICON2_DOWN	2
#define BIT_O_ICON3_DOWN	3
#define BIT_O_ICON4_DOWN	4
#define BIT_O_ICON5_DOWN	5
#define BIT_O_ICON6_DOWN	6
#define BIT_O_ICON7_DOWN	7

#define BIT_O_ICON0_UP		8
#define BIT_O_ICON1_UP		9
#define BIT_O_ICON2_UP		10
#define BIT_O_ICON3_UP		11
#define BIT_O_ICON4_UP		12
#define BIT_O_ICON5_UP		13
#define BIT_O_ICON6_UP		14
#define BIT_O_ICON7_UP		15

#define SUB_BIT_EXIST		0
#define SUB_BIT_DOWN		1
#define SUB_BIT_MOVE		2
#define SUB_BIT_UP		3
#define SUB_BIT_UPDATE		4
#define SUB_BIT_WAIT		5

/* Mode status */
#define	TS_USB_DETECT_BIT		0
#define	TS_SVIEW_DETECT_BIT		1
#define	TS_SENSIVE_MODE_BIT		2

/*****************************************************************************
* Private enumerations, structures and unions using typedef
*****************************************************************************/
struct tpkey_coord {
	uint16_t x;
	uint16_t y;
	uint8_t width;
	uint8_t sub_status;
#if (TOUCH_POINT_MODE == 2)
	uint8_t minor_width;
	uint8_t angle;
#endif
};

struct tpkey_point_info {
	uint16_t status;
#if (TOUCH_POINT_MODE == 1)
	uint16_t event_flag;
#else
	uint8_t finger_cnt;
	uint8_t time_stamp;
#endif
	struct tpkey_coord coord[MAX_SUPPORTED_FINGER_NUM];
};

struct tpkey_data {
	input_notify_t notify;

	const struct device *bus;
	const struct device *int_gpio;
	const struct device *power_gpio;
	const struct device *reset_gpio;

	struct gpio_callback int_gpio_cb;
	struct k_work init_work;
#if CONFIG_TPKEY_ESD_CHECK_PERIOD > 0
	struct k_work_delayable esd_check_work;
#endif

	int8_t enable_cnt;
	uint8_t inited : 1;
	uint8_t sleeping : 1;

	uint16_t chip_id;
	uint16_t vender_id;
	uint16_t fw_version;
	uint16_t fw_minor_version;
	uint16_t reg_data_version;

	struct input_value input_val;
};

struct tpkey_config {
	struct gpio_dt_spec int_cfg;
	struct gpio_dt_spec power_cfg;
	struct gpio_dt_spec reset_cfg;

	uint8_t slave_addr;
};

const struct device *tp_dev_g;

/*****************************************************************************
* Private variables/functions
*****************************************************************************/

#ifdef CONFIG_USED_TP_WORK_QUEUE
static struct k_work_q tp_workq;
K_THREAD_STACK_DEFINE(tp_workq_stack, 1280);
#endif

/*****************************************************************************
* Global variable or extern global variabls/functions
*****************************************************************************/
extern int tpkey_put_point(struct input_value *value, uint32_t timestamp);
extern int tpkey_get_last_point(struct input_value *value, uint32_t timestamp);

static void _tpkey_read_touch(const struct device *dev);
static void _tpkey_clean_touch(struct tpkey_data *tpkey);
static void _tpkey_submit_esd_check_work(const struct device *dev);
static void _tpkey_cancel_esd_check_work(const struct device *dev);

static void _tpkey_suspend(const struct device *dev);
static void _tpkey_resume(const struct device *dev);

/*Functions*/
/*****************************************************************************
* power on
*****************************************************************************/
static void _tpkey_set_power(const struct device *dev, bool is_on)
{
	const struct tpkey_config *tpcfg = dev->config;
	// struct tpkey_data *tpkey = dev->data;
  LOG_INF("_tpkey_set_power:%d\n",is_on);
	if (is_on) {
		gpio_pin_set_dt(&tpcfg->power_cfg, 1);
		gpio_pin_set_dt(&(tpcfg->reset_cfg), 1);
		k_msleep(20);
		gpio_pin_set_dt(&(tpcfg->reset_cfg), 0);
		k_msleep(100);
		gpio_pin_set_dt(&(tpcfg->reset_cfg), 1);
		k_msleep(200); /*delay 200ms,wait fw*/
	} else {
		gpio_pin_set_dt(&(tpcfg->reset_cfg), 1);
		gpio_pin_set_dt(&(tpcfg->power_cfg), 0);
	}
}

/*****************************************************************************
* control interrupt
*****************************************************************************/
static void _tpkey_irq_set_enabled(const struct device *dev, bool enabled)
{
	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
	unsigned key = irq_lock();

	if (enabled) {
		if (++tpkey->enable_cnt == 1) {
			gpio_pin_interrupt_configure(tpcfg->int_cfg.port,
					tpcfg->int_cfg.pin, GPIO_INT_EDGE_TO_ACTIVE);
		}
	} else {
		if (--tpkey->enable_cnt == 0) {
			gpio_pin_interrupt_configure(tpcfg->int_cfg.port,
					tpcfg->int_cfg.pin, GPIO_INT_DISABLE);
		}
	}

	irq_unlock(key);
}

/*****************************************************************************
* interrupt callback
*****************************************************************************/
static void _tpkey_irq_callback(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
	const struct device *dev = tp_dev_g;
	struct tpkey_data *tpkey = dev->data;
	if (tpkey->inited) {
		_tpkey_read_touch(dev);
	}
}

/*****************************************************************************
* read/write functons that might sleep
*****************************************************************************/

static int _tpkey_i2c_write(uint16_t reg, uint8_t reglen, const void *data, uint16_t datalen)
{
	const struct device *dev = tp_dev_g;
	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
	uint8_t retrycnt = 10;
	uint8_t txbuf[140];
	uint16_t txlen = reglen;
	int ret = 0;

	if (reglen == 2) {
		txbuf[0] = reg & 0xFF;
		txbuf[1] = reg >> 8;
	} else	{
		txbuf[0] = reg & 0xFF;
	}

	if (reglen + datalen > sizeof(txbuf)) {
		LOG_ERR("write len %u too large\n", reglen + datalen);
		return -ERANGE;
	}

	if (data && datalen) {
		memcpy(&txbuf[txlen], data, datalen);
		txlen += datalen;
	}

	for (; retrycnt > 0; retrycnt--) {
		ret = i2c_write(tpkey->bus, txbuf, txlen, tpcfg->slave_addr);
		if (ret) {
			LOG_ERR("i2c wr reg %x err %d\n", reg, ret);
			k_msleep(4);
		} else {
			break;
		}
	}

	return ret;
}

static inline int _tpkey_write_reg(uint16_t addr, uint16_t val)
{
	return _tpkey_i2c_write(addr, 2, &val, 2);
}

static inline int _tpkey_write_cmd(uint16_t addr)
{
	return _tpkey_i2c_write(addr, 2, NULL, 0);
}

static int _tpkey_i2c_read(uint16_t reg, uint8_t reglen, void *data, uint16_t datalen)
{
	const struct device *dev = tp_dev_g;
	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
	uint8_t regbuf[2];
	uint8_t retrycnt = 10;
	int ret = 0;

	if (reglen == 2) {
		regbuf[0] = reg & 0xFF;
		regbuf[1] = reg >> 8;
	} else {
		regbuf[0] = reg & 0xFF;
	}

	for (; retrycnt > 0; retrycnt--) {
		ret = i2c_write(tpkey->bus, regbuf, reglen, tpcfg->slave_addr);
		if (ret) {
			LOG_ERR("i2c wr err reg %x %d\n", reg, ret);
			k_msleep(4);
			continue;
		}

		ret = i2c_read(tpkey->bus, data, datalen, tpcfg->slave_addr);
		if (ret) {
			LOG_ERR("i2c rd err %d\n", ret);
			k_msleep(4);
			continue;
		}

		break;
	}

	return ret;
}

static inline int _tpkey_read_data(uint16_t reg, void *data, uint16_t datalen)
{
	return _tpkey_i2c_read(reg, 2, data, datalen);
}

/*****************************************************************************
* read touch point functions
*****************************************************************************/

static void _debug_report_rate(uint32_t timestamp)
{
#if CONFIG_TPKEY_DEBUG_REPORT_RATE
	static uint32_t report_timestamp;
	static uint8_t report_cnt;

	if (++report_cnt >= 64) {
		LOG_INF("TP period %u us\n",
				k_cyc_to_us_floor32((timestamp - report_timestamp) / report_cnt));
		report_timestamp = timestamp;
		report_cnt = 0;
	}
#endif
}

static int _i2c_async_read_point_cb(void *cb_data, struct i2c_msg *msgs,
					uint8_t num_msgs, bool is_err)
{
	const struct device *dev = tp_dev_g;
	struct tpkey_data *tpkey = dev->data;
	struct tpkey_point_info *pinfo;
	uint32_t timestamp;

	if (is_err) {
		LOG_ERR("i2c read err\n");
		goto fail_exit;
	}

	timestamp = k_cycle_get_32();

	_debug_report_rate(timestamp);

	pinfo = (void *)msgs->buf;

	if (pinfo->status & (BIT(4) |BIT(5))) {
		LOG_INF("big palm\n");

		if (tpkey->input_val.point.pessure_value) {
			tpkey->input_val.point.pessure_value = 0;
			tpkey_put_point(&tpkey->input_val, timestamp);
		}

		goto fail_exit;
	}
	if (pinfo->status & BIT(15)) {
		  LOG_INF("event_flag==icon\n");
      tpkey->input_val.point.pessure_value = 0;
      tpkey_put_point(&tpkey->input_val, timestamp);
		goto fail_exit;
  }
	tpkey->input_val.point.loc_x = pinfo->coord[0].x;
	tpkey->input_val.point.loc_y = pinfo->coord[0].y;
	tpkey->input_val.point.pessure_value =
		(pinfo->coord[0].sub_status & (BIT(SUB_BIT_DOWN) | BIT(SUB_BIT_MOVE))) ? 1 : 0;
	tpkey->input_val.point.gesture = 0;
	tpkey_put_point(&tpkey->input_val, timestamp);

	LOG_WRN("pressed %d, loc (%d %d)\n", tpkey->input_val.point.pessure_value,
			tpkey->input_val.point.loc_x, tpkey->input_val.point.loc_y);

fail_exit:
	return 0;
}

static int _i2c_async_read_gesture_cb(void *cb_data, struct i2c_msg *msgs,
					uint8_t num_msgs, bool is_err)
{
	uint16_t *gesture_flag;

	if (is_err) {
		LOG_ERR("i2c read err\n");
		goto fail_exit;
	}

	/*
	* 0x0126 手势：
	* 点击：1
	* 双击：2
	* 上划：4
	* 下划：5
	* 左划：6
	* 右划：7
	*/
	gesture_flag = (void *)msgs->buf;

	LOG_WRN("gesture %d\n", *gesture_flag);
fail_exit:
	return 0;
}

static int _i2c_async_write_cb(void *cb_data, struct i2c_msg *msgs,
					uint8_t num_msgs, bool is_err)
{
	if (is_err) {
		LOG_ERR("i2c write err\n");
	}

	return 0;
}

static void _tpkey_read_touch(const struct device *dev)
{
	static uint16_t reg_point = BT541_POINT_STATUS_REG;
	static uint16_t reg_clear = BT541_CLEAR_INT_STATUS_CMD;
	static uint16_t reg_gesture = 0x126;
	static struct tpkey_point_info point_info = { 0 };
	static uint16_t gesture_flag = 0;

	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
	int ret = 0;

	if (tpkey->sleeping) {
		ret = i2c_write_async(tpkey->bus, (void *)&reg_gesture, 2, tpcfg->slave_addr,
				      _i2c_async_write_cb, NULL);
		if (ret)
			goto out_exit;

		ret = i2c_read_async(tpkey->bus, (void *)&gesture_flag, 2,
				     tpcfg->slave_addr, _i2c_async_read_gesture_cb, NULL);
		if (ret)
			goto out_exit;
	} else {
		ret = i2c_write_async(tpkey->bus, (void *)&reg_point, 2, tpcfg->slave_addr,
				      _i2c_async_write_cb, NULL);
		if (ret)
			goto out_exit;

		ret = i2c_read_async(tpkey->bus, (void *)&point_info, sizeof(point_info),
				     tpcfg->slave_addr, _i2c_async_read_point_cb, NULL);
		if (ret)
			goto out_exit;

		if (ret)
			goto out_exit;
	}

	/* clear interrupt */
	ret = i2c_write_async(tpkey->bus, (void *)&reg_clear, 2,
				tpcfg->slave_addr, _i2c_async_write_cb, NULL);
	if (ret)
		goto out_exit;

out_exit:

  return;
}

static void _tpkey_clean_touch(struct tpkey_data *tpkey)
{
	unsigned int key = irq_lock();
	memset(&tpkey->input_val, 0, sizeof(tpkey->input_val));
	irq_unlock(key);
}

/*****************************************************************************
* raw data test
*****************************************************************************/
static int _get_raw_data(uint8_t *buff, uint16_t *len)
{
	const struct device *dev = tp_dev_g;
	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
	uint16_t i = 0;
	uint32_t cnt = 0;

	// clear garbage data
	for (i = 0; i < CMD_TIMES; i++) {
		_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
		k_msleep(1);
	}

	for (i = 0; i < CMD_TIMES; i++) {
		while (gpio_pin_get_raw(tpkey->int_gpio, tpcfg->int_cfg.pin)) {
			k_msleep(10);
			if (cnt++ > MAX_COUNT_STATUS) {
				return -1;
			}
		}

		_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
		k_msleep(1);
	}

	// get rawdata
	_tpkey_read_data(RAWDATA_REG_ADDR_BIT, buff, RAWDATA_LENG);
	*len = RAWDATA_LENG;

	// clear garbage data
	_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
	return 0;
}

static int _check_raw_data(uint16_t *readBuff)
{
	int lcm_module = TRULY_MODULE_310;
	int i = 0;

	/*
	int16_t rawMinTru[RAW_DATA_MAX] = { 6000, 6000, 6000, 6000, 6000, 6000, 6000, // raw data minimum standard
										6000, 6000, 6000, 6000, 6000, 6000, 6000,
										6000, 6000, 6000, 6000, 6000, 6000, 6000 };
	int16_t rawMaxTru[RAW_DATA_MAX] = { 13000, 13000, 13000, 13000, 13000, 13000, 13000, // raw data maximum standard
										13000, 13000, 13000, 13000, 13000, 13000, 13000,
										13000, 13000, 13000, 13000, 13000, 13000, 13000 };
*/
	uint16_t rawMinVis[RAW_DATA_MAX] = {
		2000, 2000, 2000, 2000, 2000, 2000, 2000, // raw data minimum standard
		2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000,
		2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, // raw data minimum standard
		2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000, 2000
	};

	uint16_t rawMaxVis[RAW_DATA_MAX] = {
		7000, 7000, 7000, 7000, 7000, 7000, 7000, // raw data maximum standard
		7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000,
		7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, // raw data maximum standard
		7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000, 7000
	};

	for (i = 0; i < RAW_DATA_NUM; i++) {
		if ((lcm_module == TRULY_MODULE_310) || (lcm_module == TRULY_MODULE_0A0)) {
			if ((readBuff[i] < rawMinVis[i]) || (readBuff[i] > rawMaxVis[i])) {
				LOG_ERR("readBuff test ERROR!\n");
				return 1;
			}
		}
	}

	return 0;
}

int tpkey_get_raw_data(const struct device *dev, void *buff, uint16_t *len)
{
	struct tpkey_data *tpkey = dev->data;
	int i = 0;

	if (!tpkey->inited || tpkey->sleeping)
		return 1;

	if ((buff == NULL) || (len == NULL))
		return 1;

	_tpkey_cancel_esd_check_work(dev);

	// disable irq
	_tpkey_irq_set_enabled(dev, false);
	// Reset interrupt
	_tpkey_write_cmd(BT541_SWRESET_CMD);

	// set 11 mode
	_tpkey_write_reg(AFE_N_COU_BIT, DEFAULT_N_COUNT_BIT); // write AFE DEFAULT N COUNT
	_tpkey_write_reg(AFE_U_COU_BIT, DEFAULT_U_COUNT_BIT); // write AFE DEFAULT U COUNT
	_tpkey_write_reg(AFE_FREQUENCY_BIT, AFE_FREQUENCY_VAL_BIT); // write AFE Frequency
	_tpkey_write_reg(DELAY_RAWDATA_BIT, DELAY_RAWDATA_VAL_BIT); // DELAY RAW DATA FOR HOST
	_tpkey_write_reg(TOUCH_MODE_BIT, RAW_DATA_MODE_BIT);

	// Reset interrupt
	_tpkey_write_cmd(BT541_SWRESET_CMD);

	if (0 != _get_raw_data(buff, len)) {
		// set touch mode
		_tpkey_write_reg(AFE_N_COU_BIT, RESET_CMD_BIT); // write AFE DEFAULT N COUNT
		_tpkey_write_reg(AFE_U_COU_BIT, AFE_NOU_COU_BIT); // write AFE DEFAULT U COUNT
		_tpkey_write_reg(AFE_FREQUENCY_BIT, AFE_NO_FREQUENCY_BIT); // write AFE Frequency
		_tpkey_write_reg(TOUCH_MODE_BIT, POINT_MODE_BIT_BIT);
		_tpkey_write_reg(SOFT_RESET_BIT, RESET_CMD); // rom reset
		k_msleep(CHIP_OFF_DELAY); //reset time

		// clear garbage data
		for (i = 0; i < CMD_TIMES; i++) {
			k_msleep(RAW_DELY_TIME_MS);
			_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
		}

		// enable irq
		//      pal_irq_control(BSP_GPIO_TP_INIT, zt2717_cb_callback, TP_INIT_PRIORITY, TP_INIT_TRRIGER_MODE);
		_tpkey_irq_set_enabled(dev, true);

		return -1;
	}

	// set touch mode
	_tpkey_write_reg(AFE_N_COU_BIT, RESET_CMD_BIT); // write AFE DEFAULT N COUNT
	_tpkey_write_reg(AFE_U_COU_BIT, AFE_NOU_COU_BIT); // write AFE DEFAULT U COUNT
	_tpkey_write_reg(AFE_FREQUENCY_BIT, AFE_NO_FREQUENCY_BIT); // write AFE Frequency
	_tpkey_write_reg(TOUCH_MODE_BIT, POINT_MODE_BIT_BIT);
	_tpkey_write_cmd(BT541_SWRESET_CMD); //0x0000
	k_msleep(400);

	// clear garbage data
	for (i = 0; i < CMD_TIMES; i++) {
		k_msleep(RAW_DELY_TIME_MS);
		_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
	}

	// enable irq
	_tpkey_irq_set_enabled(dev, true);
	_tpkey_submit_esd_check_work(dev);

	return 0;
}

int tpkey_test_raw_data(const struct device *dev)
{
	struct tpkey_data *tpkey = dev->data;
	uint16_t recbuff[TP_MAX_REABUFF] = { 0x0 };
	uint16_t len = 0;

	if (!tpkey->inited || tpkey->sleeping)
		return 1;

	if (tpkey_get_raw_data(dev, recbuff, &len))
		return 1;

	if (_check_raw_data(recbuff))
		return 1;

	LOG_INF("Raw data test pass!\n");
	return 0;
}

/*****************************************************************************
* init sequence functions
*****************************************************************************/
#if 0
static bool _tpkey_check_need_upgrade(struct tpkey_data *tpkey)
{
	uint8_t *firmware_data = m_pFirmware[m_FirmwareIdx];
	uint16_t new_version;
	uint16_t new_minor_version;
	uint16_t new_reg_version;

	new_version = (firmware_data[52] | ((uint16_t)firmware_data[53] << 8));
	new_minor_version = (firmware_data[56] | ((uint16_t)firmware_data[57] << 8));
	new_reg_version = (firmware_data[60] | ((uint16_t)firmware_data[61] << 8));

	LOG_INF("new fw version %x, minor version %x, reg data version %x\n",
			new_version, new_minor_version, new_reg_version);

	if (tpkey->fw_version > 0xFF || tpkey->fw_version < new_version)
		return true;

	if (tpkey->fw_version > new_version)
		return false;

	if (tpkey->fw_minor_version < new_minor_version)
		return true;

	if (tpkey->fw_minor_version > new_minor_version)
		return false;

	return (tpkey->reg_data_version < new_reg_version) ? true : false;
}

static int _tpkey_upgrade_firmware(struct tpkey_data *tpkey)
{
	return 0;
}
#endif

static int _tpkey_power_sequence(struct tpkey_data *tpkey)
{
	int ret = 0;

	ret = _tpkey_write_reg(0xc000, 0x0001);
	if (ret) {
		LOG_ERR("Failed to send power sequence(vendor cmd enable)");
		return ret;
	}

	ret = _tpkey_read_data(0xcc00, &tpkey->chip_id, 2);
	if (ret) {
		LOG_ERR("Failed to read chip code");
		return ret;
	}

	LOG_INF("chip code = %04x", tpkey->chip_id);

	ret = _tpkey_write_cmd(0xc004);
	if (ret) {
		LOG_ERR("Failed to send power sequence(intn clear)");
		return ret;
	}

	k_msleep(2);

	ret = _tpkey_write_reg(0xc002, 0x0001);
	if (ret) {
		LOG_ERR("Failed to send power sequence(nvm init)");
		return ret;
	}

	k_msleep(2);

	ret = _tpkey_write_reg(0xc001, 0x0001);
	if (ret) {
		LOG_ERR("Failed to send power sequence(program start)");
		return ret;
	}

	k_msleep(50);

	LOG_INF("power_sequence: OK\n");

	return ret;
}

static int _tpkey_init_touch(struct tpkey_data *tpkey)
{
	if (_tpkey_write_cmd(BT541_SWRESET_CMD))
		return -1;

	k_msleep(10);

	/* get chip information */
	if (_tpkey_read_data(BT541_VENDOR_ID, &tpkey->vender_id, 2))
		return -1;

	/* get chip firmware version */
	if (_tpkey_read_data(BT541_FIRMWARE_VERSION, &tpkey->fw_version, 2))
		return -1;

	if (_tpkey_read_data(BT541_MINOR_FW_VERSION, &tpkey->fw_minor_version, 2))
		return -7;

	if (_tpkey_read_data(BT541_DATA_VERSION_REG, &tpkey->reg_data_version, 2))
		return -1;

	LOG_INF("vender id %x, fw version %x, minor version %x, reg data version %x",
		tpkey->vender_id, tpkey->fw_version, tpkey->fw_minor_version, tpkey->reg_data_version);

	/* initialize */
	if (_tpkey_write_reg(BT541_X_RESOLUTION, CONFIG_PANEL_TIMING_HACTIVE))
		return -1;

	if (_tpkey_write_reg(BT541_Y_RESOLUTION, CONFIG_PANEL_TIMING_VACTIVE))
		return -1;

	LOG_INF("touch max x=%d, y=%d", CONFIG_PANEL_TIMING_HACTIVE, CONFIG_PANEL_TIMING_VACTIVE);

	if (_tpkey_write_reg(BT541_BUTTON_SUPPORTED_NUM, 1))
		return -1;

	if (_tpkey_write_reg(BT541_SUPPORTED_FINGER_NUM, MAX_SUPPORTED_FINGER_NUM))
		return -1;

	if (_tpkey_write_reg(BT541_INITIAL_TOUCH_MODE, TOUCH_POINT_MODE))
		return -1;

	if (_tpkey_write_reg(BT541_TOUCH_MODE, TOUCH_POINT_MODE))
		return -1;

	uint32_t int_mask = BIT(BIT_DOWN) | BIT(BIT_UP) | BIT(BIT_MOVE) | BIT(BIT_ICON_EVENT) |
				((MAX_SUPPORTED_FINGER_NUM > 1) ? BIT(BIT_PT_CNT_CHANGE) : 0);
	if (_tpkey_write_reg(BT541_INT_ENABLE_FLAG, int_mask))
		return -1;

	/* clear interrupt */
	for (int i = 0; i < 10; i++) {
		_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD);
	}

	return 0;
}

static void _tpkey_init_work(void)
{
	const struct device *dev = tp_dev_g;
	struct tpkey_data *tpkey = dev->data;

	_tpkey_set_power(dev, true);

	if (_tpkey_power_sequence(tpkey)) {
		LOG_ERR("tpkey power failed\n");
		return;
	}

	if (_tpkey_init_touch(tpkey)) {
		LOG_ERR("tpkey init failed\n");
		return;
	}

	tpkey->inited = 1;
	_tpkey_irq_set_enabled(dev, true);
	// _tpkey_submit_esd_check_work(dev);

	LOG_INF("tpkey init ok\n");
}

/*****************************************************************************
* ESD check
*****************************************************************************/
#if CONFIG_TPKEY_ESD_CHECK_PERIOD > 0
static void _tpkey_esd_check_work(struct k_work *work)
{
	const struct device *dev = tp_dev_g;
	struct tpkey_data *tpkey = dev->data;
	uint16_t vender_id = 0;

	if (!tpkey->inited)
		return;

	if (_tpkey_read_data(BT541_VENDOR_ID, &vender_id, 2))
		goto fail_exit;

	if (vender_id != tpkey->vender_id)
		goto fail_exit;

	_tpkey_submit_esd_check_work(dev);
	return;
fail_exit:
	LOG_ERR("ESD check failed\n");
	_tpkey_suspend(dev);
	_tpkey_resume(dev);
}
#endif /* CONFIG_TPKEY_ESD_CHECK_PERIOD > 0 */

static void _tpkey_submit_esd_check_work(const struct device *dev)
{
#if CONFIG_TPKEY_ESD_CHECK_PERIOD > 0
	struct tpkey_data *tpkey = dev->data;

#ifdef CONFIG_USED_TP_WORK_QUEUE
	k_work_reschedule_for_queue(&tp_workq, &tpkey->esd_check_work,
				       K_MSEC(CONFIG_TPKEY_ESD_CHECK_PERIOD));
#else
	k_work_reschedule(&tpkey->esd_check_work, K_MSEC(CONFIG_TPKEY_ESD_CHECK_PERIOD));
#endif
#endif /* CONFIG_TPKEY_ESD_CHECK_PERIOD > 0 */
}

static void _tpkey_cancel_esd_check_work(const struct device *dev)
{
#if CONFIG_TPKEY_ESD_CHECK_PERIOD > 0
	struct tpkey_data *tpkey = dev->data;
	k_work_cancel_delayable(&tpkey->esd_check_work);
#endif /* CONFIG_TPKEY_ESD_CHECK_PERIOD > 0 */
}

/*****************************************************************************
* Power state transition
*****************************************************************************/
__unused static int _tpkey_lowpower_enter(const struct device *dev)
{
	struct tpkey_data *tpkey = dev->data;
	int i;

	if (tpkey->inited && !tpkey->sleeping) {
		_tpkey_cancel_esd_check_work(dev);

		for (i = 0; i < 3; i++) {
			if (_tpkey_write_cmd(BT541_CLEAR_INT_STATUS_CMD) < 0) {
				LOG_ERR("tpd_suspend fail to clear int(%d)", i);
				k_msleep(10);
			} else {
				break;
			}
		}

		for (i = 0; i < 3; i++) {
			if (_tpkey_write_cmd(BT541_SLEEP_CMD) < 0) {
				LOG_ERR("tpd_suspend fail to send sleep cmd(%d)", i);
				k_msleep(10);
			} else {
				break;
			}
		}

		tpkey->sleeping = 1;
		_tpkey_clean_touch(tpkey);
		LOG_INF("enter low-power\n");
		return 0;
	}

	return 1;
}

__unused static int _tpkey_lowpower_exit(const struct device *dev)
{
	struct tpkey_data *tpkey = dev->data;

	if (tpkey->inited && tpkey->sleeping) {
		_tpkey_write_cmd(0x0FF8);
		k_msleep(50);

		_tpkey_power_sequence(tpkey);
		_tpkey_submit_esd_check_work(dev);

		tpkey->sleeping = 0;
		LOG_INF("exit low-power\n");
		return 0;
	}

	return 1;
}

static void _tpkey_suspend(const struct device *dev)
{
	struct tpkey_data *tpkey = dev->data;

	if (tpkey->inited) {
		tpkey->inited = 0;
		tpkey->sleeping = 0;

		_tpkey_cancel_esd_check_work(dev);
		_tpkey_irq_set_enabled(dev, false);
		_tpkey_set_power(dev, false);
		_tpkey_clean_touch(tpkey);
	}
}

static void _tpkey_resume(const struct device *dev)
{
	struct tpkey_data *tpkey = dev->data;

	if (!tpkey->inited) {
      _tpkey_init_work();
// #ifdef CONFIG_USED_TP_WORK_QUEUE
// 		k_work_submit_to_queue(&tp_workq, &tpkey->init_work);
// #else
// 		k_work_submit(&tpkey->init_work);
// #endif

// 		_tpkey_irq_set_enabled(dev, true);
	}
}

/*****************************************************************************
* device API implemention
*****************************************************************************/

static void _tpkey_dev_enable(const struct device *dev)
{
	_tpkey_irq_set_enabled(dev, true);
}

static void _tpkey_dev_disable(const struct device *dev)
{
	_tpkey_irq_set_enabled(dev, false);
}

static void _tpkey_dev_inquiry(const struct device *dev, struct input_value *val)
{
	tpkey_get_last_point(val, k_cycle_get_32());
	LOG_DBG("pressed %d, loc (%d %d)\n",
			val->point.pessure_value, val->point.loc_x, val->point.loc_y);
}

static void _tpkey_dev_register_notify(const struct device *dev, input_notify_t notify)
{
	struct tpkey_data *tpkey = dev->data;
	tpkey->notify = notify;
}

static void _tpkey_dev_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct tpkey_data *tpkey = dev->data;
	tpkey->notify = NULL;
}

#define I2C0NODE  DT_NODELABEL(i2c0)
#define I2C1NODE  DT_NODELABEL(i2c1)
#define I2C2NODE  DT_NODELABEL(i2c2)
#define I2C3NODE  DT_NODELABEL(i2c3)
#define I2C4NODE  DT_NODELABEL(i2c4)
#define I2C5NODE  DT_NODELABEL(i2c5)

static int _tpkey_dev_init(const struct device *dev)
{
	const struct tpkey_config *tpcfg = dev->config;
	struct tpkey_data *tpkey = dev->data;
  int err;
  tp_dev_g = dev;
  int i2c_bus_num = CONFIG_I2C_BUS_NUM;
  switch (i2c_bus_num)
  {
  case 0:
      #if DT_NODE_HAS_STATUS(I2C0NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C0NODE);
      #else
          LOG_ERR("can not access i2c0 dev\n");
      #endif
    break;
  case 1:
      #if DT_NODE_HAS_STATUS(I2C1NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C1NODE);
      #else
          LOG_ERR("can not access i2c1 dev\n");
      #endif
    break;
  case 2:
      #if DT_NODE_HAS_STATUS(I2C2NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C2NODE);
      #else
          LOG_ERR("can not access i2c2 dev\n");
      #endif
    break;
  case 3:
      #if DT_NODE_HAS_STATUS(I2C3NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C3NODE);
      #else
        LOG_ERR("can not access i2c3 dev\n");
      #endif
    break;
  case 4:
      #if DT_NODE_HAS_STATUS(I2C4NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C4NODE);
      #else
        LOG_ERR("can not access i2c4 dev\n");
      #endif
    break;
  case 5:
      #if DT_NODE_HAS_STATUS(I2C5NODE, okay)
        tpkey->bus = (struct device *)DEVICE_DT_GET(I2C5NODE);
      #else
        LOG_ERR("can not access i2c5 dev\n");
      #endif
    break;
  default:
    break;
  }
	if (tpkey->bus == NULL) {
		LOG_ERR("can not access i2c%d dev\n", i2c_bus_num);
		return -1;
	}

  if (tpcfg->int_cfg.port != NULL){
    if (!gpio_is_ready_dt(&tpcfg->int_cfg )) {
      LOG_ERR("can not access gpio port %s\n", tpcfg->int_cfg.port->name);
      return -ENODEV;
    }
    err = gpio_pin_configure_dt(&tpcfg->int_cfg, GPIO_INPUT);
    if (err < 0) {
      LOG_ERR("Couldn't configure int_cfg pin; (%d)", err);
      return err;
    }
  }

  if (tpcfg->power_cfg.port != NULL){
    if (!gpio_is_ready_dt(&tpcfg->power_cfg )) {
      LOG_ERR("can not access gpio port %s\n", tpcfg->power_cfg.port->name);
      return -ENODEV;
    }
    err = gpio_pin_configure_dt(&tpcfg->power_cfg, GPIO_OUTPUT);
    if (err < 0) {
      LOG_ERR("Couldn't configure power_cfg pin; (%d)", err);
      return err;
    }
  }

  if (tpcfg->reset_cfg.port != NULL){
    if (!gpio_is_ready_dt(&tpcfg->reset_cfg )) {
      LOG_ERR("can not access gpio port %s\n", tpcfg->reset_cfg.port->name);
      return -ENODEV;
    }
    err = gpio_pin_configure_dt(&tpcfg->reset_cfg, GPIO_OUTPUT);
    if (err < 0) {
      LOG_ERR("Couldn't configure reset_cfg pin; (%d)", err);
      return err;
    }
  }
  LOG_INF("name:%s,pin:%d\n",tpcfg->int_cfg.port->name,tpcfg->int_cfg.pin);
  LOG_INF("name:%s,pin:%d\n",tpcfg->power_cfg.port->name,tpcfg->power_cfg.pin);
  LOG_INF("name:%s,pin:%d\n",tpcfg->reset_cfg.port->name,tpcfg->reset_cfg.pin);
  gpio_pin_interrupt_configure_dt(&tpcfg->int_cfg, GPIO_INT_EDGE_FALLING);
	gpio_init_callback(&tpkey->int_gpio_cb, _tpkey_irq_callback, BIT(tpcfg->int_cfg.pin));
	gpio_add_callback(tpcfg->int_cfg.port, &tpkey->int_gpio_cb);
#if CONFIG_TPKEY_ESD_CHECK_PERIOD > 0
	k_work_init_delayable(&tpkey->esd_check_work, _tpkey_esd_check_work);
#endif

	tpkey->inited = 0;
	tpkey->sleeping = 0;
	tpkey->enable_cnt = 0;
	_tpkey_irq_set_enabled(dev, false);
  _tpkey_init_work();
  LOG_INF("tpkey_dev_init==\n");
	return 0;
}

#ifdef CONFIG_PM_DEVICE
static int _tpkey_dev_pm_control(const struct device *dev, enum pm_device_action action)
{
	struct tpkey_data *tpkey = dev->data;

	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("tpkey early-suspend\n");
		//_tpkey_suspend(dev);
		_tpkey_lowpower_enter(dev);
		break;
	case PM_DEVICE_ACTION_RESUME:
		if (tpkey->sleeping) {
			_tpkey_lowpower_exit(dev);
		} else {
			_tpkey_resume(dev);
		}
		LOG_INF("tpkey late-resume\n");
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		_tpkey_lowpower_enter(dev);
		break;
	default:
		break;
	}

	return 0;
}
#endif /* CONFIG_PM_DEVICE */

static struct tpkey_data tpkey_data;

static const struct tpkey_config tpkey_config = {
	.slave_addr = CONFIG_TPKEY_SLAVE_ADDR,
	.int_cfg =  GPIO_DT_SPEC_GET_OR(TPNODE, irq_gpios, 0),
	.power_cfg =  GPIO_DT_SPEC_GET_OR(TPNODE, pwr_gpios, 0),
	.reset_cfg =  GPIO_DT_SPEC_GET_OR(TPNODE, reset_gpios, 0),
};

static const struct input_dev_driver_api tpkey_driver_api = {
	.enable = _tpkey_dev_enable,
	.disable = _tpkey_dev_disable,
	.inquiry = _tpkey_dev_inquiry,
	.register_notify = _tpkey_dev_register_notify,
	.unregister_notify = _tpkey_dev_unregister_notify,
};

#if DT_NODE_HAS_STATUS(TPNODE, okay)
PM_DEVICE_DT_DEFINE(TPNODE, _tpkey_dev_pm_control);
DEVICE_DT_DEFINE(TPNODE, &_tpkey_dev_init,
			PM_DEVICE_DT_GET(TPNODE), &tpkey_data, &tpkey_config, POST_KERNEL,
			60, &tpkey_driver_api);
#endif

/*****************************************************************************
* Misc functions
*****************************************************************************/
int tpkey_get_chip_id(const struct device *dev, uint8_t *buff, uint16_t *len)
{
	struct tpkey_data *tpkey = dev->data;

	*len = 2;
	buff[0] = tpkey->chip_id & 0xff;
	buff[1] = tpkey->chip_id >> 8;

	return 0;
}

int tpkey_get_firmware_version(const struct device *dev, uint8_t *buff, uint16_t *len)
{
	struct tpkey_data *tpkey = dev->data;

	*len = 2;
	buff[0] = tpkey->fw_version & 0xff;
	buff[1] = tpkey->fw_version >> 8;

	return 0;
}

void tpkey_get_channel_num(const struct device *dev, uint8_t *buff)
{
	if (buff) {
		buff[0] = 8;
		buff[1] = 5;
	}
}

void tpkey_clean_tp_info(const struct device *dev)
{
	_tpkey_clean_touch(dev->data);
}

void tpkey_get_tp_info(const struct device *dev, uint16_t *x, uint16_t *y, uint16_t *pressed)
{
	struct tpkey_data *tpkey = dev->data;

	unsigned int key = irq_lock();
	*x = tpkey->input_val.point.loc_x;
	*y = tpkey->input_val.point.loc_y;
	*pressed = tpkey->input_val.point.pessure_value;
	irq_unlock(key);
}
