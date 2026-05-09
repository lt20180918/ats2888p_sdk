/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>

extern int dsp_test(void);
int main(void)
{
	printk("dsp sub system test! %s\n", CONFIG_BOARD);
	dsp_test();
	return 0;
}
