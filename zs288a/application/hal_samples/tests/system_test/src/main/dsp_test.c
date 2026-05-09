/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/shell/shell.h>
#include <zephyr/linker/linker-defs.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>
#include <soc.h>
#include <string.h>
#include <stdlib.h>
#include <common.h>
#include <dsp_hal.h>
#include <ipc.h>

#define DSP_LL_NAME "Main_LL.dsp"
#define DSP_HP_NAME "Main_HP.dsp"

ipc_handle_t ipchp_handle = NULL;
ipc_handle_t ipcll_handle = NULL;

dsp_handle_t hp_handle = NULL;
dsp_handle_t ll_handle = NULL;

extern int dsp_shell_cmd_hp(const struct shell *shell, size_t argc, char **argv);
extern int dsp_shell_cmd_ll(const struct shell *shell, size_t argc, char **argv);

K_THREAD_STACK_DEFINE(cpu_ipc_stack, 2048);
static struct k_thread th_cpu_ipc;
static bool b_ipcll_run;
static bool b_ipchp_run;
static bool th_cpu_ipc_started;

void task_cmd(ipc_cmd_t *p_cmd)
{
    uint32_t len = p_cmd->parm_len;
    uint32_t cmd = p_cmd->cmd;
    uint8_t from = p_cmd->from;
    uint8_t *parm = p_cmd->parm;

    uint8_t cmd_test[4];

    cmd_test[0] = *(parm) + 1;
    cmd_test[1] = *(parm + 1) + 1;
    cmd_test[2] = *(parm + 2) + 1;
    cmd_test[3] = *(parm + 3) + 1;
    switch (cmd) {
    case 0:
        if (from == IPC_FROM_HP) {
            ipc_send_cmd(ipchp_handle, 0, cmd_test, 4);
        } else if (from == IPC_FROM_LL) {
            ipc_send_cmd(ipcll_handle, 0, cmd_test, 4);
        }
        break;
    default:
        printk("Note!!! get a unvalid cmd, cmd:%d, len:%d\n", cmd, len);
        break;
    }
}

void cpu_ipc_thread(void *p1, void *p2, void *p3)
{
    uint8_t type = 0;
    void *p_data = NULL;
    uint32_t count = 0;
    uint32_t timeout = 100;
    while (1) {
        if (!b_ipcll_run && !b_ipchp_run) {
            th_cpu_ipc_started = false;
            return;
        }

        if (timeout <= 0 && count < 100000000) {
            printk("ipc_recv_poll timeout, count=%d\n", count);
            k_panic();
        }

        int ret = ipc_recv_poll(&type, &p_data, 100);
        if (ret == 0) {
            if (type == IPC_TYPE_CMD) {
                task_cmd((ipc_cmd_t *)p_data);
            }
            count++;
            timeout = 100;
        } else if (ret == -ETIMEDOUT) {
            timeout--;
            continue;
        } else {
            timeout--;
            printk("ipc_recv_poll occur error, reason=%x\n", ret);
        }
    }
}

void ipc_start(int dev_id)
{
    printk("ipc_start\n");
    if (dev_id == DEV_ID_0) {
        b_ipcll_run = true;
        ipcll_handle = ipc_init(DSP_LL);
    } else if (dev_id == DEV_ID_1) {
        b_ipchp_run = true;
        ipchp_handle = ipc_init(DSP_HP);
    }

    if (th_cpu_ipc_started == false) {
        k_thread_create(&th_cpu_ipc, cpu_ipc_stack, K_THREAD_STACK_SIZEOF(cpu_ipc_stack),
                        cpu_ipc_thread, NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0,
                        K_NO_WAIT);
        th_cpu_ipc_started = true;
    }
}

void ipc_stop(int dev_id)
{
    printk("ipc_stop\n");
    if (dev_id == DEV_ID_0) {
        b_ipcll_run = false;
        ipc_deinit(ipcll_handle);
        ipcll_handle = NULL;
    } else if (dev_id == DEV_ID_1) {
        b_ipchp_run = false;
        ipc_deinit(ipchp_handle);
        ipchp_handle = NULL;
    }
}

static int shell_dsp_load_image(const struct shell *shell, size_t argc, char **argv)
{
    uint32_t dev_id;
    if (argc != 2) {
        shell_print(shell, "usage:dsp load_image dev_id\n");
        return -1;
    }

    dev_id = strtoul(argv[1], NULL, 0);

    if (dev_id == DEV_ID_0) {
        hp_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);
        sys_write32(sys_read32(CMU_REGDSPACCEN) | (2 << 8) | (2 << 4), CMU_REGDSPACCEN);

    } else if (dev_id == DEV_ID_1) {
        ll_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);
        sys_write32(sys_read32(CMU_REGDSPACCEN) | (1 << 8) | (1 << 0), CMU_REGDSPACCEN);
    } else {
        shell_print(shell, "error dev_id=%d\n", dev_id);
        return -1;
    }

    return 0;
}

#define MAX_ARG_LEN  64
#define MAX_NEW_ARGC 10
static int shell_dsp_test(const struct shell *shell, size_t argc, char **argv)
{

    uint32_t dev_id;
    char *new_argv[MAX_NEW_ARGC];
    size_t new_argc = 0;

    if (argc < 2) {
        shell_print(shell, "usage:dsp type dev_id\n");
        return -1;
    }

    dev_id = strtoul(argv[1], NULL, 0);

    if (strcmp(argv[0], "set_cfg") == 0) {
        if (argc < 4) {
            shell_print(shell, "usage: dsp set_cfg dev_id freq(MHz) volt(mV)\n");
            return -1;
        }
        // 执行 set_cfg 的相关操作
    } else if (strcmp(argv[0], "get_cfg") == 0) {
        if (argc < 2) {
            shell_print(shell, "usage: dsp get_cfg dev_id\n");
            return -1;
        }
        // 执行 get_cfg 的相关操作
    } else if (strcmp(argv[0], "cm_test") == 0) {
        if (argc < 3) {
            shell_print(shell, "usage: dsp cm_test dev_id run/stop\n");
            return -1;
        }
        // 执行 cm_test 的相关操作
    } else if (strcmp(argv[0], "pw_test") == 0) {
        if (argc < 3) {
            shell_print(shell, "usage: dsp pw_test dev_id sel ms(default=10000ms)\n");
            shell_print(shell, "sel: 0-cpu_float_cal_load, 1-coremark_main, other-dhry_main\n");
            return -1;
        }
        // 执行 pw_test 的相关操作
    } else if (strcmp(argv[0], "data_test") == 0) {
        if (argc < 3) {
            shell_print(shell, "usage: dsp data_test dev_id run/stop\n");
            return -1;
        }
        // 执行 data_test 的相关操作
    } else if (strcmp(argv[0], "dvfs_test") == 0) {
        if (argc < 3) {
            shell_print(shell, "usage: dsp dvfs_test dev_id run/stop\n");
            return -1;
        }

        // 执行 dvfs_test 的相关操作
        if (!strcmp(argv[2], "run")) {
            ipc_start(dev_id);

        } else if (!strcmp(argv[2], "stop")) {
            ipc_stop(dev_id);
        }

    } else if (strcmp(argv[0], "ipc_test") == 0) {
        if (argc < 3) {
            shell_print(shell, "usage: dsp ipc_test dev_id run/stop\n");
            return -1;
        }

        // 执行 ipc_test 的相关操作
        if (!strcmp(argv[2], "run")) {
            ipc_start(dev_id);

        } else if (!strcmp(argv[2], "stop")) {
            ipc_stop(dev_id);
        }

    } else if (strcmp(argv[0], "idle_test") == 0) {
        if (argc < 2) {
            shell_print(shell, "usage: dsp idle_test dev_id\n");
            return -1;
        }
        // 执行 idle_test 的相关操作
    } else {
        shell_print(shell, "Unknown command: %s\n", argv[0]);
        return -1;
    }

    /* 1. 填入你想要的第一个命令：test */
    new_argv[new_argc] = malloc(MAX_ARG_LEN);
    strcpy(new_argv[new_argc], "test");
    new_argc++;

    new_argv[new_argc] = malloc(MAX_ARG_LEN);
    strncpy(new_argv[new_argc], argv[0], MAX_ARG_LEN - 1);
    new_argv[new_argc][MAX_ARG_LEN - 1] = '\0';
    new_argc++;

    for (int i = 2; i < argc; i++) {
        new_argv[new_argc] = malloc(MAX_ARG_LEN);
        strncpy(new_argv[new_argc], argv[i], MAX_ARG_LEN - 1);
        new_argv[new_argc][MAX_ARG_LEN - 1] = '\0';
        new_argc++;
    }
    // printk("new_argc=%d\n", new_argc);
    // printk("new_argv:\n");
    // for (int i = 0; i < new_argc; i++) {
    //     printk("  new_argv[%d]: %s\n", i, new_argv[i]);
    // }
    if (dev_id == DEV_ID_0) {
        dsp_shell_cmd_ll(shell, new_argc, new_argv);
    } else if (dev_id == DEV_ID_1) {
        dsp_shell_cmd_hp(shell, new_argc, new_argv);
    } else {
        shell_print(shell, "error dev_id=%d\n", dev_id);
        return -1;
    }

    /* 释放内存 */
    for (int i = 0; i < new_argc; i++) {
        free(new_argv[i]);
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_dsp,
                               SHELL_CMD(load_image, NULL, "dsp load image", shell_dsp_load_image),
                               SHELL_CMD(set_cfg, NULL, "dsp set config", shell_dsp_test),
                               SHELL_CMD(get_cfg, NULL, "dsp get config", shell_dsp_test),
                               SHELL_CMD(cm_test, NULL, "dsp coremark test", shell_dsp_test),
                               SHELL_CMD(pw_test, NULL, "dsp power test", shell_dsp_test),
                               SHELL_CMD(data_test, NULL, "dsp data test", shell_dsp_test),
                               SHELL_CMD(dvfs_test, NULL, "dsp dvfs test", shell_dsp_test),
                               SHELL_CMD(ipc_test, NULL, "dsp ipc test", shell_dsp_test),
                               SHELL_CMD(idle_test, NULL, "dsp idle test", shell_dsp_test),
                               SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(dsp, &sub_dsp, "dsp test commands", NULL);