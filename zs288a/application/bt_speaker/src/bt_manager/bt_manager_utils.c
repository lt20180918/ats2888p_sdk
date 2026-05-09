#include "bt_manager_utils.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include "printk_dma.h"

#define BT_MANAGER_PRINT_BUF_LEN		64
static char s_bt_mgr_print_buf[BT_MANAGER_PRINT_BUF_LEN];

static int bt_manager_print_hex_space(const char *prefix, const void *data, int size, bool space)
{
	int  i = 0, j = 0;
	char c1, c2, *sbuf = s_bt_mgr_print_buf;

	if (prefix != NULL) {
		while ((sbuf[j] = prefix[j]) != '\0' && (j + 6) < BT_MANAGER_PRINT_BUF_LEN) {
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

		if (((i + 1) % 16) == 0 || (j + 6) >= BT_MANAGER_PRINT_BUF_LEN) {
#ifdef CONFIG_ACTIONS_PRINTK_DMA
			sbuf[j++] = '\n';
			sbuf[j] = '\r';
			uart_dma_send_buf_ex(sbuf,j);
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
		uart_dma_send_buf_ex(sbuf,j);
#else
		sbuf[j] = '\0';
		printk("%s\n", sbuf);
#endif
	}

	return i;
}

int bt_manager_print_hex(const char *prefix, const void *data, int size)
{
	return bt_manager_print_hex_space(prefix, data, size, true);
}

int bt_manager_print_linkkey(const char *prefix, const void *data, int size)
{
	return bt_manager_print_hex_space(prefix, data, size, false);
}

