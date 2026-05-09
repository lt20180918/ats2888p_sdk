/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio Driver Shell implementation
 */
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>
#include <drivers/power_phy.h>
#include "charger.h"
#include "cw6305.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(bshell, CONFIG_LOG_DEFAULT_LEVEL);

extern int dump_cw6305_all_reg(void);
extern bool _cw6305_write_bytes(uint8_t reg, uint8_t *data, uint16_t len);
extern charger_phy_t charger_phy;

static int cmd_read_register(const struct shell *shell,
			      size_t argc, char **argv)
{
    charger_phy_t *charger = &charger_phy;

	charger->charger_debug_open = 1;
	dump_cw6305_all_reg();
	charger->charger_debug_open = 0;

	return 0;
}

static int cmd_write_register(const struct shell *shell,
			      size_t argc, char **argv)
{
	unsigned long addr;
	uint8_t value;
	bool result;

    charger_phy_t *charger = &charger_phy;

	addr = strtoul(argv[1], NULL, 16);
	value = (uint8_t)strtoul(argv[2], NULL, 16);
	LOG_INF("0x%lx: 0x%x", addr, value);
	charger->charger_debug_open = 1;
	result = _cw6305_write_bytes(addr, &value, 1);
	charger->charger_debug_open = 0;
	
	if(!result) {
		LOG_ERR("set reg fail: 0x%lx", addr);
	}

	return 0;
}

static int cmd_set_cc_current(const struct shell *shell,
			      size_t argc, char **argv)
{
	unsigned long val;

	val = strtoul(argv[1], NULL, 10);
    ext_charger_set_cc_current(charge_get_cc_current_ma(val));

	return 0;
}

static int cmd_get_cc_current(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val;

    val = charge_get_cc_current_level(ext_charger_get_cc_current());
    LOG_INF("get cc current %dma.", val);

	return 0;
}

static int cmd_open_charger(const struct shell *shell,
			      size_t argc, char **argv)
{
    ext_charger_enable();

	return 0;
}

static int cmd_close_charger(const struct shell *shell,
			      size_t argc, char **argv)
{
    ext_charger_disable();

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_charger,
	SHELL_CMD(mdb, NULL, "Read register.", cmd_read_register),
	SHELL_CMD(mwb, NULL, "Write register.", cmd_write_register),
	SHELL_CMD(set_cc_current, NULL, "Set cc current register.", cmd_set_cc_current),
	SHELL_CMD(get_cc_current, NULL, "Get cc current register.", cmd_get_cc_current),
	SHELL_CMD(open, NULL, "Open charger.", cmd_open_charger),
	SHELL_CMD(close, NULL, "Close charger.", cmd_close_charger),

	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(charger, &sub_charger, "Actions charger commands", NULL);
