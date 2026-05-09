/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt platform wrapper of the debug.
 */

#ifndef __BT_PLATFORM_DEBUG_WRAPPER_H__
#define __BT_PLATFORM_DEBUG_WRAPPER_H__

#include "os_common_api.h"

extern int bt_platform_debug_print_hex(const char *prefix, const void *data, int size);

#define BT_PLATFORM_DEBUG_NO_NAME_LOG_ERR(...)	\
		do {	\
				Z_LOG_ACTS(LOG_LEVEL_ERR, __VA_ARGS__);  \
		} while (0)

#define BT_PLATFORM_DEBUG_NO_NAME_LOG_WRN(...)	\
		do {	\
				Z_LOG_ACTS(LOG_LEVEL_WRN, __VA_ARGS__);  \
		} while (0)

#define BT_PLATFORM_DEBUG_NO_NAME_LOG_INF(...)	\
		do {	\
				Z_LOG_ACTS(LOG_LEVEL_INF, __VA_ARGS__);  \
		} while (0)
		
#define BT_PLATFORM_DEBUG_NO_NAME_LOG_DBG(...)	\
		do {	\
				Z_LOG_ACTS(LOG_LEVEL_DBG, __VA_ARGS__);  \
		} while (0)

#define BT_PLATFORM_DEBUG_LOG_ERR(...)         SYS_LOG_ERR(__VA_ARGS__)
#define BT_PLATFORM_DEBUG_LOG_WRN(...)         SYS_LOG_WRN(__VA_ARGS__)
#define BT_PLATFORM_DEBUG_LOG_INF(...)         SYS_LOG_INF(__VA_ARGS__)
#define BT_PLATFORM_DEBUG_LOG_DBG(...)         SYS_LOG_DBG(__VA_ARGS__)

#define BT_PLATFORM_ASSERT(cond)                __ASSERT_NO_MSG(cond)
#define BT_PLATFORM_ASSERT_MSG(cond, msg, ...)  __ASSERT(cond, msg, ##__VA_ARGS__)

#define bt_plartform_printf(...)                printk(__VA_ARGS__)


#endif /*__BT_PLATFORM_DEBUG_WRAPPER_H__*/

