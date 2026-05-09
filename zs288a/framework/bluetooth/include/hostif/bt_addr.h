/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt address.
 */

#ifndef __BT_ADDR_H__
#define __BT_ADDR_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BT_ADDR_LE_PUBLIC       0x00
#define BT_ADDR_LE_RANDOM       0x01
#define BT_ADDR_LE_PUBLIC_ID    0x02
#define BT_ADDR_LE_RANDOM_ID    0x03
#define BT_ADDR_LE_UNRESOLVED   0xFE /* Resolvable Private Address * (Controller unable to resolve) */
#define BT_ADDR_LE_ANONYMOUS    0xFF /* No address provided * (anonymous advertisement)*/
typedef uint8_t bt_addr_le_type_t;

/** Length in bytes of a standard Bluetooth address */
#define BT_ADDR_SIZE 6

/** Bluetooth Device Address */
typedef struct {
	uint8_t  val[BT_ADDR_SIZE];
} bt_addr_t;

/** Length in bytes of an LE Bluetooth address. Not packed, so no sizeof() */
#define BT_ADDR_LE_SIZE 7

/** Bluetooth LE Device Address */
typedef struct {
	bt_addr_le_type_t type;
	bt_addr_t a;
} bt_addr_le_t;

#ifdef __cplusplus
}
#endif

#endif /*__BT_ADDR_H__ */

