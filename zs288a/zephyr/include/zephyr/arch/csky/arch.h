/*
 * Copyright (c) 2013-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 *
 */

#ifndef ZEPHYR_INCLUDE_ARCH_CSKY_ARCH_H_
#define ZEPHYR_INCLUDE_ARCH_CSKY_ARCH_H_


/* Add include for DTS generated information */
#include <zephyr/irq.h>
#include <zephyr/arch/csky/irq.h>
#include <zephyr/arch/csky/thread.h>
#include <zephyr/arch/csky/error.h>



#ifdef __cplusplus
extern "C" {
#endif

/* ARM GPRs are often designated by two different names */
#define sys_define_gpr_with_alias(name1, name2) union { uint32_t name1, name2; }

/* APIs need to support non-byte addressable architectures */

#define OCTET_TO_SIZEOFUNIT(X) (X)
#define SIZEOFUNIT_TO_OCTET(X) (X)

#define STACK_ALIGN  4
#define ARCH_STACK_PTR_ALIGN STACK_ALIGN


#define _NANO_ERR_CPU_EXCEPTION (0)     /* Any unhandled exception */
#define _NANO_ERR_INVALID_TASK_EXIT (1) /* Invalid task exit */
#define _NANO_ERR_STACK_CHK_FAIL (2)    /* Stack corruption detected */
#define _NANO_ERR_ALLOCATION_FAIL (3)   /* Kernel Allocation Failure */
#define _NANO_ERR_SPURIOUS_INT (4)      /* Spurious interrupt */
#define _NANO_ERR_KERNEL_OOPS (5)       /* Kernel oops (fatal to thread) */
#define _NANO_ERR_KERNEL_PANIC (6)      /* Kernel panic (fatal to system) */

#ifndef __ASSEMBLER__
#include <zephyr/arch/csky/csi.h>
#include <zephyr/arch/common/sys_io.h>
#include <zephyr/arch/common/sys_bitops.h>



struct arch_esf {
        uint32_t r0;
        uint32_t r1;
        uint32_t r2;
        uint32_t r3;
        uint32_t r4;
        uint32_t r5;
        uint32_t r6;
        uint32_t r7;
        uint32_t r8;
        uint32_t r9;
        uint32_t r10;
        uint32_t r11;
        uint32_t r12;
        uint32_t r13;
        uint32_t r14;
        uint32_t r15;
        uint32_t epsr;
        uint32_t epc;
        uint32_t vec;
};

struct irq_frame{
        uint32_t r15;
        uint32_t r0;
        uint32_t r1;
        uint32_t r2;
        uint32_t r3;
        uint32_t r12;
        uint32_t r13;
        uint32_t epsr;
	    uint32_t epc;
};

typedef struct arch_esf NANO_ESF;




extern NANO_ESF _default_esf;
/** kernel provided routine to report any detected fatal error. */
extern void _NanoFatalErrorHandler(unsigned int reason,
                                                 const NANO_ESF * pEsf);

/** User provided routine to handle any detected fatal error post reporting. */
extern void _SysFatalErrorHandler(unsigned int reason,
                                                const NANO_ESF * pEsf);

extern void panic(const char *err_msg);

#ifndef CONFIG_DISABLE_IRQ_STAT
static ALWAYS_INLINE unsigned int _arch_irq_lock(void)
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

static ALWAYS_INLINE void _arch_irq_unlock(unsigned int flags)
{
        __asm__ __volatile__(
                "mtcr   %0, psr \n"
                :
                :"r" (flags)
                :"memory"
                );
}
#else
extern unsigned int _arch_irq_lock(void);
extern void _arch_irq_unlock(unsigned int flags);
extern void sys_irq_stat_msg_ctl(bool enable);
#endif


extern uint32_t sys_clock_cycle_get_32(void);

static inline uint32_t arch_k_cycle_get_32(void)
{
	return sys_clock_cycle_get_32();
}

//extern uint64_t sys_clock_cycle_get_64(void);

static inline uint64_t arch_k_cycle_get_64(void)
{
	return sys_clock_cycle_get_32();
}

static ALWAYS_INLINE void arch_nop(void)
{
	__asm__ volatile("nop");
}

static ALWAYS_INLINE unsigned int arch_irq_lock(void)
{
	return _arch_irq_lock();
}
static ALWAYS_INLINE void arch_irq_unlock(unsigned int key)
{
	_arch_irq_unlock(key);
}

static inline bool arch_irq_unlocked(unsigned int key)
{
	//_arch_irq_unlock(key);
	if(key & PSR_IE_Msk)
		return true;
	else
		return false;
}

typedef struct sys_irq_flags {
	uint32_t keys[2];
} SYS_IRQ_FLAGS;

void sys_irq_lock(SYS_IRQ_FLAGS *flags);
void sys_irq_unlock(const SYS_IRQ_FLAGS *flags);

#endif

#define ARCH_IRQ_CONNECT(irq_p, priority_p, isr_p, isr_param_p, flags_p) \
({ \
        Z_ISR_DECLARE(irq_p, 0, isr_p, isr_param_p); \
        _irq_priority_set(irq_p, priority_p, flags_p); \
        irq_p; \
})



#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_ARCH_CSKY_ARCH_H_ */
