/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */

#ifndef _BTIF_HFG_H_
#define _BTIF_HFG_H_

#include "btif_hfp.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

enum btsrv_hfp_hf_ag_indicators {
	BTSRV_HFP_AG_SERVICE_IND,
	BTSRV_HFP_AG_CALL_IND,
	BTSRV_HFP_AG_CALL_SETUP_IND,
	BTSRV_HFP_AG_CALL_HELD_IND,
	BTSRV_HFP_AG_SINGNAL_IND,
	BTSRV_HFP_AG_ROAM_IND,
	BTSRV_HFP_AG_BATTERY_IND,
	BTSRV_HFP_AG_MAX_IND,
};

typedef enum {
	BTSRV_HFP_NONE_EV = 0,

} btsrv_hfp_event_e;


typedef void (*btsrv_hfp_ag_callback)(uint16_t acl_hdl, btsrv_hfp_event_e event,  uint8_t *param, int param_size);

int btif_hfp_ag_register_processer(void);
int btif_hfp_ag_start(btsrv_hfp_ag_callback cb);
int btif_hfp_ag_stop(void);
int btif_hfp_ag_update_indicator(enum btsrv_hfp_hf_ag_indicators index, uint8_t value);
int btif_hfp_ag_send_event(uint16_t acl_hdl, uint8_t *event, uint16_t len);



/**
 * @} end defgroup bt_service_apis
 */

#endif /*_BTIF_HFG_H_*/

