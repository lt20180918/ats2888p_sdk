/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

//#include <fw_version.h>
#include <app_manager.h>
#include <stream.h>
#include <thread_timer.h>
#include <partition/partition.h>
#include <property_manager.h>
#include <zephyr/drivers/flash.h>
#include <os_common_api.h>
#include <drivers/nvram_config.h>
#include "boot.h"
#include "recovery.h"
#include <soc.h>

#define REBOOT_AFTER_OTA

#define CONFIG_OTA_STATE_FLAG    "REC_OTA_FLAG"


typedef enum {
	OTA_TYPE_BLUETOOTH,
	OTA_TYPE_DISK,
	OTA_TYPE_DC5V_UART,
	OTA_TYPE_UART,
} ota_type_t;
void ota_enter(ota_type_t type)
{
	printf("nothing to do in ota_enter, type %d\n", type);
}

bool ota_upgrade_is_allowed(void)
{
	char ota_flag[4] = { 0 };
	uint32_t pstore_flag = 0;

	soc_pstore_get(SOC_PSTORE_TAG_OTA_UPGRADE, &pstore_flag);
	if (pstore_flag) {
		SYS_LOG_INF("pstore_flag:%d\n", pstore_flag);
		return true;
	}

	nvram_config_get(CONFIG_OTA_STATE_FLAG, ota_flag, 4);
	if (!memcmp(ota_flag, "yes", strlen("yes"))) {
		return true;
	}

	return false;
}

int ota_upgrade_set_over(void)
{
	nvram_config_set(CONFIG_OTA_STATE_FLAG, "no", 4);

	/*clear hardware flags for upgrade overr*/
	soc_pstore_set(SOC_PSTORE_TAG_OTA_UPGRADE, 0);

	printk("-----set upgrade over\n");
	return 0;
}

/*--------------------------main-----------------------------*/
int main(void)
{
	const struct partition_entry *part_temp;
	char buf[8] = {0,0,0,0,0,0,0,0};
	const struct device *nor_dev;
	int ret;

#ifdef CONFIG_WATCHDOG
	watchdog_start(30*1000);
	watchdog_clear();
#endif

	part_temp = partition_get_temp_part();
	nor_dev = device_get_binding(CONFIG_OTA_TEMP_PART_DEV_NAME);

	SYS_LOG_INF("=== enter ota app ===\n");
	SYS_LOG_INF("ota recovery ...");

	if(ota_upgrade_is_allowed()) {
		ret = recovery_ota();
		if(ret == 0) {
		}
		ota_upgrade_set_over();
	}
	else {
		SYS_LOG_WRN("not allow ota!\n");
		goto exit_ota;
	}

	SYS_LOG_INF("recovery success, reboot...\n");

#ifdef CONFIG_WATCHDOG
	watchdog_clear();
#endif

#ifndef REBOOT_AFTER_OTA
	SYS_LOG_INF("erase temp part: 0x%x\n", part_temp->offset);
	flash_write(nor_dev, part_temp->offset, buf, 8);
	
	system_boot();
#endif

exit_ota:
#ifdef CONFIG_WATCHDOG
	watchdog_clear();
#endif

	SYS_LOG_INF("erase temp part: 0x%x\n", part_temp->offset);
	flash_write(nor_dev, part_temp->offset, buf, 8);
	SYS_LOG_INF("exit ota app...\n");

	sys_pm_reboot(REBOOT_TYPE_GOTO_OTA);
	return 0;
}

extern char z_main_stack[CONFIG_MAIN_STACK_SIZE];
APP_DEFINE(main, z_main_stack, CONFIG_MAIN_STACK_SIZE,
	   CONFIG_APP_PRIORITY, NULL, NULL, NULL, NULL);
