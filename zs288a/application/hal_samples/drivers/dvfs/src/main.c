/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include <stdlib.h>
#include <string.h>
#include <drivers/dvfs.h>
#include <soc.h>


struct dvfs_dts_config {
  uint32_t cpu_level_cnt;
  const uint8_t *cpu_levelid_array;
  const uint16_t *cpufreq_array;
#ifdef CONFIG_SOC_EAGLE
  uint32_t dsp_level_cnt;
  const uint8_t *dsp_levelid_array;
	const uint16_t *dspfreq_array;
#endif
};

int cpu_dvfs_default_level;
static uint8_t dvfs_levelid_array[] = LEVELID_ARRAY;
static uint16_t dvfs_cpufreq_array[] = CPUFREQ_ARRAY;
#ifdef CONFIG_SOC_EAGLE
int dsp_dvfs_default_level;
static uint8_t dsp_dvfs_levelid_array[] = DSP_LEVELID_ARRAY;
static uint16_t dvfs_dspfreq_array[] = DSPFREQ_ARRAY;
#endif

static const struct dvfs_dts_config dvfs_data = {
	.cpu_level_cnt = DVFS_LEVEL_CNT,
	.cpu_levelid_array = dvfs_levelid_array,
	.cpufreq_array = dvfs_cpufreq_array,
#ifdef CONFIG_SOC_EAGLE
	.dsp_level_cnt = DSP_DVFS_LEVEL_CNT,
	.dsp_levelid_array = dsp_dvfs_levelid_array,	
	.dspfreq_array = dvfs_dspfreq_array,
#endif
};

void dvfs_test0(void)
{
	printk("dvfs test0: cpu set/unset, dsp set/unset\n");
	for (int i = 0; i < dvfs_data.cpu_level_cnt; i++) {
		dvfs_set_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d set********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		if (dvfs_data.cpu_levelid_array[i] != dvfs_get_current_level()) {
			printk("cpu dvfs err!!!");
			while(1);
		}
		dvfs_unset_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d unset********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		/* release set, cpu level should be in default */
		if (cpu_dvfs_default_level != dvfs_get_current_level()) {
			printk("cpu dvfs err!!!");
			while(1);	
		}
	}

#ifdef CONFIG_SOC_EAGLE
	for (int i = 0; i < dvfs_data.dsp_level_cnt; i++) {
		dsp_dvfs_set_level(dvfs_data.dsp_levelid_array[i], "");
		k_sleep(K_MSEC(5));
		printk("*******************dsp=%d lev=%d set********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		if (dvfs_data.dsp_levelid_array[i] != dsp_dvfs_get_current_level()) {
			printk("dsp dvfs err!!!");
			while(1);
		}
		dsp_dvfs_unset_level(dvfs_data.dsp_levelid_array[i], "");
		printk("*******************dsp=%d lev=%d unset********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		/* release set, dsp level should be in default */
		if (dsp_dvfs_default_level != dsp_dvfs_get_current_level()) {
			printk("dsp dvfs err!!!");
			while(1);
		}
		k_sleep(K_MSEC(5));
	}
#endif
}

void dvfs_test1(void)
{
	printk("dvfs test1: cpu/dsp set, cpu/dsp unset\n");
	for (int i = 0; i < dvfs_data.cpu_level_cnt; i++) {
		dvfs_set_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d set********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		if (dvfs_data.cpu_levelid_array[i] != dvfs_get_current_level()) {
			printk("cpu dvfs err!!!");
			while(1);
		}
	}

#ifdef CONFIG_SOC_EAGLE
	for (int i = 0; i < dvfs_data.dsp_level_cnt; i++) {
		dsp_dvfs_set_level(dvfs_data.dsp_levelid_array[i], "");
		k_sleep(K_MSEC(5));
		printk("*******************dsp=%d lev=%d set********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		if (dvfs_data.dsp_levelid_array[i] != dsp_dvfs_get_current_level()) {
			printk("dsp dvfs err!!!");
			while(1);
		}
	}
#endif

	for (int i = dvfs_data.cpu_level_cnt - 1; i >= 0; i--) {
		dvfs_unset_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d unset********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		if (i > 0) {
			if (dvfs_data.cpu_levelid_array[i - 1] != dvfs_get_current_level()) {
				printk("cpu dvfs err!!!");
				while(1);
			}
		} else {
			if (cpu_dvfs_default_level != dvfs_get_current_level()) {
				printk("cpu dvfs err!!!");
				while(1);
			}			
		}
	}

#ifdef CONFIG_SOC_EAGLE
	for (int i = dvfs_data.dsp_level_cnt - 1; i >= 0; i--) {
		dsp_dvfs_unset_level(dvfs_data.dsp_levelid_array[i], "");
		k_sleep(K_MSEC(5));
		printk("*******************dsp=%d lev=%d unset********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		/* only max level unset, dsp can return to default level*/
		if (i > 0) {
			if (dvfs_data.dsp_levelid_array[i - 1]  != dsp_dvfs_get_current_level()) {
				printk("dsp dvfs err!!!");
				while(1);
			}
		} else {
			if (dsp_dvfs_default_level != dsp_dvfs_get_current_level()) {
				printk("dsp dvfs err!!!");
				while(1);
			}			
		}
	}
#endif
}

void dvfs_test2(void)
{
	printk("dvfs test2: cpu/dsp set, cpu/dsp unset\n");
	for (int i = 0; i < dvfs_data.cpu_level_cnt; i++) {
		dvfs_set_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d set********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		if (dvfs_data.cpu_levelid_array[i] != dvfs_get_current_level()) {
			printk("cpu dvfs err!!!");
			while(1);
		}
	}

#ifdef CONFIG_SOC_EAGLE
	for (int i = 0; i < dvfs_data.dsp_level_cnt; i++) {
		dsp_dvfs_set_level(dvfs_data.dsp_levelid_array[i], "");
		k_sleep(K_MSEC(5));
		printk("*******************dsp=%d lev=%d set********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		if (dvfs_data.dsp_levelid_array[i] != dsp_dvfs_get_current_level()) {
			printk("dsp dvfs err!!!");
			while(1);
		}
	}
#endif

	for (int i = 0; i < dvfs_data.cpu_level_cnt; i++) {
		dvfs_unset_level(dvfs_data.cpu_levelid_array[i], "");
		printk("*******************cpu=%d lev=%d unset********************\n\n\n",
		       dvfs_data.cpufreq_array[i], dvfs_data.cpu_levelid_array[i]);
		/* only max level unset, cpu can return to default level*/
		if (i < dvfs_data.cpu_level_cnt - 1) {
			if (dvfs_data.cpu_levelid_array[dvfs_data.cpu_level_cnt - 1] != dvfs_get_current_level()) {
				printk("cpu dvfs err!!!");
				while(1);
			}
		} else {
			if (cpu_dvfs_default_level != dvfs_get_current_level()) {
				printk("cpu dvfs err!!!");
				while(1);
			}			
		}
	}

#ifdef CONFIG_SOC_EAGLE
	for (int i = 0; i < dvfs_data.dsp_level_cnt; i++) {
		dsp_dvfs_unset_level(dvfs_data.dsp_levelid_array[i], "");
		k_sleep(K_MSEC(5));
		printk("*******************dsp=%d lev=%d unset********************\n\n\n",
		       dvfs_data.dspfreq_array[i], dvfs_data.dsp_levelid_array[i]);
		/* only max level unset, dsp can return to default level*/
		if (i < dvfs_data.dsp_level_cnt - 1) {
			if (dvfs_data.dsp_levelid_array[dvfs_data.dsp_level_cnt - 1] != dsp_dvfs_get_current_level()) {
				printk("dsp dvfs err!!!");
				while(1);
			}
		} else {
			if (dsp_dvfs_default_level != dsp_dvfs_get_current_level()) {
				printk("dsp dvfs err!!!");
				while(1);
			}			
		}
	}
#endif
}

int main(void)
{
	printk("go to dvfs test\n");

	cpu_dvfs_default_level = dvfs_get_current_level();
	printk("cpu default level = %d\n", cpu_dvfs_default_level);
#ifdef CONFIG_SOC_EAGLE
	dsp_dvfs_default_level = dsp_dvfs_get_current_level();
	printk("dsp default level = %d\n", dsp_dvfs_default_level);
#endif

	dvfs_test0();
	dvfs_test1();
	dvfs_test2();

	while (1) {
		k_msleep(100);
	}
}

