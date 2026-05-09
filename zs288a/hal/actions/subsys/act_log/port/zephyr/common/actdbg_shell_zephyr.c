/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <version.h>
#if (KERNELVERSION >= 0x3020000)
#include <zephyr/shell/shell.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell_uart.h>
#else
#include <shell/shell.h>
#endif

#include "components.h"

#ifdef CONFIG_ACTLOG2
int cmd_print_stored_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_dump(actlog_inst.handle, argc, argv);
}

int cmd_erase_stored_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_erase(actlog_inst.handle, argc, argv);
}

int cmd_query_stored_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_query(actlog_inst.handle, argc, argv);
}
int cmd_flush_enable_stored_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_flush_enable(actlog_inst.handle, argc, argv);
}

int cmd_set_level_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actlog_set_level(argc, argv);
}

int cmd_set_num_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actlog_set_num(argc, argv);
}

int cmd_get_info_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actlog_get_info(argc, argv);
}

int cmd_test_actlog(const struct shell *shell, size_t argc, char **argv)
{
    return actlog_selftest(argc, argv);
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_actlog,
    SHELL_CMD(find, NULL, "Query if there is a stored", cmd_query_stored_actlog),
    SHELL_CMD(erase, NULL, "Erase stored", cmd_erase_stored_actlog),
    SHELL_CMD(print, NULL, "Print stored to shell", cmd_print_stored_actlog),
    SHELL_CMD(level, NULL, "Set level filter actlog to shell", cmd_set_level_actlog),
    SHELL_CMD(num, NULL, "Set num filter actlog to shell", cmd_set_num_actlog),
    SHELL_CMD(info, NULL, "get actlog info to shell", cmd_get_info_actlog),
    SHELL_CMD(rt_log, NULL, "runtime log enable/disable save log to flash",
              cmd_flush_enable_stored_actlog),
    SHELL_CMD(test, NULL, "test actlog", cmd_test_actlog),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);
#endif

#ifdef CONFIG_ACTDUMP

#include <mem_manager.h>

ACTDBG_WEAK int cmd_init_actdump(const struct shell *shell, size_t argc, char **argv)
{
    return 0;
}

static int cmd_save_actdump(const struct shell *shell, size_t argc, char **argv)
{
    actdump_save(NULL, 0, NULL);
    return 0;
}

static int cmd_transfer_actdump(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t *print_buf = mem_malloc(512);

    if (!print_buf) {
        return -ENOMEM;
    }

    actdump_dump(NULL, print_buf, 512, NULL);

    mem_free(print_buf);

    return 0;
}

int cmd_test_actdump(const struct shell *shell, size_t argc, char **argv)
{
    return actdump_selftest(argc, argv);
}
int cmd_erase_stored_actdump(const struct shell *shell, size_t argc, char **argv)
{
    return actdump_clear();
}


SHELL_STATIC_SUBCMD_SET_CREATE(sub_actdump,
                               SHELL_CMD(init, NULL, "actdump data init", cmd_init_actdump),
                               SHELL_CMD(save, NULL, "test save ram to flash", cmd_save_actdump),
                               SHELL_CMD(list, NULL, "test get flash coredump info",
                                         cmd_transfer_actdump),
                               SHELL_CMD(test, NULL, "test actdump", cmd_test_actdump),
                               SHELL_CMD(erase, NULL, "Erase stored", cmd_erase_stored_actdump),
                               SHELL_SUBCMD_SET_END /* Array terminated. */
);
#endif

#ifdef CONFIG_ACTTRACE
int cmd_print_stored_acttrace(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_dump(acttrace_inst.handle, argc, argv);
}

int cmd_erase_stored_acttrace(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_erase(acttrace_inst.handle, argc, argv);
}

int cmd_query_stored_acttrace(const struct shell *shell, size_t argc, char **argv)
{
    return actdbg_stored_query(acttrace_inst.handle, argc, argv);
}

int cmd_test_acttrace(const struct shell *shell, size_t argc, char **argv)
{
    return acttrace_selftest(argc, argv);
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_acttrace,
        SHELL_CMD(find, NULL, "Query if there is a stored acttrace", cmd_query_stored_acttrace),
        SHELL_CMD(erase, NULL, "Erase stored acttrace", cmd_erase_stored_acttrace),
        SHELL_CMD(print, NULL, "Print stored acttrace to shell", cmd_print_stored_acttrace),
        SHELL_CMD(test, NULL, "test acttrace", cmd_test_acttrace),
        SHELL_SUBCMD_SET_END /* Array terminated. */
);
#endif

SHELL_STATIC_SUBCMD_SET_CREATE(sub_actdbg,
#ifdef CONFIG_ACTLOG2
                               SHELL_CMD(log, &sub_actlog, "actlog commands", NULL),
#endif
#ifdef CONFIG_ACTDUMP
                               SHELL_CMD(dump, &sub_actdump, "actdump commands ", NULL),
#endif
#ifdef CONFIG_ACTTRACE
                               SHELL_CMD(trace, &sub_acttrace, "acttrace commands ", NULL),
#endif
                               SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(actdbg, &sub_actdbg, "actdbg command", NULL);
