/*
 * Copyright (c) 2022 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file soc_udelay.S  for Actions SoC
 */

#include <zephyr/toolchain.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>

GTEXT(__cpu_loop4_delay)
GTEXT(__ram_udiv)
 
SECTION_FUNC(ramfunc, __ram_udiv)
    cmpnei     r1, 0
    bt         div_0_1  // <__udiv32+0x8>
    trap       3
div_0_1:
    cmpnei      r0, 0
    bt          div_0_2	   //95a6 <__udiv32+0xe>
    rts
div_0_2:
    push      	r4
    movi      	r2, 1      	//0x1, r8, r0
    mov      	r3, r0
    ff1      	r4, r3
    lsl      	r2, r4
    lsl      	r0, r4
    mov      	r3, r1
    ff1      	r4, r3
    addi      	r4, 1      	//0x1
    mov      	r3, r0
    lsr      	r3, r4
    nor      	r4, r4
    addi      	r4, 33      	//0x21
    lsl      	r2, r4
    lsl      	r0, r4
    cmpnei      r2, 0
    bf          div_0_5	//95dc <__udiv32+0x44>
div_0_3:
    lslc      	r0, r0, 1      	//0x1
    addc      	r3, r3
    cmphs      	r3, r1
    bf      	div_0_4	//95d8 <__udiv32+0x40>
    subu      	r3, r1
	div_0_4:
    addc      	r2, r2
    bf      	div_0_3	//95cc <__udiv32+0x34>
div_0_5:
    mov      	r0, r2
    mov      	r1, r3
    pop      	r4

SECTION_FUNC(ramfunc, __cpu_loop4_delay)
loop0:
	cmpnei      r0, 0
	bt          loop1
	rts
loop1:
	subi        r0, 1
	mov         r0, r0
	mov         r0, r0
	mov         r0, r0
	br          loop0



