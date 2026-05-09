/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief CRC utils
 */

#ifndef __ACTDBG_CRC_H__
#define __ACTDBG_CRC_H__
#include <stdint.h>
uint16_t actdbg_crc16(const uint8_t *src, int len, uint16_t polynomial,
		     uint16_t initial_value, int pad);

uint32_t actdbg_crc32(uint32_t crc, const uint8_t *buf, int len);

#endif /* __ACTDBG_CRC_H__ */
