/* clock_control.h - public clock controller driver API */

/*
 * Copyright (c) 2015 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public Clock Control APIs
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_PMIO_ACTS_H_
#define ZEPHYR_INCLUDE_DRIVERS_PMIO_ACTS_H_

/**
 * @brief Clock Control Interface
 * @defgroup clock_control_interface Clock Control Interface
 * @ingroup io_interfaces
 * @{
 */

#include <errno.h>
#include <stddef.h>

#include <zephyr/types.h>
#include <zephyr/device.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/slist.h>

#ifdef __cplusplus
extern "C" {
#endif


/* DTS config for PMIO */
#define PMIONODE	DT_NODELABEL(pmio)

typedef enum {
	PMIO_STATUS_OFF = 0,
	PMIO_STATUS_ON  = 1,
} pmio_status;

typedef enum {
	PMIO_STATUS_OK	= 0,
	PMIO_STATUS_NO_GPIOS = -1,		
	PMIO_STATUS_ERR = -2,
} pmio_err_code;

typedef int (*pmio_get)(const struct device *dev, pmio_status *status);

typedef int (*pmio_set)(const struct device *dev, pmio_status status);

struct pmio_driver_api {
	pmio_get	get_io_vbus;
	pmio_set	set_io_baten;
};

static inline int pmio_get_io_vbus(const struct device *dev, pmio_status *status)
{
	const struct pmio_driver_api *api =
		(const struct pmio_driver_api *)dev->api;

	if (api->get_io_vbus == NULL) {
		return -ENOSYS;
	}

	return api->get_io_vbus(dev, status);
}

static inline int pmio_set_io_baten(const struct device *dev, pmio_status status)
{
	const struct pmio_driver_api *api =
		(const struct pmio_driver_api *)dev->api;

	if (api->set_io_baten == NULL) {
		return -ENOSYS;
	}

	return api->set_io_baten(dev, status);
}


#ifdef __cplusplus
}
#endif

/**
 * @}
 */

#endif /* ZEPHYR_INCLUDE_DRIVERS_PMIO_ACTS_H_ */
