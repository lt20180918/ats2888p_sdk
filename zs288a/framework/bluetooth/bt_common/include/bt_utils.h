/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt utils APIs.
 */

#ifndef __BT_UTILS_H__
#define __BT_UTILS_H__

#include "bt_types.h"

#define BT_STRINGIFY(x)  #x

#ifndef __COUNTER__
/* XCC (GCC-based compiler) doesn't support __COUNTER__
 * but this should be good enough
 */
#define __COUNTER__ __LINE__
#endif

#define ___in_bt_section(a, b, c) \
	__attribute__((section("." BT_STRINGIFY(a) "." BT_STRINGIFY(b) "." BT_STRINGIFY(c))))
#define __in_bt_section_unique(seg) ___in_bt_section(seg, __FILE__, __COUNTER__)

#define __IN_BT_HOST_SECTION           __in_bt_section_unique(bthost_bss)//__in_section_unique(bthost_bss)
#define __IN_BT_HOST_SECTION_NOINT     __in_bt_section_unique(noinit)
#define __IN_BT_STACK_SECTION           __IN_BT_HOST_SECTION

#ifndef __bt_ramfunc
#if !defined(CONFIG_XIP)
#define __bt_ramfunc
#elif defined(CONFIG_ARCH_HAS_RAMFUNC_SUPPORT)
#if defined(CONFIG_ARM)
#define __bt_ramfunc	__attribute__((noinline))			\
			__attribute__((long_call, section(".ramfunc")))
#else
#define __bt_ramfunc	__attribute__((noinline))			\
			__attribute__((section(".ramfunc")))
#endif
#endif /* __bt_ramfunc */
#endif /* __bt_ramfunc */

#define BT_CONTAINER_OF(ptr, type, field) \
		((type *)(((char *)(ptr)) - offsetof(type, field)))

#define BT_ARCH_STACK_PTR_ALIGN		8

#define BT_MIN(a, b) (((a) < (b)) ? (a) : (b))

/**
 * @brief Obtain the maximum of two values.
 *
 * @note Arguments are evaluated twice. Use Z_MAX for a GCC-only, single
 * evaluation version
 *
 * @param a First value.
 * @param b Second value.
 *
 * @returns Maximum value of @p a and @p b.
 */
#define BT_MAX(a, b) (((a) > (b)) ? (a) : (b))

#define BT_ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))

#define BT_BIT(n)  (1UL << (n))

#define BT_BIT_MASK(n) (BT_BIT(n) - 1UL)

#define BT_ARG_UNUSED(x) (void)(x)

/**
 * @brief Divide and round up.
 *
 * Example:
 * @code{.c}
 * DIV_ROUND_UP(1, 2); // 1
 * DIV_ROUND_UP(3, 2); // 2
 * @endcode
 *
 * @param n Numerator.
 * @param d Denominator.
 *
 * @return The result of @p n / @p d, rounded up.
 */
#define BT_DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))

#define bt_utils_snprintf snprintf
#define bt_utils_vsnprintf vsnprintf

void bt_utils_str2hex(char *pbDest, char *pszSrc, int32_t nLen);

int32_t bt_utils_isdigit(char c);

int32_t bt_utils_isalpha(char c);

bool bt_utils_char2hex(char c, uint8_t *x);

bool bt_utils_hex2char(uint8_t x, char *c);

int32_t bt_utils_hex2bin(const char *hex, int32_t hexlen, uint8_t *buf, int32_t buflen);

#endif /*_BT_UTILS_H_ */

