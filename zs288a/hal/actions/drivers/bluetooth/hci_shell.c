/*
 * Copyright (c) 2018 Prevas A/S
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/shell/shell.h>
#include <stdlib.h>
#include <drivers/adc.h>
#include <ctype.h>
#include <zephyr/sys/util.h>
#include <zephyr/devicetree.h>

#ifndef CONFIG_ACTS_BT
#include <bluetooth/buf.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#endif

#include <drivers/bluetooth/bt_drv.h>
#include "btdrv_ctx.h"
#ifdef CONFIG_BT_DRV_MANAGER
#include "bt_drv_manager.h"
#endif


//#define LOG_LEVEL CONFIG_LOG_DEFAULT_LEVEL
//#include <zephyr/logging/log.h>
//LOG_MODULE_REGISTER(btdrv_shell);

#ifdef CONFIG_BT_HCI_SHELL

#define CONSOLE_CMD_BUF_SIZE  60

int console_get_byte_value(char* str_buf, uint8_t* value)
{
    char*  s = str_buf;
    char   tmp_buf[3];

    if (!(isxdigit(s[0]) && isxdigit(s[1])))
        return 0;

    tmp_buf[0] = s[0];
    tmp_buf[1] = s[1];
    tmp_buf[2] = '\0';

    *value = (uint8_t)strtoul(tmp_buf, NULL, 16);
    s += 2;

    return (int)(s - str_buf);
}

static int print_hex(const char *prefix, const uint8_t *data, int size)
{
	int n = 0;

	if (!size) {
		printk("%s zero-length signal packet\n", prefix);
		return 0;
	}

	if (prefix) {
		printk("%s", prefix);
	}

	while (size--) {
		printk("%02x ", *data++);
		n++;
		if (n % 16 == 0) {
			printk("\n");
		}
	}

	if (n % 16) {
		printk("\n");
	}

	return 0;
}



// HCI_Command
static int cmd_hci_tx(const struct shell *shell, size_t argc, char **argv)
{
	if (argc < 4)
	{
		shell_error(shell, "Usage:\n hcitx [OGF] [OCF] [PayloadLen] [PAYLOAD], eg. {hcitx 03 1a 01 00}\n");
		return -1;
	}

	int argc_valid = argc -1;
	uint8_t  data_buf[20];
	int   data_len = 0;

	uint8_t   OGF = 0;
	uint8_t   OCF = 0;
	uint16_t  OpCode;
	uint16_t  payload_len = 0;
	char* s = NULL;
	int result = 0;

	data_buf[0] = 0x01;

	s = argv[1];
	console_get_byte_value(s, &OGF);
	s = argv[2];
	console_get_byte_value(s, &OCF);
	OpCode = (OGF << 10) | OCF;
	memcpy(&data_buf[1], &OpCode, 2);

	s = argv[3];
	console_get_byte_value(s, (uint8_t*)&payload_len);
	data_buf[3] = payload_len;  // Parameter Total Length
	data_len = 4 + payload_len;

	if ((argc_valid - 3) < payload_len)
	{
		printk("cmd_hci_tx err date_len %d invalid\n", data_len);
		goto Err;
	}

	int i;
	for(i=0; i < payload_len; i++)
	{
		s = argv[4+i];
		console_get_byte_value(s, &data_buf[4+i]);
	}
	print_hex("TX:", data_buf, data_len);
		    
	if (data_len > 0)
	{    
		result = btdrv_send(data_buf[0], &data_buf[1], data_len-1);
	}

	if (result != 0)
	{
	    printk("cmd_hci_tx err %d", result);
	}

Err:	
	//free(data_buf);
	return 0;
}
#endif



int bt_vs_write_bb_reg(uint32_t addr, uint32_t val)
{
#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		return bt_bqb_vs_write_bb_reg(addr, val);
	}
#endif

#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
	return bt_stack_vs_write_bb_reg(addr, val);
#elif defined(CONFIG_BT_DRV_MANAGER)
	return btdrv_vs_write_bb_reg(addr, val);
#else
	return 0;
#endif
}

int bt_vs_read_bb_reg(uint32_t addr, uint8_t size)
{
#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		return bt_bqb_vs_read_bb_reg(addr, size);
	}
#endif

#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
	return bt_stack_vs_read_bb_reg(addr, size);
#elif defined(CONFIG_BT_DRV_MANAGER)
	return btdrv_vs_read_bb_reg(addr, size);
#else
	return 0;
#endif
}

int bt_vs_write_rf_reg(uint16_t addr, uint16_t val)
{
#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		return bt_bqb_vs_write_rf_reg(addr, val);
	}
#endif

#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
	return bt_stack_vs_write_rf_reg(addr, val);
#elif defined(CONFIG_BT_DRV_MANAGER)
	return btdrv_vs_write_rf_reg(addr, val);
#else
	return 0;
#endif
}

int bt_vs_read_rf_reg(uint16_t addr, uint8_t size)
{
#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		return bt_bqb_vs_read_rf_reg(addr, size);
	}
#endif

#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
	return bt_stack_vs_read_rf_reg(addr, size);
#elif defined(CONFIG_BT_DRV_MANAGER)
	return btdrv_vs_read_rf_reg(addr, size);
#else
	return 0;
#endif
}

static int shell_cmd_bqb_bb(const struct shell *shell,
                    size_t argc, char **argv)
{
    uint32_t addr = strtoul(argv[2], NULL, 16);
    uint32_t val = strtoul(argv[3], NULL, 16);
    uint8_t size = strtoul(argv[3], NULL, 10);

    if (!strcmp(argv[1], "read")) {
        bt_vs_read_bb_reg(addr, size);
    } else if (!strcmp(argv[1], "write")) {
        bt_vs_write_bb_reg(addr, val);
    } else {
        return -EINVAL;
    }

    return 0;
}

static int shell_cmd_bqb_rf(const struct shell *shell,
                    size_t argc, char **argv)
{
    uint16_t addr = strtoul(argv[2], NULL, 16);
    uint16_t val = strtoul(argv[3], NULL, 16);
    uint8_t size = strtoul(argv[3], NULL, 10);

    if (!strcmp(argv[1], "read")) {
        bt_vs_read_rf_reg(addr, size);
    } else if (!strcmp(argv[1], "write")) {
        bt_vs_write_rf_reg(addr, val);
    } else {
        return -EINVAL;
    }

    return 0;
}


static int shell_cmd_bqb_bb1(const struct shell *shell,
					size_t argc, char **argv)
{
	uint32_t addr = strtoul(argv[2], NULL, 16);
	uint32_t val = strtoul(argv[3], NULL, 16);
	uint8_t size = strtoul(argv[3], NULL, 10);

	addr |= (1<<27); 
	if (!strcmp(argv[1], "read")) {
		bt_vs_read_bb_reg(addr, size);
	} else if (!strcmp(argv[1], "write")) {
		bt_vs_write_bb_reg(addr, val);
	} else {
		return -EINVAL;
	}

	return 0;
}

static int shell_cmd_bqb_rf1(const struct shell *shell,
				size_t argc, char **argv)
{
	uint16_t addr = strtoul(argv[2], NULL, 16);
	uint16_t val = strtoul(argv[3], NULL, 16);
	uint8_t size = strtoul(argv[3], NULL, 10);

	addr |= (1<<15); 
	if (!strcmp(argv[1], "read")) {
		bt_vs_read_rf_reg(addr, size);
	} else if (!strcmp(argv[1], "write")) {
		bt_vs_write_rf_reg(addr, val);
	} else {
		return -EINVAL;
	}

	return 0;
}




SHELL_STATIC_SUBCMD_SET_CREATE(btdrv_cmds,

#ifdef CONFIG_BT_HCI_SHELL
	SHELL_CMD(hci-tx, NULL, "HCI tx cmd", cmd_hci_tx),
#endif
	SHELL_CMD(bb-reg, NULL, "read/write btc bb ctl", shell_cmd_bqb_bb),
	SHELL_CMD(rf-reg, NULL, "read/write btc rf ctl", shell_cmd_bqb_rf),

	SHELL_CMD(bb1-reg, NULL, "read/write btc1 bb ctl", shell_cmd_bqb_bb1),
	SHELL_CMD(rf1-reg, NULL, "read/write btc1 rf ctl", shell_cmd_bqb_rf1),

	SHELL_SUBCMD_SET_END /* Array terminated. */
);


SHELL_CMD_REGISTER(bt, &btdrv_cmds, "bt driver commands", NULL);

