/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt debug api.
 */

#ifndef __BT_DEBUG_H__
#define __BT_DEBUG_H__

#include "bt_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BT_DEBUG_ENABLE

#ifdef BT_DEBUG_ENABLE
#include "bt_platform_debug_wrapper.h"

//#define BT_DEBUG_PRINT_FORCE_NO_FUNC_NAME

#if !defined(BT_DEBUG_PRINT_FORCE_NO_FUNC_NAME)
#define BT_LOG_ERR(...)         BT_PLATFORM_DEBUG_LOG_ERR(__VA_ARGS__)
#define BT_LOG_WRN(...)         BT_PLATFORM_DEBUG_LOG_WRN(__VA_ARGS__)
#define BT_LOG_INF(...)         BT_PLATFORM_DEBUG_LOG_INF(__VA_ARGS__)
#define BT_LOG_DBG(...)         BT_PLATFORM_DEBUG_LOG_DBG(__VA_ARGS__)
#else 
#define BT_LOG_ERR(...)         BT_PLATFORM_DEBUG_NO_NAME_LOG_ERR(__VA_ARGS__)
#define BT_LOG_WRN(...)         BT_PLATFORM_DEBUG_NO_NAME_LOG_WRN(__VA_ARGS__)
#define BT_LOG_INF(...)         BT_PLATFORM_DEBUG_NO_NAME_LOG_INF(__VA_ARGS__)
#define BT_LOG_DBG(...)         BT_PLATFORM_DEBUG_NO_NAME_LOG_DBG(__VA_ARGS__)
#endif /*!defined(BT_DEBUG_PRINT_FORCE_NO_FUNC_NAME)*/

#define bt_printf(...)          bt_plartform_printf(__VA_ARGS__)
#define BT_ASSERT(cond)                       BT_PLATFORM_ASSERT(cond)
#define BT_ASSERT_MSG(cond, msg, ...)         BT_PLATFORM_ASSERT_MSG(cond, msg, ##__VA_ARGS__)

#else /*BT_DEBUG_ENABLE*/
#define BT_LOG_DBG(...)
#define BT_LOG_ERR(...)
#define BT_LOG_WRN(...)
#define BT_LOG_INF(...)
#define bt_printf(...)
#define BT_ASSERT(cond)
#define BT_ASSERT_MSG(cond, fmt, ...)
#endif /*BT_DEBUG_ENABLE*/

/* Compile-time assertion that makes the build to fail.
 * Common implementation swallows the message.
 */
#define BT_BUILD_ASSERT(cond)

extern int bt_debug_print_hex(const char *prefix, const void *data, int32_t size);

#ifdef __cplusplus
}
#endif

#endif /* __BT_LOG_H__ */

