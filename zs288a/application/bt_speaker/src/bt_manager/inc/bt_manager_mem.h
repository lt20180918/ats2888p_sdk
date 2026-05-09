/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __BT_MANAGER_MEM_H__
#define __BT_MANAGER_MEM_H__

#ifdef __cplusplus
extern "C" {
#endif

void* bt_manager_mem_malloc(int size);

void bt_manager_mem_free(void* ptr);

#ifdef __cplusplus
}
#endif

#endif
