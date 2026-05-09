/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt PAWR manager.
*/

#ifndef __BT_MANAGER_PAWR_H__
#define __BT_MANAGER_PAWR_H__

#include "btif_le_adv.h"
#include "btif_le_scan.h"
#include "btif_le_pa.h"
#include "btif_le_pa_sync.h"

/**
 * @defgroup bt_manager_pawr_apis Bt Manager Pawr APIs
 * @ingroup bluetooth_system_apis
 * @{
 */
enum PAWR_EVENT{
	/* PAWR */
	BT_PAWR_SYNCED,
	BT_PAWR_SYNC_LOST,
	BT_PAWR_SCAN_SYNCED,
	BT_PAWR_SCAN_SYNC_LOST,
	BT_PAWR_SCAN_SYNCING,
	BT_PAWR_SCAN_CONFLICT,
};
#define PAWR_NAME "pawr_actions" // Notice: Modification not allowed
#define PAWR_NAME_LEN (sizeof(PAWR_NAME) - 1)
#define NAME_LEN 32



typedef int (*bt_pawr_vnd_rsp_cb)(const uint8_t *buf,uint16_t len);
typedef int (*bt_pawr_vnd_rec_cb)(const uint8_t *buf,uint16_t len);

typedef struct {
	struct bt_le_adv_param *extadv_param;
	btsrv_le_pa_param_t pa_param;
	btsrv_le_pawr_param_t ext_pawr_param;
} bt_mgr_pawr_start_param_t;

//int bt_manager_pawr_adv_start(bt_pawr_vnd_rsp_cb cb,struct bt_le_per_adv_param *per_adv_param);
int bt_manager_pawr_adv_start(bt_pawr_vnd_rsp_cb cb, bt_mgr_pawr_start_param_t *params);
int bt_manager_pawr_adv_stop(void);

int bt_manager_pawr_receive_start(bt_pawr_vnd_rec_cb cb, struct bt_le_scan_param *param, int8_t rssi);
int bt_manager_pawr_receive_stop(void);

int bt_manager_pawr_vnd_rsp_send(uint8_t *buf,uint8_t len, uint8_t type);
int bt_manager_pawr_vnd_per_send(uint8_t *buf,uint8_t len, uint8_t type);

int bt_manager_pawr_set_ext_adv(uint8_t *buf, uint16_t len);
void bt_manager_pawr_match_mac_set(uint8_t *mac);

void bt_manager_pawr_set_adv_feature_info(uint32_t feature);
void bt_manager_pawr_set_scan_filter_feature_info(uint32_t feature);

int bt_manager_get_pawr_adv_handle(void);

int bt_manager_get_pawr_sync_handle(void);


#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
#define BT_DATA_PAWR_TWS_DATA     0xfd
#else
#define BT_DATA_PAWR_TWS_DATA BT_DATA_MANUFACTURER_DATA
#endif

#define BT_DATA_PAWR_MATCH_INFO    0xfe


typedef struct{
	bt_addr_le_t peer;
	uint32_t feature;
}pawr_match_info_t;


/**
 * @} end defgroup bt_manager_pawr_apis
 */
#endif  // __BT_MANAGER_PAWR_H__
