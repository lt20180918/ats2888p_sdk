/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/util.h>
#include <stdio.h>
#include <stdlib.h>
#include <soc_regs.h>
#include <soc_gpio.h>
#include <dsp_hal.h>
#include "ipc.h"

#define DSP_LL_NAME "Main_LL.dsp"
#define DSP_HP_NAME "Main_HP.dsp"

ipc_handle_t ipchp_handle = NULL;
ipc_handle_t ipcll_handle = NULL;

dsp_handle_t hp_handle = NULL;
dsp_handle_t ll_handle = NULL;

extern void test_memory_test(void);

int main(void)
{
    soc_pmu_set_vdd_voltage(1100);
    //  soc_freq_set_cpu_clk(312);

    printf("hello seal run\n");

    test_memory_test();

    ll_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);
    hp_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);

    while (1) {
        k_msleep(10);
    };

    return 0;
}
