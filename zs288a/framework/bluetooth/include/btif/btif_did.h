/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for did.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_DID_H__
#define __BTIF_DID_H__

#include "bt_status.h"
/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

struct bt_device_id_info{
	uint16_t vendor_id;
	uint16_t product_id;
	uint16_t id_source;
};

typedef enum {
	BTSRV_DID_EVT_DISCOVER_COMPLETE_CFM = 0,
} btsrv_did_evt_t;

typedef struct {
	bt_status_t status;
	uint16_t vendor_id;
	uint16_t product_id;
} btsrv_did_evt_discover_complete_cfm_t;

typedef void (*btsrv_did_evt_callback)(uint16_t acl_handle, btsrv_did_evt_t evt, void* data);

bt_status_t btif_did_start(btsrv_did_evt_callback cb);
bt_status_t btif_did_register_sdp(uint8_t *data, uint32_t len);
bt_status_t btif_did_discover(uint16_t acl_handle);
/**
 * @} end defgroup bt_service_apis
 */

#endif /*__BTIF_DID_H__*/

