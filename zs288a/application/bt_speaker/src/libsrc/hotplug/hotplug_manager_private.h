
/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __HOTPLUG_MANAGER_PRIVATE_H__
#define __HOTPLUG_MANAGER_PRIVATE_H__
#include <hotplug_manager.h>


enum usb_otg_state {
	OTG_STATE_UNDEFINED = 0,

	/* single-role peripheral, and dual-role default-b */
	OTG_STATE_B_IDLE,
	OTG_STATE_B_SRP_INIT,
	OTG_STATE_B_PERIPHERAL,

	/* extra dual-role default-b states */
	OTG_STATE_B_WAIT_ACON,
	OTG_STATE_B_HOST,

	/* dual-role default-a */
	OTG_STATE_A_IDLE,
	OTG_STATE_A_WAIT_VRISE,
	OTG_STATE_A_WAIT_BCON,
	OTG_STATE_A_HOST,
	OTG_STATE_A_SUSPEND,
	OTG_STATE_A_PERIPHERAL,
	OTG_STATE_A_WAIT_VFALL,
	OTG_STATE_A_VBUS_ERR,
};


/**
 * @cond INTERNAL_HIDDEN
 */

/** @def MAX_HOTPLUG_DEVICE_NUM
 *
 *  @brief support max hotplug device number
 *
 *  @details max hotplug device number , if user want support much more devices
 *  must modify this macros
 */
#define MAX_HOTPLUG_DEVICE_NUM 15

typedef int (*hotplug_device_get_type)(void *hotplug_device);

/** @def hotplug_device_get_state
 *
 *  @brief type of function pointer of device get state
 *
 *  @details this function return device state
 *  @return hotplug_state_e
 */
typedef int (*hotplug_device_get_state)(void *hotplug_device);

/** @def hotplug_device_hotplug_detect
 *
 *  @brief type of function pointer of device hotplug detect
 *
 *  @details this function return device hotplug state changed
 *  @return hotplug_state_e
 */
typedef int (*hotplug_device_hotplug_detect)(void *hotplug_device);

/** @def hotplug_device_hotplug_fs_process
 *
 *  @brief type of function pointer of device hot plug fs process
 *
 *  @details this function do fs process accodrding device state
 *  such as: mount fs when storage plugin and unmount fs when storage plug out
 *  @return 0 int success
 *  @others failed
 *
 */
typedef int (*hotplug_device_hotplug_fs_process)(void *hotplug_device, int device_state);

/** hotpulg device structure */
struct hotplug_device_t {
	/**type of device type @hotplug_type_e */
	uint8_t type;
	/*to support multiple instance*/
	uint8_t inst_index;	
	hotplug_device_get_type get_type;
	/**function pointer of get state ,plug in or plug out*/
	hotplug_device_get_state get_state;
	/**function pointer of detect */
	hotplug_device_hotplug_detect hotplug_detect;
	/**function pointer of fs prorss when device hotplug in/ hotplug out */
	hotplug_device_hotplug_fs_process fs_process;
};

struct hotplug_manager_context_t {
	uint8_t device_num;
	const struct hotplug_device_t *device[MAX_HOTPLUG_DEVICE_NUM];
};

int hotplug_linein_init(void);
int hotplug_linein_det_init(void);
int	hotplug_sdcard_init(void);
int	hotplug_usb_init(void);
int hotplug_gpio_det_init(void);
uint8_t usb_hotplug_get_otgstate(uint8_t busid);
bool usb_hotplug_device_mode(uint8_t busid);
int hotplug_charger_init(void);


/**
 * @brief register hotplug device
 *
 * @param device register device
 *
 * @return 0 success
 * @return others failed
 */

int hotplug_device_register(const struct hotplug_device_t *device);

/**
 * @brief unregister hotplug device
 *
 * @param device unregister device
 *
 * @return 0 success
 * @return others failed
 */

int hotplug_device_unregister(const struct hotplug_device_t *device);
/**
 * INTERNAL_HIDDEN @endcond
 */
/**
 * @} end defgroup hotplug_manager_apis
 */
#endif

