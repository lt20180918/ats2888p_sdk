/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system manager interface
 */

#ifndef _SYS_MANAGER_H
#define _SYS_MANAGER_H
#include <os_common_api.h>

/**
 * @brief restore factory config
 *
 * @details this rontine clear user property config 
 * and used factory default config
 *
 * @return 0 success
 * @return others failed
 */

int system_restore_factory_config(void);

/**
 * @brief sys power off
 *
 * @details This routine make system power off . 
 *  first lock key and tts , exit all  foreground app and background service
 *  stop system monitor and make system power down
 *
 * @return N/A
 */

void system_power_off(void);
/**
 * @brief sys power reboot
 *
 * @details This routine make system power reboot . 
 *  first lock key and tts , exit all  foreground app and background service
 *  stop system monitor and make system power reboot
 *
 * @return N/A
 */
void system_power_reboot(int reason);

enum{
	REBOOT_REASON_NORMAL = 0x01,
	REBOOT_REASON_OTA_FINISHED = 0x02,
	REBOOT_REASON_FACTORY_RESTORE = 0x03,
	REBOOT_REASON_SYSTEM_EXCEPTION = 0x04,
	REBOOT_REASON_PRODUCT_FINISHED = 0x05,
	REBOOT_REASON_GOTO_BQB = 0x06, /* FCC -> BQB */
	REBOOT_REASON_GOTO_BQB_ATT = 0x07, /* ATT -> BQB */
	REBOOT_REASON_GOTO_PROD_CARD_ATT = 0x08, /* ATT -> CARD PRODUCT */
	REBOOT_REASON_CLEAR_TWS_INFO  = 0x09,
	REBOOT_REASON_ENTER_PAIR_MODE = 0x0a,
	REBOOT_REASON_CHG_BOX_OPENED = 0x0b,
	REBOOT_REASON_PRODUCTION_TEST_CFO_ADJUST = 0xc,
	REBOOT_REASON_SUPER_BR_BQB = 0x0d,
	REBOOT_REASON_SUPER_LE_BQB = 0x0e,
	REBOOT_REASON_HCI_TIMEOUT = 0x0f,
};

#endif


