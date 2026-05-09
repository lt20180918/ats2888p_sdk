/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Private kernel definitions
 *
 * This file contains private kernel function/macro definitions and various
 * other definitions for the Nios II processor architecture.
 *
 * This file is also included by assembly language files which must #define
 * _ASMLANGUAGE before including this header file.  Note that kernel
 * assembly source files obtains structure offset values via "absolute
 * symbols" in the offsets.o module.
 */

#ifndef ZEPHYR_ARCH_CSKY_INCLUDE_KERNEL_ARCH_FUNC_H_
#define ZEPHYR_ARCH_CSKY_INCLUDE_KERNEL_ARCH_FUNC_H_

#include <kernel_arch_data.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef _ASMLANGUAGE
extern void _FaultInit(void);
extern void _CpuIdleInit(void);
static ALWAYS_INLINE void arch_kernel_init(void)
{
	_CpuIdleInit();
}


static ALWAYS_INLINE void
arch_thread_return_value_set(struct k_thread *thread, unsigned int value)
{
	thread->arch.swap_return_value = value;
}

extern int _arch_irq_vector_read(void);
extern int _arch_exception_vector_read(void);

static ALWAYS_INLINE int _IsInIsr(void)
{
    return (_arch_irq_vector_read() >= 0);
}

static ALWAYS_INLINE int _IsInExc(void)
{
    return (_arch_exception_vector_read() > 0);
}

static ALWAYS_INLINE int __IsInExc_EXCLUDE_TSPEND(void)
{
	return ((_arch_exception_vector_read() > 0 )  && (_arch_exception_vector_read() != 22));
}

extern void k_cpu_atomic_idle(unsigned int key);

#define _is_in_isr() (_IsInIsr())

static inline bool arch_is_in_isr(void)
{
	return _IsInIsr()|| _IsInExc();
}


#define _is_in_exc() (_IsInExc())

#define _is_in_exc_exclude_tspend() (__IsInExc_EXCLUDE_TSPEND())

extern void _IntLibInit(void);

//extern void arch_coredump_info_dump(const _esf_t *esf);
extern void arch_coredump_info_dump(const struct arch_esf *esf);

extern uint16_t arch_coredump_tgt_code_get(void);


#endif /* _ASMLANGUAGE */

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_ARCH_CSKY_INCLUDE_KERNEL_ARCH_FUNC_H_ */
