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

ipc_handle_t ipchp_handle = NULL;
ipc_handle_t ipcll_handle = NULL;

dsp_handle_t ll_handle = NULL;
dsp_handle_t hp_handle = NULL;

#define DSP_HP_NAME "Main_HP.dsp"
#define DSP_LL_NAME "Main_LL.dsp"

//#define CONFIG_SW_WDT   /* Enable generic DSP event and software watchdog */
//#define CONFIG_SUB_IMAGE_LOAD   /* Enable sub-image loading for LL DSP*/

#ifdef CONFIG_SUB_IMAGE_LOAD

#define DSP_POST_PROC_NAME "PostProc.dsp"
#define DSP_SUB_TEST_NAME  "SubTest.dsp"

/* Sub images loaded together with LL DSP main image */
static const struct sub_image_item sub_files[] = {
    { DSP_POST_PROC_NAME, DSP_IMAGE_POST_PROC },
    { DSP_SUB_TEST_NAME,  DSP_IMAGE_SUB_TEST  },
};

#define DSP_SUB_FILES_NUM (sizeof(sub_files) / sizeof(sub_files[0]))
#endif

#ifdef CONFIG_SW_WDT
#include <dsp_event.h>

/* DSP recovering flags (debounce) */
static bool ll_recovering = false;
static bool hp_recovering = false;

static void dsp_restart(dsp_handle_t *handle_slot, dev_handle_t dev_handle, const char *image_name, bool *recovering)
{
    if (*recovering) {
        printk("DSP %s already recovering, ignore\n", image_name);
        return;
    }

    *recovering = true;

    if (*handle_slot) {
        dsp_hal_deinit(*handle_slot);
        *handle_slot = NULL;
    }

    /* Allow hardware to settle before re-init */
     k_sleep(K_MSEC(50));

#ifdef CONFIG_SUB_IMAGE_LOAD
    if (dev_handle == DSP_LL) {
        *handle_slot = dsp_mult_image_hal_init(DSP_LL, DSP_LL_NAME, sub_files, DSP_SUB_FILES_NUM);
    } else
#endif
    {
        *handle_slot = dsp_hal_init(dev_handle, image_name);
    }

    *recovering = false;

    printk("DSP %s restart OK\n", image_name);
}

static void dsp_ll_timeout_handler(dsp_handle_t *handle_slot)
{
    /* Business logic to be implemented */

    dsp_restart(handle_slot, DSP_LL, DSP_LL_NAME, &ll_recovering);
    /* Additional LL-specific handling can be added here */
}

static void dsp_hp_timeout_handler(dsp_handle_t *handle_slot)
{
    /* Business logic to be implemented */

    dsp_restart(handle_slot, DSP_HP, DSP_HP_NAME, &hp_recovering);
    /* Additional HP-specific handling can be added here */
}

static void dsp_sw_wdt_event_handler(const struct dsp_event *evt)
{
    switch (evt->dsp_id) {
        case DEV_ID_0:
            dsp_ll_timeout_handler(&ll_handle);
            break;

        case DEV_ID_1:
            dsp_hp_timeout_handler(&hp_handle);
            break;

        default:
            printk("Unknown DSP id %d\n", evt->dsp_id);
            break;
    }
}
#endif

extern void dsp_demo_init(void);

int main(void)
{
    soc_pmu_set_vdd_voltage(1100);
    // soc_freq_set_cpu_clk(312);

    printf("hello seal run\n");
#ifdef CONFIG_SUB_IMAGE_LOAD
    ll_handle = dsp_mult_image_hal_init(DSP_LL, DSP_LL_NAME, sub_files, ARRAY_SIZE(sub_files));
#else
    ll_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);
#endif
    hp_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);

#ifdef CONFIG_SW_WDT
    /*
     * Initialize DSP event framework and register software watchdog
     * timeout event handler.
     *
     * If the generic DSP event mechanism is required, dsp_hal_sw_wdt_enable() 
     * callback must be dsp_event_callback.
     *
     * If the generic DSP event mechanism is not required, user can
     * directly call dsp_hal_sw_wdt_enable() and provide their own callback.
     *
     * Note:
     * - The callback registered to dsp_hal_sw_wdt_enable() is executed in syswork context.
     * - The callback must be non-blocking and must NOT contain any actual business logic.
     * - The user is responsible for deferring the event and handling the business logic.
     */
    dsp_event_init();
    dsp_event_register_handler(DSP_EVENT_SW_WDT_TIMEOUT, dsp_sw_wdt_event_handler);

    dsp_hal_sw_wdt_enable(ll_handle, 30, dsp_event_callback);
    dsp_hal_sw_wdt_enable(hp_handle, 30, dsp_event_callback);
#endif

    ipcll_handle = ipc_init(DSP_LL);
    ipchp_handle = ipc_init(DSP_HP);

    dsp_demo_init();

#ifdef CONFIG_SW_WDT
    dsp_hal_sw_wdt_disable(ll_handle);
    dsp_hal_sw_wdt_disable(hp_handle);

    dsp_event_register_handler(DSP_EVENT_SW_WDT_TIMEOUT, NULL);
    dsp_event_deinit();
#endif

    return 0;
}
