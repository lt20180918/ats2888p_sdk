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
#include <common.h>
#include "soc_sleep_dbg.h"

__weak void cpu_idle(void)
{

}

static void power_test_init(void)
{
	bt_power_off();
	mem_all_power_off();
	device_all_power_off();
}


K_THREAD_STACK_DEFINE(cpu_coremark_stack, 2048);
static struct k_thread th_cpu_coremark;
static bool b_coremark_run;

static void coremark_test_thread(void *arg1, void *arg2, void *arg3)
{
	unsigned int i;
	unsigned int test_num = (unsigned int) arg1;
	printk("coremark_test_thread =%d\n", test_num);
	for(i = 0; i < test_num; i++){
		if(!b_coremark_run)
			break;
		coremark_main();
		if(!b_coremark_run)
			break;
		k_msleep(100);
		dhry_main();
		k_msleep(100);

	}
	printk("coremark_test_thread exit\n");
}
void coremark_start(int num)
{
	printk("coremark_start\n");
	b_coremark_run = true;
	k_thread_create(&th_cpu_coremark,  cpu_coremark_stack,
			  K_THREAD_STACK_SIZEOF(cpu_coremark_stack),
			  coremark_test_thread, (void *)num, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0, K_NO_WAIT);
}

void coremark_stop(void)
{
	printk("coremark_stop\n");
	b_coremark_run = false;
}

static int shell_cmd_cpu_test(const struct shell *shell,  size_t argc, char **argv)
{
	if (argc !=  2 ) {
		shell_print(shell, "usage:test stop/run\n");
		return -1;
	}
	if(!strcmp(argv[1], "run"))
		coremark_start(100000000);
	else
		coremark_stop();
	return 0;
}

#define MEM_TEST_LEN	0x1000
static unsigned int t_data[MEM_TEST_LEN/4];

static int mem_check(void)
{
	unsigned int i,tmp, val = k_cycle_get_32();
	tmp = val;
	for(i = 0 ; i < MEM_TEST_LEN/4; i++){
		tmp ^=  (0x12345678 + i);
		t_data[i] = tmp;
	}
	tmp = val;
	for(i = 0 ; i < MEM_TEST_LEN/4; i++){
		tmp ^=  (0x12345678 + i);
		if(tmp != t_data[i]){
			printk("----mem check err: 0x%x!=0x%x\n", tmp, t_data[i]);
			return 0;
		}
	}
	return 1;

}

K_THREAD_STACK_DEFINE(data_test_thread_stack, 2048);
static struct k_thread th_data;
static bool b_data_run;

static void data_test_thread(void *arg1, void *arg2, void *arg3)
{
	unsigned int i;
	unsigned int test_num = (unsigned int) arg1;
	printk("data_test_thread =%d\n", test_num);
	for(i = 0; i < test_num; i++){
		if(!b_data_run)
			break;
		if(!xip_check()){
			k_panic();
		}
		if(!mem_check()){
			k_panic();
		}
		k_msleep(100);
		if((i&0xf) == 0){
			printk("--data_test_thread=%d\n", i);
		}

	}
	printk("data_test_thread exit\n");

}
void data_test_start(int num)
{
	printk("data_test_start\n");
	b_data_run = true;
	k_thread_create(&th_data,  data_test_thread_stack,
			  K_THREAD_STACK_SIZEOF(data_test_thread_stack),
			  data_test_thread, (void *)num, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO-1, 0, K_NO_WAIT);
}

void data_test_stop(void)
{
	printk("data_test_stop\n");
	b_data_run = false;
}

static int shell_cmd_data_test(const struct shell *shell,  size_t argc, char **argv)
{
	if (argc !=  2 ) {
		shell_print(shell, "usage:data stop/run\n");
		return -1;
	}
	if(!strcmp(argv[1], "run"))
		data_test_start(100000000);
	else
		data_test_stop();
	return 0;
}



static void cpu_float_cal_load(void)
{
    /* volatile变量防止优化 */
    volatile uint32_t os_load_var1 = 0x12345678;
    volatile uint32_t os_load_var2 = 0x87654321;
    volatile uint32_t os_load_result = 0;
    //while(1)
    {
        // 密集运算
        os_load_var1 += os_load_var2;
        os_load_var2 -= os_load_var1;
        os_load_result = os_load_var1 * os_load_var2;
        os_load_result /= (os_load_var1 + 1);
        os_load_result ^= 0xFFFFFFFF;
        // 浮点运算
        #if defined(__FPU_PRESENT) && (__FPU_PRESENT == 1)
        volatile float f1 = 3.1415926f * os_load_var1;
        volatile float f2 = 2.71828f / os_load_var2;
        volatile float f3 = f1 * f2 + f1 / f2;
        os_load_result = (uint32_t)(f3 * 1000.0f);
        #endif
    }
}
__sleepfunc void cpu_load_task(int sel, uint32_t ms)
{
	uint32_t st_ms, end_ms;
	st_ms = k_uptime_get_32();
	if(sel == 0){
		printk("cpu_float_cal_load test\n");
		do{
			cpu_float_cal_load();
			end_ms = k_uptime_get_32();
		}while((end_ms-st_ms) < ms);
	}else if(sel == 1){
		printk("coremark_main test\n");
		do{
			coremark_main();
			end_ms = k_uptime_get_32();
		}while((end_ms-st_ms) < ms);
	}else{
		printk("dhry_main test\n");
		do{
			dhry_main();
			end_ms = k_uptime_get_32();
		}while((end_ms-st_ms) < ms);
	}
}

static int shell_cpu_idle(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t old_volt, cpu_freq, set_volt_mv, set_freq_mhz;
	if (argc !=  3 ) {
		shell_print(shell, "usage:cpu idle  freq_mhz  volt_mv\n");
		return -1;
	}
	set_freq_mhz = strtoul(argv[1], NULL, 0);
	set_volt_mv = strtoul(argv[2], NULL, 0);
	shell_print(shell, "---cpu idle test:  freq_mhz=%d  volt_mv=%d---\n", set_freq_mhz, set_volt_mv);
	old_volt = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);
	soc_freq_get_cpu_freq(&cpu_freq);
	shell_print(shell, "old cpu:  freq_mhz=%d  volt_mv=%d\n", cpu_freq, old_volt);
	soc_pmu_set_vdd_voltage(set_volt_mv);
	soc_freq_set_cpu_clk(set_freq_mhz);
	old_volt = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);
	soc_freq_get_cpu_freq(&cpu_freq);
	printk_dma_switch(0);
	shell_print(shell, "new cpu:  freq_mhz=%d  volt_mv=%d\n", cpu_freq, old_volt);
	cpu_idle();
	return 0;
}
static int shell_cpu_load(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t old_volt, cpu_freq, set_volt_mv, set_freq_mhz, sel, ms = 3000;
	if (argc <  4 ) {
		shell_print(shell, "usage:cpu load  freq_mhz  volt_mv  sel\n");
		return -1;
	}
	set_freq_mhz = strtoul(argv[1], NULL, 0);
	set_volt_mv = strtoul(argv[2], NULL, 0);
	sel = strtoul(argv[3], NULL, 0);
	if(argc == 5)
		ms = strtoul(argv[4], NULL, 0);
	shell_print(shell, "---cpu load test: cpu freq_mhz=%d  volt_mv=%d- ms=%d--\n", set_freq_mhz, set_volt_mv, ms);
	old_volt = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);
	soc_freq_get_cpu_freq(&cpu_freq);
	shell_print(shell, "old cpu:  freq_mhz=%d  volt_mv=%d\n", cpu_freq, old_volt);
	soc_pmu_set_vdd_voltage(set_volt_mv);
	soc_freq_set_cpu_clk(set_freq_mhz);
	old_volt = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);
	soc_freq_get_cpu_freq(&cpu_freq);
	printk_dma_switch(0);
	shell_print(shell, "new cpu:  freq_mhz=%d  volt_mv=%d\n", cpu_freq, old_volt);
	cpu_load_task(sel, ms);
	return 0;
}


#include <drivers/hrtimer.h>

static struct hrtimer g_ht;
static unsigned int ht_st_ms, ht_end_ms;
static void wk_htimer_fun(struct hrtimer *ttimer, void *expiry_fn_arg)
{
	static int t;
	unsigned int cycle, ms;
	//sys_pm_enter_deep_sleep();
	cycle = k_cycle_get_32();
	ms = cycle%(ht_end_ms-ht_st_ms) + ht_st_ms;
	printk("%d ---htimer =%dms--\n", t++, ms);
	hrtimer_start(&g_ht, 1000*ms, 0);
	if(t & 0x01){
		sys_pm_enter_deep_sleep();
	}
}
static void sleep_test(unsigned int ms)
{
	hrtimer_init(&g_ht, wk_htimer_fun, NULL);
	hrtimer_start(&g_ht, 1000*ms, 0);
}
static int shell_cmd_sleep_test(const struct shell *shell,
                    size_t argc, char **argv)
{
	ht_st_ms =1000;
	ht_end_ms = 2000;
	if(argc >=2 ){
		ht_st_ms = strtoul(argv[1], NULL, 10);
		if(argc == 3)
			ht_end_ms = strtoul(argv[2], NULL, 10);
	}
	if(ht_st_ms >= ht_end_ms)
		ht_end_ms = ht_st_ms + 1000;

	sleep_test(ht_st_ms);
    sys_s3_wksrc_set(SLEEP_WK_SRC_T1);
    shell_print(shell, "set t1 %d -- %d ms wakeup\n", ht_st_ms, ht_end_ms);
    return 0;
}

#define PSRAM_VADDR		        0x38000000
#define PSRAM_MAX_SIZE			0x800000
static int test_psram(void)
{
	unsigned int *p = (unsigned int *)PSRAM_VADDR;
	unsigned int i;

	for(i = 1; i < 0x200000; i = i << 1){
		p[i] = 0x12345678+i;
	}
	for(i = 1; i < 0x200000; i = i << 1){
		if(p[i] != 0x12345678+i){
			printf("0. off=0x%x, 0x%x!=0x%x \n",i*4, p[i], 0x12345678+i);
			return -1 ;
		}
	}
	for(i = 1; i < 0x200000; i += 0x1020 ){
		p[i] = 0x12345678+i;
	}
	for(i = 1; i < 0x200000; i += 0x1020){
		if(p[i] != 0x12345678+i){
			printf("1.off=0x%x, 0x%x!=0x%x\n",i*4, p[i], 0x12345678+i);
			return -1 ;
		}
	}
	printf("psram test ok\n");
	return 0;
}
static int shell_cmd_psram_test(const struct shell *shell, size_t argc, char **argv)
{
	return test_psram();
}

static int shell_cmd_shutdown_ram(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t bitmap, i;
	if (argc !=  2 ) {
		shell_print(shell, "usage:ram_pg bitmap\n");
		return -1;
	}
	bitmap = strtoul(argv[1], NULL, 0);
	shell_print(shell, "ram shutdown bitmap=0x%x\n", bitmap);
	for(i = 0; i < 32; i++){
		if(bitmap & (1<<i)){
			shell_print(shell, "ram%d shutdown\n", i);
			soc_pmu_shutdown_ram(i, 1);
		}else{
			soc_pmu_shutdown_ram(i, 0);
		}
	}
	return 0;
}

static int shell_cmd_retention_ram(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t bitmap, i;
	if (argc !=  2 ) {
		shell_print(shell, "usage:ram_rt bitmap\n");
		return -1;
	}
	bitmap = strtoul(argv[1], NULL, 0);
	shell_print(shell, "ram  retention bitmap=0x%x\n", bitmap);
	for(i = 0; i < 32; i++){
		if(bitmap & (1<<i)){
			shell_print(shell, "ram%d retention\n", i);
			soc_pmu_retention_ram(i, 1);
		}else{
			soc_pmu_retention_ram(i, 0);
		}
	}
	return 0;
}


const uint32_t clk_mem_id[] = {MEMORY_ID_RAM0, MEMORY_ID_RAM1, MEMORY_ID_RAM2, MEMORY_ID_RAM3, MEMORY_ID_RAM4,
	MEMORY_ID_RAM5, MEMORY_ID_RAM6, MEMORY_ID_RAM7, MEMORY_ID_RAM8, MEMORY_ID_RAM9
};

static int shell_cmd_clkdi_ram(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t bitmap, i;
	if (argc !=  2 ) {
		shell_print(shell, "usage:ram_clk bitmap\n");
		return -1;
	}
	bitmap = strtoul(argv[1], NULL, 0);
	shell_print(shell, "ram_clk disable bitmap=0x%x\n", bitmap);
	for(i = 0; i < ARRAY_SIZE(clk_mem_id); i++){

		if(bitmap & (1<<i)){
			shell_print(shell, "ram%d clk disable\n", i);
			acts_clock_peripheral_disable(clk_mem_id[i]);
		}else{
			acts_clock_peripheral_enable(clk_mem_id[i]);
			shell_print(shell, "ram%d clk enable\n", i);
		}
	}
	return 0;
}


static int shell_cmd_power_test(const struct shell *shell, size_t argc, char **argv)
{
	power_test_init();
	return 0;
}

static int shell_cmd_dev_on(const struct shell *shell, size_t argc, char **argv)
{
	uint32_t clkid;
	if (argc !=  2 ) {
		shell_print(shell, "usage:dev_on clkid\n");
		return -1;
	}
	clkid = strtoul(argv[1], NULL, 0);
	printk("dev clkid=%d test\n", clkid);
	power_test_init();
	if(clkid <= CLOCK_ID_MAX_ID){
		acts_clock_peripheral_enable(clkid);
		acts_reset_peripheral_deassert(clkid);
	}else{
		printk("all dev power test\n");
	}
	cpu_idle();
	return 0;
}


SHELL_STATIC_SUBCMD_SET_CREATE(sub_cpu,
	SHELL_CMD(idle, NULL, "cpu idle  freq_mhz  volt_mv", shell_cpu_idle),
	SHELL_CMD(load, NULL, "cpu load  freq_mhz  volt_mv sel ms", shell_cpu_load),
	SHELL_CMD(sleep, NULL, "cpu sleep st end(ms)", shell_cmd_sleep_test),
	SHELL_CMD(test, NULL, "cpu test", shell_cmd_cpu_test),
	SHELL_CMD(data, NULL, "cpu data", shell_cmd_data_test),
	SHELL_CMD(psram, NULL, "cpu data", shell_cmd_psram_test),
	SHELL_CMD(ram_pg, NULL, "ram_pg bitmap", shell_cmd_shutdown_ram),
	SHELL_CMD(ram_rt, NULL, "ram_rt bitmap", shell_cmd_retention_ram),
	SHELL_CMD(ram_clk, NULL, "ram_clk bitmap", shell_cmd_clkdi_ram),
	SHELL_CMD(pw_test, NULL, "pw_test", shell_cmd_power_test),
	SHELL_CMD(dev_on, NULL, "dev_on clkid", shell_cmd_dev_on),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(cpu, &sub_cpu, "cpu commands", NULL);
