/*
 * Copyright (c) 2013-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 *
 *
 * Interrupt management: enabling/disabling and dynamic ISR
 * connecting/replacing.  SW_ISR_TABLE_DYNAMIC has to be enabled for
 * connecting ISRs at runtime.
 */

#include <zephyr/kernel.h>
#include <zephyr/arch/cpu.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/toolchain.h>
#include <zephyr/linker/sections.h>
#include <zephyr/sw_isr_table.h>
#include <zephyr/irq.h>
#include <zephyr/kernel_structs.h>
#include <zephyr/arch/csky/csi.h>
#include <kernel_internal.h>
#include <soc.h>


//#define SYS_LOG_DOMAIN "irq_mgr"
//#define SYS_LOG_LEVEL CONFIG_SYS_LOG_DEFAULT_LEVEL
//#include <logging/sys_log.h>
#define ACT_LOG_MODEL_ID ALF_MODEL_IRQ_MANAGE

extern void _irq_do_offload(void);


/**
 *
 * @brief Enable an interrupt line
 *
 * Enable the interrupt. After this call, the CPU will receive interrupts for
 * the specified <irq>.
 *
 * @return N/A
 */
void arch_irq_enable(unsigned int irq)
{
	unsigned int key;

	key = irq_lock();

	csi_vic_enable_irq(irq);
	csi_vic_set_wakeup_irq(irq);

	irq_unlock(key);
}

/**
 *
 * @brief Disable an interrupt line
 *
 * Disable an interrupt line. After this call, the CPU will stop receiving
 * interrupts for the specified <irq>.
 *
 * @return N/A
 */
void arch_irq_disable(unsigned int irq)
{
	unsigned int key;

	key = irq_lock();

	csi_vic_disable_irq(irq);
	csi_vic_clear_wakeup_irq(irq);

	irq_unlock(key);
}

/**
 * @brief Return IRQ enable state
 *
 * @param irq IRQ line
 * @return interrupt enable state, true or false
 */
int arch_irq_is_enabled(unsigned int irq)
{
	return csi_vic_get_enabled_irq(irq);
}



/**
 * @brief Return IRQ pending state
 *
 * @param irq IRQ line
 * @return irq pending state, true or false
 */
int arch_irq_get_pending(unsigned int irq)
{
	return csi_vic_get_pending_irq(irq);
}

/**
 * @internal
 *
 * @brief Set an interrupt's priority
 *
 * The priority is verified if ASSERT_ON is enabled. The maximum number
 * of priority levels is a little complex, as there are some hardware
 * priority levels which are reserved: three for various types of exceptions,
 * and possibly one additional to support zero latency interrupts.
 *
 * @return N/A
 */
void _irq_priority_set(unsigned int irq, unsigned int prio, uint32_t flags)
{
	unsigned int key;

	if (prio >= 4) {
		return;
	}

	//if ((prio == 0) && (irq != IRQ_ID_BT_BASEBAND && irq != IRQ_ID_BT_TWS)){
      //  printk("\n\n!!!Warning: set irq %d priority %d\n\n", irq, prio);
	//}

	key = irq_lock();

	csi_vic_set_prio(irq, prio);

	irq_unlock(key);
}

/**
 *
 * ebrief Spurious interrupt handler
 *
 * Installed in all dynamic interrupt slots at boot time. Throws an error if
 * called.
 *
 * See __reserved().
 *
 * @return N/A
 */
void z_irq_spurious(const void *unused)
{
	ARG_UNUSED(unused);
	printk("irq handle not binder\n");
	__asm__("bkpt");
}

/* FIXME: IRQ direct inline functions have to be placed here and not in
 * arch/cpu.h as inline functions due to nasty circular dependency between
 * arch/cpu.h and kernel_structs.h; the inline functions typically need to
 * perform operations on _kernel.  For now, leave as regular functions, a
 * future iteration will resolve this.
 * We have a similar issue with the k_event_logger functions.
 *
 * See https://jira.zephyrproject.org/browse/ZEP-1595
 */

#ifdef CONFIG_SYS_POWER_MANAGEMENT
void _arch_isr_direct_pm(void)
{
}
#endif

#if defined(CONFIG_KERNEL_EVENT_LOGGER_SLEEP) || \
	defined(CONFIG_KERNEL_EVENT_LOGGER_INTERRUPT)
void _arch_isr_direct_header(void)
{
	_sys_k_event_logger_interrupt();
	_sys_k_event_logger_exit_sleep();
}
#endif

__ramfunc int _arch_irq_vector_read(void)
{
    int irqnum;

	__asm__ volatile(
	"mfcr    %0, psr \n\t"
    "lsri    %0, 16  \n\t"
    "sextb   %0      \n\t"
    "subi    %0, 32  \n\t"
	:"=r"(irqnum) : :);

	return irqnum;
}

__ramfunc int _arch_exception_vector_read(void)
{
    int excnum;

	__asm__ volatile(
	"mfcr    %0, psr \n\t"
    "lsri    %0, 16  \n\t"
    "sextb   %0      \n\t"
	:"=r"(excnum) : :);

	return excnum;
}

static u32_t irq_count = 0;


/**
 * @brief Interrupt demux function
 *
 * Given a bitfield of pending interrupts, execute the appropriate handler
 *
 * @param ipending Bitfield of interrupts
 */
void sys_isr_enter_soc(int irqnum);
void sys_isr_exit_soc(int irqnum);

__ramfunc void _isr_wrapper(void)
{

    struct _isr_table_entry *ite;
    u32_t irqnum = _arch_irq_vector_read();
	//_kernel.nested++;
#ifdef CONFIG_IRQ_OFFLOAD
	_irq_do_offload();
#endif

#ifdef CONFIG_IRQ_STAT
	sys_isr_enter_soc(irqnum);
#endif
#ifdef CONFIG_MONITOR_IRQ_STACKSIZE
	if(csi_get_sp() - (uint32_t)z_interrupt_stacks[0] < CONFIG_MONITOR_IRQ_MIN_FREESIZE){
		printk("isr stack free size too low %d\n", csi_get_sp() - (uint32_t)z_interrupt_stacks[0]);
        panic(0);
	}
#endif
	irq_count++;
	ite = &_sw_isr_table[irqnum];

	if(ite->isr){
	    ite->isr(ite->arg);
	}else{
		printk("irq@%d without isr routine\n", irqnum);
        panic(0);
	}
#ifdef CONFIG_IRQ_STAT
	sys_isr_exit_soc(irqnum);
#endif

	//_kernel.nested--;
}

uint32_t _arch_irq_get_irq_count(void)
{
	return irq_count;
}

#ifdef CONFIG_DISABLE_IRQ_STAT

//#include <stack_backtrace.h>

static u32_t disable_irq_timer;
static u8_t irq_stat_msg_on = 1;

void sys_irq_stat_msg_ctl(bool enable)
{
	irq_stat_msg_on = enable;
}

static ALWAYS_INLINE unsigned int __arch_irq_lock(void)
{
        unsigned long flags;
        __asm__ __volatile__(
                "mfcr   %0, psr \n"
                "psrclr ie      \n"
                :"=r"(flags)
                :
                :"memory"
                );
        return flags;
}

static ALWAYS_INLINE void __arch_irq_unlock(unsigned int flags)
{
        __asm__ __volatile__(
                "mtcr   %0, psr \n"
                :
                :"r" (flags)
                :"memory"
                );
}

unsigned int _arch_irq_lock(void)
{
    u32_t flags;

    flags = __arch_irq_lock();

    if(flags & PSR_IE_Msk){
        disable_irq_timer = k_cycle_get_32();
    }

    return flags;
}

void _arch_irq_unlock(unsigned int flags)
{
    u32_t disable_irq_us;

    if(flags & PSR_IE_Msk){
        disable_irq_us = k_cyc_to_us_floor32(k_cycle_get_32() - disable_irq_timer);

        if(irq_stat_msg_on && (disable_irq_us > CONFIG_DISABLE_IRQ_US)){
        	printk("\n\n!!! 0x%p disalbed irq %d.%d ms larger than %d us\n\n", __builtin_return_address(0),
        			disable_irq_us / 1000, disable_irq_us % 1000, CONFIG_DISABLE_IRQ_US);
			//dump_stack();
        }
    }
    __arch_irq_unlock(flags);
}

#endif

#if defined(CONFIG_SYS_IRQ_LOCK)
__ramfunc void sys_irq_lock(SYS_IRQ_FLAGS *flags)
{
	u32_t key;

	if (!_is_in_exc_exclude_tspend()) {
		k_sched_lock();
	}

	key = irq_lock();

	flags->keys[0] = VIC->ISER[0];
	flags->keys[1] = VIC->ISER[1];

	/* only enable irq0(bluetooth irq) */
#ifdef CONFIG_SYS_IRQ_LOCK_EXCEPT_BT_CON
	VIC->ICER[0] = flags->keys[0] & ~(1u << IRQ_ID_BT_BASEBAND);
#else
	VIC->ICER[0] = flags->keys[0];
#endif

	VIC->ICER[1] = flags->keys[1];

	irq_unlock(key);
}

__ramfunc void sys_irq_unlock(const SYS_IRQ_FLAGS *flags)
{
	u32_t key;

	key = irq_lock();

	VIC->ISER[0] = flags->keys[0];
	VIC->ISER[1] = flags->keys[1];

	irq_unlock(key);

	if (!_is_in_exc_exclude_tspend()) {
		k_sched_unlock();
	}
}
#else
void sys_irq_lock(SYS_IRQ_FLAGS *flags)
{
	flags->keys[0] = irq_lock();
}

void sys_irq_unlock(const SYS_IRQ_FLAGS *flags)
{
	irq_unlock(flags->keys[0]);
}
#endif


