/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt host status.
 */

#ifndef __BT_STATUS_H__
#define __BT_STATUS_H__

#include <stdint.h>

#ifdef __cplusplus
	extern "C" {
#endif


/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_status_apis
 * @{
 */

#define BT_STATUS_SUCCESS                     0x00    /* Operation Success */
#define BT_STATUS_FAIL                        0x01    /* Operation Fail  */
#define BT_STATUS_BUSY                        0x02    /* Operation fail due to busy  */
#define BT_STATUS_INVALID_PARAM               0x03    /* Invalid argument */
#define BT_STATUS_OOM                         0x04    /* Out of memory */
#define BT_STATUS_CONN_EXIST                  0x05    /* Connection exist */
#define BT_STATUS_CONN_NOT_EXIST              0x06    /* Connection not exist */
#define BT_STATUS_INVALID_STATE               0x07    /* Invalid State */
#define BT_STATUS_INVALID_LEN                 0x08    /* Invalid Length */
#define BT_STATUS_UNSUPPORT                   0x09    /* Unsupport */
#define BT_STATUS_LOCAL_HOST_PLAY             0x0a    /* Trigger by user*/
#define BT_STATUS_LOCAL_HOST_TERM             0x0c    /* local host terminate */
#define BT_STATUS_TIMEOUT                     0x0d    /* timeout */
#define BT_STATUS_DEVICE_NOT_EXIST            0x0e    /* device not exist */
#define BT_STATUS_DISALLOW                    0x0f    /* opearation disallow */
#define BT_STATUS_LINKKEY_MISS                0x90    /* Remote device linkkey miss */
typedef uint8_t bt_status_t;

/**
 * @} end defgroup bt_status_apis
 */


#ifdef __cplusplus
}
#endif

#endif /**__BT_STATUS_H__*/

