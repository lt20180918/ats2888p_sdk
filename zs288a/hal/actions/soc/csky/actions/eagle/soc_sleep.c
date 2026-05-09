/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file soc_sleep.c  sleep  for Actions SoC
 */



#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/drivers/timer/system_timer.h>
#include <zephyr/linker/linker-defs.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>
#include <partition/partition.h>
#include "spicache.h"
#include <soc.h>


#define HOSC_CTL_READY_SHIFT        28
#define HOSC_CTL_READY_MASK         (0x1 << HOSC_CTL_READY_SHIFT)

//#define CONFIG_SLEEP_PRINTK_DEBUG

#define CONFIG_SLEEP_STAGE_DEBUG

//#define CONFIG_SLEEP_DISABLE_BT

//#define CONFIG_JTAG_DEBUG

//#define CONFIG_SLEEP_WD_DIS_DEBUG

//#define CONFIG_SLEEP_DUMP_INFO

//#define CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY

#define CONFIG_VBUS_GPIO_ENABLE (DT_NODE_HAS_STATUS(DT_NODELABEL(vbus), okay) \
                                   && DT_NODE_HAS_PROP(DT_NODELABEL(vbus), vbus_det_gpios))

/*sleep mode*/
#define SLEEP_MODE_NORMAL  		0	 /*normal sleep*/
#define SLEEP_MODE_BT_OFF 		1    /*sleep bt power off*/
#define SLEEP_MODE_LOWPOWER 	2	 /*sleep bt power off, only onoff wakeup*/

struct sleep_wk_data {
	uint16_t wksrc;
	uint16_t wk_en_bit;
	const char *wksrc_msg;
};

static const struct sleep_wk_data wk_msg[] = {
	{SLEEP_WK_SRC_PMU, 		IRQ_ID_PMU,  	"PMU" },
	{SLEEP_WK_SRC_RTC,      IRQ_ID_RTC,     "RTC" },
	{SLEEP_WK_SRC_BT0, 		IRQ_ID_BT,  	"BT0" },
	{SLEEP_WK_SRC_GPIO, 	IRQ_ID_GPIO,    "GPIO" },
	{SLEEP_WK_SRC_T0,		IRQ_ID_TIMER0, 	"T0" },
	{SLEEP_WK_SRC_T1,		IRQ_ID_TIMER1,	"T1" },
	{SLEEP_WK_SRC_T2,		IRQ_ID_TIMER2,	"T2" },
	{SLEEP_WK_SRC_T3,		IRQ_ID_TIMER3,	"T3" },
	{SLEEP_WK_SRC_T4,		IRQ_ID_TIMER4,	"T4" },
	{SLEEP_WK_SRC_T5,		IRQ_ID_TIMER5,	"T5" },
	{SLEEP_WK_SRC_BT0TWS0,		IRQ_ID_TWS, "TWS0" },

};

#define SLEEP_WKSRC_NUM ARRAY_SIZE(wk_msg)


/* sleep context structure */
struct sleep_context_t {
	uint32_t sleep_mode; /*control sleep mode*/
	uint32_t g_sleep_cycle;
	enum S_WK_SRC_TYPE g_sleep_wksrc_src;

#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY
	uint32_t check_start_addr;
	uint32_t check_len;
	uint32_t check_sum;
	uint32_t resume_sum;
#endif
};

static struct sleep_context_t sleep_context_obj;
#define current_sleep (&sleep_context_obj)


static volatile uint16_t __act_s2_sleep_data g_sleep_wksrc_en;
static int64_t __act_s2_sleep_data g_sleep_update_time, g_sleep_ms;
static uint32_t __act_s2_sleep_data g_sleep_st, check_cnt, g_sleep_t2cnt, g_wk_source_bitmap;

/* Save and restore the registers */
static const uint32_t backup_regs_addr[] = {
	CMU_S1CLKCTL,
	PMUADC_CTL,
	SPLL_CTL,
	VIC_ISER0,
	VIC_ISER1,
	VIC_IWER0,
	VIC_IWER1,
	WAKE_UP_EN0,
	WAKE_UP_EN1,
	CMU_MEMCLKEN0,
	CMU_MEMCLKEN1,
	PWRGATE_DIG,
	CMU_SPI0CLK,	
};

/*gpio not use in sleep*/
static const uint32_t backup_regs_gpio[] = {
#ifdef SLEEP_GPIO_REG_SET_HIGHZ
	SLEEP_GPIO_REG_SET_HIGHZ
#endif
};

#ifdef SLEEP_AOD_GPIO_REG_UNSET_HIGHZ
static const uint32_t backup_regs_aod_gpio[] = {
	SLEEP_AOD_GPIO_REG_UNSET_HIGHZ
};
#endif



extern void sys_spinor_power_ctrl(uint32_t is_powerdown);


/*g_cyc2ms_mul = (1000<<16) / soc_rc32K_freq() / */
static uint32_t __act_s2_sleep_data g_cyc2ms_mul;  //

static __sleepfunc uint32_t rc32k_cyc_to_ms(uint32_t cycle)
{

	uint64_t tmp = g_cyc2ms_mul;
	tmp = tmp * cycle;
	return (tmp >> 16);
}

#ifdef CONFIG_SLEEP_PRINTK_DEBUG

__sleepfunc int uart_out_ch(int c, void *ctx)
{
	ARG_UNUSED(ctx);

	/* Wait for transmitter to be ready */
	while (sys_read32(UART0_REG_BASE + 12) &  BIT(6));

	/* send a character */
	if(c == '\n')
		sys_write32('\r', UART0_REG_BASE + 8);

	sys_write32(c, UART0_REG_BASE+8);

	return 0;
}

__sleepfunc void uart_out_flush(void)
{
	/* Wait for transmitter complete */
	while (sys_read32(UART0_REG_BASE + 12) &  BIT(21));
}

__sleepfunc int sl_printk(const char *fmt, ...)
{
	va_list args;

	uart_out_flush();

	va_start(args, fmt);
	pbrom_libc_api->p_cbvprintf(uart_out_ch, NULL, fmt, args);
	va_end(args);

	uart_out_flush();

	return 0;
}
#else
__sleepfunc int sl_printk(const char *fmt, ...)
{
	ARG_UNUSED(fmt);
	return 0;
}
#endif

#ifdef CONFIG_SLEEP_STAGE_DEBUG
__sleepfunc void sleep_stage(unsigned int index)
{
	 unsigned int val,stage;
	 stage = (index&0x7f)+0x80;
	 val = sys_read32(RTC_REMAIN2)& (~(0xff<<8)); //bit8~15
	 sys_write32( val | (stage << 8), RTC_REMAIN2);
}

#else
void sleep_stage(int index)
{

}
#endif



#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY

static uint32_t check_sum(uint32_t *buf, int len)
{
	int i;
	uint32_t chk = 0;

	for (i = 0; i < (len / 4); i++)
		chk += buf[i];

	return chk;
}

static void suspend_check(void)
{
	uint32_t chk;
	chk = check_sum((uint32_t *)current_sleep->check_start_addr,
					current_sleep->check_len);
	current_sleep->check_sum = chk;
}

static void resume_check(void)
{
	uint32_t chk;
	chk = check_sum((uint32_t *)current_sleep->check_start_addr,
					current_sleep->check_len);
	current_sleep->resume_sum = chk;
}

static void wakeup_check_dump(void)
{

	printk("checksum resume:0x%x suspend:0x%x,addr=0x%x, len=0x%x\n", current_sleep->resume_sum, current_sleep->check_sum ,
				current_sleep->check_start_addr, current_sleep->check_len);

	if (current_sleep->check_sum != current_sleep->resume_sum){
		printk("\n----- error memory integrity check -----------\n");

	}
}
#endif



void sys_s3_wksrc_set(enum S_WK_SRC_TYPE src)
{
	g_sleep_wksrc_en |= (1 << src);
}

void sys_s3_wksrc_clr(enum S_WK_SRC_TYPE src)
{
	g_sleep_wksrc_en &= ~(1 << src);
}

enum S_WK_SRC_TYPE sys_s3_wksrc_get(void)
{
	return current_sleep->g_sleep_wksrc_src;
}

static enum S_WK_SRC_TYPE sys_sleep_check_wksrc(void)
{
	int i;
	uint32_t wk_pd0, wk_pd1, wkbit;

	current_sleep->g_sleep_wksrc_src = 0;

	wk_pd0 = sys_read32(VIC_ISPR0);
	wk_pd1 = sys_read32(VIC_ISPR1);
	printk("WK VIC_ISPR0=0x%x\n", wk_pd0);
	printk("WK VIC_ISPR1=0x%x\n", wk_pd1);
	printk("PMU_INTMASK=0x%x, WAKE_PD_SVCC=0x%x\n", sys_read32(PMU_INTMASK), sys_read32(WAKE_PD_SVCC));

	for (i = 0; i < SLEEP_WKSRC_NUM; i++) {
		if ((1 << wk_msg[i].wksrc) & g_sleep_wksrc_en) {
			wkbit = wk_msg[i].wk_en_bit;
			 if (wkbit >= 32) {
				wkbit -= 32;
				if (wk_pd1 & (1 << wkbit)) {
					break;
				}
			} else {
				if (wk_pd0 & (1 << wkbit)) {
					break;
				}
			}
		}
	}

	if (i != SLEEP_WKSRC_NUM) {
		current_sleep->g_sleep_wksrc_src = wk_msg[i].wksrc;
		printk("wksrc = %s\n", wk_msg[i].wksrc_msg);
	} else {
		printk("no wksrc\n");
		current_sleep->g_sleep_wksrc_src = 0;
	}

	return current_sleep->g_sleep_wksrc_src;
}

static void sys_set_wksrc_before_sleep(void)
{
	int i;
	uint32_t wk_en0 = 0, wk_en1 = 0;

	if(current_sleep->sleep_mode !=SLEEP_MODE_NORMAL){
		g_sleep_wksrc_en = 1<<SLEEP_WK_SRC_PMU;
	}

	sys_write32(sys_read32(VIC_ISER0), VIC_ICER0);
	sys_write32(sys_read32(VIC_ISER1), VIC_ICER1);
	sys_write32(sys_read32(VIC_IWER0), VIC_IWDR0);
	sys_write32(sys_read32(VIC_IWER1), VIC_IWDR1);


	if (g_sleep_wksrc_en) {
		for (i = 0; i < SLEEP_WKSRC_NUM; i++) {
			if ((1 << wk_msg[i].wksrc) & g_sleep_wksrc_en){
				printk("%d wksrc=%s \n",i, wk_msg[i].wksrc_msg);
			 if (wk_msg[i].wk_en_bit >= 32) {
					wk_en1 |=  1 << (wk_msg[i].wk_en_bit - 32);
				} else {
					wk_en0 |=  1 << (wk_msg[i].wk_en_bit);
				}
			}
		}

		if(wk_en0) {
			sys_write32(wk_en0, VIC_ISER0);
			sys_write32(wk_en0, VIC_IWER0);
			sys_write32(wk_en0, WAKE_UP_EN0);

		}
		
		if(wk_en1) {
			sys_write32(wk_en1, VIC_ISER1);
			sys_write32(wk_en1, VIC_IWER1);
			sys_write32(wk_en1, WAKE_UP_EN1);
		}
	
	}else{
		printk("not set wksrc\n");
	}
#if 0
	printk("VIC_ISPR0-1=0x%x,0x%x\n", sys_read32(VIC_ISPR0), sys_read32(VIC_ISPR1));
	printk("VIC_ISER0-1=0x%x,0x%x\n", sys_read32(VIC_ISER0), sys_read32(VIC_ISER1));
	printk("VIC_IWER0-1=0x%x,0x%x\n", sys_read32(VIC_IWER0), sys_read32(VIC_IWER1));
	printk("VIC_IABR0-1=0x%x,0x%x\n", sys_read32(VIC_IABR0), sys_read32(VIC_IABR1));
	printk("WAKE_UP_EN0-1=0x%x,0x%x\n", sys_read32(WAKE_UP_EN0), sys_read32(WAKE_UP_EN1));
	printk("-------\n");
#endif
}

static uint32_t sleep_reg_backups[ARRAY_SIZE(backup_regs_addr)];
static uint32_t sleep_gpio_reg_backups[ARRAY_SIZE(backup_regs_gpio)];
#ifdef SLEEP_AOD_GPIO_REG_UNSET_HIGHZ
static uint32_t sleep_aod_gpio_reg_backups[ARRAY_SIZE(backup_regs_aod_gpio)];
#endif

static void sys_pm_backup_registers(void)
{
	int i;
	
	for (i = 0; i < ARRAY_SIZE(backup_regs_gpio); i++){ /* set gpio highz */
		sleep_gpio_reg_backups[i] = sys_read32(backup_regs_gpio[i]);
		sys_write32(0x1000, backup_regs_gpio[i]);
	}

#ifdef SLEEP_AOD_GPIO_REG_UNSET_HIGHZ
	if (soc_get_aod_mode() == 0) {
		for (i = 0; i < ARRAY_SIZE(backup_regs_aod_gpio); i++) { // set gpio highz
			sleep_aod_gpio_reg_backups[i] = sys_read32(backup_regs_aod_gpio[i]);
			sys_write32(0x1000, backup_regs_aod_gpio[i]);
		}
	}
#endif

	for (i = 0; i < ARRAY_SIZE(backup_regs_addr); i++) {
		sleep_reg_backups[i] = sys_read32(backup_regs_addr[i]);
	}
}

static void sys_pm_restore_registers(void)
{
	int i;
	for (i = ARRAY_SIZE(backup_regs_gpio) - 1; i >= 0; i--) {
		sys_write32(sleep_gpio_reg_backups[i], backup_regs_gpio[i]);
	}
	
#ifdef SLEEP_AOD_GPIO_REG_UNSET_HIGHZ
	if (soc_get_aod_mode() == 0) {
		for (i = ARRAY_SIZE(backup_regs_aod_gpio) - 1; i >= 0; i--) {
			sys_write32(sleep_aod_gpio_reg_backups[i], backup_regs_aod_gpio[i]);
		}
	}
#endif

	for (i = ARRAY_SIZE(backup_regs_addr) - 1; i >= 0; i--)
		sys_write32(sleep_reg_backups[i], backup_regs_addr[i]);
}


static void soc_pmu_onoff_wk_set(void)
{
	sys_write32(sys_read32(PMU_INTMASK) | (1 << 1), PMU_INTMASK); /* ONOFF SHORT WAKEUP */
	sys_s3_wksrc_set(SLEEP_WK_SRC_PMU);
	printk("PMU_INTMASK=0x%x, WAKE_PD_SVCC=0x%x\n", sys_read32(PMU_INTMASK), sys_read32(WAKE_PD_SVCC));
	sys_write32(sys_read32(WAKE_PD_SVCC), WAKE_PD_SVCC);
	printk("after PMU_INTMASK=0x%x, WAKE_PD_SVCC=0x%x\n", sys_read32(PMU_INTMASK), sys_read32(WAKE_PD_SVCC));

}

#ifdef CONFIG_WAKEUP_REMOTE_ENABLE
static void soc_pmu_remote_wk_set(void)
{
	sys_write32(sys_read32(PMU_INTMASK) | (1 << 6), PMU_INTMASK); /* Remote WAKEUP */
	sys_s3_wksrc_set(SLEEP_WK_SRC_PMU);
}
#endif


#ifdef CONFIG_WAKEUP_GPIO_ENABLE

/* 设置GPIO唤醒源 */
static void soc_gpio_wakeup_set(void)
{
	printk("gpio=%d wakeup!\n", CONFIG_WAKEUP_GPIO_PIN);

	if(CONFIG_WAKEUP_GPIO_LEVEL == 0) {
		//gpio falling edge wakeup
		sys_write32(GPIO_CTL_GPIO_INEN|GPIO_CTL_SMIT|GPIO_CTL_PULL_ENABLE| GPIO_CTL_INTC_EN | GPIO_CTL_INTC_MASK |
					GPIO_CTL_INC_TRIGGER_FALLING_EDGE|GPIO_CTL_PADDRV_LEVEL(3), GPION_CTL(CONFIG_WAKEUP_GPIO_PIN));
	} else {
		//gpio rising edge wakeup
		sys_write32(GPIO_CTL_GPIO_INEN|GPIO_CTL_SMIT|GPIO_CTL_PULL_ENABLE| GPIO_CTL_PULL_SET | GPIO_CTL_INTC_EN | GPIO_CTL_INTC_MASK |
					GPIO_CTL_INC_TRIGGER_RISING_EDGE |GPIO_CTL_PADDRV_LEVEL(3), GPION_CTL(CONFIG_WAKEUP_GPIO_PIN));
	}
	
	sys_s3_wksrc_set(SLEEP_WK_SRC_GPIO);

	printk("gpio cfg: 0x%08x\n", sys_read32(GPION_CTL(CONFIG_WAKEUP_GPIO_PIN)));
	printk("gpio idata: 0x%08x\n", sys_read32(GPION_IDAT(CONFIG_WAKEUP_GPIO_PIN)));	
}

static void soc_gpio_check(void)
{
	printk("*******gpio=%d check----\n", CONFIG_WAKEUP_GPIO_PIN);
	if(sys_read32(GPIO_REG_IRQ_PD(GPIO_REG_BASE, CONFIG_WAKEUP_GPIO_PIN)) & GPIO_BIT(CONFIG_WAKEUP_GPIO_PIN)){
		printk("*******gpio=%d wakeup----\n", CONFIG_WAKEUP_GPIO_PIN);
		printk("gpio idata: 0x%08x\n", sys_read32(GPION_IDAT(CONFIG_WAKEUP_GPIO_PIN)));
		sys_write32(GPIO_BIT(CONFIG_WAKEUP_GPIO_PIN), GPIO_REG_IRQ_PD(GPIO_REG_BASE, CONFIG_WAKEUP_GPIO_PIN));
	}
}
#endif


#ifdef CONFIG_WAKEUP_WIO_ENABLE
/* 设置WIO唤醒源 */
static void soc_wio_wakeup_set(void)
{
	printk("wio=%d wakeup!\n", CONFIG_WAKEUP_WIO_PIN);

	if(CONFIG_WAKEUP_WIO_LEVEL == 0) {
		//wio falling edge wakeup
		printk("wio falling edge wk!\n");
		sys_write32(GPIO_CTL_GPIO_INEN|GPIO_CTL_SMIT|GPIO_CTL_PULL_ENABLE| GPIO_CTL_INTC_EN | GPIO_CTL_INTC_MASK |
				GPIO_CTL_INC_TRIGGER_FALLING_EDGE|GPIO_CTL_PADDRV_LEVEL(3), WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN));
	} else {
		//wio rising edge wakeup
		printk("wio rising edge wk!\n");
		sys_write32(GPIO_CTL_GPIO_INEN|GPIO_CTL_SMIT|GPIO_CTL_PULL_ENABLE| GPIO_CTL_PULL_SET | GPIO_CTL_INTC_EN | GPIO_CTL_INTC_MASK |
				GPIO_CTL_INC_TRIGGER_RISING_EDGE |GPIO_CTL_PADDRV_LEVEL(3), WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN));
	}
	
	sys_s3_wksrc_set(SLEEP_WK_SRC_GPIO);

	printk("wio cfg: 0x%08x\n", sys_read32(WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN)));
}

static void soc_wio_check(void)
{
	printk("*******wio=%d check----\n", CONFIG_WAKEUP_WIO_PIN);
	if(sys_read32(WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN)) & WIO_CTL_INT_PD_MASK){
		printk("*******wio=%d wakeup----\n", CONFIG_WAKEUP_WIO_PIN);
		printk("wio reg: 0x%08x\n", sys_read32(WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN)));
		sys_write32(WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN), sys_read32(WIO_REG_CTL(CONFIG_WAKEUP_WIO_PIN)));
	}
}

#endif

static void soc_cmu_sleep_exit(void)
{
	
#ifdef CONFIG_WAKEUP_GPIO_ENABLE
	soc_gpio_check();
#endif

#ifdef CONFIG_WAKEUP_WIO_ENABLE
	soc_wio_check();
#endif

	sys_pm_restore_registers();
	sys_write32(0x1, CMU_GPIOCLK); /* select gpio clk RC4M */
	sys_sleep_check_wksrc();	

}

static void soc_wakeup_src_cfg(void)
{
	/* set bt wakeup src */
	if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_BT0)) != 0) {
		sys_s3_wksrc_set(SLEEP_WK_SRC_BT0); 
	}

	if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_PMU)) != 0) {
		/* set onoff wakeup src */
		soc_pmu_onoff_wk_set(); 
#ifdef CONFIG_WAKEUP_REMOTE_ENABLE
		soc_pmu_remote_wk_set();
#endif
		printk("PMU_INTMASK: 0x%08x\n", sys_read32(PMU_INTMASK));
	}
	
#ifdef CONFIG_WAKEUP_GPIO_ENABLE
	if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_GPIO)) != 0) {
		soc_gpio_wakeup_set();
	}
#endif
	
#ifdef CONFIG_WAKEUP_WIO_ENABLE
	if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_GPIO)) != 0) {
		soc_wio_wakeup_set();
	}
#endif

#if CONFIG_VBUS_GPIO_ENABLE
	if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_GPIO)) != 0) {
		sys_s3_wksrc_set(SLEEP_WK_SRC_GPIO);
	}
#endif

    if((g_wk_source_bitmap & (1 << SLEEP_WK_SRC_T1)) != 0) {
        /* set timer1 wakeup src */
        sys_s3_wksrc_set(SLEEP_WK_SRC_T1); 
    }

}


static void soc_cmu_sleep_prepare(int force_bt_pg)
{
	/* backup reg */
	sys_pm_backup_registers();  
	soc_wakeup_src_cfg();
	// close PMUADC
	sys_write32(0x0, PMUADC_CTL);
	// Disable SPLL
	sys_write32(0x0, SPLL_CTL);

	/* pwrgat peripheral */
	//sys_write32(sys_read32(PWRGATE_DIG)
	//			& ~PWRGATE_DIG_CIM_MEM_CTL_PG								/*disable cim memctl */
	//			& ~PWRGATE_DIG_CIM_PG										/*disable cim */
	//			& ~PWRGATE_DIG_DSP_MEM_CTL_PG								/*disable dsp memctl */
	//			& ~PWRGATE_DIG_DSP_PG, PWRGATE_DIG); /*disable dsp */

	if (0 == force_bt_pg) {
		/* disable BT */
		sys_write32((sys_read32(RMU_MRCR0) & ~(1 << (RESET_ID_BTHUB))) 	, RMU_MRCR0); /* disable bluetooth hub */ 
		/* pwrgat peripheral: BT_PG(BT_FORCE) */
		//sys_write32((sys_read32(PWRGATE_DIG) | (PWRGATE_DIG_BT1_FORCE) | (PWRGATE_DIG_BT0_FORCE))
		//			& ~(PWRGATE_DIG_BT1_PG) & ~(PWRGATE_DIG_BT0_PG), PWRGATE_DIG);
	} 

	/*spi0 clk switch to hosc*/
	sys_write32(0x0, CMU_SPI0CLK);
	/* select gpio clk RC32K */
	sys_write32(0x0, CMU_GPIOCLK); 

	//printk("VOUT_CTL1_S1: 0x%08x, VOUT_CTL1_S3: 0x%08x\n", sys_read32(VOUT_CTL1_S1), sys_read32(VOUT_CTL1_S3));
    printk("PWRGATE_DIG: 0x%08x\n", sys_read32(PWRGATE_DIG));

	sys_set_wksrc_before_sleep(); /* init wakeup src */

}


#ifdef CONFIG_CPU_PWRGAT
extern void __cpu_suspend();
extern void __cpu_resume();
#define 	NOR_CS_PIN          GPIO_0
#define 	DEBUG_UART_TX_PIN  	GPIO_24
#define 	DEBUG_UART_RX_PIN	GPIO_25

#define SOC_DEEP_SLEEP_BACKUP_NUM (22)
/* backup context: R0 - R13   r14(super sp)  R15(lr)  psr vbr ccr capr  chr irq_sp*/
uint32_t __act_s2_sleep_data soc_sleep_backup[SOC_DEEP_SLEEP_BACKUP_NUM];


static uint32_t __act_s2_sleep_data uart_ctl, uart_br;
/*uart pwrgat gpio backup */
static uint32_t __act_s2_sleep_data uart0_gpio_backups[2];

static void uart_suspend(void)
{
	uart_ctl = sys_read32(UART0_REG_BASE);
	uart_br = sys_read32(UART0_REG_BASE + 0x10);
	if (current_sleep->sleep_mode != SLEEP_MODE_NORMAL) {
		uart0_gpio_backups[0] = sys_read32(GPION_CTL(DEBUG_UART_TX_PIN));
		uart0_gpio_backups[1] = sys_read32(GPION_CTL(DEBUG_UART_RX_PIN));
		sys_write32(0x1000, GPION_CTL(DEBUG_UART_TX_PIN));
		sys_write32(0x1000, GPION_CTL(DEBUG_UART_RX_PIN));
	}
}

__sleepfunc static void uart_resume(void)
{
	if (current_sleep->sleep_mode != SLEEP_MODE_NORMAL){
		sys_write32(uart0_gpio_backups[0], GPION_CTL(DEBUG_UART_TX_PIN));
		sys_write32(uart0_gpio_backups[1], GPION_CTL(DEBUG_UART_RX_PIN));
	}
	/* resume uart */
	sys_write32(uart_ctl, UART0_REG_BASE);
	sys_write32(uart_br, UART0_REG_BASE + 0x10);
}



#define  SPI_CACHE_MAPPING_BACKUP_REG_NUM     16
static uint32_t __act_s2_sleep_data spi_cache_mapping_backup[SPI_CACHE_MAPPING_BACKUP_REG_NUM];
/* Save and restore the icache registers */
static uint32_t  icache_backup_regs_addr[] = {
	SPI0_CTL,
	SPI0_DELAYCHAIN,
	SPICACHE_CTL,
	MEMORYCTL,
	MEMORYCTL2,
};

static uint32_t __act_s2_sleep_data icache_backups[ARRAY_SIZE(icache_backup_regs_addr)];

static void icache_backup_registers(void)
{
	unsigned int i;

	for (i = 0; i < SPI_CACHE_MAPPING_BACKUP_REG_NUM; i++)
		spi_cache_mapping_backup[i] = sys_read32(SPI_CACHE_MAPPING_ADDR0 + 4 * i);

	for (i = 0; i < ARRAY_SIZE(icache_backup_regs_addr); i++)
		icache_backups[i] = sys_read32(icache_backup_regs_addr[i]);
}

__sleepfunc static void icache_restore_registers(void)
{
	unsigned int i;
	
	for (i = 0; i < ARRAY_SIZE(icache_backup_regs_addr); i++)
		sys_write32(icache_backups[i], icache_backup_regs_addr[i]);

	for (i = 0; i < SPI_CACHE_MAPPING_BACKUP_REG_NUM; i++)
		sys_write32(spi_cache_mapping_backup[i], SPI_CACHE_MAPPING_ADDR0 + 4 * i);

	sys_write32(1, SPICACHE_INVALIDATE);
	soc_udelay(10);
	while((sys_read32(SPICACHE_INVALIDATE) & 0x1) == 1);

	//sys_write32(sys_read32(SPI0_CTL)&(~(0x3<4)), SPI0_CTL);
	//soc_udelay(10);
	//sys_write32(sys_read32(SPI0_CTL)|(0x3<4), SPI0_CTL);

}

#if 1


/*norcs pwrgat gpio backup */
static uint32_t __act_s2_sleep_data nor_cs_gpio_backups;

__sleepfunc static void pwrgat_gpio_nor_backup_registers(void)
{
	nor_cs_gpio_backups = sys_read32(GPION_CTL(NOR_CS_PIN));
	sys_write32(1 << (NOR_CS_PIN % 32), GPION_BSR(NOR_CS_PIN));
	sys_write32(0x1040, GPION_CTL(NOR_CS_PIN));
	sys_write32(1 << (NOR_CS_PIN % 32), GPION_BSR(NOR_CS_PIN));
}


__sleepfunc static void pwrgat_gpio_nor_restore_registers(void)
{
		sys_write32(nor_cs_gpio_backups, GPION_CTL(NOR_CS_PIN));
}
#endif

#define  NVIC_IPR_REG_NUM     16
static uint32_t __act_s2_sleep_data  nvic_ipr_backup[NVIC_IPR_REG_NUM], tspend_ipr;
#define VIC_TSPR 0xE000EC10

static void nvic_backup_registers(void)
{
	unsigned int i;
	for (i = 0; i < NVIC_IPR_REG_NUM; i++)
		nvic_ipr_backup[i] = sys_read32(VIC_IPR0 + 4 * i);
	tspend_ipr = sys_read32(VIC_TSPR);
}

__sleepfunc static void nvic_restore_registers(void)
{
	unsigned int i;
	for (i = 0; i < NVIC_IPR_REG_NUM; i++)
		sys_write32(nvic_ipr_backup[i], VIC_IPR0 + 4 * i);
	sys_write32(tspend_ipr, VIC_TSPR);
}


/* dma backup */
#define  DMA_NUM                              20
#define  REG_NUM_PER_DMA                      6
#define  DMAX_REG_NUM                         (DMA_NUM * REG_NUM_PER_DMA)

static uint32_t __act_s2_sleep_data dmax_backup[DMAX_REG_NUM];
static uint32_t __act_s2_sleep_data dmaie_backup[2];
static uint32_t __act_s2_sleep_data dma_line_backup[10];

static void dma_backup_registers(void)
{
	unsigned int i, j;


	dmaie_backup[0] = sys_read32(DMA_REG_BASE + 0x4);
	dmaie_backup[1] = sys_read32(DMA_REG_BASE + 0xc);


	for (i = 0; i < 10; i++) {
		/* DMA LINE */
		dma_line_backup[i] = sys_read32(DMA_REG_BASE + 0x1c00 + 4 * i);
	}


	for (i = 0; i < DMA_NUM; i++) {
		for (j = 0; j < REG_NUM_PER_DMA; j++) {
			/* DMAxCTL~DMAxBC */
			dmax_backup[i*REG_NUM_PER_DMA + j] = sys_read32(DMA_REG_BASE + 0x100*(i+1) + 4*j);
		}
	}
}

__sleepfunc static void dma_restore_registers(void)
{
	unsigned int i, j;

	for (i = 0; i < DMA_NUM; i++) {
		for (j = 0; j < REG_NUM_PER_DMA; j++) {
			/* DMAxCTL~DMAxBC */
			if(j != 1)  // DMA_START
				sys_write32(dmax_backup[i*REG_NUM_PER_DMA + j], DMA_REG_BASE + 0x100*(i+1) + 4*j);
		}
	}

	for (i = 0; i < DMA_NUM; i++) //DMA_START last recovery
		sys_write32(dmax_backup[i*REG_NUM_PER_DMA + 1], DMA_REG_BASE + 0x100*(i+1) + 4);


	for (i = 0; i < 10; i++) //LINE  recovery
		sys_write32(dma_line_backup[i], DMA_REG_BASE + 0x1c00 + 4 * i);

	sys_write32(dmaie_backup[0] , DMA_REG_BASE + 0x4);
	sys_write32(dmaie_backup[1] , DMA_REG_BASE + 0xc);

}

static void soc_cpu_poweroff_bak(void)
{
	uart_suspend();
	icache_backup_registers();
	nvic_backup_registers();
	dma_backup_registers();
}

__sleepfunc static void soc_cpu_poweroff_recovery(void)
{
	uart_resume();
	icache_restore_registers();
	nvic_restore_registers();
	dma_restore_registers();
}
#endif

__sleepfunc static void __cpu_enter_sleep(void)
{
	uint32_t devclk[3];
	uint32_t wd_ctl, ctl_s1m, sys_clk, memctl2;
	//uint32_t val;
	//volatile int loop = 1;
	//jtag_enable();
	/*spi0  cache disable*/
	//sys_clear_bit(SPICACHE_CTL, 0);
	//sys_write32(0x10, JTAG_CTL);

	devclk[0] = sys_read32(CMU_DEVCLKEN0);
	devclk[1] = sys_read32(CMU_DEVCLKEN1);
	devclk[2] = sys_read32(CMU_DEVCLKEN2);

	sys_write32((1 << CLOCK_ID_BTHUB_CK32K768) |
				(1 << CLOCK_ID_BTHUB_RC4M) |
				(1 << CLOCK_ID_BTHUB_HOSC) |
				(1 << CLOCK_ID_BTHUB_RC32K)|
				(1 << CLOCK_ID_BTHUB_SPLLM), CMU_DEVCLKEN0);
	
	sys_write32((1 << (CLOCK_ID_TIMER0 - 32)) |
				(1 << (CLOCK_ID_TIMER1 - 32)) |
				(1 << (CLOCK_ID_TIMER2 - 32)) |
				(1 << (CLOCK_ID_TIMER3 - 32)), CMU_DEVCLKEN1);

#if CONFIG_VBUS_GPIO_ENABLE
	sys_write32(sys_read32(CMU_DEVCLKEN1) | (1 << (CLOCK_ID_GPIO - 32)), CMU_DEVCLKEN1);
#endif

	sys_write32(0x0, CMU_DEVCLKEN2);

	sys_clk = sys_read32(CMU_SYSCLK);
	/*cpu clk select rc4M*/
	sys_write32(0x0, CMU_SYSCLK);
	wd_ctl = sys_read32(WD_CTL);
	if(sys_test_bit(WD_CTL, 4)) {
		/*if wdt enable, feed wdt*/
		sys_set_bit(WD_CTL, 0);
	}
	sleep_stage(3);
	ctl_s1m = sys_read32(VOUT_CTL1_S1M);
	memctl2 = sys_read32(MEMORYCTL2);
	sys_write32(0x0a403222, MEMORYCTL2); // VDD<=0.95v
	sys_write32((ctl_s1m & ~(0xff)) | 0x88, VOUT_CTL1_S1M); // 0.95
	//val = sys_read32(VOUT_CTL1_S1);	
	//sys_write32((val & ~(0xfF)) | 0x88, VOUT_CTL1_S1); //0.95
	soc_udelay(30);/*delay for vdd&cpuclk&spi0 clk switch ok*/

#ifdef CONFIG_CPU_PWRGAT
	sys_write32((uint32_t)__cpu_resume, RTC_REMAIN4);
	sys_write32(0xb5, RTC_REMAIN5);
	//while(loop);
	__cpu_suspend();
#else
	__asm__ volatile ("DOZE"); //enter S3
#endif
	sys_write32(wd_ctl, WD_CTL);
	sys_write32(ctl_s1m, VOUT_CTL1_S1M);
	soc_udelay(30);/*delay for vdd*/
	sys_write32(memctl2, MEMORYCTL2);
	sys_write32(devclk[0], CMU_DEVCLKEN0);
	sys_write32(devclk[1], CMU_DEVCLKEN1);
	sys_write32(devclk[2], CMU_DEVCLKEN2);

	if(sys_test_bit(WD_CTL, 4)) {
		/*if wdt enable, feed wdt*/
		sys_set_bit(WD_CTL, 0);
	}
	sleep_stage(4);
	g_sleep_t2cnt = sys_read32(T2_CNT);/*T2 counter before clock sync*/
	sys_write32(sys_clk, CMU_SYSCLK); //recovery

}

__sleepfunc static void cpu_enter_sleep(void)
{
	uint32_t corepll_backup, sysclk_bak;
	unsigned int i;
	uint32_t bk_clksrc0, bk_clksrc1;
	//volatile int loop=1;
	sleep_stage(0);
#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY
	suspend_check();
#endif

#ifdef CONFIG_CPU_PWRGAT
	soc_cpu_poweroff_bak();
#endif
	bk_clksrc0 = sys_read32(CMU_MEMCLKSRC0);
	bk_clksrc1 = sys_read32(CMU_MEMCLKSRC1);
	sys_write32((bk_clksrc0 & ~(7 << 25)) | (0 << 25), CMU_MEMCLKSRC0); /*shareRAM select  RC4M */

	sysclk_bak =  sys_read32(CMU_SYSCLK);
	/*first switch cpu clk source (hosc)*/
	sys_write32((sysclk_bak&(~0x7)) | 0x1, CMU_SYSCLK);
	/*cpu clk select HOSC*/
	sys_write32(0x1, CMU_SYSCLK);

	sleep_stage(1);
	/*nor enter deep power down */
	sys_spinor_power_ctrl(1);

#ifdef CONFIG_CPU_PWRGAT
	pwrgat_gpio_nor_backup_registers();
#endif
	//while(loop);
	soc_udelay(1);
	corepll_backup = sys_read32(COREPLL_CTL);
	/* disable COREPLL */
	sys_write32(sys_read32(COREPLL_CTL) & ~(1 << 7), COREPLL_CTL);
	sys_write32(0, COREPLL_CTL);

	/*disable avdd, corepll use must enable*/
	sys_clear_bit(AVDDLDO_CTL, 0);

	sleep_stage(2);
	__cpu_enter_sleep();
	sleep_stage(5);	

	/* hosc+rc4m */
	//sys_write32(0x3, CMU_S1CLKCTL);

	sleep_stage(6);
	/*enable avdd, for pll*/
	sys_set_bit(AVDDLDO_CTL, 0);

	for(i = 0; i < 300; i++){
		if(sys_read32(HOSC_CTL) & HOSC_CTL_READY_MASK)
			break;
		soc_udelay(5);
	}
	sleep_stage(7);
	sys_write32(corepll_backup, COREPLL_CTL);
	/*spi0 clk switch to hosc*/
	sys_write32(0x0, CMU_SPI0CLK);
	for(i = 0; i < 300; i++){
		if(sys_read32(COREPLL_CTL) & (1<<8))
			break;
		soc_udelay(5);
	}
	check_cnt = i;
	sleep_stage(8);
#ifdef CONFIG_CPU_PWRGAT
	pwrgat_gpio_nor_restore_registers();
#endif	
	sys_spinor_power_ctrl(0);
	sleep_stage(9);
	/*first switch clk ahb div*/
	sys_write32((sys_read32(CMU_SYSCLK)&0x7) | (sysclk_bak & (~0x7)) , CMU_SYSCLK);
	soc_udelay(1);
	sys_write32(sysclk_bak, CMU_SYSCLK);
	sleep_stage(10);

	/* restore memory clock sources */
	sys_write32(bk_clksrc0, CMU_MEMCLKSRC0);
	sys_write32(bk_clksrc1, CMU_MEMCLKSRC1);

#ifdef CONFIG_CPU_PWRGAT
	soc_cpu_poweroff_recovery();		
	sleep_stage(11);
#endif

#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY
	resume_check();
#endif

}
#if 1

#ifdef CONFIG_SLEEP_PRINTK_DEBUG
#define soc_enter_sleep_switch_uart(x)		NULL
#else
#ifdef CONFIG_SLEEP_UART_SILENT
#define soc_enter_sleep_switch_uart(x)		NULL
#else
static const struct acts_pin_config bt_pin_cfg_uart[] = {
	{24, ((0x19 | GPIO_CTL_PADDRV_LEVEL(1)) & (~GPIO_CTL_PULL_MASK)) | GPIO_CTL_PULLUP},
	{25, ((0x19 | GPIO_CTL_PADDRV_LEVEL(1)) & (~GPIO_CTL_PULL_MASK)) | GPIO_CTL_PULLUP},
};

static const struct acts_pin_config cpu_pin_cfg_uart[] = {
	{24, ((0x3 | GPIO_CTL_PADDRV_LEVEL(1)) & (~GPIO_CTL_PULL_MASK)) | GPIO_CTL_PULLUP},
	{25, ((0x3 | GPIO_CTL_PADDRV_LEVEL(1)) & (~GPIO_CTL_PULL_MASK)) | GPIO_CTL_PULLUP},
};

static void soc_enter_sleep_switch_uart(bool bt_uart)
{
	if(current_sleep->sleep_mode) {
		return;
	}

	if (bt_uart) {
		acts_pinmux_setup_pins(bt_pin_cfg_uart, ARRAY_SIZE(bt_pin_cfg_uart));
	} else {
		acts_pinmux_setup_pins(cpu_pin_cfg_uart, ARRAY_SIZE(cpu_pin_cfg_uart));
	}
}
#endif /* CONFIG_SLEEP_UART_SILENT */
#endif /* CONFIG_SLEEP_TIMER_DEBUG */
#endif



void dump_reg(const char *promt)
{
	//int i;
	printk("%s sleep_mode=%d, check_cnt=%d \n", promt, current_sleep->sleep_mode, check_cnt);

#if 0
	printk("CMU_MEMCLKEN0=0x%x\n", sys_read32(CMU_MEMCLKEN0));
	printk("CMU_MEMCLKEN1=0x%x\n", sys_read32(CMU_MEMCLKEN1));
	printk("HOSC_CTL=0x%x\n", sys_read32(HOSC_CTL));
	printk("COREPLL_CTL=0x%x\n", sys_read32(COREPLL_CTL));
	
	printk("CMU_MEMCLKSRC0=0x%x\n", sys_read32(CMU_MEMCLKSRC0));
	printk("CMU_MEMCLKSRC1=0x%x\n", sys_read32(CMU_MEMCLKSRC1));

	printk("VIC_ISPR0=0x%x\n", sys_read32(VIC_ISPR0));
	printk("VIC_ISPR1=0x%x\n", sys_read32(VIC_ISPR1));
	printk("VIC_ISER0=0x%x\n", sys_read32(VIC_ISER0));
	printk("VIC_ISER1=0x%x\n", sys_read32(VIC_ISER1));
	printk("VIC_IWER0-1=0x%x,0x%x\n", sys_read32(VIC_IWER0), sys_read32(VIC_IWER1));
	printk("VIC_IABR0-1=0x%x,0x%x\n", sys_read32(VIC_IABR0), sys_read32(VIC_IABR1));

	printk("VIC_IPR0=0x%x\n", sys_read32(VIC_IPR0));
	printk("VIC_IPR1=0x%x\n", sys_read32(VIC_IPR1));
	//printk("VIC_TSPR=0x%x\n", sys_read32(VIC_TSPR));
	printk("RTC_REMAIN5=0x%x\n", sys_read32(RTC_REMAIN5));
	printk("RTC_REMAIN4=0x%x\n", sys_read32(RTC_REMAIN4));
	printk("RTC_REMAIN0=0x%x\n", sys_read32(RTC_REMAIN0));


	for (i = 0; i < 96 ; i++) {
		printk("gpio%d=0x%x\n", i, sys_read32(GPION_CTL(i)));
	}

	printk("WIO0_CTL=0x%x\n", sys_read32(WIO0_CTL));
	printk("WIO1_CTL=0x%x\n", sys_read32(WIO1_CTL));
	printk("WIO2_CTL=0x%x\n", sys_read32(WIO2_CTL));
	printk("WIO3_CTL=0x%x\n", sys_read32(WIO3_CTL));
	printk("WIO4_CTL=0x%x\n", sys_read32(WIO4_CTL));	
	
	printk("RMU_MRCR0=0x%x\n", sys_read32(RMU_MRCR0));
	printk("RMU_MRCR1=0x%x\n", sys_read32(RMU_MRCR1));
	printk("RMU_MRCR2=0x%x\n", sys_read32(RMU_MRCR2));
	
	printk("CMU_DEVCLKEN0=0x%x\n", sys_read32(CMU_DEVCLKEN0));
	printk("CMU_DEVCLKEN1=0x%x\n", sys_read32(CMU_DEVCLKEN1));
	printk("CMU_DEVCLKEN2=0x%x\n", sys_read32(CMU_DEVCLKEN2));
	
	printk("PMU_DET=0x%x\n", sys_read32(PMU_DET));
	printk("NVIC_ISPR0=0x%x\n", sys_read32(VIC_ISPR0));
	printk("NVIC_ISPR1=0x%x\n", sys_read32(VIC_ISPR1));
	
	printk("CMU_MEMCLKEN0=0x%x\n", sys_read32(CMU_MEMCLKEN0));
	printk("CMU_MEMCLKEN1=0x%x\n", sys_read32(CMU_MEMCLKEN1));
	printk("CMU_MEMCLKEN2=0x%x\n", sys_read32(CMU_MEMCLKEN2));
	printk("CMU_MEMCLKEN3=0x%x\n", sys_read32(CMU_MEMCLKEN3));
	
	printk("CMU_MEMCLKSRC0=0x%x\n", sys_read32(CMU_MEMCLKSRC0));
	printk("CMU_MEMCLKSRC1=0x%x\n", sys_read32(CMU_MEMCLKSRC1));


	printk("PWRGATE_DIG=0x%x\n", sys_read32(PWRGATE_DIG));
	printk("VOUT_CTL1_S3=0x%x\n", sys_read32(VOUT_CTL1_S3));
#endif	
}

unsigned int soc_sleep_cycle(void)
{
	return current_sleep->g_sleep_cycle;
}

 __sleepfunc int64_t soc_sys_uptime_get(void)
{
	if(g_sleep_st){
		unsigned int ms;
		while(g_sleep_t2cnt == sys_read32(T2_CNT)); // wait for clock sync
		ms =  rc32k_cyc_to_ms(sys_read32(T2_CNT)-g_sleep_st);
		return (g_sleep_update_time+g_sleep_ms) + ms;
	}else{
		return (k_uptime_get()+g_sleep_ms);
	}
}

 
static void soc_timer_sleep_prepare(void)
{
	g_sleep_update_time = k_uptime_get();
	acts_clock_peripheral_disable(CLOCK_ID_TIMER2); // for switch clk source
	if (soc_dvfs_opt() < 2)
		clk_set_rate(CLOCK_ID_TIMER2, 0x2); /* select CK32768 before enter S3 */
	else
		clk_set_rate(CLOCK_ID_TIMER2, 0x4); /* select RC32K before enter S3 */
	g_sleep_st = sys_read32(T2_CNT);
	acts_clock_peripheral_enable(CLOCK_ID_TIMER2);
}

static void soc_timer_exit_sleep(void)
{
	unsigned int end;
	acts_clock_peripheral_disable(CLOCK_ID_TIMER2); // for switch clk source
	end =  sys_read32(T2_CNT);
	/* select hosc for k_cycle_get */
	clk_set_rate(CLOCK_ID_TIMER2, 0);
	acts_clock_peripheral_enable(CLOCK_ID_TIMER2);
	end = end - g_sleep_st;
	if (soc_dvfs_opt() < 2)
		current_sleep->g_sleep_cycle += (CONFIG_HOSC_CLK_MHZ * 1000 * 1000 / 32768)*end;
	else
		current_sleep->g_sleep_cycle += soc_rc32K_mutiple_hosc()*end;
	g_sleep_ms += rc32k_cyc_to_ms(end);
	g_sleep_st = 0;
}

static uint8_t g_lcd_aod_mode;
void soc_set_aod_mode(int is_aod)
{
	g_lcd_aod_mode = is_aod ? 1 : 0;
	if (is_aod) {
		sys_s3_wksrc_set(SLEEP_WK_SRC_RTC);
	} else {
		sys_s3_wksrc_clr(SLEEP_WK_SRC_RTC);
	}
}
int soc_get_aod_mode(void)
{
	return g_lcd_aod_mode;
}

void soc_set_sleep_mode(uint8_t mode)
{
	if(mode > SLEEP_MODE_LOWPOWER)
		mode = SLEEP_MODE_LOWPOWER;
	current_sleep->sleep_mode = mode;
	printk("sleep mode=%d\n", current_sleep->sleep_mode);
}

int soc_in_sleep_mode(void)
{
	return (g_sleep_st > 0);
}

void soc_enter_deep_sleep(void)
{
	dump_reg("before deep:");

	soc_pmu_check_onoff_reset_func();
	soc_cmu_sleep_prepare(!current_sleep->sleep_mode);
	soc_timer_sleep_prepare();
	soc_enter_sleep_switch_uart(true);
	cpu_enter_sleep();/* wfi,enter to sleep */
	soc_enter_sleep_switch_uart(false);
	sleep_stage(12);
	soc_timer_exit_sleep();
	sleep_stage(13);
	//sys_write32(0x00, JTAG_CTL);
	soc_cmu_sleep_exit();
	sleep_stage(14);
#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY
	wakeup_check_dump();
#endif
	dump_reg("after:");

}


void soc_enter_light_sleep(void)
{

}

static int soc_sleep_init(void)
{

#ifdef CONFIG_SLEEP_STAGE_DEBUG
	uint32_t val;
	soc_pstore_get(SOC_PSTORE_TAG_SLEEP_DBG_STAGE, &val);
	printk("SLEEP_DBG_STAGE=0x%x, RTC_REMAIN0=0x%x\n", val, sys_read32(RTC_REMAIN0));
#endif
	g_lcd_aod_mode = 0;
	current_sleep->g_sleep_cycle = 0;
	current_sleep->sleep_mode = 0;
	g_sleep_ms = 0;
	g_sleep_st = 0;
	g_sleep_wksrc_en = 0;
	g_cyc2ms_mul = (1000<<16) / soc_rc32K_freq();
	g_wk_source_bitmap =  (1 << SLEEP_WK_SRC_PMU) | (1 << SLEEP_WK_SRC_BT0) | (1 << SLEEP_WK_SRC_T1); // CONFIG_WAKEUP_SRC_BITMAP;
#if CONFIG_VBUS_GPIO_ENABLE
	g_wk_source_bitmap |= (1 << SLEEP_WK_SRC_GPIO);
#endif
	printk("wk src bitmap: 0x%x\n", g_wk_source_bitmap);
#ifdef CONFIG_SLEEP_MEMORY_CHECK_INTEGRITY
		current_sleep->check_start_addr = 0x10000000; //0x21024000; //0x21000400;
		current_sleep->check_len = 0x20000; //0x4000;   //
#endif

	return 0;
}

SYS_INIT(soc_sleep_init, PRE_KERNEL_1, 80);
