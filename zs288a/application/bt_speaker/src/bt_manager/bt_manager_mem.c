/*
 * Copyright (c) 2021 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_manager_mem.h"
#include <mem_manager.h>
#include <os_common_api.h>

void* bt_manager_mem_malloc(int size)
{
	void* ptr = mem_malloc(size);
	if (!ptr) {  
		SYS_LOG_ERR("malloc failed %d bytes\n", size);
	}
	return ptr;
}

void bt_manager_mem_free(void* ptr)
{
	if (!ptr) {
		SYS_LOG_ERR("Invalid mem address %x\n", ptr);
		return;
	}
	mem_free(ptr);
}

