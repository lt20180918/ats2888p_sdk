/*
 * Copyright (c) 2013-2014, Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Definitions of various linker Sections.
 *
 * Linker Section declarations used by linker script, C files and Assembly
 * files.
 */

#ifndef ZEPHYR_INCLUDE_LINKER_SECTIONS_ACT_H_
#define ZEPHYR_INCLUDE_LINKER_SECTIONS_ACT_H_

#define _ACT_S2_NOT_SAVE_SECTION_NAME			.act_s2_not_save_mem
#define _ACT_SLEEP_DATA_SECTION_NAME			.sleep.noinit

#include <zephyr/linker/section_tags.h>

#endif /* ZEPHYR_INCLUDE_LINKER_SECTIONS_ACT_H_ */
