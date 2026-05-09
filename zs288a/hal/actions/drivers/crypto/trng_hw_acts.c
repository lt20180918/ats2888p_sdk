/*
 * Copyright (c) 2017 Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define TRNGNODE      DT_NODELABEL(trng)

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/device.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <drivers/se/se.h>
#include <soc.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/entropy.h>

LOG_MODULE_REGISTER(trng, CONFIG_LOG_TRNG_LEVEL);

/* TRNG Register Addresses **************************************************/

#define TRNG_CTRL                   (SE_REG_BASE+0x0400)
#define TRNG_LR                     (SE_REG_BASE+0x0404)
#define TRNG_MR                     (SE_REG_BASE+0x0408)
#define TRNG_ILR                    (SE_REG_BASE+0x040c)
#define TRNG_IMR                    (SE_REG_BASE+0x0410)

/* TRNG Register Bit Definitions ********************************************/

/* Control Register */

#define TRNG_CTRL_EN_SHIFT          (0)
#define TRNG_CTRL_EN_MASK           (0x1 << TRNG_CTRL_EN_SHIFT)
#define TRNG_CTRL_EN                (0x1 << TRNG_CTRL_EN_SHIFT)
#define TRNG_CTRL_MODE_SHIFT        (1)
#define TRNG_CTRL_MODE_MASK         (0x3 << TRNG_CTRL_MODE_SHIFT)
#define TRNG_CTRL_MODE_OSC_LFSR     (0x0 << TRNG_CTRL_MODE_SHIFT)
#define TRNG_CTRL_MODE_OSC          (0x1 << TRNG_CTRL_MODE_SHIFT)
#define TRNG_CTRL_MODE_LFSR         (0x2 << TRNG_CTRL_MODE_SHIFT)
#define TRNG_CTRL_CLK_EN_SHIFT      (3)
#define TRNG_CTRL_CLK_EN_MASK       (0x1 << TRNG_CTRL_CLK_EN_SHIFT)
#define TRNG_CTRL_CLK_EN            (0x1 << TRNG_CTRL_CLK_EN_SHIFT)
#define TRNG_CTRL_OSAMPLE_MOD_SHIFT (6)
#define TRNG_CTRL_OSAMPLE_MOD_MASK  (0x3 << TRNG_CTRL_OSAMPLE_MOD_SHIFT)
#define TRNG_CTRL_OSAMPLE_HIG_LOW   (0x0 << TRNG_CTRL_OSAMPLE_MOD_SHIFT)
#define TRNG_CTRL_OSAMPLE_HIG       (0x1 << TRNG_CTRL_OSAMPLE_MOD_SHIFT)
#define TRNG_CTRL_OSAMPLE_LOW       (0x2 << TRNG_CTRL_OSAMPLE_MOD_SHIFT)
#define TRNG_CTRL_OPOST_EN_SHIFT    (8)
#define TRNG_CTRL_OPOST_EN_MASK     (0x1 << TRNG_CTRL_OPOST_EN_SHIFT)
#define TRNG_CTRL_OPOST_EN          (0x1 << TRNG_CTRL_OPOST_EN_SHIFT)
#define TRNG_CTRL_OXOR_MODE_SHIFT   (9)
#define TRNG_CTRL_OXOR_MODE_MASK    (0x1 << TRNG_CTRL_OXOR_MODE_SHIFT)
#define TRNG_CTRL_OXOR_MODE         (0x1 << TRNG_CTRL_OXOR_MODE_SHIFT)
#define TRNG_CTRL_SMPCLK_MODE_SHIFT (10)
#define TRNG_CTRL_SMPCLK_MODE_MASK  (0x1 << TRNG_CTRL_SMPCLK_MODE_SHIFT)
#define TRNG_CTRL_SMP_SE_CLK        (0x1 << TRNG_CTRL_SMPCLK_MODE_SHIFT)
#define TRNG_CTRL_READY_SHIFT       (31)
#define TRNG_CTRL_READY_MASK        (0x1 << TRNG_CTRL_READY_SHIFT)
#define TRNG_CTRL_READY             (0x1 << TRNG_CTRL_READY_SHIFT)

struct trng_acts_data {
	struct k_mutex mtx;
};

static struct trng_acts_data trng_data = {};

uint32_t trng_acts_process(uint32_t *trng_low, uint32_t *trng_high)
{
	uint32_t trng_ctrl_value;
#if (CONFIG_LOG_SHA_LEVEL > LOG_LEVEL_INF)
	static uint32_t trng_cnt = 0;
#endif

	/* Wait TRNG Ready */

	while ((sys_read32(TRNG_CTRL) & TRNG_CTRL_READY) == 0);

	*trng_low  = sys_read32(TRNG_LR);
	*trng_high = sys_read32(TRNG_MR);

#if (CONFIG_LOG_SHA_LEVEL > LOG_LEVEL_INF)
	LOG_DBG("trng_cnt  = 0x%08x", trng_cnt++);
#endif
	LOG_DBG("trng_low  = 0x%08x", *trng_low);
	LOG_DBG("trng_high = 0x%08x", *trng_high);

	trng_ctrl_value = sys_read32(TRNG_CTRL);

	/* Clear TRNG Ready and Finish TRNG */

	trng_ctrl_value |= TRNG_CTRL_READY;

	sys_write32(trng_ctrl_value, TRNG_CTRL);

	/* wait TRNG clear */

	soc_udelay(1);

	return 0;
}

static int trng_acts_get_entropy(const struct device *dev, uint8_t *buffer,
				     uint16_t buflen)
{
	struct trng_acts_data *data = dev->data;
	ssize_t read_len;
	uint8_t *rd_buf = (uint8_t *)buffer;
	uint32_t trng_low;
	uint32_t trng_high;
	uint32_t to_copy;

	LOG_DBG("\n%s, out_addr=0x%p, len=0x%08x", __func__, buffer, buflen);

	k_mutex_lock(&data->mtx, K_FOREVER);

	read_len = buflen;

	/* Wait until the buffer is filled */

	while (buflen > 0) {
		trng_acts_process(&trng_low, &trng_high);

		if (buflen <= sizeof(uint32_t)) {
			to_copy = buflen;
			memcpy(rd_buf, &trng_low, to_copy);
		} else if (buflen <= (2 * sizeof(uint32_t))) {
			to_copy = buflen;
			memcpy(rd_buf, &trng_low, sizeof(uint32_t));
			rd_buf += sizeof(uint32_t);
			memcpy(rd_buf, &trng_high, buflen - sizeof(uint32_t));
		} else {
			to_copy = 2 * sizeof(uint32_t);
			memcpy(rd_buf, &trng_low, sizeof(uint32_t));
			rd_buf += sizeof(uint32_t);
			memcpy(rd_buf, &trng_high, sizeof(uint32_t));
			rd_buf += sizeof(uint32_t);
		}

		buflen -= to_copy;
		LOG_DBG("remains=0x%08x", buflen);
    }

	/* Release rd_lock for next read */

	k_mutex_unlock(&data->mtx);

	return 0;
}

static int trng_acts_init(const struct device *dev)
{
	struct trng_acts_data *data = dev->data;
	uint32_t trng_ctrl_value;
	uint32_t clken0_val;

	clken0_val = sys_read32(CMU_DEVCLKEN0);

	/* check whether the CLOCK_ID_SE has been enabled or not */

	if (!(clken0_val & (0x1 << CLOCK_ID_SE))) {
		/* if not initialized, we should init it */

		/* SE CLK = HOSC/1 */

		sys_write32((0 << 8) | (0 << 0), CMU_SECCLK);

		/* enable SE controller clock */

		acts_clock_peripheral_enable(CLOCK_ID_SE);

		/* reset SE controller */

		acts_reset_peripheral(RESET_ID_SE);
	}

	/* enable TRNG controller clock */

	sys_write32(TRNG_CTRL_CLK_EN, TRNG_CTRL);

	trng_ctrl_value = sys_read32(TRNG_CTRL);

	/* TRNG Mode : OSC+LFSR(0x149) */

	trng_ctrl_value = (trng_ctrl_value & ~TRNG_CTRL_MODE_MASK);

	trng_ctrl_value |= (TRNG_CTRL_OSAMPLE_HIG | TRNG_CTRL_OPOST_EN);

	sys_write32(trng_ctrl_value, TRNG_CTRL);

	/* TRNG Enable */

	trng_ctrl_value |= TRNG_CTRL_EN;

	sys_write32(trng_ctrl_value, TRNG_CTRL);

	k_mutex_init(&data->mtx);

	return 0;
}

static const struct entropy_driver_api entropy_acts_api_funcs = {
	.get_entropy = trng_acts_get_entropy,
};

#if DT_NODE_EXISTS(TRNGNODE)
DEVICE_DT_DEFINE(TRNGNODE, &trng_acts_init, NULL, &trng_data, NULL,
                 PRE_KERNEL_1, CONFIG_ENTROPY_INIT_PRIORITY,
                 &entropy_acts_api_funcs);
#endif
