/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt memory APIs.
 */

#ifndef __BT_MEMORY_H__
#define __BT_MEMORY_H__

#include "bt_types.h"

#ifdef __cplusplus
extern "C" {
#endif

void *bt_mem_malloc(uint32_t size);

void bt_mem_free(void *ptr);

void bt_mem_set(void *ptr, uint8_t val, uint32_t size);

void *bt_mem_cpy(void *dest, const void *source, uint32_t size);

int bt_mem_cmp(const void *p1, const void *p2, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /*__BT_MEMORY_H__*/

