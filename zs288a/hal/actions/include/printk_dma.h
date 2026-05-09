/*
 * Copyright (c) 2015 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_PRINTK_DMA_H_
#define ZEPHYR_INCLUDE_PRINTK_DMA_H_


#ifdef CONFIG_ACTIONS_PRINTK_DMA
void trace_set_panic(void);
void printk_dma_switch(int sw_dma);
int uart_dma_send_buf(const uint8_t *buf, int len);
int uart_dma_send_buf_ex(const uint8_t *buf, int len);
int uart_dma_send_buf_prepare(const uint8_t *buf, int len);
void uart_dma_send_buf_prepare_over(void);
#endif

#ifdef CONFIG_PRINTK
void printk_acts(const char *fmt, ...);
#endif

#endif

