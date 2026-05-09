/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Clock Control Shell implementation
 */
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/fs/fs.h>
#include <drivers/dev_acts.h>
#include <drivers/clock_control.h>


#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(clock_control_shell, LOG_LEVEL_INF);

extern const char* _get_clksrc_str(uint8_t id);
extern const char* _get_clkdev_str(uint8_t id);

static int dump_cmu_analog_register(struct device *dev) 
{
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);

#if defined CONFIG_SOC_FALCON
	printk("HOSC_CTL: 				0x%08x\n", cmualog_reg->hosc_ctl);
	printk("HOSCLDO_CTL: 		0x%08x\n", cmualog_reg->hoscldo_ctl);
	printk("RC64M_CTL: 			0x%08x\n", cmualog_reg->rc64m_ctl);
	printk("LOSC_CTL: 				0x%08x\n", cmualog_reg->losc_ctl);
	printk("RC4M_CTL: 				0x%08x\n", cmualog_reg->rc4m_ctl);
	printk("AVDDLDO_CTL: 		0x%08x\n", cmualog_reg->avddldo_ctl);
	printk("COREPLL_CTL: 		0x%08x\n", cmualog_reg->corepll_ctl);
	printk("DEVPLL_CTL: 			0x%08x\n", cmualog_reg->devpll_ctl);
	printk("DSPPLL_CTL: 			0x%08x\n", cmualog_reg->dsppll_ctl);
	printk("AUDIOPLL0_CTL: 		0x%08x\n", cmualog_reg->audiopll0_ctl);
	printk("AUDIOPLL1_CTL: 		0x%08x\n", cmualog_reg->audiopll1_ctl);
	printk("RC32K_CTL: 			0x%08x\n", cmualog_reg->rc32k_ctl);
	printk("RC32K_CAL: 			0x%08x\n", cmualog_reg->rc32k_cal);	
	printk("RC32K_COUNT: 		0x%08x\n", cmualog_reg->rc32k_count);
	printk("HOSCOK_CTL: 			0x%08x\n", cmualog_reg->hoscok_ctl);
	printk("HCL200K_CTL: 		0x%08x\n", cmualog_reg->hcl200k_ctl);
	printk("HGLFCLK_CTL: 		0x%08x\n", cmualog_reg->hglfclk_ctl);		
#elif defined CONFIG_SOC_EAGLE
	printk("HOSC_CTL:			0x%08x\n", cmualog_reg->hosc_ctl);
	printk("HOSCLDO_CTL:		0x%08x\n", cmualog_reg->hoscldo_ctl);
	printk("RC4M_CTL:			0x%08x\n", cmualog_reg->rc4m_ctl);
	printk("AVDDLDO_CTL:		0x%08x\n", cmualog_reg->avddldo_ctl);
	printk("COREPLL_CTL:		0x%08x\n", cmualog_reg->corepll_ctl);
	printk("SPLL_CTL: 			0x%08x\n", cmualog_reg->spll_ctl);
	printk("AUDIOPLL0_CTL:		0x%08x\n", cmualog_reg->audiopll0_ctl);
	printk("RC32K_CTL:			0x%08x\n", cmualog_reg->rc32k_ctl);
	printk("RC32K_CAL:			0x%08x\n", cmualog_reg->rc32k_cal); 
	printk("RC32K_COUNT:		0x%08x\n", cmualog_reg->rc32k_count);
	printk("HOSCOK_CTL: 			0x%08x\n", cmualog_reg->hoscok_ctl);
	printk("HCL200K_CTL:		0x%08x\n", cmualog_reg->hcl200k_ctl);
	printk("HGLFCLK_CTL:		0x%08x\n", cmualog_reg->hglfclk_ctl);	
#endif

	return 0;
}


static int dump_cmu_digital_register(struct device *dev) 
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);

	printk("CMU_SYSCLK: 				0x%08x\n", cmudig_reg->cmu_sysclk);
	printk("CMU_DEVCLKEN0: 			0x%08x\n", cmudig_reg->cmu_devclken0);
	printk("CMU_DEVCLKEN1: 			0x%08x\n", cmudig_reg->cmu_devclken1);
	printk("CMU_DEVCLKEN2: 			0x%08x\n", cmudig_reg->cmu_devclken2);
	printk("CMU_SD0CLK: 				0x%08x\n", cmudig_reg->cmu_sd0clk);
	printk("CMU_SD1CLK: 				0x%08x\n", cmudig_reg->cmu_sd1clk);
	printk("CMU_SPI0CLK: 			0x%08x\n", cmudig_reg->cmu_spi0clk);
#if defined CONFIG_SOC_FALCON
	printk("CMU_DECLK: 				0x%08x\n", cmudig_reg->cmu_declk);
#elif defined CONFIG_SOC_EAGLE
	printk("CMU_SEGLEDCLK:			0x%08x\n", cmudig_reg->cmu_segledclk);
#endif
	printk("CMU_LCDCLK: 				0x%08x\n", cmudig_reg->cmu_lcdclk);
	printk("CMU_MEMCLKEN0: 			0x%08x\n", cmudig_reg->cmu_memclken0);
	printk("CMU_MEMCLKEN1: 			0x%08x\n", cmudig_reg->cmu_memclken1);
#if defined CONFIG_SOC_FALCON
	printk("CMU_MEMCLKEN2: 			0x%08x\n", cmudig_reg->cmu_memclken2);
	printk("CMU_MEMCLKEN3: 			0x%08x\n", cmudig_reg->cmu_memclken3);
#endif
	printk("CMU_MEMCLKSRC0: 		0x%08x\n", cmudig_reg->cmu_memclksrc0);
	printk("CMU_MEMCLKSRC1: 		0x%08x\n", cmudig_reg->cmu_memclksrc1);
#if defined CONFIG_SOC_FALCON
	printk("CMU_MEMCLKSRC2: 		0x%08x\n", cmudig_reg->cmu_memclksrc2);
	printk("CMU_MEMCLKSRC3: 		0x%08x\n", cmudig_reg->cmu_memclksrc3);
#endif
	printk("CMU_S1CLKCTL: 			0x%08x\n", cmudig_reg->cmu_s1clkctl);
	printk("CMU_S1BTCLKCTL: 		0x%08x\n", cmudig_reg->cmu_s1btclkctl);
	printk("CMU_S3CLKCTL: 			0x%08x\n", cmudig_reg->cmu_s3clkctl);

	return 0;
}



/* @brief command to dump the clock control controller registers */
static int cmd_dump_register(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct device *dev = NULL;
	
	if (argc != 2) {
		shell_error(shell, "Invalid parameter");
		shell_fprintf(shell, SHELL_NORMAL,
				"Usage: dumpreg [cmua|cmud]\n");
		return -1;
	}

	if (!strcmp(argv[1], "cmua")) {
		dev = (struct device *)DEVICE_DT_GET(CMUNODE);
		dump_cmu_analog_register(dev);
	} else if (!strcmp(argv[1], "cmud")) {
		dev = (struct device *)DEVICE_DT_GET(CMUNODE);
		dump_cmu_digital_register(dev);
	} else {
		shell_error(shell, "invalid %s", argv[1]);
	}
	
	return 0;
}


/* @brief command to dump the clock control dev struct */
static int cmd_dump_clkdev(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct device *dev = (struct device *)DEVICE_DT_GET(CMUNODE);;
	struct cmu_drv_data *data = dev->data;
	uint8_t loop, idx = 1;

	printk("** Showing clockdev infomation **\n");
	printk("id  enable  clksrc      devname        maxfreq    truefreq\n");

	for(loop=0; loop<SUPPORT_CLOCK_DEV_NUM; loop++) {
		if(data->cmu_clock_dev[loop].use_flag) {
			printk("%-4d%-8d%-12s%-15s%-11d%-11d\n",
				idx, data->cmu_clock_dev[loop].clk_enable_flag,
				(data->cmu_clock_dev[loop].clock_src_id >= CLOCKSRC_ID_BASE) ?
				_get_clksrc_str(data->cmu_clock_dev[loop].clock_src_id-CLOCKSRC_ID_BASE) : "NULL", 
				_get_clkdev_str(data->cmu_clock_dev[loop].clock_dev_id),
				data->cmu_clock_dev[loop].device_max_freq_hz, 
				data->cmu_clock_dev[loop].device_true_freq_hz);		
			idx++;
		}
	}

	return 0;
}

/* @brief command to dump the clock source infor */
static int cmd_dump_clksrc(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct device *dev = (struct device *)DEVICE_DT_GET(CMUNODE);;
	struct cmu_drv_data *data = dev->data;
	struct clock_src_ctx *p_clk_src;
	uint8_t loop, idx = 1;

	p_clk_src = &data->cmu_rc4m_ctx;
	
	printk("** Showing clocksrc infomation **\n");
	printk("id    name      status    freq\n");

	for(loop=0; loop<5; loop++) {
		printk("%-6d%-10s%-10s%-11d\n",
			idx, 
			(p_clk_src->clock_src_id >= CLOCKSRC_ID_BASE) ?
			_get_clksrc_str(p_clk_src->clock_src_id-CLOCKSRC_ID_BASE) : "NULL", 
			(p_clk_src->clock_src_status == CLOCK_CONTROL_STATUS_ON) ?
			"ON":"OFF",
			p_clk_src->clock_src_freq_hz);		
		idx++;
		p_clk_src += 1;
	}

	return 0;
}


SHELL_STATIC_SUBCMD_SET_CREATE(sub_acts_clkctrl,
	SHELL_CMD(dumpreg, NULL, "Dump register.", cmd_dump_register),
	SHELL_CMD(clkdev, NULL, "Dump clockdev infor.", cmd_dump_clkdev),
	SHELL_CMD(clksrc, NULL, "Dump clocksrc infor.", cmd_dump_clksrc),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(clkctrl, &sub_acts_clkctrl, "Actions clock control commands", NULL);
