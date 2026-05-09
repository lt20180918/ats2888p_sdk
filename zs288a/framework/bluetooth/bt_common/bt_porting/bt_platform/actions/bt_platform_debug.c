/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt debug wrap function
 */
#include <stdio.h>
#include <stdbool.h>

#include "bt_platform_debug_wrapper.h"

#ifdef CONFIG_ACTIONS_PRINTK_DMA
#include "printk_dma.h"
#endif

#define STACK_PRINT_BUF_LEN		64
static char print_buf[STACK_PRINT_BUF_LEN];

int bt_platform_debug_print_hex(const char *prefix, const void *data, int size)
{
	int  i = 0, j = 0;
	char c1, c2, *sbuf = print_buf;
	bool space = true;

	if (prefix != NULL) {
		while ((sbuf[j] = prefix[j]) != '\0' && (j + 6) < STACK_PRINT_BUF_LEN) {
			j++;
		}
	}

	for (i = 0; i < size; i++) {
		c1 = ((uint8_t *)data)[i] >> 4;
		c2 = ((uint8_t *)data)[i] & 0x0F;
		if (space) {
			sbuf[j++] = ' ';
		}
		sbuf[j++] = (c1 >= 10) ? (c1 + 'a' - 10) : (c1 + '0');
		sbuf[j++] = (c2 >= 10) ? (c2 + 'a' - 10) : (c2 + '0');

		if (((i + 1) % 16) == 0 || (j + 6) >= STACK_PRINT_BUF_LEN) {
#ifdef CONFIG_ACTIONS_PRINTK_DMA
			sbuf[j++] = '\n';
			sbuf[j] = '\r';
			uart_dma_send_buf_ex((const uint8_t *)sbuf,j);
#else
			sbuf[j] = '\0';
			printk("%s\n", sbuf);
#endif
			j = 0;
		}
	}

	if (j > 0) {
#ifdef CONFIG_ACTIONS_PRINTK_DMA
		sbuf[j++] = '\n';
		sbuf[j] = '\r';
		uart_dma_send_buf_ex((const uint8_t *)sbuf,j);
#else
		sbuf[j] = '\0';
		printk("%s\n", sbuf);
#endif
	}

	return i;
}

