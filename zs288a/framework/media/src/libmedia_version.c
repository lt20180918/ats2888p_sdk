/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief lib OTA version interface
 */
#include <zephyr/kernel.h>

#define LIBMEDIA_VERSION_NUMBER     0x01000000
#define LIBMEDIA_VERSION_STRING     "1.0.0"

uint32_t libmedia_version_dump(void)
{
	printk("libmedia: version %s ,release time: %s:%s\n",LIBMEDIA_VERSION_STRING, __DATE__, __TIME__);
	return LIBMEDIA_VERSION_NUMBER;
}