/*
 * Copyright (c) 2013-2015 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for ASRC drivers and applications
 */

#ifndef __ASRC_H__
#define __ASRC_H__

#include <stddef.h>
#include <stdint.h>
#include <types.h>
#include <zephyr/types.h>
#include <zephyr/device.h>
//#include <drivers/cfg_drv/dev_config.h>

#ifdef __cplusplus
extern "C" {
#endif

#define  COFF_TABLE_TYPE_UP          1
#define  COFF_TABLE_TYPE_DONW_2_1    2
#define  COFF_TABLE_TYPE_DOWN_88_48  3

typedef struct {
	uint8_t  coff_data[0x4000];
	uint32_t coff_tail[4];
} asrc_coff_table_t;

/**********************************************************************************/
/* dsp device driver api                                                          */
/**********************************************************************************/

/**
 * @cond INTERNAL_HIDDEN
 *
 * These are for internal use only, so skip these in public documentation.
 */

/**
 * @typedef asrc_api_poweron
 * @brief Callback API for power on
 */
typedef int (*asrc_api_poweron)(struct device *dev);

/**
 * @typedef asrc_api_poweroff
 * @brief Callback API for power off
 */
typedef int (*asrc_api_poweroff)(struct device *dev);

/**
 * @typedef asrc_api_load_coff_table
 * @brief Callback API for load coff table
 */
typedef int (*dsp_api_load_coff_table)(struct device *dev, int coff_tbl_type, const void *coff_tbl, uint32_t table_size, int asrc_ch);

struct asrc_driver_api {
	asrc_api_poweron poweron;
	asrc_api_poweroff poweroff;
	dsp_api_load_coff_table load_coff_table;
};

/**
 * @endcond
 */

/**
 * @brief start the asrc device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int asrc_poweron(struct device *dev)
{
	const struct asrc_driver_api *api = dev->api;

	return api->poweron(dev);
}

/**
 * @brief stop the asrc device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int asrc_poweroff(struct device *dev)
{
	const struct asrc_driver_api *api = dev->api;

	return api->poweroff(dev);
}

/**
 * @brief load asrc coff table
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param coff_tbl     Buffer of the coff table file sdmap.
 * @param table_size   Length of the coff table file.
 * @param asrc_ch   ASRC channel id, 0 ~ 3.
 * @param coff_tbl_type   COFF_TABLE_TYPE_XXX.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int asrc_load_coff_table(struct device *dev, int coff_tbl_type, const void *coff_tbl, uint32_t table_size, int asrc_ch)
{
	const struct asrc_driver_api *api = dev->api;

	return api->load_coff_table(dev, coff_tbl_type, coff_tbl, table_size, asrc_ch);
}


/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* __ASRC_H__ */
