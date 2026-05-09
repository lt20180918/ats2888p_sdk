/*
 * Copyright (c) 2013-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Full C support initialization
 *
 *
 * Initialization of full C support: zero the .bss, copy the .data if XIP,
 * call _Cstart().
 *
 * Stack is available in this module, but not the global data/bss until their
 * initialization is performed.
 */

#include <kernel_internal.h>
#include <zephyr/irq.h>
#include <zephyr/linker/linker-defs.h>


#ifdef CONFIG_ROM_PERF_ENABLE
extern void print_brom_performance(void);
#endif

/**
 *
 * @brief Prepare to and run C code
 *
 * This routine prepares for the execution of and runs C code.
 *
 * @return N/A
 */

volatile int jtag =1;
void jtag_wait(void)
{
	printk("jtag wait\n");
	while(jtag);
}

void _PrepC(void)
{
	z_bss_zero();
#ifdef CONFIG_XIP
	z_data_copy();
#endif
	printk("c init ok\n");
	//while(jtag);
	printk("c ramsize =0x%x \n", (uint32_t) &__ramfunc_size);
	printk("c init ok fater\n");
	z_cstart();
	CODE_UNREACHABLE;
}

void _update_time_slice_before_swap(void)
{
}

void _check_stack_sentinel(void)
{

}

