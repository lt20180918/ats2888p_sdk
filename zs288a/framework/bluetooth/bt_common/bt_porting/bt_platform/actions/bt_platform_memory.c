/** @brief Bluetooth common memory wrapper function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <core/mem_manager.h>
#include "bt_platform_wrapper.h"

void *bt_platform_mem_malloc(int size)
{
	void *p = mem_malloc(size);
	return p;
}

void bt_platform_mem_free(void *ptr)
{
	if (ptr != NULL) {
		mem_free(ptr);
	}
}