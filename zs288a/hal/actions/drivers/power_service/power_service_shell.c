/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio Driver Shell implementation
 */
#include <soc.h>
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(pshell, CONFIG_LOG_DEFAULT_LEVEL);

#define POWERSERVICE  DT_NODELABEL(powerservice)

#if DT_NODE_HAS_STATUS(POWERSERVICE, okay)
extern int battery_set_measure_interval(uint16_t seconds);

static int cmd_set_bat_measure_interval(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint16_t seconds;

	seconds = (uint16_t)strtoul(argv[1], NULL, 10);
    if (seconds == 0) {
        LOG_ERR("param seconds should be larger than 0.");
        return -1;
    }

    battery_set_measure_interval(seconds);
    LOG_INF("set interval to %ds success.", seconds);

	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_powsvc,
	SHELL_CMD(set_bat_measure_interval, NULL, "Set bat measure interval in uint second.", cmd_set_bat_measure_interval),

	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(powsvc, &sub_powsvc, "Actions power service commands", NULL);
#endif
