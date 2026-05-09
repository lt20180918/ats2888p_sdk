/*
 * Copyright (c) 2013-2014, Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * DESCRIPTION
 * Platform independent, commonly used macros and defines related to linker
 * script.
 *
 * This file may be included by:
 * - Linker script files: for linker section declarations
 * - C files: for external declaration of address or size of linker section
 * - Assembly files: for external declaration of address or size of linker
 *   section
 */

#ifndef ZEPHYR_INCLUDE_LINKER_LINKER_DEFS_ACTS_H_
#define ZEPHYR_INCLUDE_LINKER_LINKER_DEFS_ACTS_H_

#include <zephyr/toolchain.h>
#include <zephyr/toolchain/common.h>
#include <zephyr/linker/sections.h>
#include <zephyr/sys/util.h>
#include <offsets.h>

#ifdef _LINKER

#elif defined(_ASMLANGUAGE)

#else /* ! _ASMLANGUAGE */

#include <zephyr/types.h>

#ifdef CONFIG_SLEEP_FUNC_IN_SRAM
#define __sleepfunc	__attribute__((noinline))			\
			__attribute__((long_call, section(".sleepfunc")))
extern char _sleepfunc_ram_start[];
extern char _sleepfunc_ram_end[];
extern char _sleepfunc_ram_size[];
extern char _sleepfunc_rom_start[];
#else
#define __sleepfunc __ramfunc
#endif

#endif /* ! _ASMLANGUAGE */

#endif /* ZEPHYR_INCLUDE_LINKER_LINKER_DEFS_ACTS_H_ */
