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

int main(void)
{
    printf("===========hello falcon2 audio test cpu run=============\n");
    soc_pmu_set_vdd_voltage(1000);
    ll_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);
    hp_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);

    ipcll_handle = ipc_init(DSP_LL);
    ipchp_handle = ipc_init(DSP_HP);

    return 0;
}
