/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system reboot interface for Actions SoC
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <soc.h>
#include <zephyr/pm/pm.h>
#include <zephyr/linker/linker-defs.h>
#include <drivers/pmu.h>
#include <drivers/rtc.h>
#include <drivers/clock_control.h>
#include <drivers/input/input_dev.h>

#ifdef CONFIG_RTC_BACKUP_TIME_FUNCTION_EN
#include <drivers/nvram_config.h>
#endif

#define REBOOT_REASON_MAGIC 		0x4252	/* 'RB' */

//static bool g_b_boot_abnormal;  /*ture: boot abnormal, false: boot ok*/

int soc_get_vbus_status(vbus_status_t *status)
{
#define VBUSDETNODE                 DT_NODELABEL(vbus)
#if defined(CONFIG_INPUT_DEV) && DT_NODE_EXISTS(VBUSDETNODE)
	const struct device *det_dev = (const struct device *)DEVICE_DT_GET(VBUSDETNODE);
	struct input_value val = {0};
	input_dev_inquiry(det_dev, &val);
	*status = (vbus_status_t)(val.vbus.state);
#else
	const struct device *pmvdd_dev = device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));
	*status = (vbus_status_t)pmuvdd_get_dc5v_status(pmvdd_dev);
#endif
	return 0;
}

int sys_pm_get_wakeup_source(union sys_pm_wakeup_src *src)
{
	uint32_t wk_pd;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	if (!src) {
		return -EINVAL;
	}
	
	src->data = 0;

	wk_pd = pmusvcc_get_wakeup_source(pmsvcc_dev);

	if (wk_pd & PMU_WKSRC_S4_ONOFF_LONG) {
		src->t.long_onoff = 1;
	}
	
	if (wk_pd & PMU_WKSRC_S4_ONOFF_SHORT) {
		src->t.short_onoff = 1;
	}

	if (wk_pd & PMU_WKSRC_S4_DC5VIN) {
		src->t.dc5vin = 1;
	}
	
	if (wk_pd & PMU_WKSRC_S4_DC5VOUT) {
		src->t.dc5vout = 1;
	}

	if (wk_pd & PMU_WKSRC_S4_REMOTE) {
		src->t.remote = 1;	
	}

	if (wk_pd & PMU_WKSRC_S4_REMOTE2) {
		src->t.remote2 = 1;	
	}

	if (wk_pd & PMU_WKSRC_S4_WIO) {
		src->t.wio = 1;
	}

	if (wk_pd & PMU_WKSRC_S4_WIO0LV) {
		src->t.wio0lv = 1;
	}

	if (wk_pd & PMU_WKSRC_S4_DC5VCMP) {
		src->t.dc5vcmp = 1;
	}

	if (wk_pd & PMU_WKSRC_S4_BATWK) {
		src->t.bat = 1;
	}
	
	if (wk_pd & PMU_WKSRC_S4_ALARM8HZ) {
		src->t.alarm = 1;
	}

	if (soc_boot_get_watchdog_is_reboot() == 1) {
		src->t.watchdog = 1;
	}
	
	if(src->data == 0) {
		src->t.onoff_reset = 1;
	}
	
	return 0;
}


uint32_t acts_clock_rc32k_set_cal_cyc(uint32_t cal_cyc)
{
	uint32_t freq;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));
	
	freq = clock_control_set_rc32k_calcyc(clock_control_dev, cal_cyc);

	return freq;
}



#ifdef CONFIG_RTC_BACKUP_TIME_FUNCTION_EN
#include <drivers/alarm.h>

void sys_pm_poweroff_backup_time(void)
{
	int ret;
	uint32_t rc32k_freq;
	const struct device *rtc_dev = device_get_binding(CONFIG_RTC_0_NAME);
	struct sys_pm_backup_time pm_bak_time = {0};
	struct rtc_time rtc_time = {0};
	rc32k_freq = acts_clock_rc32k_set_cal_cyc(300);

#if (CONFIG_RTC_CLK_SOURCE == 2) // rc32k , need calibration  each hour
	#if IS_ENABLED(CONFIG_RTC_ENABLE_CALIBRATION)
	uint32_t b_cal = 0;
	soc_pstore_get(SOC_PSTORE_TAG_RTC_RC32K_CAL, &b_cal);
	//printk("rtc cal=%d\n", b_cal);
	if(b_cal) {
		const struct device *alarm_dev = device_get_binding(CONFIG_ALARM8HZ_0_NAME);
		struct alarm_status alarm_sta;
		uint32_t cycle, cycle_8hz, ms;
		uint32_t alram_ms = 1000*60*60; // 1h wakeup
		if(alarm_dev){
			acts_alarm_get_alarm(alarm_dev, &alarm_sta);
			printk("user alarm=%d\n", alarm_sta.is_on);
			if(alarm_sta.is_on){
				pm_bak_time.user_alarm_cycles = soc_pmu_get_alarm8hz();
				cycle_8hz = soc_pmu_get_counter8hz_cycles(false);
				if(pm_bak_time.user_alarm_cycles > cycle_8hz){
					cycle = pm_bak_time.user_alarm_cycles - cycle_8hz;
				}else{
					cycle = PMU_COUTNER8HZ_MAX - cycle_8hz +  pm_bak_time.user_alarm_cycles;
				}
				printk("alarm_cnt=%d,8hz_cnt=%d, diff_cycle=%d\n", pm_bak_time.user_alarm_cycles, cycle_8hz, cycle);
				ms =  (uint64_t)cycle*32768*125 /rc32k_freq; // cal real ms
				printk("user set alarm after %d ms\n", ms);
				pm_bak_time.is_user_alarm_on = 1;
				if(ms < alram_ms *2) {  // It is multiplied by 2 because the user's alarm may be lost due to calculation error
					alram_ms = ms;	// use  user alarm
					pm_bak_time.is_user_cur_use = 1;
				}
			}
		}
		pm_bak_time.is_use_alarm_cal = 1;
		soc_pmu_alarm8hz_enable(alram_ms);
		printk("pwoer set alarm=%d ms\n", alram_ms);
	}
	#endif
#endif

	ret = soc_pmu_get_counter8hz_cycles(true);
	if ((ret > 0) && rtc_dev) {
		pm_bak_time.counter8hz_cycles = ret;
		ret = rtc_get_time(rtc_dev, &rtc_time);
		if (!ret) {
			rtc_tm_to_time(&rtc_time, &pm_bak_time.rtc_time_sec);
			pm_bak_time.rtc_time_msec = rtc_time.tm_ms+5;
			pm_bak_time.is_backup_time_valid = 1;
			pm_bak_time.rc32k_freq = rc32k_freq;
			ret = nvram_config_set(CONFIG_RTC_BACKUP_TIME_NVRAM_NAME,
					&pm_bak_time, sizeof(struct sys_pm_backup_time));
			if (ret) {
				printk("failed to save pm backup time to nvram\n");
			} else {
				printk("power off current 8hz: %d, rc32k_freq=%d\n", pm_bak_time.counter8hz_cycles, rc32k_freq);
				print_rtc_time(&rtc_time);
			}
		}
	}

}
#endif

/*
**  system power off
*/
void sys_pm_poweroff(void)
{
	unsigned int key;
	uint32_t wk_bitmap;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	/* wait 10ms, avoid trigger onoff wakeup pending */
	k_busy_wait(10000);
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(0);
#endif

	wk_bitmap = PMU_WKSRC_S4_ONOFF_LONG | PMU_WKSRC_S4_DC5VIN | PMU_WKSRC_S4_ALARM8HZ | PMU_WKSRC_S4_WIO0LV_DETEN;
	pmusvcc_set_wakeup_source_s4(pmsvcc_dev, wk_bitmap);

	printk("system power down!\n");

	key = irq_lock();
#ifdef CONFIG_PM_DEVICE
	printk("dev power off\n");
	//pm_power_off_devices();
	printk("dev power end\n");
#endif

#ifdef CONFIG_RTC_BACKUP_TIME_FUNCTION_EN
	sys_pm_poweroff_backup_time();
#endif
	soc_pstore_set(SOC_PSTORE_TAG_HR_RESET, 0);/*poweroff set 0*/
	k_busy_wait(10);
	while(1) {
		sys_write32(2, POWER_CTL_SVCC);		//enter S4
		/* wait 10ms */
		k_busy_wait(10000);
		printk("poweroff fail, need reboot!\n");
		sys_pm_reboot(0);
	}

	/* never return... */
}

void sys_pm_reboot(int type)
{
	unsigned int key;

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(0);
#endif
	if(type == REBOOT_TYPE_GOTO_SWJTAG){
		printk("set jtag flag\n");
		type = REBOOT_TYPE_NORMAL;
		sys_set_bit(RTC_REMAIN2, 0); //bit 0 adfu flag
	}
	printk("system reboot, type 0x%x!\n", type);

	key = irq_lock();
#ifdef CONFIG_PM_DEVICE
	printk("dev power off\n");
	//pm_power_off_devices();
	printk("dev power end\n");
#endif
	soc_pstore_set(SOC_PSTORE_TAG_HR_RESET, 0);/*poweroff set 0*/
	/* store reboot reason in RTC_REMAIN0 for bootloader */
	sys_write32((REBOOT_REASON_MAGIC << 16) | (type & 0xffff), RTC_REMAIN3);
	k_busy_wait(500);
	sys_write32(0x5f, WD_CTL);
	while (1) {
		;
	}

	/* never return... */
}

int sys_pm_get_reboot_reason(u16_t *reboot_type, u8_t *reason)
{
	uint32_t reg_val;

	reg_val = soc_boot_get_reboot_reason();
	if ((reg_val >> 16) != REBOOT_REASON_MAGIC) {
		return -1;
	}

	*reboot_type = reg_val &  0xff00;
	*reason      =  reg_val & 0xff;

	return 0;
}

extern void  __cpu_loop4_delay(uint32_t cpumhz);
extern uint32_t __ram_udiv(uint32_t num, uint32_t div);
__ramfunc void soc_udelay(uint32_t us)
{
	uint32_t cpu_mhz, wait_cycles;
	uint32_t cmu_sysclk = sys_read32(CMU_SYSCLK);
	uint8_t cpuclk_src = cmu_sysclk & 0x7;
	uint8_t cpuclk_div = (cmu_sysclk & 0xf0) >> 4;
	if (cpuclk_src == 0) { //RC4MH
		cpu_mhz = 4;
	}
	else if (cpuclk_src == 1) { //HOSC
		cpu_mhz = 32;
	}
	else if (cpuclk_src == 2) { //corepll
		cpu_mhz = (uint32_t)((sys_read32(COREPLL_CTL) & 0x3f) * 8) ;
	}else{// rc32K
		cpu_mhz = 1;
	}
	if(cpuclk_div < 14)
		cpuclk_div = (cpuclk_div+1);
	else if(cpuclk_div == 14){ // 1.5
		cpu_mhz = cpu_mhz<<1;
		cpuclk_div = 3; 
	}else{
		cpu_mhz = cpu_mhz<<1;
		cpuclk_div = 5;  // 2.5 
	}

	if(cpuclk_div != 1)
		cpu_mhz = __ram_udiv(cpu_mhz, cpuclk_div);

	/* 20% udelay margin */
	wait_cycles = ((cpu_mhz*us)>>3) + 1;
	__cpu_loop4_delay(wait_cycles);

}

static void __config_cpu_pwrgat_reg(bool is_pwrgat)
{
	printk("b- PWRGATE_DIG(0x%x) =0x%x\n", PWRGATE_DIG, sys_read32(PWRGATE_DIG));
	if (is_pwrgat) {
		/*SHARERAM_FORCE/RAM0_MAIN_FORCE = 0   MAINCPU_PG=0, RAM_AUTOSLEEP=1 */
		sys_write32((sys_read32(PWRGATE_DIG) & 0x3ebfffff) | 0x00800000, PWRGATE_DIG);
		/* SHARERAM_DS/RAM0_DS=1 */
		sys_write32(sys_read32(RAM_DEEPSLEEP) | 0x00020001, RAM_DEEPSLEEP);
	} else {
		/*SHARERAM_FORCE/RAM0_MAIN_FORCE = 0  MAINCPU_PG=1, RAM_AUTOSLEEP=1 */
		sys_write32((sys_read32(PWRGATE_DIG) & 0xbebfffff) | 0x80800000, PWRGATE_DIG);
		/* SHARERAM_DS=1 */
		sys_write32(sys_read32(RAM_DEEPSLEEP) | 0x00020000, RAM_DEEPSLEEP);
	}
	printk("PWRGATE_DIG(0x%x) =0x%x\n", PWRGATE_DIG, sys_read32(PWRGATE_DIG));
}


static int soc_pm_init(void)
{

	printk("WAKE_PD_SVCC=0x%x\n", sys_read32(WAKE_PD_SVCC));


	sys_write32(0x3, CMU_S1CLKCTL); 	// hosc+rc4m
	sys_write32(0x3, CMU_S1BTCLKCTL); 	// hosc+rc4m

	if (soc_dvfs_opt() < 2)
		sys_write32(0xb, CMU_S3CLKCTL); // S3 enable hosc and RC4M, SRARM
	else
		sys_write32(0x9, CMU_S3CLKCTL); // S3 disable hosc, enable RC4M, SRAM

	sys_write32(0x1, CMU_PMUWKUPCLK);//1=RC4M, 0=RC32K
	sys_write32(0x1, CMU_GPIOCLK); //select gpio clk RC4M  1=RC4M, 0=RC32K
	//sys_write32(0x58, RC4M_CTL); // choose SVCC as the voltage domain of RC4M
	//sys_write32(0x06e04253, VOUT_CTL1_S3); // vdd=0.70V, vd12=0.70V

	sys_write32(0x03e04163, VOUT_CTL1_S3); //sd  vdd=0.7V, vd12=0.7V

	//sys_write32((sys_read32(VOUT_CTL1_S1M) & ~(0xff)) | 0xdd, VOUT_CTL1_S1M); //vdd 1.2

	printk("CMU_MEMCLKSRC0=0x%x\n", sys_read32(CMU_MEMCLKSRC0));
	printk("CMU_MEMCLKSRC1=0x%x\n", sys_read32(CMU_MEMCLKSRC1));
	printk("CMU_MEMCLKEN0=0x%x\n", sys_read32(CMU_MEMCLKEN0));
	printk("CMU_MEMCLKEN1=0x%x\n", sys_read32(CMU_MEMCLKEN1));

	#ifdef CONFIG_CPU_PWRGAT
	__config_cpu_pwrgat_reg(1);
	#else
	__config_cpu_pwrgat_reg(0);
	#endif
	//sys_write32((sys_read32(VOUT_CTL1_S1) & ~(0xF << 8)) | (0xC << 8), VOUT_CTL1_S1); // VD12_S1BT=1.2V
	//sys_write32((sys_read32(VOUT_CTL1_S1) & ~(0xF << 0)) | (0x6 << 0), VOUT_CTL1_S1); // VDD_S1BT=0.85V

	return 0;
}


SYS_INIT(soc_pm_init, PRE_KERNEL_1, 20);


