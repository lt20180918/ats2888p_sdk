/*
 * Copyright (c) 2013-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 *
 */

#include <zephyr/kernel.h>
#include <zephyr/toolchain.h>
#include <zephyr/kernel_structs.h>
#include <wait_q.h>
#include <kernel_internal.h>
#include <types.h>
#include <zephyr/linker/linker-defs.h>

#ifdef CONFIG_INIT_STACKS
#include <string.h>
#endif /* CONFIG_INIT_STACKS */


/** Handle arch-specific logic for setting up new threads
 *
 * The stack and arch-specific thread state variables must be set up
 * such that a later attempt to switch to this thread will succeed
 * and we will enter z_thread_entry with the requested thread and
 * arguments as its parameters.
 *
 * At some point in this function's implementation, z_setup_new_thread() must
 * be called with the true bounds of the available stack buffer within the
 * thread's stack object.
 *
 * The provided stack pointer is guaranteed to be properly aligned with respect
 * to the CPU and ABI requirements. There may be space reserved between the
 * stack pointer and the bounds of the stack buffer for initial stack pointer
 * randomization and thread-local storage.
 *
 * Fields in thread->base will be initialized when this is called.
 *
 * @param thread Pointer to uninitialized struct k_thread
 * @param stack Pointer to the stack object
 * @param stack_ptr Aligned initial stack pointer
 * @param entry Thread entry function
 * @param p1 1st entry point parameter
 * @param p2 2nd entry point parameter
 * @param p3 3rd entry point parameter
 */
void arch_new_thread(struct k_thread *thread, k_thread_stack_t *stack,
		     char *stack_ptr, k_thread_entry_t entry,
		     void *p1, void *p2, void *p3)
{

	thread->callee_saved.r0 = (uint32_t)entry;
	thread->callee_saved.r1 = (uint32_t)p1;
	thread->callee_saved.r2 = (uint32_t)p2;
	thread->callee_saved.r3 = (uint32_t)p3;

	thread->callee_saved.pc = (uint32_t)z_thread_entry;
	thread->callee_saved.psr = 0x80000140UL;
	thread->callee_saved.is_irq = (uint32_t)1;
	thread->callee_saved.sp = ((uint32_t)stack_ptr) & 0xfffffffc;
	thread->arch.basepri = 0;
}


void arch_switch_to_main_thread(struct k_thread *main_thread, char *stack_ptr,
			 k_thread_entry_t _main)

{
 /* get high address of the stack, i.e. its start (stack grows down) */
 char *start_of_main_stack;

 start_of_main_stack = stack_ptr;

 _current = main_thread;

 /* the ready queue cache already contains the main thread */

 __asm__ __volatile__(

	 /* move to main() thread stack */
	 "mov	  sp, %0 \t\n"
	 "psrset  ie \t\n"
	 "mov	  r0, %1 \t\n"
	 "jsr	  %2 \t\n"

	 :
	 : "r"(start_of_main_stack),
	   "r"(_main), "r"(z_thread_entry)

	 : "r0", "r1", "sp"
 );

 CODE_UNREACHABLE;
}


uint32_t csky_get_current_pc(void);
__asm__ (
 ".text\n\t"
 ".global csky_get_current_pc\n\t"
 "csky_get_current_pc:\n\t"
 "mov	 r0, lr\n\t"
 "rts\n\t");

uint32_t csky_get_current_sp(void);
__asm__ (
 ".text\n\t"
 ".global csky_get_current_sp\n\t"
 "csky_get_current_sp:\n\t"
 "mov	 r0, sp\n\t"
 "rts\n\t");


uint32_t csky_get_current_psr(void);
 __asm__ (
	 ".text\n\t"
	 ".global csky_get_current_psr\n\t"
	 "csky_get_current_psr:\n\t"
	 "mfcr r0, psr\n\t"
	 "rts\n\t");

 unsigned int get_user_sp(void)
 {
	 uint32_t *sp_ptr = (uint32_t *) z_interrupt_stacks[0];
	 return sp_ptr[CONFIG_ISR_STACK_SIZE / 4 - 2];
 }


#ifdef CONFIG_STACK_MONITOR

#define CUR_TH_NAME(th)  (k_thread_name_get(th)?k_thread_name_get(th):"NA")

 void check_thread_stack_overlow(void)
 {
	 unsigned long stack_bottom, sp;
	 int free_size;
	 struct k_thread *thread = _current;

	 if(k_is_in_isr()){
		sp = get_user_sp();
	 }else{
		sp = csky_get_current_sp();
	 }

	 stack_bottom = (unsigned long)thread->stack_info.start;
	 /* check coarsely */
	 free_size = (long)(sp - stack_bottom);
	 if (free_size >= 256){
		 return;
	 }else {
#ifdef CONFIG_STACK_MONITOR_PARANOID
		 unsigned int *stack_ptr;
		 int real_free_size;
		 /* check more precisely */
		 stack_ptr = (unsigned int *)(stack_bottom+4);
		 real_free_size = 0;
		 while ((unsigned long)stack_ptr < sp) {
			 if (*(stack_ptr++) != 0xaaaaaaaa)
				 break;

			 real_free_size += 4;
		 }

		 if (free_size > real_free_size)
			 free_size = real_free_size;
#endif
	 }
 	 if (free_size <= 0) {
		 printk("*** Stack overflow detected ***\n");
		 printk("Thread:%p %-10s, SP: 0x%lx, sp_b = 0x%lx orverride %d bytes!\n", thread, CUR_TH_NAME(thread), sp, stack_bottom, -free_size);
		 z_except_reason(K_ERR_STACK_CHK_FAIL);
	 } else if (free_size <= CONFIG_STACK_MONITOR_WARN_THRESHOLD) {
		 printk("*** Stack usage warning *** \n");
		 printk("Thread: %p %-10s, SP: 0x%lx: sp_b = 0x%lx stack only has %d bytes free space!\n",
				 thread, CUR_TH_NAME(thread), sp, stack_bottom, free_size);

	 }
 }
#endif



#if defined(CONFIG_KERNEL_SHOW_STACK)
bool arch_check_exception_in_irq(const _esf_t *esf)
{
	uint32_t irqnum;
	if(esf != NULL){
		irqnum = (esf->epsr>>16)&0xff;
		if(irqnum >= 32)
			return true;
	}
	return false;
}
#if 0
unsigned int arch_getpc_by_esf(const _esf_t *esf)
{
	return esf->epc;

}
unsigned int arch_getlr_by_esf(const _esf_t *esf)
{
	return esf->r15;
}
#endif
unsigned int arch_get_irqnum_sp(unsigned int *irq_num, 	const _esf_t *esf, unsigned int *pc, unsigned int *lr)
{
	uint32_t sp, psr;
	sp  =  csky_get_current_sp(); // irq sp
	if(esf == NULL){// irq
		psr = csky_get_current_psr();
		*irq_num  = ((psr>>16)&0xff)-32;
	}else{ //exception in irq
		*irq_num = ((esf->epsr>>16)&0xff) - 32;
	}
	return sp;
}
unsigned int arch_get_thread_sp(const struct k_thread *th, int in_irq, const _esf_t *esf, unsigned int *pc, unsigned int *lr)
{

    uint32_t *sp_ptr = (uint32_t *) z_interrupt_stacks[0];

	if(th == NULL){ // current thread
		if(in_irq){ // in irq or  exception in irq
			*pc = sp_ptr[CONFIG_ISR_STACK_SIZE / 4 - 1];
			return sp_ptr[CONFIG_ISR_STACK_SIZE / 4 - 2];// sp ( r0-r3,r12, r13, psr, pc(r15), r9, r10)
		}else{
			if(esf != NULL){// exception
				*pc = esf->epc;
				if(esf->vec == 7){
		            *pc =  esf->r15;
				}
				return  esf->r14;
			}else{
				*pc = csky_get_current_pc();
				return csky_get_current_sp();
			}
		}
	}else{
		*pc = th->callee_saved.pc;
		*lr = th->callee_saved.lr;
		return  th->callee_saved.sp; //
	}

}

bool arch_check_pcaddr_vaild(unsigned int pc)
{
	if ((pc >= (unsigned long)&__rom_region_start) && (pc <= (unsigned long)&__rom_region_end)) {
		return 1;
	}

	if ((pc >= (unsigned long)&__ramfunc_start) && (pc <= (unsigned long)&__ramfunc_end)) {
		return 1;
	}

	return 0;
}

static const char * csky_toolchain_str = CONFIG_ARCH_TOOLCHAIN_PATH;
char *arch_get_toolchain_path(void)
{
	return (char *)csky_toolchain_str;
}

#endif

void arch_get_stack(const struct k_thread *th, uint32_t *sp, uint32_t *sp_len)
{
	uint32_t stack_start, stack_sz;

	if (k_is_in_isr()) {
		*sp = csky_get_current_sp();
		stack_start = (uint32_t)z_interrupt_stacks;
		stack_sz = CONFIG_ISR_STACK_SIZE;
	} else {
		*sp = csky_get_current_sp();
		stack_start = (uint32_t)th->stack_info.start;
		stack_sz = th->stack_info.size;

	}

	*sp_len = (stack_start + stack_sz - *sp) / sizeof(uint32_t);

	//fix sp len maybe invalid
	if(*sp_len > 0x2000){
		*sp_len = 0x100;
	}
}



