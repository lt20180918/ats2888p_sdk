/*
 * Copyright (c) 2013-2016 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Per-arch thread definition
 *
 * This file contains definitions for
 *
 *  struct _thread_arch
 *  struct _callee_saved
 *
 * necessary to instantiate instances of struct k_thread.
 */

#ifndef ZEPHYR_INCLUDE_ARCH_CSKY_THREAD_H_
#define ZEPHYR_INCLUDE_ARCH_CSKY_THREAD_H_



#ifndef _ASMLANGUAGE
#include <zephyr/types.h>


struct _callee_saved {
	uint32_t r4;  /* r4 */
	uint32_t r5;  /* r5 */
	uint32_t r6;  /* r6 */
	uint32_t r7;  /* r7 */
	uint32_t r8;  /* r8 */
	uint32_t r9;  /* r9 */
	uint32_t r10;  /* r10 */
	uint32_t r11;  /* r11 */
	uint32_t sp; /* r14 */
	uint32_t pc;
	uint32_t psr;
	uint32_t is_irq;

	//_caller_saved
	uint32_t r0;    // r0
	uint32_t r1;    // r1
	uint32_t r2;    // r2
	uint32_t r3;    // r3
	uint32_t r12;    // r12
	uint32_t r13;    // r13
	uint32_t lr;    // r15

};

typedef struct _callee_saved _callee_saved_t;


#ifdef CONFIG_FLOAT
struct _preempt_float {
	float  s16;
	float  s17;
	float  s18;
	float  s19;
	float  s20;
	float  s21;
	float  s22;
	float  s23;
	float  s24;
	float  s25;
	float  s26;
	float  s27;
	float  s28;
	float  s29;
	float  s30;
	float  s31;
};
#endif

struct _thread_arch {

	/* interrupt locking key */
	uint32_t basepri;

	/* r0 in stack frame cannot be written to reliably */
	volatile uint32_t swap_return_value;

#ifdef CONFIG_FLOAT
	/*
	 * No cooperative floating point register set structure exists for
	 * the Cortex-M as it automatically saves the necessary registers
	 * in its exception stack frame.
	 */
	struct _preempt_float  preempt_float;
#endif
};

typedef struct _thread_arch _thread_arch_t;

#endif /* _ASMLANGUAGE */
#endif /* ZEPHYR_INCLUDE_ARCH_CSKY_THREAD_H_ */
