
/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hotplug manager interface
 * @brief manager all hotplug devive, include hotplug detected,
 *  state report , and get hotplug state. 
 */

#ifndef __HOTPLUG_MANAGER_H__
#define __HOTPLUG_MANAGER_H__
#include <zephyr/device.h>
#include <drivers/input/input_dev.h>


/**
 * @defgroup hotplug_manager_apis App hot plug Manager APIs
 * @ingroup system_apis
 * @{
 */

/** hotplug state enum */
typedef enum
{
	/** hotplug state not changed */
	HOTPLUG_NONE = 0,
	/** hotplug state plug in at system boot*/
	HOTPLUG_IN_AT_BOOT,
	/** hotplug state plug out at system boot*/
	HOTPLUG_OUT_AT_BOOT,
	/** hotplug state plug in*/
	HOTPLUG_IN,
	/** hotplug state plug out*/
	HOTPLUG_OUT,
}hotplug_state_e;

/** hotplug device type enum */
typedef enum
{
	/** hotplug type aux*/
	HOTPLUG_AUX = 1,
	/** hotplug type earphone*/
	HOTPLUG_EARPHONE,
	/** hotplug type sdcard*/
	HOTPLUG_SDCARD,
	/** hotplug type usb device*/
	HOTPLUG_USB_DEVICE,
	/** hotplug type usb host*/
	HOTPLUG_USB_HOST,
	/** hotplug type usb stub*/
	HOTPLUG_USB_STUB,
	/** hotplug type charger*/
	HOTPLUG_CHARGER,
	/** hotplug type guitar*/
	HOTPLUG_GUITAR,
	/** hotplug type mic*/
	HOTPLUG_MIC,
}hotplug_type_e;

/**
 * @brief hotplug manager init function
 * @details init hotplug manager struct and init hotplug device 
 *
 * @return 0 success
 * @return others failed
 */
int hotplug_manager_init(void);

/**
 * @brief hotplug manager deinit function
 * @details stop hotplug thread_timer 
 */
void hotplug_manager_deinit(void);

/**
 * @brief hotplug manager get device state
 *
 * @param hotplug_device_type hotplug type of device.
 *
 * @return hotplug state of target device
 */
int hotplug_manager_get_state(int hotplug_device_type);

#endif
