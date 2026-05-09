/* Macros for tagging symbols and putting them in the correct sections. */

/*
 * Copyright (c) 2013-2014, Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_LINKER_SECTION_TAGS_ACT_H_
#define ZEPHYR_INCLUDE_LINKER_SECTION_TAGS_ACT_H_

#include <zephyr/toolchain.h>
#include <linker/sections_acts.h>

#if !defined(_ASMLANGUAGE)

#if defined(CONFIG_ARM) ||  defined(CONFIG_CSKY)

#define __act_s2_notsave	Z_GENERIC_SECTION(_ACT_S2_NOT_SAVE_SECTION_NAME)

#ifdef CONFIG_SLEEP_FUNC_IN_SRAM
#define __act_s2_sleep_data	Z_GENERIC_SECTION(_ACT_SLEEP_DATA_SECTION_NAME)
#else
#define __act_s2_sleep_data      /*sleep func in sram section, so sleep_data in data section*/
#endif

#endif /* CONFIG_ARM */

#endif /* !_ASMLANGUAGE */

#endif /* ZEPHYR_INCLUDE_LINKER_SECTION_TAGS_ACT_H_ */
