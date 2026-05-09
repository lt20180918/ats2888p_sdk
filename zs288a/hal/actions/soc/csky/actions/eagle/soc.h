/*
 * Copyright (c) 2016 Open-RnD Sp. z o.o.
 * Copyright (c) 2016 Linaro Limited.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file SoC configuration macros for the LEOPARD family processors.
 *
 */

#ifndef _FALCON_SOC_H_
#define _FALCON_SOC_H_

#include <zephyr/sys/util.h>
#include <zephyr/sys/printk.h>
#include <zephyr/irq.h>
#include <types.h>

#ifndef _ASMLANGUAGE

#include <soc_regs.h>

/* Add include for DTS generated information */
#include <zephyr/devicetree.h>
#include <printk_dma.h>

#include "soc_clock.h"
#include "soc_reset.h"
#include "soc_irq.h"
#include "soc_gpio.h"
#include "soc_pinmux.h"
#include "soc_pmu.h"
#include "soc_pm.h"
#include "soc_sleep.h"
#include "soc_timer.h"
#include "soc_boot.h"
#include "soc_se.h"
#include "soc_memctrl.h"
#include "soc_pstore.h"

void jtag_set(void);
int soc_dvfs_opt(void);
void soc_watchdog_clear(void);
void wd_clear_wdreset_cnt(void);


//#define __FPU_PRESENT			1
#ifndef __MPU_PRESENT
#define __MPU_PRESENT           1
#endif
//#define CHIP_FALCON            1

#endif /* !_ASMLANGUAGE */

#endif /* _FALCON_SOC_H_ */
