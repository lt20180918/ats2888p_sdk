/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file security engine for Actions SoC
 */

#ifndef SE_H_
#define SE_H_

#include <zephyr/kernel.h>

#define CPY_MEM_TO_FIFO             0
#define CPY_FIFO_TO_MEM             1
#define CPY_MEM_TO_MEM              2
#define CPY_MEMU8_TO_FIFO           3

extern struct k_mutex se_lock;
extern void se_memcpy(void *out, const void *in,
                      size_t size, uint8_t direct);
#endif /* SE_H_ */
