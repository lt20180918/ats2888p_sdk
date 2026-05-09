/* Copyright (c) 2022 Nordic Semiconductor ASA
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __BT_STR_H__
#define __BT_STR_H__

#include "bt_addr.h"
#include "bt_uuid.h"

/* NOTE: These helper functions always encodes into the same buffer storage.
 * It is the responsibility of the user of this function to copy the information
 * in this string if needed.
 *
 * NOTE: These functions are not thread-safe!
 */
const char *bt_hex(const void *buf, uint32_t len);
uint8_t bt_u8_to_dec(char *buf, uint8_t buflen, uint8_t value);
const char *bt_addr_str(const bt_addr_t *addr);
const char *bt_addr_le_str(const bt_addr_le_t *addr);
const char *bt_uuid_str(const struct bt_uuid *uuid);

#endif /*__BT_STR_H__*/

