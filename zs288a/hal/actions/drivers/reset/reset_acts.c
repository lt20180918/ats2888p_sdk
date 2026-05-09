/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @brief UART Driver for Actions SoC
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <string.h>
#include <soc.h>
#include <soc_reset.h>
#include <drivers/dev_acts.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/arch/cpu.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/reset.h>


#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(rmu);

#define DT_DRV_COMPAT actions_acts_rmu


#define ACTS_RESET_OFFSET(id) (((id) >> 5U) * 4)
#define ACTS_RESET_REG_BIT(id)	   ((id)&0x1FU)

struct reset_acts_config {
	uintptr_t base;
};

static int reset_acts_status(const struct device *dev, uint32_t id,
			      uint8_t *status)
{
	const struct reset_acts_config *config = dev->config;

	*status = !!sys_test_bit(config->base + ACTS_RESET_OFFSET(id),
				 ACTS_RESET_REG_BIT(id));

	return 0;
}

static int reset_acts_line_assert(const struct device *dev, uint32_t id)
{
	const struct reset_acts_config *config = dev->config;
	unsigned int key;
	
	key = irq_lock();

#if DT_INST_PROP(0, set_bit_to_deassert)
	sys_clear_bit(config->base + ACTS_RESET_OFFSET(id),
		    ACTS_RESET_REG_BIT(id));
#else
	sys_set_bit(config->base + ACTS_RESET_OFFSET(id),
		    ACTS_RESET_REG_BIT(id));
#endif

	irq_unlock(key);

	LOG_DBG("rmu assert,id: %d, val:0x%x\n", id, sys_read32(config->base + ACTS_RESET_OFFSET(id)));

	return 0;
}

static int reset_acts_line_deassert(const struct device *dev, uint32_t id)
{
	const struct reset_acts_config *config = dev->config;
	unsigned int key;
	
	key = irq_lock();

#if DT_INST_PROP(0, set_bit_to_deassert)
	sys_set_bit(config->base + ACTS_RESET_OFFSET(id),
		    ACTS_RESET_REG_BIT(id));
#else
	sys_clear_bit(config->base + ACTS_RESET_OFFSET(id),
		      ACTS_RESET_REG_BIT(id));
#endif

	irq_unlock(key);

	//printk("rmu deassert,id: %d, val:0x%x\n", id, sys_read32(config->base + ACTS_RESET_OFFSET(id)));

	return 0;
}

static int reset_acts_line_toggle(const struct device *dev, uint32_t id)
{
	reset_acts_line_assert(dev, id);
	reset_acts_line_deassert(dev, id);

	return 0;
}

static const struct reset_driver_api reset_acts_driver_api = {
	.status = reset_acts_status,
	.line_assert = reset_acts_line_assert,
	.line_deassert = reset_acts_line_deassert,
	.line_toggle = reset_acts_line_toggle,
};

static const struct reset_acts_config reset_acts_config = {
	.base = DT_REG_ADDR(RMUNODE),
};

#if DT_NODE_HAS_STATUS(RMUNODE, okay)
DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, &reset_acts_config, PRE_KERNEL_1,
		      CONFIG_RESET_INIT_PRIORITY, &reset_acts_driver_api);
#endif

