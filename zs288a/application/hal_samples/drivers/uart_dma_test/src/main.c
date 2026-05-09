/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>
#include <hal_serial.h>

#define TEST_UART_COM  3
#define TEST_UART_BAUD            1000000

#define T_BUF_LEN 2048
static char test_buf[T_BUF_LEN+1];

static void uart_buadrate_set(void *h_uart, unsigned int buad)
{
	struct uart_config cfg;
	hal_uart_cfg_get(h_uart, &cfg);
	if(cfg.baudrate != buad){
		cfg.baudrate = buad;
		printk("set uart%d buad=%d\n", TEST_UART_COM, cfg.baudrate);
		hal_uart_cfg_set(h_uart, &cfg);
		hal_uart_cfg_get(h_uart, &cfg);
	}
	printk("cur uart%d buad=%d\n", TEST_UART_COM,  cfg.baudrate);
}


static int shell_uart_tx_test(const struct shell *shell, size_t argc, char **argv)
{
	char *pend;
	void *h_uart;
	unsigned int len, all_len = 0;
	size_t txlen, num = 0;
	if (argc != 2) {
		shell_print(shell, "use uart_tx len\n");
	}
	len = strtoul(argv[1], &pend, 0);
	shell_print(shell, "uart tx len=0x%x\n", len);

	h_uart = hal_uart_open(TEST_UART_COM);
	if(h_uart == NULL){
		shell_print(shell, "hal_uart_open open fail\n");
		return -1;
	}
	uart_buadrate_set(h_uart, TEST_UART_BAUD);
	while(all_len < len){
		txlen = sprintf(test_buf, "%d:1234567890abcdefgh01234abc111222333444555666777888999\n", num++);
		hal_uart_write(h_uart, test_buf, txlen);
		all_len += txlen;
		printk("%d len=%d\n", num, txlen);
	}
	printk("--tx all len=%d----\n", all_len);
	hal_uart_close(h_uart);
	return 0;
}

static int shell_uart_rx_test(const struct shell *shell, size_t argc, char **argv)
{
	char *pend;
	void *h_uart;
	unsigned int len, all_len = 0, show_len = 0;
	int b_rx_show;
	size_t rxlen;
	if (argc != 3) {
		shell_print(shell, "use uart_rx len show\n");
		return -1;
	}
	len = strtoul(argv[1], &pend, 0);
	shell_print(shell, "uart rx len=0x%x\n", len);
	if (!strcmp(argv[2], "show"))
		b_rx_show = 1;
	else
		b_rx_show = 0;

	h_uart = hal_uart_open(TEST_UART_COM);
	if(h_uart == NULL){
		shell_print(shell, "hal_uart_open open fail\n");
		return -1;
	}
	uart_buadrate_set(h_uart, TEST_UART_BAUD);
	while(all_len < len){
		rxlen = hal_uart_read_ov(h_uart, test_buf, T_BUF_LEN, 100);
		if(rxlen > 0){
			all_len += rxlen;
			if(b_rx_show){
				test_buf[rxlen] = 0;
				printk("all=%d, rxlen=%d :%s\n", all_len, rxlen, test_buf);
			}else{
				printk(".");
			}
		}else{
			if(show_len != all_len){
				show_len = all_len;
				printk("\n cur rxall=%d \n", all_len);
			}
		}
	}
	printk("\n --rx all len=%d----\n", all_len);
	hal_uart_close(h_uart);
	return 0;
}

int main(void)
{
	printk("uart dma test! %s\n", CONFIG_BOARD);
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_uart_dma,
	SHELL_CMD(uart_tx, NULL, "uart_tx len", shell_uart_tx_test),
	SHELL_CMD(uart_rx, NULL, "uart_rx len", shell_uart_rx_test),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(uart_dma, &sub_uart_dma, "uart dma commands", NULL);

