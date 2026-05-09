/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <device.h>
#include <misc/shell.h>
#include <stdlib.h>
#include <soc.h>
#include <string.h>

#include "components.h"

#ifdef CONFIG_ACTLOG2
/* actdbg logprint stg_id */
int cmd_print_stored_actlog(int argc, char *argv[])
{
    return actdbg_stored_dump(actlog_inst.handle, argc, argv);
}

/* actdbg logerase stg_id */
int cmd_erase_stored_actlog(int argc, char *argv[])
{
    return actdbg_stored_erase(actlog_inst.handle, argc, argv);
}

/* actdbg logfind stg_id */
int cmd_query_stored_actlog(int argc, char *argv[])
{
    return actdbg_stored_query(actlog_inst.handle, argc, argv);
}
int cmd_flush_enable_stored_actlog(int argc, char *argv[])
{
    return actdbg_stored_flush_enable(actlog_inst.handle, argc, argv);
}

/* actdbg loglevel module_name level */
int cmd_set_level_actlog(int argc, char *argv[])
{
    return actlog_set_level(argc, argv);
}

int cmd_set_num_actlog(int argc, char *argv[])
{
    return actlog_set_num(argc, argv);
}

int cmd_get_info_actlog(int argc, char *argv[])
{
    return actlog_get_info(argc, argv);
}

/* actdbg logtest [delay_ms] [test_count] */
int cmd_test_actlog(int argc, char *argv[])
{
    return actlog_selftest(argc, argv);
}

#endif

#ifdef CONFIG_ACTDUMP

ACTDBG_WEAK int cmd_init_actdump(int argc, char *argv[])
{
    return 0;
}

static int cmd_save_actdump(int argc, char *argv[])
{
    actdump_save(NULL, 0, NULL);
    return 0;
}

static int cmd_transfer_actdump(int argc, char *argv[])
{
    uint8_t *print_buf = actdbg_osal_malloc(512);

    if (!print_buf) {
        return -ENOMEM;
    }

    actdump_dump(NULL, print_buf, 512, NULL);

    actdbg_osal_free(print_buf);

    return 0;
}

/* actdbg dumptest [delay_ms] [test_count] */
int cmd_test_actdump(int argc, char *argv[])
{
    return actdump_selftest(argc, argv);
}

int cmd_erase_stored_actdump(int argc, char *argv[])
{
    return actdump_clear();
}

#endif

#ifdef CONFIG_ACTTRACE
int cmd_print_stored_acttrace(int argc, char *argv[])
{
    return actdbg_stored_dump(acttrace_inst.handle, argc, argv);
}

int cmd_erase_stored_acttrace(int argc, char *argv[])
{
    return actdbg_stored_erase(acttrace_inst.handle, argc, argv);
}

int cmd_query_stored_acttrace(int argc, char *argv[])
{
    return actdbg_stored_query(acttrace_inst.handle, argc, argv);
}

int cmd_test_acttrace(int argc, char *argv[])
{
    return acttrace_selftest(argc, argv);
}

#endif


const struct shell_cmd actdbg_commands[] = {
#ifdef CONFIG_ACTLOG2
    {"logfind", cmd_query_stored_actlog, "Query if there is a stored"},
    {"logerase", cmd_erase_stored_actlog, "Erase stored"},
    {"logprint", cmd_print_stored_actlog, "Print stored to shell"},
    {"loglevel", cmd_set_level_actlog, "Set level filter actlog to shell"},
    {"lognum", cmd_set_num_actlog, "Set num filter actlog to shell"},
    {"loginfo", cmd_get_info_actlog, "get actlog info to shell"},
    {"logrt_log", cmd_flush_enable_stored_actlog, "runtime log enable/disable save log to flash"},
    {"logtest", cmd_test_actlog, "test actlog"},
#endif

#ifdef CONFIG_ACTDUMP
    {"dumpinit", cmd_init_actdump, "actdump data init"},
    {"dumpsave", cmd_save_actdump, "test save ram to flash"},
    {"dumplist", cmd_transfer_actdump, "test get flash coredump info"},
    {"dumptest", cmd_test_actdump, "test actdump"},
    {"dumperase", cmd_erase_stored_actdump, "Erase stored"},
#endif

#ifdef CONFIG_ACTTRACE
    {"tracefind", cmd_query_stored_acttrace, "Query if there is a stored acttrace"},
    {"traceerase", cmd_erase_stored_acttrace, "Erase stored acttrace"},
    {"traceprint", cmd_print_stored_acttrace, "Print stored acttrace to shell"},
    {"tracetest", cmd_test_acttrace, "test acttrace"},
#endif

    {NULL, NULL, NULL}
};

SHELL_REGISTER("actdbg", actdbg_commands);
