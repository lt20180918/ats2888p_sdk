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
#include <zephyr/arch/cpu.h>
#include <zephyr/kernel_structs.h>
//#include <zephyr/inttypes.h>
#include <zephyr/arch/csky/arch.h>
#include <soc.h>
#include <zephyr/arch/csky/csi.h>
#include <kernel_arch_interface.h>

//#include <logging/sys_log.h>

#include <zephyr/logging/log.h>
#define FATAL_LOG_LEVEL  3
LOG_MODULE_DECLARE(os, FATAL_LOG_LEVEL);
#define PR_EXC LOG_ERR


//#define list_for_each_crash_dump(a)
//	for (a = crash_dump_start; a < crash_dump_end; a++)



#ifdef CONFIG_MPU_EXCEPTION_DRIVEN
extern int mpu_handler(void);
#endif

extern int xspi_crc_error_exception(void);


NANO_ESF _default_esf = {
	0xdeadbaad, //r0
	0xdeadbaad, //r1
	0xdeadbaad, //r2
	0xdeadbaad, //r3
	0xdeadbaad, //r4
	0xdeadbaad, //r5
	0xdeadbaad, //r6
	0xdeadbaad, //r6
	0xdeadbaad, //r7
	0xdeadbaad, //r8
	0xdeadbaad, //r9
	0xdeadbaad, //r10
	0xdeadbaad, //r11
	0xdeadbaad, //r12
	0xdeadbaad, //r13
	0xdeadbaad, //r14
	0xdeadbaad, //r15
	0xdeadbaad, //epsr
	0xdeadbaad  //epc
};

const char exception_names[][32] = {
	"RESET PC",
	"BUS ERROR",
	"ADDRESS ERROR",
	"ZERO DIVIDE",
	"ILLEGAL INSTRUCTION",
	"PRIVILEGE VIOLATION",
	"TRACE",
	"BREAKPOINT ERROR",
	"FATAL ERROR",
	"Idly4 ERROR",
	"",
	"",
	"UNASSIGNED RESERVED HAI",
	"UNASSIGNED RESERVED FP",
	"",
	"",
	"TRAP #0",
	"TRAP #1",
	"TRAP #2",
	"TRAP #3",
	"UNASSIGNED RESERVED 20",
	"UNASSIGNED RESERVED 21",
	"UNASSIGNED RESERVED 22",
	"UNASSIGNED RESERVED 23",
	"UNASSIGNED RESERVED 24",
	"UNASSIGNED RESERVED 25",
	"UNASSIGNED RESERVED 26",
	"UNASSIGNED RESERVED 27",
	"UNASSIGNED RESERVED 28",
	"UNASSIGNED RESERVED 29",
	"UNASSIGNED RESERVED 30",
	"SYSTEM DESCRIPTION POINT",
};

#if 0
static const char reg_name[][4] = {
    "r0", "r1", "r2", "r3",
    "r4", "r5", "r6", "r7",
    "r8", "r9", "r10","r11",
    "r12", "r13","sp", "lr",
};
#endif

const char separate_line[] = "----------------------------------------\r\n";

static void crash_dump_register(void)
{
	//int i;
	u32_t *addr, irq_num;
	const NANO_ESF *pEsf = &_default_esf;
    addr = (u32_t *)pEsf;
    PR_EXC("CPU Exception : %d", pEsf->vec);
    PR_EXC("Exception reason : %s", &exception_names[pEsf->vec][0]);

	PR_EXC("r0:  0x%08x  r1:  0x%08x  r2:  0x%08x r3:  0x%08x", pEsf->r0, pEsf->r1, pEsf->r2, pEsf->r3);
	PR_EXC("r4:  0x%08x  r5:  0x%08x  r6:  0x%08x r7:  0x%08x", pEsf->r4, pEsf->r5, pEsf->r6, pEsf->r7);
	PR_EXC("r8:  0x%08x  r9:  0x%08x  r10: 0x%08x r11:  0x%08x", pEsf->r8, pEsf->r9, pEsf->r10, pEsf->r11);
	PR_EXC("r12: 0x%08x  r13: 0x%08x  sp: 0x%08x  lr:  0x%08x", pEsf->r12, pEsf->r13, pEsf->r14, pEsf->r15);

    PR_EXC("epsr: %8x", pEsf->epsr);
	irq_num = (pEsf->epsr>>16)&0xff;
	if(irq_num>=32){
		PR_EXC("Exception in irq fun irq_num= %d", irq_num-32);
	}
    PR_EXC("Current thread ID = %p, Faulting instruction pc = 0x%x",
        k_current_get(), pEsf->epc);
	PR_EXC("cpu error addr: %x", sys_read32(CPU_ERROR_ADDR));
}


static u8_t sys_fault_cnt;
static u8_t sys_fault_reason;
//按照CSKY calling convention文档寄存器使用约定
//a0-a3(r0-r3)用作寄存器传参，同时用作函数返回值
//s0-s7(r4-r11)用作子函数局部变量
//t0-t1(r12,r13)用作临时寄存器
//sp(r14)用作堆栈指针
//ra(r15)用作链接寄存器，存储返回地址
void _NanoFatalErrorHandler(unsigned int reason,
                                          const NANO_ESF *pEsf)
{

#ifndef CONFIG_CPU_REBOOT_IF_EXCEPTION
		//volatile int flag = 0;
#endif
	sys_fault_cnt++;
	sys_fault_reason = reason;
   // if(!xspi_crc_error_exception()){
       // sys_write32((sys_read32(MEMORYCTL) & (~0x01030000)) | MEMORYCTL_CRCERROR_BIT, MEMORYCTL);
        //printk("exception reason %d\n", reason);
		//sys_fault_reason = 0xff;
        //return;
   // }

#ifdef CONFIG_MPU_EXCEPTION_DRIVEN
    if(sys_read32(MPUIP)){
        if(!mpu_handler()){
			sys_fault_reason = 0xfd;
            return;
        }
    }
#endif

#ifdef CONFIG_ACTIONS_CSKY_WATCHPOINT
	extern int wp_get_callback(void);

	if(reason == 7){
		if(!wp_get_callback()){
			return;
		}
	}
#endif

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	trace_set_panic();
#endif

	crash_dump_register();
	_SysFatalErrorHandler(reason, pEsf);

	k_sys_fatal_error_handler(reason, pEsf);
}

void trap_c(const NANO_ESF *pEsf)
{
	_NanoFatalErrorHandler(pEsf->vec, pEsf);
}

void panic(const char *err_msg)
{
	PR_EXC("Oops: system panic:\n");
	if (err_msg) {
		PR_EXC("%s\n", err_msg);
	}

	if(_is_in_exc() && !_is_in_isr()){
		//exception has occured, return set panic
		printk("\n !!!panic in exception, return...\n");
		return;
	}
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	trace_set_panic();
#endif
	irq_lock();

    __BKPT();
    __asm__ __volatile ("nop" ::: "memory");
}

void csky_except(int reason_p)
{
	PR_EXC("systme except: reason=%d:\n", reason_p);

	if(_is_in_exc() && !_is_in_isr()){
		//exception has occured, return set panic
		printk("\n !!!except again, return...\n");
		return;
	}

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	trace_set_panic();
#endif
	irq_lock();

    __BKPT();
    __asm__ __volatile ("nop" ::: "memory");
}


uint32_t get_excpetion_user_register(uint32_t index)
{
    uint32_t *ptr = (uint32_t *)&_default_esf;
    return ptr[index];
}

uint32_t get_exception_esf_info(void)
{
	return (uint32_t)&_default_esf;
}


