/********************************************************************************
 *                            USDK(ZS283A)
 *                            Module: SYSTEM
 *                 Copyright(c) 2003-2017 Actions Semiconductor,
 *                            All Rights Reserved.
 *
 * History:
 *      <author>      <time>                      <version >          <desc>
 *      wuyufan   2019-2-18-4:09:22             1.0             build this file
 ********************************************************************************/
/*!
 * \file     temp_comp.h
 * \brief
 * \author
 * \version  1.0
 * \date  2019-2-18-4:09:22
 *******************************************************************************/

#ifndef TEMP_COMP_H_
#define TEMP_COMP_H_

#include <drivers/compensation.h>
#include <drivers/clock_control.h>


#ifndef _ASMLANGUAGE

/* DTS config for tempcomp */
#define TEMPCOMPNODE	DT_NODELABEL(tempcomp)
#define TEMPCOMPPROP(prop)	DT_PROP(TEMPCOMPNODE, prop)
#define TEMPCOMP_HAS_PROP(prop)	DT_NODE_HAS_PROP(TEMPCOMPNODE, prop)

#define TEMPCOMP_LEVEL_CNT TEMPCOMPPROP(tempcomp_level_num)
#define TEMPERATURE_ARRAY TEMPCOMPPROP(temp_level_array)
#define COMPENSATION_ARRAY TEMPCOMPPROP(comp_level_array)

/* The time interval in millisecond to read temperature and do compensation. */
#define HANDLE_INTERVAL_MS TEMPCOMPPROP(handle_interval)


#define HOSC_CTL_HOSC_CAP(x)	 ((x) << HOSC_CTL_HOSC_CAP_SHIFT)

#define CAP_TEMP_NA (0x7F)

enum tempcomp_type_t {
	TYPE_CALIB_RF,
	TYPE_TEMPCOMP_NUM,
};

/* the unit of temp_val is 0.1 Celsius(Example: 25 Celsius corresponds to temp_val=250) */
typedef void (*tempcomp_notify_t) (int temp_val);

/**
 * struct tempcomp_config_data
 * @brief The hardware data that related to BOARD
 */
struct tempcomp_config_data {
	uint32_t interval_ms;
    uint32_t level_cnt;
    const int8_t *temperature_array;
    const int16_t *compensation_array;
};

struct tempcomp_param_t {
	uint8_t tempcomp_type;
	tempcomp_notify_t notify;
};

/**
 * struct tempcomp_drv_data
 * @brief The meta data which related to Actions tempcomp.
 */
struct tempcomp_drv_data {
	const struct device *tempcomp_dev;
	uint8_t normal_cap;
	uint8_t current_cap;
	int last_temp;
	int current_temp;
	struct k_work_delayable timer;

	struct tempcomp_param_t tempcomp_param[TYPE_TEMPCOMP_NUM];

	uint8_t state; /* if 1 indicates the delay worker is runing */
};


/**
 * @brief Type definition of tempcomp API function for start sample and comp.
 * See tempcomp_start() for argument descriptions.
 */
typedef int (*tempcomp_api_tempcomp_start)(const struct device *dev);

/**
 * @brief Type definition of tempcomp API function for stop sample and comp.
 * See tempcomp_stop() for argument descriptions.
 */
typedef int (*tempcomp_api_tempcomp_stop)(const struct device *dev);

typedef int (*tempcomp_api_tempcomp_register_notify)(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type);
typedef int (*tempcomp_api_tempcomp_unregister_notify)(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type);

/**
 * @brief tempcomp driver API
 *
 * This is the mandatory API any tempcomp driver needs to expose.
 */
__subsystem struct tempcomp_driver_api {
	tempcomp_api_tempcomp_start tempcomp_start;
	tempcomp_api_tempcomp_stop tempcomp_stop;
	tempcomp_api_tempcomp_register_notify tempcomp_register_notify;
	tempcomp_api_tempcomp_unregister_notify tempcomp_unregister_notify;	
};

/**
 * @brief start temperature sample and compensation.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 *
 * @retval 0:success; others:fail
 */
static inline int tempcomp_start(const struct device *dev)
{
	const struct tempcomp_driver_api *api =
				(const struct tempcomp_driver_api *)dev->api;

	return api->tempcomp_start(dev);
}

/**
 * @brief stop temperature sample and compensation.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 *
 * @retval 0:success; others:fail
 */
static inline int tempcomp_stop(const struct device *dev)
{
	const struct tempcomp_driver_api *api =
				(const struct tempcomp_driver_api *)dev->api;

	return api->tempcomp_stop(dev);
}

static inline int tempcomp_register_notify(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	const struct tempcomp_driver_api *api =
				(const struct tempcomp_driver_api *)dev->api;

	return api->tempcomp_register_notify(dev, notify, type);
}

static inline int tempcomp_unregister_notify(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	const struct tempcomp_driver_api *api =
				(const struct tempcomp_driver_api *)dev->api;

	return api->tempcomp_unregister_notify(dev, notify, type);
}

static inline int soc_tempcomp_start(void)
{
	const struct device * dev= device_get_binding(DEVICE_DT_NAME(TEMPCOMPNODE));
	if(dev != NULL) {
		return tempcomp_start(dev);
	} else {
		return -1;
	}
}


static inline int soc_tempcomp_stop(void)
{
	const struct device * dev= device_get_binding(DEVICE_DT_NAME(TEMPCOMPNODE));
	if(dev != NULL) {
		return tempcomp_stop(dev);
	} else {
		return -1;
	}
}

static inline int soc_tempcomp_register_notify(tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	const struct device * dev= device_get_binding(DEVICE_DT_NAME(TEMPCOMPNODE));
	if(dev != NULL) {
		return tempcomp_register_notify(dev, notify, type);
	} else {
		return -1;
	}
}

static inline int soc_tempcomp_unregister_notify(tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	const struct device * dev= device_get_binding(DEVICE_DT_NAME(TEMPCOMPNODE));
	if(dev != NULL) {
		return tempcomp_unregister_notify(dev, notify, type);
	} else {
		return -1;
	}
}

extern int8_t tempcomp_temp_array[];
extern int16_t tempcomp_comp_array[];


extern int soc_pmu_get_temperature(void);

#endif /* _ASMLANGUAGE */

#endif /* TEMP_COMP_H_ */
