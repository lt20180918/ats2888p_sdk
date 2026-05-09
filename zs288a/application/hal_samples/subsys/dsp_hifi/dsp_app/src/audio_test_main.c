/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/types.h>
#include <zephyr/sys/util.h>
#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <dsp_hal.h>
#include "ipc.h"
#include "dsp_app.h"
#include "audio_test_main.h"

#define DSP_LL_NAME "Main_LL.dsp"
#define DSP_HP_NAME "Main_HP.dsp"

int audio_test_main(dsp_app_context_t *ctx)
{
    ipc_handle_t ipchp_handle = NULL;
    ipc_handle_t ipcll_handle = NULL;
    dsp_handle_t hp_handle = NULL;
    dsp_handle_t ll_handle = NULL;
    int test_core = AUDIO_TEST_HP_CORE;

    printk("%s enter, test core:%d\n", __FUNCTION__, test_core);

    if ((test_core == AUDIO_TEST_HP_CORE) || (test_core == AUDIO_TEST_DUAL_CORE)) {
        hp_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);
        ipchp_handle = ipc_init(DSP_HP);
        if ((!hp_handle) || (!ipchp_handle)) {
            printk("hp init error,%p, %p\n", hp_handle, ipchp_handle);
        }
    }

    if ((test_core == AUDIO_TEST_LP_CORE) || (test_core == AUDIO_TEST_DUAL_CORE)) {
        ll_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);
        ipcll_handle = ipc_init(DSP_LL);
        if ((!ll_handle) || (!ipcll_handle)) {
            printk("ll init error,%p, %p\n", ll_handle, ipcll_handle);
        }
    }

    while (1) {
		printk("wait test\n");
        k_msleep(1000);
    }

    printf("%s exit\n", __FUNCTION__);

    return 0;
}