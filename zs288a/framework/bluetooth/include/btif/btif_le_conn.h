/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */

#ifndef _BTIF_LE_CONN_H_
#define _BTIF_LE_CONN_H_
#include "bt_addr.h"
#include "bt_status.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

bt_addr_le_t *btif_get_le_addr_by_handle(uint16_t handle);


/**
 * @} end defgroup bt_service_apis
 */

#endif /*_BTIF_LE_CONN_H_*/

