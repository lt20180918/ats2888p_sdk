/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_CONFIG_H
#define __ACTDBG_CONFIG_H
#include <stdio.h>
#include <stdarg.h>

#include <version.h>
#if (KERNELVERSION >= 0x3020000)
#include <zephyr/kernel.h>
#else
#include <kernel.h>
#endif

/* actdbg config */
#ifndef CONFIG_ACTDBG_PRIO
#define CONFIG_ACTDBG_PRIO K_HIGHEST_APPLICATION_THREAD_PRIO
#endif
#ifndef CONFIG_ACTDBG_STACKSIZE
#define CONFIG_ACTDBG_STACKSIZE 2048
#endif

/* actdump config */
#ifndef CONFIG_ACTDUMP_SECTION
#define ACTDUMP_SECTION
#else
#define ACTDUMP_SECTION Z_GENERIC_SECTION(.actdump)
#endif
#define CONFIG_ACTDBG_PRINTK(...) printk(__VA_ARGS__)

#define CONFIG_ACTDBG_VPRINTK(format, args)  vprintk(format, args)

#define CONFIG_ACTDBG_SNPRINTK(buffer, size, format, ...)  snprintk(buffer, size, format, ##__VA_ARGS__)                          

#define CONFIG_ACTDBG_VSNPRINTK(buffer, size, format, args) vsnprintk(buffer, size, format, args)

#define CONFIG_ACTDBG_ZEPHYR_VERSION(major, minor)                                   \
  ((KERNEL_VERSION_MAJOR > (major)) ||                                             \
   ((KERNEL_VERSION_MAJOR == (major)) && (KERNEL_VERSION_MINOR > (minor))) ||      \
   ((KERNEL_VERSION_MAJOR == (major)) && ((KERNEL_VERSION_MINOR + 1) > (minor)) && \
    (KERNEL_PATCHLEVEL == 99)))
#endif