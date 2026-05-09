/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file peripheral reset interface for Actions SoC
 */

#include <zephyr/kernel.h>
#include <soc.h>
#include <zephyr/drivers/reset.h>


void acts_reset_peripheral_assert(int reset_id)
{
	struct device *rmu_dev;

	rmu_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(RMUNODE));
	if(NULL == rmu_dev) {
		printk("assert binding rmu dev fail!\n");
		return;
	}

	reset_line_assert(rmu_dev, reset_id);
}

void acts_reset_peripheral_deassert(int reset_id)
{
	struct device *rmu_dev;

	rmu_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(RMUNODE));
	if(NULL == rmu_dev) {
		printk("deassert binding rmu dev fail!\n");
		return;
	}

	reset_line_deassert(rmu_dev, reset_id);
}

void acts_reset_peripheral(int reset_id)
{
	acts_reset_peripheral_assert(reset_id);
	acts_reset_peripheral_deassert(reset_id);
}

