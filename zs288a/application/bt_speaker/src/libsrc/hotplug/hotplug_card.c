/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file hotplug sdcard interface
 */

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "hotpug_manager"
#endif
#include <os_common_api.h>
#include <msg_manager.h>
#include <string.h>
#include <fs_manager.h>
#include "hotplug_manager_private.h"

#include <zephyr/drivers/disk.h>


struct sdcard_detect_state_t {
	uint8_t prev_state;
	uint8_t stable_state;
	uint8_t detect_cnt;
};

static struct sdcard_detect_state_t sdcard_detect_state;

int _sdcard_get_state(void *hotplug_device)
{
	uint8_t stat = STA_NODISK; /* STA_DISK_OK; */
	int sdcard_state = HOTPLUG_NONE;

	stat = disk_access_status("SD");

	if(DISK_STATUS_OK == stat){
		sdcard_state = HOTPLUG_IN;
	} 
	else {
		sdcard_state = HOTPLUG_OUT;
	}

	return sdcard_state;
}

int _sdcard_hotplug_detect(void *hotplug_device)
{
	int report_state = HOTPLUG_NONE;
	int state = HOTPLUG_NONE;

	state = _sdcard_get_state(hotplug_device);
	//SYS_LOG_INF("state: %d \n", state);

	if (state <= HOTPLUG_NONE) {
		goto exit;
	}

	if (state == sdcard_detect_state.prev_state) {
		sdcard_detect_state.detect_cnt++;
		if (sdcard_detect_state.detect_cnt >= 1) { //1-->3 
			sdcard_detect_state.detect_cnt = 0;
			if (state != sdcard_detect_state.stable_state) {
				sdcard_detect_state.stable_state = state;
				//SYS_LOG_INF("stable state: %d \n", sdcard_detect_state.stable_state);
				report_state = sdcard_detect_state.stable_state;
			}
		}
	} else {
		sdcard_detect_state.detect_cnt = 0;
		sdcard_detect_state.prev_state = state;
	}

exit:
	return report_state;
}

static int _sdcard_hotplug_fs_process(void *hotplug_device, int device_state)
{
	int res = -1;

	switch (device_state) 
	{
		case HOTPLUG_IN:
		{
		#ifdef CONFIG_FS_MANAGER
			res = fs_manager_disk_uninit("/SD:");
			SYS_LOG_INF("sdcard hotplug mount\n");
			res = fs_manager_disk_init("/SD:");
			/**already muount fs when fs_disk_detect */
			res = 0;
		#endif
			break;
		}
		case HOTPLUG_OUT:
		{
		#ifdef CONFIG_FS_MANAGER
			SYS_LOG_INF("sdcard hotplug unmount\n");
//			res = fs_manager_disk_uninit("/SD:");
			res = 0;
		#endif
			break;
		}
		default:
			break;
	}
	SYS_LOG_INF("res: %d\n", res);
	return res;
}

static const struct hotplug_device_t sdcard_hotplug_device = {
	.type = HOTPLUG_SDCARD,
	.inst_index = 0,
	.get_state = _sdcard_get_state,
	.hotplug_detect = _sdcard_hotplug_detect,
	.fs_process = _sdcard_hotplug_fs_process,
};

int hotplug_sdcard_init(void)
{
	memset(&sdcard_detect_state, 0, sizeof(struct sdcard_detect_state_t));

#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
#ifdef CONFIG_FS_MANAGER
        if (fs_manager_get_volume_state("/SD:")) {
            sdcard_detect_state.stable_state = HOTPLUG_IN;
        } else {
            sdcard_detect_state.stable_state = HOTPLUG_OUT;
        }
#else
        sdcard_detect_state.stable_state = HOTPLUG_OUT;
#endif
#endif
	SYS_LOG_INF("sdcard state: %d\n", sdcard_detect_state.stable_state);

	return hotplug_device_register(&sdcard_hotplug_device);
}
