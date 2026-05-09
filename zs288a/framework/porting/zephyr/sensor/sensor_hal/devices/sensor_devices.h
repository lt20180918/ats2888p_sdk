/*******************************************************************************
 * @file    sensor_devices.h
 * @author  MEMS Application Team
 * @version V1.0
 * @date    2022-08-03
 * @brief   sensor devices module
*******************************************************************************/

#ifndef _SENSOR_DEVICES_H
#define _SENSOR_DEVICES_H

/******************************************************************************/
//includes
/******************************************************************************/
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sensor_dev.h>
#include <sensor_bus.h>
#include <zephyr/drivers/spi.h>
#include <drivers/i2c.h>
#include <sensor_acc_lis2dw12.h>
#include <sensor_acc_stk8321.h>
#include <sensor_acc_sc7a20.h>
#include <sensor_acc_qma6100.h>
#include <sensor_mag_mmc5603nj.h>
#include <sensor_baro_icp10125.h>
#include <sensor_hr_gh3011.h>
#include <sensor_hr_vc9201.h>
#include <sensor_hr_vc9202.h>
#include <sensor_hr_hx3605.h>
#include <sensor_hr_hx3690.h>

/******************************************************************************/
//constants
/******************************************************************************/
#define SENSOR_DEV_NULL		{ 0 }, { 0 }, { 0 }, { 0 }, NULL

/**
 * See /hal/actions/dts/bindings/sensor/actions,acts-sensor.yml
 */

#define SENSOR_GPIO_PIN(node_id, prop) \
	COND_CODE_1(DT_NODE_HAS_STATUS(node_id, okay), \
		(COND_CODE_1(DT_NODE_HAS_PROP(node_id, prop), \
			(DT_PROP(DT_GPIO_CTLR_BY_IDX(node_id, prop, 0), group) * 32 + \
				DT_GPIO_PIN_BY_IDX(node_id, prop, 0)), (0))), (0))

/* ACC Sensor GPIO Config */
#define ACC_BUS				DT_PROP(DT_ALIAS(sensor_aac), bus_id)
#define ACC_POWER			SENSOR_GPIO_PIN(DT_ALIAS(sensor_aac), power_gpios)
#define ACC_RESET			SENSOR_GPIO_PIN(DT_ALIAS(sensor_aac), reset_gpios)
#define ACC_ISR				SENSOR_GPIO_PIN(DT_ALIAS(sensor_aac), int_gpios)
#define ACC_TRIG			DT_PROP(DT_ALIAS(sensor_aac), trig_id)

/* Heart-rate Sensor GPIO Config */
#define HR_BUS				DT_PROP(DT_ALIAS(sensor_hr), bus_id)
#define HR_POWER			SENSOR_GPIO_PIN(DT_ALIAS(sensor_hr), power_gpios)
#define HR_RESET			SENSOR_GPIO_PIN(DT_ALIAS(sensor_hr), reset_gpios)
#define HR_ISR				SENSOR_GPIO_PIN(DT_ALIAS(sensor_hr), int_gpios)
#define HR_TRIG				DT_PROP(DT_ALIAS(sensor_hr), trig_id)

/* Magnet Sensor GPIO Config */
#define MAG_BUS				DT_PROP(DT_ALIAS(sensor_mag), bus_id)
#define MAG_POWER			SENSOR_GPIO_PIN(DT_ALIAS(sensor_mag), power_gpios)
#define MAG_RESET			SENSOR_GPIO_PIN(DT_ALIAS(sensor_mag), reset_gpios)
#define MAG_ISR				SENSOR_GPIO_PIN(DT_ALIAS(sensor_mag), int_gpios)
#define MAG_TRIG			DT_PROP(DT_ALIAS(sensor_mag), trig_id)

/* Baro Sensor GPIO Config */
#define BARO_BUS			DT_PROP(DT_ALIAS(sensor_baro), bus_id)
#define BARO_POWER			SENSOR_GPIO_PIN(DT_ALIAS(sensor_baro), power_gpios)
#define BARO_RESET			SENSOR_GPIO_PIN(DT_ALIAS(sensor_baro), reset_gpios)
#define BARO_ISR			SENSOR_GPIO_PIN(DT_ALIAS(sensor_baro), int_gpios)
#define BARO_TRIG			DT_PROP(DT_ALIAS(sensor_baro), trig_id)

/******************************************************************************/
//sensor device
/******************************************************************************/
//extern const sensor_dev_t sensor_dev[];
//extern __act_s2_sleep_data sensor_dev_t sensor_dev[];

extern const sensor_dev_t acc_sensor_dev[];
extern const sensor_dev_t gyro_sensor_dev[];
extern const sensor_dev_t mag_sensor_dev[];
extern const sensor_dev_t baro_sensor_dev[];
extern const sensor_dev_t temp_sensor_dev[];
extern const sensor_dev_t hr_sensor_dev[];
extern const sensor_dev_t gnss_sensor_dev[];
extern const sensor_dev_t offbody_sensor_dev[];
extern const sensor_dev_t * const sensor_dev_list[];

#endif  /* _SENSOR_DEVICES_H */
