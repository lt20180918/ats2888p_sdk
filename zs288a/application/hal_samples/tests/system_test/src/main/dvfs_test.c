/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/shell/shell.h>
#include <zephyr/linker/linker-defs.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>
#include <soc.h>
#include <string.h>
#include <stdlib.h>
#include <drivers/dvfs.h>



static struct k_work_delayable  dvfs_work;
static int dvfs_level_id ;
volatile bool  b_dvfs_test, b_dvfs_set;


#define  DVFS_NUM_LEVEL  7
const uint32_t g_dvfs_table[DVFS_NUM_LEVEL] = {DVFS_LEVEL_S2, DVFS_LEVEL_SYS, DVFS_LEVEL_NORMAL, DVFS_LEVEL_PERFORMANCE, DVFS_LEVEL_MID_PERFORMANCE, DVFS_LEVEL_HIGH_PERFORMANCE, DVFS_LEVEL_ULTRA_PERFORMANCE};

static void dvfs_nor_work(struct k_work *work)
{
	uint32_t ms;
	if(!b_dvfs_set){
		printk("dvfs set=%d\n", dvfs_level_id);
		dvfs_set_level(dvfs_level_id, "dvfs test");
		b_dvfs_set = true;
	}else{
		printk("dvfs unset=%d\n", dvfs_level_id);
		dvfs_unset_level(dvfs_level_id, "dvfs test");
		b_dvfs_set = false;
		dvfs_level_id = g_dvfs_table[k_cycle_get_32()%DVFS_NUM_LEVEL];
		printk("next level=%d\n", dvfs_level_id);
	}
	if(b_dvfs_test){
		ms = k_cycle_get_32()%1000 + 800;
		k_work_reschedule(&dvfs_work, K_MSEC(ms));
		printk("next time=%dms dvfs\n", ms);
		
	}
}
void coremark_start(int num);
void coremark_stop(void);
void data_test_start(int num);
void data_test_stop(void);
static int shell_dvfs_test(const struct shell *shell, size_t argc, char **argv)
{

	if (argc !=  2 ) {
		shell_print(shell, "usage:test stop/run\n");
		return -1;
	}
	if(!strcmp(argv[1], "run")){
		coremark_start(100000000);
		data_test_start(100000000);
		b_dvfs_test = true;
		dvfs_level_id = DVFS_LEVEL_NORMAL;
		dvfs_unset_level(dvfs_get_current_level(),"dvfs test");	
		k_work_init_delayable(&dvfs_work, dvfs_nor_work);
		k_work_reschedule(&dvfs_work, K_MSEC(1000));
	}else{
		coremark_stop();
		data_test_stop();
		b_dvfs_test = false;
	}
	return 0;
}
#ifdef CONFIG_ACTS_DVFS_V2
static int shell_cmd_mdvfs(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t level, m;
	if (argc != 4) {
		printk("usage:dvfs mdvfs master(0-2) set/unset level\n");
		return -1;
	}
	m = strtoul(argv[1], NULL, 10);
	level = strtoul(argv[3], NULL, 10);

	if (!strcmp(argv[2], "set")) {
		master_dvfs_set_level(m, level, "mdvfs");
	} else if (!strcmp(argv[2], "unset")) {
		master_dvfs_unset_level(m, level, "mdvfs");
	} else if (!strcmp(argv[2], "dump")) {
		dvfs_dump_freqvolt_table();
	}
	return 0;
}


K_THREAD_STACK_DEFINE(dvfs_thread_stack, 2048);
static struct k_thread th_dvfs;
volatile bool  b_dvfs_th_run;

#define NUM_DVFS_ITEM 10
static void dvfs_test_thread(void *arg1, void *arg2, void *arg3)
{
	uint32_t level_id[NUM_DVFS_ITEM], m[NUM_DVFS_ITEM], num, i;
	printk("-----dvfs_test_thread enter-------\n");
	while(b_dvfs_th_run){
		num = k_cycle_get_32()%NUM_DVFS_ITEM;
		if(num < 5)
			num = 5;
		for(i = 0; i < num; i++){
			level_id[i] = g_dvfs_table[k_cycle_get_32()%DVFS_NUM_LEVEL];
			k_msleep(1);
			m[i] = k_uptime_get_32()%DVFS_TYPE_NUM;
			printk("---%d m=%d dvfs set=%d---\n", i, m[i], level_id[i]);
			master_dvfs_set_level(m[i], level_id[i], "mdvfs test");
			k_msleep(k_cycle_get_32()%500 + 400);
		}
		for(i = 0; i < num; i++){
			printk("---%d m=%d dvfs unset=%d---\n", i, m[i], level_id[i]);
			master_dvfs_unset_level(m[i], level_id[i], "mdvfs test");
			k_msleep(k_cycle_get_32()%500 + 400);
		}
		dvfs_dump_freqvolt_table();
	}
	printk("----dvfs_test_thread exit--------\n");

}


static int shell_dvfs_mtest(const struct shell *shell, size_t argc, char **argv)
{
	if (argc !=  2 ) {
		shell_print(shell, "usage:mtest stop/run\n");
		return -1;
	}
	if(!strcmp(argv[1], "run")){
		printk("dvfs master test run\n");
		b_dvfs_th_run = true;
		dvfs_unset_level(dvfs_get_current_level(),"dvfs mtest");	
		k_thread_create(&th_dvfs,  dvfs_thread_stack,
				  K_THREAD_STACK_SIZEOF(dvfs_thread_stack),
				  dvfs_test_thread, NULL, NULL, NULL, 2, 0, K_NO_WAIT);
	}else{
		printk("dvfs master test stop\n");
		b_dvfs_th_run = false;
	}
	return 0;
}


#endif

SHELL_STATIC_SUBCMD_SET_CREATE(sub_dvfs,
	SHELL_CMD(test, NULL, "dvfs test", shell_dvfs_test),
	#ifdef CONFIG_ACTS_DVFS_V2
	SHELL_CMD(mdvfs, NULL, "dvfs mdvfs", shell_cmd_mdvfs),
	SHELL_CMD(mtest, NULL, "dvfs mtest", shell_dvfs_mtest),
	#endif
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(dvfs, &sub_dvfs, "dvfs commands", NULL);
