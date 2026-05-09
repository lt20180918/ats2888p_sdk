/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief erroh
 */

#ifndef ZEPHYR_INCLUDE_ARCH_CSKY_ERROR_H_
#define ZEPHYR_INCLUDE_ARCH_CSKY_ERROR_H_



#ifdef __cplusplus
extern "C" {
#endif

#ifndef __ASSEMBLER__

extern void csky_except(int reason_p);
#define ARCH_EXCEPT(reason_p)	csky_except(reason_p)

#endif


#ifdef __cplusplus
}
#endif

#endif
