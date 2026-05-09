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
#include <dsp.h>
#include <dsp_hal.h>
#include <soc_dsp.h>

#define DSP_HP_NAME "Main_HP.dsp"
#define DSP_LL_NAME "Main_LL.dsp"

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

 int main(void)
{
    // sys_write32((1 << 11) | (3 << 8), JTAG_CTL);  // HP group3
     sys_write32((1 << 15) | (3 << 12), JTAG_CTL); // LP group3

#ifdef CONFIG_SUB_IMAGE_LOAD
    dsp_mult_image_hal_init( DSP_LL, DSP_LL_NAME, sub_files, ARRAY_SIZE(sub_files));
#else
    dsp_hal_init(DSP_LL, DSP_LL_NAME);
#endif

    dsp_hal_init(DSP_HP, DSP_HP_NAME);

    printk("==================================================\n");
    printk("                 COMMAND HELP                      \n");
    printk("==================================================\n");
    printk("\n");
    printk("FOR DSPHP:\n");
    printk("  Basic Help:\n");
    printk("    dsphp help           - Display basic usage for dsphp\n");
    printk("    dsphp help dbg       - Display dbg functions help\n");
    printk("    dsphp help audio     - Display audio functions help\n");
    printk("  \n");
    printk("  Examples:\n");
    printk("    dsphp dbg top        - Show system status overview\n");
    printk("    dsphp audio dump_reg dac  - Dump DAC related registers\n");
    printk("\n");
    printk("FOR DSPLL:\n");
    printk("  Basic Help:\n");
    printk("    dspll help           - Display basic usage for dspll\n");
    printk("    dspll help dbg       - Display dbg functions help\n");
    printk("    dspll help audio     - Display audio functions help\n");
    printk("    dspll help test      - Display test functions help\n");
    printk("  \n");
    printk("  Examples:\n");
    printk("    dspll dbg top        - Show system status overview\n");
    printk("    dspll audio dump_reg dac  - Dump DAC related registers\n");
    printk("\n");
    printk("==================================================\n");
    printk("                                                  \n");
    printk("==================================================\n");

    while (1) {
        k_sleep(K_SECONDS(5));
    }

    return 0;
}

