/*
 * Copyright (c) 2020 Lexmark International, Inc.
 * Copyright (c) 2022 Qualcomm Innovation Center, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <tracing_user.h>
#include <kernel_internal.h>
#include <zephyr/kernel_structs.h>
#include <ksched.h>

#define RUNNING_CYCLES(end, start)	((uint32_t)((long)(end) - (long)(start)))

struct _isr_table_entry_user {
	uint32_t irq_cnt;
	uint32_t max_irq_cycles;
	uint32_t irq_total_us;
};

static struct _isr_table_entry_user _sw_isr_table_usr[CONFIG_NUM_IRQS];
static u32_t ts_irq_enter, irq_cycles;
static u32_t stop_cycle;
static struct _isr_table_entry_user *ite;
static u32_t irqnum;

void sys_trace_isr_enter_user(int nested_interrupts)
{
	irqnum = __get_IPSR() - 16;

	ts_irq_enter = k_cycle_get_32();

	ite = &_sw_isr_table_usr[irqnum];
}

void sys_trace_isr_exit_user(int nested_interrupts)
{
	ite->irq_cnt++;
	stop_cycle = k_cycle_get_32();
	irq_cycles = RUNNING_CYCLES(stop_cycle, ts_irq_enter);
	ite->irq_total_us += k_cyc_to_ns_floor64(irq_cycles) / 1000;
	if (irq_cycles > ite->max_irq_cycles)
		ite->max_irq_cycles = irq_cycles;

#ifdef CONFIG_TRACING_IRQ_PROFILER_MAX_LATENCY
	if(irq_cycles >= CONFIG_TRACING_IRQ_PROFILE_MAX_LATENCY_CYCLES){
		printk("irq@%d run %dus not meet latency\n", irqnum, (u32_t)(k_cyc_to_ns_floor64(irq_cycles) / 1000));
	}
#endif
}