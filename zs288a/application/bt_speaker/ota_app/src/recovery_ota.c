/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <string.h>
#include <fw_version.h>
#include <ota_upgrade.h>
#include <ota_backend.h>
#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include "recovery.h"
#include <soc_pm.h>
#include <soc.h>
#include <os_common_api.h>
#include "ota_backend_temp_part.h"
#ifdef CONFIG_WATCHDOG
#include <watchdog_hal.h>
#endif


static void *g_ota;
static void *backend_temp_part;

static void ota_app_backend_callback(void *backend, int cmd, int state)
{
	int err;

	printk("backend %p state %d.\n", backend, state);
	SYS_LOG_INF("backend %p state %d", backend, state);
	if (cmd == OTA_BACKEND_UPGRADE_STATE) {
		if (state == 1) {
			err = ota_upgrade_attach_backend(g_ota, backend);
			if (err) {
				SYS_LOG_INF("unable attach backend");
				return;
			}
		} else {
			ota_upgrade_detach_backend(g_ota, backend);
		}
	}
}

#ifdef CONFIG_OTA_BACKEND_TEMP_PART
int ota_app_temp_part_init(void)
{
	ota_backend_temp_part_param_t temp_part_init_param;

	memset(&temp_part_init_param, 0x0, sizeof(ota_backend_temp_part_param_t));
	temp_part_init_param.dev_name = CONFIG_OTA_TEMP_PART_DEV_NAME;

	backend_temp_part = ota_backend_temp_part_init(ota_app_backend_callback, &temp_part_init_param);
	if (!backend_temp_part) {
		SYS_LOG_ERR("failed to init temp part for ota");
		return -ENODEV;
	}

	return 0;
}

void ota_app_temp_part_deinit(void)
{
	if(backend_temp_part)
		ota_backend_temp_part_exit(backend_temp_part);
}
#endif


static void ota_app_notify(ota_state_e state)
{
	SYS_LOG_INF("ota state: %d", state);

	if(state == OTA_DONE) {
		printk("------ upgrade done.\n");
	}
}

int ota_app_init(void)
{
	ota_upgrade_param_t param;

	SYS_LOG_INF("ota app init");

	memset(&param, 0x0, sizeof(ota_upgrade_param_t));

	param.notify = ota_app_notify;
	param.flag_use_recovery = 1;
	param.flag_use_recovery_app = 1;
	param.no_version_control = 1;

	g_ota = ota_upgrade_init(&param);
	if (!g_ota) {
		SYS_LOG_INF("ota app init error");
		return -1;
	}

	SYS_LOG_INF("ota app init ok.");
	return 0;
}

int recovery_ota(void)
{
	int ret;

	printk("ota recovery main\n");

	ota_app_init();

	ota_app_temp_part_init();

	ret = ota_upgrade_start(g_ota);
	printk("ota_upgrade_start return: %d\n", ret);
	if(ret != 0) {
		printk("------ upgrade failed!\n");
		return -1;
	}
	printk("------ upgrade success.\n");

	ota_app_temp_part_deinit();

	return 0;
}
