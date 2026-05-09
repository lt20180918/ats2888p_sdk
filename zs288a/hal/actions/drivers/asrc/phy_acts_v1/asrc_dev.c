/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <errno.h>
#include <soc.h>
#include <zephyr/kernel.h>
#include <soc_asrc.h>
#include <drivers/asrc.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(asrc_dev, CONFIG_LOG_DEFAULT_LEVEL);

#define  CONFIG_ASRC_NAME                  "ASRC"

struct asrc_acts_config {
	int reserved;
};

struct asrc_acts_data {
	int reserved;
};

static const struct asrc_acts_config asrc_acts_config = {
	.reserved = 0,
};
static struct asrc_acts_data asrc_data;

DEVICE_DECLARE(asrc_acts);

static int asrc_acts_poweron(struct device *dev)
{
	//asrc rom0/1 use asrc-clk
    sys_write32(sys_read32(CMU_MEMCLKSRC1) & ~((1 << CMU_MEMCLKSRC1_ASRCROM0CLKSRC) | (1 << CMU_MEMCLKSRC1_ASRCROM1CLKSRC)), CMU_MEMCLKSRC1);  

    //asrc clk enable
    acts_clock_peripheral_enable(CLOCK_ID_ASRC);

	//ASRC clk source:0=SPLL96M, 1=COREPLL, 2=AUDIOPLL
    sys_write32((1 << CMU_ASRCCLK_ASRCCLKSRC_SHIFT) | (2 << 0), CMU_ASRCCLK);  //div:3, 168M
    //sys_write32((1 << CMU_ASRCCLK_ASRCCLKSRC_SHIFT) | (15 << 0), CMU_ASRCCLK);   //div:2.5, 202M

	k_busy_wait(10);
    acts_reset_peripheral_deassert(RESET_ID_ASRC);
    printk("asrc power on\n");
	return 0;
}

static int asrc_acts_poweroff(struct device *dev)
{
	acts_reset_peripheral_assert(RESET_ID_ASRC);
    k_busy_wait(5);

    sys_write32((2 << 0), CMU_ASRCCLK);
    acts_clock_peripheral_disable(CLOCK_ID_ASRC);
    printk("asrc power off\n");
	return 0;
}

static int asrc_acts_init(const struct device *dev)
{
    asrc_acts_poweroff((struct device *)dev);
	return 0;
}

const struct asrc_driver_api asrc_drv_api = {
	.poweron = asrc_acts_poweron,
	.poweroff = asrc_acts_poweroff,
	.load_coff_table = NULL,
};

int asrc_acts_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret = 0;
	switch (action) {
    case PM_DEVICE_ACTION_RESUME:
        break;
    case PM_DEVICE_ACTION_SUSPEND:
        break;
	default:
		ret = -EINVAL;
        break;
	}
	return ret;
}

PM_DEVICE_DEFINE(asrc_acts, asrc_acts_pm_control);

DEVICE_DEFINE(asrc_acts, CONFIG_ASRC_NAME,
		asrc_acts_init, PM_DEVICE_GET(asrc_acts), &asrc_data, &asrc_acts_config,
		POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &asrc_drv_api);
