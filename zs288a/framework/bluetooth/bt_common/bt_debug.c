/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt debug interface
 */
#include "bt_debug.h"
#include "bt_platform_debug_wrapper.h"

int bt_debug_print_hex(const char *prefix, const void *data, int32_t size)
{
	return bt_platform_debug_print_hex((const char *)prefix, (const void *)data, size);
}

