/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <dev_def.h>
#include <dsp.h>

typedef struct {
	dev_handle_t dsp_dev_handle;
	const char *dsp_name;
} dsp_driver_t;

#define DSP_CORE_NUM  2
#define DSP_LL_NAME "Main_LL.dsp"
#define DSP_HP_NAME "Main_HP.dsp"

dsp_driver_t g_dsp_driver_table[DSP_CORE_NUM] = {
    {.dsp_dev_handle = DSP_HP, .dsp_name = DSP_HP_NAME},
    {.dsp_dev_handle = DSP_LL, .dsp_name = DSP_LL_NAME},
};


int main(void)
{
    int i, ret;
    uint32_t entry_point = 0;

    for (i = 0; i < DSP_CORE_NUM; i++) {
        printk("start test %s driver\n", g_dsp_driver_table[i].dsp_name);
        /* test driver binding */
        struct device *dev = (struct device *)device_get_binding(g_dsp_driver_table[i].dsp_dev_handle->name);
        if (dev == NULL) {
            printk("cannot find device \"%s\"\n", g_dsp_driver_table[i].dsp_name);
            return -1;
        }
        printk("driver binding ok\n");

        /* test image load */
        ret = dsp_load_image(dev, g_dsp_driver_table[i].dsp_name, &entry_point, DSP_IMAGE_MAIN);
        if (ret) {
            printk("failed to load main image \"%s\"\n", g_dsp_driver_table[i].dsp_name);
            return -1;
        }
        printk("image load ok\n");

        /* test power on */
        ret = dsp_poweron(dev, entry_point, 0, NULL);
        if (ret) {
            printk("failed to poweron dsp.\n");
            return -1;
        }
        printk("power on ok\n");

        k_msleep(3000);
        
        /* test power off */
        ret = dsp_poweroff(dev);
        if (ret) {
            printk("failed to poweroff dsp.\n");
            return -1;
        }

        printk("finish test %s driver\n", g_dsp_driver_table[i].dsp_name);
    }

    while (1)
    {
        printk("wait reboot\n");
        k_msleep(3000);
    }

    return 0;
}

