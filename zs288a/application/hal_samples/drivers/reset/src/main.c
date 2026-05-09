/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <stdbool.h>
#include <soc_reset.h>
#include <soc_regs.h>

#define RESET_SAMPLE_TEST_CNT (3)


int main(void)
{
	int loop=0;
	uint32_t uart0_ctl_bak, uart0_br_bak;

	uart0_ctl_bak = sys_read32(UART0_CTL);
	uart0_br_bak = sys_read32(UART0_BR);

	while(loop < RESET_SAMPLE_TEST_CNT) {
		printk("RESET Test Cnt: %d\n", loop+1);

		acts_reset_peripheral_assert(RESET_ID_UART0);
		printk("not show after assert!\n");

		acts_reset_peripheral_deassert(RESET_ID_UART0);
		sys_write32(uart0_ctl_bak, UART0_CTL);
		sys_write32(uart0_br_bak, UART0_BR);
		printk("show after deassert!\n");

		acts_reset_peripheral_assert(RESET_ID_UART0);
		printk("not show after assert!\n");

		acts_reset_peripheral(RESET_ID_UART0);
		sys_write32(uart0_ctl_bak, UART0_CTL);
		sys_write32(uart0_br_bak, UART0_BR);		
		printk("show after toggle!\n");

		loop++;
	}

	printk("RESET Test Finish!\n");

	return 0;
}

