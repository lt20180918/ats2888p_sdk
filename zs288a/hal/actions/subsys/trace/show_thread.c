/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file peripheral clock interface for Actions SoC
 */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <errno.h>
#include <zephyr/kernel.h>
#include <kernel_internal.h>
#include <zephyr/kernel_structs.h>
#include <zephyr/linker/linker-defs.h>
#include <printk_dma.h>


#define  th_name(th)   (k_thread_name_get(th)!= NULL?k_thread_name_get(th):"NA")

/*arch/thread.c*/
extern bool arch_check_exception_in_irq( const _esf_t *esf);
extern unsigned int arch_get_irqnum_sp(unsigned int *irq_num, 	const _esf_t *esf, unsigned int *pc, unsigned int *lr);
extern unsigned int arch_get_thread_sp(const struct k_thread *th, int in_irq, const _esf_t *esf, unsigned int *pc, unsigned int *lr);
extern bool arch_check_pcaddr_vaild(unsigned int pc);
extern char *arch_get_toolchain_path(void);



static void show_dump_mem(const char *msg, uint32_t mem_addr, uint32_t len)
{
	int i;
	uint32_t *ptr = (uint32_t *)mem_addr;
	printk("%s=0x%08x end=0x%08x\n", msg, mem_addr, mem_addr + len);
	printk("%08x: ", mem_addr);
	for(i = 0; i < len/4; i++)
	{
		printk("%08x ", ptr[i]);
		if((i % 8 == 7) && (i+1 !=len/4)){
			printk("\n");
			printk("%08x: ",(uint32_t)(&ptr[i+1]));
		}
	}
	printk("\n\n");
}

static uint32_t show_check_sp_end_addr(uint32_t sp_cur, uint32_t *sp_st)
{
	struct k_thread *thread_list;

	thread_list  = ((struct k_thread *)(_kernel.threads));
	while (thread_list != NULL) {
        if(sp_cur >= thread_list->stack_info.start && sp_cur <= (thread_list->stack_info.start + thread_list->stack_info.size)){
            break;
        }
		thread_list = (struct k_thread *)(thread_list->next_thread);
	}

    if(!thread_list){
		 *sp_st = (uint32_t) z_interrupt_stacks[0];
        return (uint32_t) z_interrupt_stacks[0] + CONFIG_ISR_STACK_SIZE;
    }else{
		*sp_st = (uint32_t)thread_list->stack_info.start;
        return thread_list->stack_info.start + thread_list->stack_info.size;
    }
}
/*
addr  currut pc
sp  current sp
*/
static void show_backtrace_print_elx(uint32_t addr1, uint32_t addr2, uint32_t sp)
{
	uint32_t where = sp;
	uint32_t pc , st_sp;
    uint32_t stk_end = show_check_sp_end_addr(sp, &st_sp);
	if(sp > stk_end){
		printk("stack overflow SP<%08x> from [END <%08x>]\n", sp, stk_end);
		return;
	}
	printk("Call Trace:\n");
	printk("%s", arch_get_toolchain_path());
	if(addr1)
   		printk("%08x ", addr1);
	if(addr2)
   		printk("%08x ", addr2);

	while (where < stk_end) {
		pc = *(uint32_t*)where;
		if( (pc > (uint32_t)&__rom_region_start) && (pc < (uint32_t)&__rom_region_end) ){
			if(arch_check_pcaddr_vaild(pc))
				printk("%08x ", pc);
		}
		where += 4;
	}
	printk("\n\n");
	printk("cur sp=0x%x, dump all stack data:\n", sp);
	show_dump_mem("sp=", st_sp, stk_end - st_sp);
}



static uint8_t th_get_cpu_load(const struct k_thread *ph, unsigned int *exec_cycles)
{
#ifdef CONFIG_SCHED_THREAD_USAGE
	int ret = 0;
	k_thread_runtime_stats_t rt_stats_thread;
	k_thread_runtime_stats_t rt_stats_all;
	if(ph == NULL)
		return 0;
	ret = 0;
	if (k_thread_runtime_stats_get((struct k_thread *)ph, &rt_stats_thread) != 0) {
		ret++;
	}
	if (k_thread_runtime_stats_all_get(&rt_stats_all) != 0) {
		ret++;
	}
	if (ret == 0) {
		*exec_cycles = rt_stats_thread.execution_cycles;
		return (rt_stats_thread.execution_cycles * 100U) / rt_stats_all.execution_cycles;
	}else{
		return 111;//error
	}
#else
	return 222;
#endif
}

static void th_get_stack_info(const struct k_thread *ph, unsigned int *stack_sz,  unsigned int *used_per)
{
#if defined(CONFIG_THREAD_STACK_INFO)
	uint8_t *buf;
	size_t size, unused, i;
	int ret;
	if(ph == NULL){// IRQ
		buf =   K_KERNEL_STACK_BUFFER(z_interrupt_stacks[0]);
		size =  K_KERNEL_STACK_SIZEOF(z_interrupt_stacks[0]);;
		unused = 0;
		for (i = 0; i < size; i++) {
			if (buf[i] == 0xAAU) {
				unused++;
			} else {
				break;
			}
		}
	}else{
		size = ph->stack_info.size;
		ret = k_thread_stack_space_get(ph, &unused);
		if (ret) {
			return;
		}
	}
	*stack_sz = size;
	*used_per = ((size - unused) * 100U) / size;
#endif
}

static void show_print_thread_info(struct k_thread *th)
{
	unsigned int stack_sz = 0, stack_used_per = 0, stack_used;
	char state_str[32];
	unsigned int cpu_load_per, cpu_cycle = 0;
	th_get_stack_info(th, &stack_sz, &stack_used_per);
	cpu_load_per =  th_get_cpu_load(th, &cpu_cycle);
	stack_used = stack_sz*stack_used_per/100;
	if(th != NULL){
		printk("%s %p %s state: %s, pri=%d stack size %zu usage %zu (%u %%) cycle=%d cpuload=%u %% \n", ((th == k_current_get()) ? "*" : " "),
			th, th_name(th), k_thread_state_str(th, state_str, 32),k_thread_priority_get(th), stack_sz, stack_used, stack_used_per, cpu_cycle, cpu_load_per);
	}else{
		printk("irq info : stack size %zu usage %zu (%u %%)\n", stack_sz, stack_used, stack_used_per);
	}
}

static void show_other_thread_stack(const struct k_thread *thread)
{
	uint32_t user_sp, user_pc = 0,  user_lr = 0;
	user_sp = arch_get_thread_sp(thread, 0, NULL, &user_pc, &user_lr);	
	show_print_thread_info((struct k_thread *)thread);
	show_backtrace_print_elx(user_pc, user_lr, user_sp);
}

static void show_irq_stack(const _esf_t *esf)
{
	uint32_t irq_sp, irq_pc = 0, irq_lr = 0, irq_num = 0;
	unsigned int stack_sz = 0, stack_used_per = 0, stack_used;
	irq_sp = arch_get_irqnum_sp(&irq_num, esf, &irq_pc, &irq_lr);
	if(irq_sp == 0)
		return;
	th_get_stack_info(NULL, &stack_sz, &stack_used_per);
	stack_used = stack_sz*stack_used_per/100;
	printk("dump stack in irq=%d\n", irq_num);
	printk("show irq stack, stack size %zu usage %zu (%u %%) :\n", stack_sz, stack_used, stack_used_per);
	show_backtrace_print_elx(irq_pc, irq_lr, irq_sp);
}
/*if in irq, first show irq stack,second show current_thread*/
static void show_current_thread_stack(const struct k_thread *thread, const _esf_t *esf)
{
	uint32_t user_sp, user_pc = 0, user_lr = 0;
	int in_irq = 0;
	if(esf != NULL){// show in exception
		if(arch_check_exception_in_irq(esf)){
			show_irq_stack(esf);
			in_irq = 1;
		}			
	}else{ // show in thread or irq
		if(k_is_in_isr()){ // show in irq
			show_irq_stack(NULL);
			in_irq = 1;
		}
	}
	/*show current_thread*/
	user_sp = arch_get_thread_sp(NULL, in_irq, esf, &user_pc, &user_lr);
	show_print_thread_info((struct k_thread *)thread);
	show_backtrace_print_elx(user_pc, user_lr, user_sp);
}


static void thread_show_info(const struct k_thread *cthread, void *user_data)
{
	if(cthread != k_current_get())	
		show_other_thread_stack(cthread);
}

static void show_all_threads_stack(const _esf_t *esf)
{
	show_current_thread_stack(k_current_get(), esf);
	k_thread_foreach(thread_show_info, (void*)esf);
}


#ifdef CONFIG_ACTLOG2
 void actdbg_exception_run(void);
 void actlog_enable_flush_panic(void);
 void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf);
#endif
extern void soc_pmu_check_onoff_reset_func(void);
extern void jtag_set(void);


void k_sys_fatal_error_handler(unsigned int reason, const struct arch_esf *esf)
{
	static int sys_crash_cnt = 0;
	if(sys_crash_cnt){// dump onece
		printk("crash num=%d\n", sys_crash_cnt++);
		return;
	}
	sys_crash_cnt = 1;

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	trace_set_panic();
#endif
	printk("stop system\n");

#ifdef CONFIG_ACTLOG_TEST
	actlog_enable_flush_panic();
#endif

#ifdef CONFIG_ACTLOG2
	actdbg_exception_run();
#endif
	soc_pmu_check_onoff_reset_func();

	show_all_threads_stack(esf);
#ifdef CONFIG_ACTDUMP
	printk("----ramdump---\n");
	actdump_sys_dump(0, esf);
#endif

#ifndef CONFIG_CPU_REBOOT_IF_EXCEPTION
	volatile int flag = true;
	arch_irq_lock();
	jtag_set();
	while(flag);
#else
	sys_pm_reboot(REBOOT_TYPE_NORMAL);
#endif
}

/*extern for show all stack*/
void show_stack(void)
{
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(0);
#endif
	show_all_threads_stack(NULL);
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(1);
#endif

}
/*extern for show current thread stack*/
void dump_stack(void)
{
	show_current_thread_stack(k_current_get(), NULL);
}

