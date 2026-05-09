/*
 * Copyright (c) 2020 Lexmark International, Inc.
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <kernel_internal.h>
#include <zephyr/kernel_structs.h>
#include <ksched.h>
#include <zephyr/sw_isr_table.h>
#include <zephyr/irq.h>

struct _isr_stat_table {
	uint32_t irq_cnt;
	uint32_t max_irq_cycles;
	uint32_t irq_total_us;
	uint32_t etner_irq_cycles;
};

static struct _isr_stat_table _isr_table_soc[CONFIG_NUM_IRQS];
//static uint32_t ts_irq_enter;


//#define CONFIG_IRQ_CPU_LOAD_DEBUG

#ifdef CONFIG_IRQ_CPU_LOAD_DEBUG

extern void idle(void *unused1, void *unused2, void *unused3);

static uint32_t cpuload_isr_total_cycles;
static uint32_t cpuload_isr_in_idle_cycles;
static uint32_t irq_pre_total_us[IRQ_TABLE_SIZE];
static uint32_t irq_pre_total_cnt[IRQ_TABLE_SIZE];


void cpuload_irq_manager_curr_state(void)
{
	int i;
	unsigned int key;
	struct _isr_table_entry *ite;
	struct _isr_stat_table *its;
	key = irq_lock();
	printk("\n(%u)total isr %d us, in idle %d us\n", k_uptime_get_32(),
			 k_cyc_to_us_ceil32(cpuload_isr_total_cycles), k_cyc_to_us_ceil32(cpuload_isr_in_idle_cycles));

	printk("current irqs cpuload state:\n");
	for (i=0; i<IRQ_TABLE_SIZE; i++) {
		ite = &_sw_isr_table[i];
		its = &_isr_table_soc[i];
		if(ite->isr != z_irq_spurious) {
			printk("irq@%d runtime %dus, cnt=%d\n", i, (its->irq_total_us-irq_pre_total_us[i]), (its->irq_cnt-irq_pre_total_cnt[i]));
		}
	}
	irq_unlock(key);
}
#endif
void dump_irqstat(void)
{
	struct _isr_table_entry *ite;
	struct _isr_stat_table *its;
	int i;
	printk("IRQ statistics:\n");
	printk("irq  prio    count        max_time (us)        total (us) isr\n");
	for (i = 0; i < IRQ_TABLE_SIZE; i++) {
		ite = &_sw_isr_table[i];
		if(ite->isr != z_irq_spurious) {
			its = &_isr_table_soc[i];
		    if(irq_is_enabled(i)){
                printk("%2d(*) %2d   %10d", i, NVIC_GetPriority(i), its->irq_cnt);
		    }else{
                printk("%2d    %2d   %10d", i, NVIC_GetPriority(i), its->irq_cnt);
		    }
			printk("    %10d    %10d   %p\n",    k_cyc_to_us_ceil32(its->max_irq_cycles), its->irq_total_us, ite->isr);
		}
	}
	#ifdef CONFIG_IRQ_CPU_LOAD_DEBUG
	cpuload_irq_manager_curr_state();
	#endif
}
void clear_irqstat(void)
{
	unsigned int key;
	struct _isr_stat_table *its;
    int i;
	key = irq_lock();	
	/* clear irq statistics */
	for (i = 0; i < IRQ_TABLE_SIZE; i++) {
		its = &_isr_table_soc[i];
		its->irq_cnt = 0;
		its->max_irq_cycles = 0;
		its->irq_total_us = 0;

	}
	irq_unlock(key);
}

void sys_isr_enter_soc(int irqnum)
{
	struct _isr_stat_table *ise = &_isr_table_soc[irqnum];
	ise->etner_irq_cycles = k_cycle_get_32();
}

void sys_isr_exit_soc(int irqnum)
{
	uint32_t irq_cycles, stop_cycle, us;
#ifdef CONFIG_IRQ_CPU_LOAD_DEBUG
	struct _isr_table_entry *ite;
	static uint32_t pre_time, curr_time;
	uint32_t i, print_flag = 0;
#endif
	struct _isr_stat_table *ise = &_isr_table_soc[irqnum];
	ise->irq_cnt++;
	stop_cycle = k_cycle_get_32();
	irq_cycles = (stop_cycle-ise->etner_irq_cycles);
	us =  k_cyc_to_us_ceil32(irq_cycles);
	ise->irq_total_us += us;
	if (irq_cycles > ise->max_irq_cycles)
		ise->max_irq_cycles = irq_cycles;

#ifdef CONFIG_IRQ_LATENCY_STAT
	if(us >= CONFIG_IRQ_LATENCY_STAT_TIME_US){
		printk("irq@%d run %dus not meet latency, irq cnt=%d\n", irqnum, us, ise->irq_cnt);
	}
#endif

#ifdef CONFIG_IRQ_CPU_LOAD_DEBUG
	cpuload_isr_total_cycles += irq_cycles;
	if (_current->entry.pEntry == idle) {
		cpuload_isr_in_idle_cycles += irq_cycles;
	}
	curr_time = k_uptime_get_32();
	if ((curr_time - pre_time) > 1000) {
		pre_time = curr_time;
		for (i=0; i<IRQ_TABLE_SIZE; i++) {
			ite = &_sw_isr_table[i];
			ise = &_isr_table_soc[i];
			if(ite->isr != z_irq_spurious) {
				us = ise->irq_total_us - irq_pre_total_us[i];
				if (us > 200000) {
					printk("current irq@%d overtime run %dus, irqcnt=%d\n", i, us, (ise->irq_cnt-irq_pre_total_cnt[i]));
					print_flag = 1;
				} 
				irq_pre_total_us[i] = ise->irq_total_us;
				irq_pre_total_cnt[i] = ise->irq_cnt;
			}
		}
		/* irq total cpu > 30% (300ms)  print log */
		us = k_cyc_to_us_ceil32(cpuload_isr_total_cycles);
		if ((us > 300000) || print_flag) {
			printk("(%u)total isr %d us, in idle %d us\n", curr_time, us, k_cyc_to_us_ceil32(cpuload_isr_in_idle_cycles));
		}
		cpuload_isr_total_cycles = 0;
		cpuload_isr_in_idle_cycles = 0;
	}
#endif

}
