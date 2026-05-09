/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_CONFIG_H
#define __ACTDBG_CONFIG_H

#include <stdio.h>
#include <stdarg.h>
#include <autoconf.h>
#include <kernel.h>

#ifndef CONFIG_ACTDBG_PRIO
#define CONFIG_ACTDBG_PRIO 0
#endif
#ifndef CONFIG_ACTDBG_STACKSIZE
#define CONFIG_ACTDBG_STACKSIZE 4096
#endif

#ifndef ARCH_STACK_PTR_ALIGN
#define ARCH_STACK_PTR_ALIGN 8
#endif

#define CONFIG_BOARD            	"ATS3639_DVB_BOARD"
#define CONFIG_SOC_SERIES 			"seal"
#define CONFIG_BOARD_REVISION 		""


/* actdump config */
#ifndef CONFIG_ACTDUMP_SECTION
#define ACTDUMP_SECTION
#else
#define ACTDUMP_SECTION __attribute__ ((__section__(.actdump)))
#endif

#define snprintk(...) snprintf(__VA_ARGS__)
#define vsnprintk(str, size, fmt, ap) vsnprintf(str, size, fmt, ap)

#define CONFIG_ACTDBG_PRINTK(...) printk(__VA_ARGS__)

#define CONFIG_ACTDBG_VPRINTK(format, args)  vprintk(format, args)

#define CONFIG_ACTDBG_SNPRINTK(buffer, size, format, ...)  snprintf(buffer, size, format, ##__VA_ARGS__)                          

#define CONFIG_ACTDBG_VSNPRINTK(buffer, size, format, args) vsnprintf(buffer, size, format, args)


static inline bool linker_is_in_rodata(const void *addr)
{
	extern char __rodata_start[];
	extern char __rodata_end__[];
	#define RO_START __rodata_start
	#define RO_END __rodata_end__

	return (((const char *)addr >= (const char *)RO_START) &&
		((const char *)addr < (const char *)RO_END));

	#undef RO_START
	#undef RO_END
}

extern int hex2char(uint8_t x, char *c);

#endif