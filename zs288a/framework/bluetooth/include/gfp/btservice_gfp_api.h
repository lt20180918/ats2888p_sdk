/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt service interface
 */

#ifndef _BTSERVICE_GFP_API_H_
#define _BTSERVICE_GFP_API_H_
#include "btif_base.h"
#include "btif_tws.h"

#include <acts_bluetooth/sdp.h>


typedef int (*btsrv_gfp_pairing_request_callback)(uint8_t* , uint32_t);
typedef void (*btsrv_gfp_auth_timeout_start)(uint32_t);
typedef void (*btsrv_gfp_auth_timeout_stop)(void);

void btsrv_gfp_pairing_request_reg(btsrv_gfp_pairing_request_callback callback);
void btsrv_gfp_cap_io_set(bool enable);
void btsrv_gfp_confirm_pairing_reply(bool success);
void btsrv_gfp_timeout_start_cb(btsrv_gfp_auth_timeout_start cb);
void btsrv_gfp_timeout_stop_cb(btsrv_gfp_auth_timeout_stop cb);

#endif
