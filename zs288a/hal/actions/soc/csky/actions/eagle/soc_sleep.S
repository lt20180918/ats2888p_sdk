/*
 * Copyright (c) 2022 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file soc_sleep.S  sleep  for Actions SoC
 */

#include <zephyr/toolchain.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>


GTEXT(__cpu_suspend)
GTEXT(__cpu_resume)
GTEXT(__cpu_loop4_delay)

GDATA(soc_sleep_backup)

SECTION_FUNC(ramfunc, __cpu_suspend)
//ddd1:
//	br		ddd1
	subi    r14, r14, 4
	st.w    r13, (r14, 0x0)	
	lrw     r13, soc_sleep_backup
	stm     r0-r12, (r13)
	addi    r10, r13, 52   //13*4
	ld.w    r0, (r14, 0x0)
	addi    r14, r14, 4
	mov     r1, r14
	mov     r2, r15
	mfcr    r3, psr
	mfcr    r4, vbr	
	mfcr	r5, cr<18, 0>  //ccr
	mfcr	r6, cr<19, 0>  //cpar
	mfcr	r7, cr<31, 0>  //chr
	mfcr	r8, cr<15, 1>  //irq sp
	stm     r0-r8, (r10)
	DOZE
	ldm     r0-r12, (r13)  //// recovery r0-r12
	subi    r14, r14, 4
	ld.w    r13, (r14, 0x0) // recovery r13
	addi    r14, r14, 4
	rts

 
SECTION_FUNC(ramfunc, __cpu_resume)
#	lrw 	R0,0xC000C020
#	movi     r1, 0
#	stw 	r1,(R0,0)
#ddd:
#	br		ddd
	lrw     r13, soc_sleep_backup
	addi    r10, r13, 52   //13*4
	ldm     r0-r8, (r10)
	mov     r14, r1
	mov     r15, r2
	mtcr    r3, psr
	mtcr    r4, vbr
	mtcr	r5, cr<18, 0>
	mtcr	r6, cr<19, 0>
	mtcr	r7, cr<31, 0>
	mtcr	r8, cr<15, 1>  //irq sp
	subi    r14, r14, 4       // sp-4 save r13
	st.w    r0, (r14, 0x0)	  // save r13
	ldm     r0-r12, (r13)
	ld.w    r13, (r14, 0x0)   // load r13
	addi    r14, r14, 4        // recovery r14
	rts




