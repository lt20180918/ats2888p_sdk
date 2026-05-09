/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt bt device manager for some neessary local information.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_DM_H__
#define __BTIF_DM_H__

#include "bt_addr.h"
#include "bt_status.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup btif device manager
 * @{
 */

#define CFG_BT_MAC                  "BT_MAC"
#define CFG_BT_NAME                 "BT_NAME"
#define CFG_BLE_NAME                "BT_LE_NAME"
#define CFG_BLE_AUDIO               "BT_LE_AUDIO"

#define CFG_BT_NAME_LEN  32 /* 31 + 1(null)*/

typedef struct bt_link_key_info {
	bt_addr_t addr;
	uint8_t link_key[16];
} bt_link_key_info_t;

/**
 * @brief Get linkkey information
 *
 * This routine Get linkkey information.
 * @param info for store get linkkey information
 * @param cnt want to get linkkey number
 *
 * return int  number of linkkey getted
 */
uint8_t btif_dm_br_read_link_key(bt_link_key_info_t *info, uint8_t cnt);

/**
 * @brief Writ original linkkey information
 *
 * This routine Writ original linkkey information.
 * @param addr update device mac address
 * @param link_key original linkkey
 *
 * return 0: successfull, other: failed.
 */
bt_status_t btif_dm_br_write_link_key(bt_link_key_info_t *info);

/**
 * @brief clean bt service linkkey from nvram
 *
 * This routine clean bt service linkkey from nvram.
 */
bt_status_t btif_dm_br_clean_link_key(const bt_addr_t *addr);

/**
 * @brief clean bt service linkkey from nvram
 *
 * This routine clean bt service linkkey from nvram.
 */
bt_status_t btif_dm_br_clean_all_link_key(void);

/**
 * @brief clean bt service linkkey from nvram
 *
 * This routine clean bt service linkkey from nvram.
 */
bt_status_t btif_dm_br_read_local_mac(bt_addr_t *addr);

bt_status_t btif_dm_br_write_local_device_name(char* name, uint8_t len);

/**
 * @brief clean bt service linkkey from nvram
 *
 * This routine clean bt service linkkey from nvram.
 */
bt_status_t btif_dm_le_read_local_mac(bt_addr_le_t *addr);


/**
 * @} end defgroup bt_service_apis
 */

#endif /*__BTIF_DM_H__*/

