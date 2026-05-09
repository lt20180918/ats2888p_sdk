/*******************************************************************************
 * @file    sensor_bus.h
 * @author  MEMS Application Team
 * @version V1.0
 * @date    2020-08-12
 * @brief   sensor testing module
*******************************************************************************/

#ifndef _SENSOR_BUS_H
#define _SENSOR_BUS_H

/******************************************************************************/
//includes
/******************************************************************************/
#include <sensor_dev.h>
#ifdef CONFIG_I2CMT_ACTS
  #include <drivers/i2cmt.h>
#endif
#ifdef CONFIG_SPIMT_ACTS
  #include <drivers/spimt.h>
#endif

/******************************************************************************/
//constants
/******************************************************************************/
typedef enum {
	BUS_I2C = 0,
	BUS_SPI,
	NUM_BUS,
} bus_type_e;

#ifndef CONFIG_I2CMT_ACTS
typedef struct i2c_task {
	task_trig_t trig;      // task trig
} i2c_task_t;
#endif

#ifndef CONFIG_SPIMT_ACTS
typedef struct spi_task {
	task_trig_t trig;      // task trig
} spi_task_t;
#endif

/******************************************************************************/
//typedefs
/******************************************************************************/
typedef void (*sensor_bus_cb_t) (uint8_t *buf, int len, void *ctx);

/******************************************************************************/
//functions
/******************************************************************************/
int sensor_bus_read(const sensor_dev_t *dev, uint16_t reg, uint8_t *buf, uint16_t len);
int sensor_bus_write(const sensor_dev_t *dev, uint16_t reg, uint8_t *buf, uint16_t len);

#ifdef CONFIG_SENSOR_TASK_POLL
int sensor_bus_task_start(const sensor_dev_t *dev, sensor_bus_cb_t cb, void *ctx);
int sensor_bus_task_stop(const sensor_dev_t *dev);
#endif

#endif  /* _SENSOR_DEV_H */
