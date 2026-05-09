/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file peripheral clock interface for Actions SoC
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <soc.h>
#include <drivers/clock_control.h>


/**
 * @brief actions peripheral clock enable
 *
 * @param clock_id clock id to enable
 *
 * @return none
 */
void acts_clock_peripheral_enable(uint8_t clock_id)
{
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	clock_control_on(clock_control_dev, (clock_control_subsys_t)(&clock_id));
}

/**
 * @brief actions peripheral clock disable
 *
 * @param clock_id clock id to disable
 *
 * @return none
 */
void acts_clock_peripheral_disable(uint8_t clock_id)
{
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	clock_control_off(clock_control_dev, (clock_control_subsys_t)(&clock_id));
}

int clk_rate_get_corepll(void)
{
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	return clock_control_get_corepll(clock_control_dev);
}

int clk_rate_get_devpll(void)
{
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	return clock_control_get_devpll(clock_control_dev);
}

int soc_freq_get_cpu_freq(uint32_t *rate_hz)
{
	int result = -1;
	uint8_t cpu_clkid = CLOCK_ID_CPU;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	if(rate_hz != NULL) {
		result = clock_control_get_rate(clock_control_dev, (void*)&cpu_clkid, rate_hz);
	}

	return result;
}

int soc_freq_set_cpu_clk(uint32_t cpu_mhz)
{
	uint32_t cpu_freq_hz;
	uint8_t cpu_clkid = CLOCK_ID_CPU;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	cpu_freq_hz = MHZ(cpu_mhz);
	
	return clock_control_set_rate(clock_control_dev, (void*)&cpu_clkid, (void*)&cpu_freq_hz);
}

int soc_freq_set_dsp_clk(uint32_t dsp_mhz)
{
	uint32_t dsp_freq_hz;
	uint8_t dsp_clkid = CLOCK_ID_DSP;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	dsp_freq_hz = MHZ(dsp_mhz);
	
	return clock_control_set_rate(clock_control_dev, (void*)&dsp_clkid, (void*)&dsp_freq_hz);
}

int soc_freq_set_shareram_clk(uint32_t shareram_mhz)
{
	uint32_t shareram_freq_hz;
	uint8_t dsp_clkid = MEMORY_ID_SHARERAM;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	shareram_freq_hz = MHZ(shareram_mhz);

	return clock_control_set_rate(clock_control_dev, (void*)&dsp_clkid, (void*)&shareram_freq_hz);
}

int clk_set_rate(int clock_id,  uint32_t rate_hz)
{
	int result;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	result = clock_control_set_rate(clock_control_dev, (void*)&clock_id, (void*)&rate_hz);
	return result;
}


int clk_get_rate(int clock_id, uint32_t *rate)
{
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	return clock_control_get_rate(clock_control_dev, (void*)&clock_id, rate);
}

__ramfunc void clk_set_ahb_div(uint32_t div)
{
	uint32_t cmu_sysclk;

	cmu_sysclk = sys_read32(CMU_SYSCLK) & (~CMU_SYSCLK_AHBCLKDIV_MASK);

	if (div == 1)
		sys_write32(cmu_sysclk | (0x2<<CMU_SYSCLK_AHBCLKDIV_SHIFT), CMU_SYSCLK);
	else if (div == 2)
		sys_write32(cmu_sysclk, CMU_SYSCLK);
	else if (div == 4)
		sys_write32(cmu_sysclk | (0x1<<CMU_SYSCLK_AHBCLKDIV_SHIFT), CMU_SYSCLK);
	else
		printk("ahb div=%d is inval\n", div);
}

__ramfunc void clk_set_dsp_ahb_div(uint32_t div)
{
	uint32_t cmu_auddspclk;

	cmu_auddspclk = sys_read32(CMU_AUDDSPCLK) & (~CMU_AUDDSPCLK_DSPAPBCLKDIV_MASK);

	if (div == 1)
		sys_write32(cmu_auddspclk, CMU_AUDDSPCLK);
	else if (div == 2)
		sys_write32(cmu_auddspclk | (0x1<<CMU_AUDDSPCLK_DSPAPBCLKDIV_SHIFT), CMU_AUDDSPCLK);
	else if (div == 4)
		sys_write32(cmu_auddspclk | (0x2<<CMU_AUDDSPCLK_DSPAPBCLKDIV_SHIFT), CMU_AUDDSPCLK);
	else if (div == 8)
		sys_write32(cmu_auddspclk | (0x3<<CMU_AUDDSPCLK_DSPAPBCLKDIV_SHIFT), CMU_AUDDSPCLK);	
	else
		printk("dsp ahb div=%d is inval\n", div);
}
