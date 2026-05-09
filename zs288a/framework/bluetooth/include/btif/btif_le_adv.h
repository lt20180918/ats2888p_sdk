/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for LE Advertising.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_LE_ADV_H__
#define __BTIF_LE_ADV_H__

#include "bt_le_adv.h"
#include "bt_status.h"
#include "bt_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

/* Configure max number of the advertising set */
#define BTSRV_LE_ADV_MAX_ADV_SET       CONFIG_BT_EXT_ADV_MAX_ADV_SET

/* Invalid LE advertising handle */
#define BTSRV_LE_ADV_INVALID_HANDLE    0

/* LE Advertising handle, range: 0x01 to 0xF0 */
typedef uint8_t btsrv_le_adv_handle_t;

/* LE Advertising event */
enum {
	/* Indication that adv start successed or failed with err code */
	BTSRV_LE_ADV_EVT_START_IND,
	/* Indication that adv update params successed or failed with err code */
	BTSRV_LE_ADV_EVT_UPDATE_PARAM_IND,
	/* Indication that adv scanned by remote device */
	BTSRV_LE_ADV_EVT_REMOTE_SCANNED_IND,
	/* Indication that adv stop successed or failed with err code */
	BTSRV_LE_ADV_EVT_STOP_IND,
	/* Indication that adv delete successed or failed with err code */
	BTSRV_LE_ADV_EVT_DELETE_IND,
};
typedef uint8_t btsrv_le_adv_event_t;

typedef struct {
	bt_status_t status;
} btsrv_le_adv_evt_start_ind_t;

typedef struct {
	bt_status_t status;
} btsrv_le_adv_evt_update_param_ind_t;

typedef struct {
	/* Remote address */
	bt_addr_le_t *remote_addr;
} btsrv_le_adv_evt_remote_scanned_ind_t;

typedef struct {
	bt_status_t status;
	/* Advertising stopped reason */
	bt_status_t reason;
	/* Stop due to connection complete, if acl handle is valid */
	uint16_t acl_handle;
} btsrv_le_adv_evt_stop_ind_t;

typedef struct {
	bt_status_t status;
} btsrv_le_adv_evt_delete_ind_t;

/**
 * @brief LE advertising event callback
 *
 * This callback notify the advertising set event.
 *
 * @param handle  The advertising set handle.
 * @param evt  The advertising event.
 * @param param  The advertising event parameters.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
typedef bt_status_t (*btsrv_le_adv_event_callback)(btsrv_le_adv_handle_t handle, btsrv_le_adv_event_t evt, void *param);

/**
 * @brief LE advertising create
 *
 * Create the advertising set.
 *
 * @param param  The parameters to initialize the advertising set.
 * @param cb  The callback to be used to notify the advertising set event.
 *
 * @return The advertising set handle.
 */
btsrv_le_adv_handle_t btif_le_adv_create(struct bt_le_adv_param *param, btsrv_le_adv_event_callback cb);

/**
 * @brief LE advertising delete
 *
 * Delete the advertising set, need stop the advertising set first(include extened & periodic advertising).
 *
 * @param handle  The advertising set handle.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_delete(btsrv_le_adv_handle_t handle);

typedef  struct bt_le_ext_adv_start_param btsrv_le_adv_start_pararm_t;

/**
 * @brief LE advertising start
 *
 * Start the advertising set.
 *
 * @param handle  The advertising set handle.
 * @param param  The parameters to start the advertising set.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_start(btsrv_le_adv_handle_t handle, btsrv_le_adv_start_pararm_t *param);

/**
 * @brief LE advertising stop
 *
 * Stop the advertising set.
 *
 * @param handle  The advertising set handle.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_stop(btsrv_le_adv_handle_t handle);

/**
 * @brief set LE advertising data
 *
 * Set the advertising data.
 *
 * @param handle  The advertising set handle.
 * @param data  AD type data for advertising.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_set_adv_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

/**
 * @brief set scan response data
 *
 * Set the scan response data of the advertising set.
 *
 * @param handle  The advertising set handle.
 * @param data  AD type data for scan response.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_set_scan_rsp_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

/**
 * @brief update the advertising parameters
 *
 * Update the parameters of the advertising set.
 *
 * @param handle  The advertising set handle.
 * @param param  parameters to update the advertising set.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_adv_update_param(btsrv_le_adv_handle_t handle, struct bt_le_adv_param *param);

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BTIF_LE_ADV_H__*/


