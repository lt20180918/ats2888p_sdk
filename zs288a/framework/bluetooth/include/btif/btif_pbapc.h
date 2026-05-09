/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */

#ifndef _BTIF_PBAPC_H_
#define _BTIF_PBAPC_H_

#include <stdint.h>
#include "bt_addr.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

typedef struct parse_vcard_result pbap_vcard_result_t;

typedef enum {
	/** notifying that pbap connect failed*/
	BTSRV_PBAP_CONNECT_FAILED,
	/** notifying that pbap connected*/
	BTSRV_PBAP_CONNECTED,
	/** notifying that pbap disconnected */
	BTSRV_PBAP_DISCONNECTED,
	/** notifying that pbap vcard result */
	BTSRV_PBAP_VCARD_RESULT,
} btsrv_pbap_event_e;

typedef struct {
	uint16_t acl_handle;
} btsrv_pbap_evt_connect_cfm_t;

typedef btsrv_pbap_evt_connect_cfm_t btsrv_pbap_evt_disconnect_ind_t;

typedef void (*btsrv_pbap_callback)(btsrv_pbap_event_e event, uint8_t app_id, void *data, uint8_t size);

struct bt_get_pb_param {
	bt_addr_t bd;
	uint8_t app_id;
	char *pb_path;
	btsrv_pbap_callback cb;
};

int btif_pbap_start(void);
int btif_pbap_get_phonebook(struct bt_get_pb_param *param);
int btif_pbap_abort_get(uint8_t app_id);

/**
 * @} end defgroup bt_service_apis
 */

#endif /*_BTIF_PBAPC_H_*/

