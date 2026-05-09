/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SOC_DSP_H_
#define SOC_DSP_H_

#include <zephyr/kernel.h>
#include <stdint.h>
#include <soc_regs.h>
#include <soc_irq.h>
#include <soc_clock.h>
#include <rbuf/rbuf_mem.h>

#define     RMU_BASE                                                          0xC0000000
#define     MRCR0                                                             (RMU_BASE+0x0000)
#define     MRCR1                                                             (RMU_BASE+0x0004)
#define     MRCR2                                                             (RMU_BASE+0x0008)

//#define     CMU_MEMCLKSRC1_ASRCROM0CLKSRC                                     6
//#define     CMU_MEMCLKSRC1_ASRCROM1CLKSRC                                     6
#define     CMU_DEVCLKEN2_ASRCCLKEN                                           4
#define     CMU_ASRCCLK_ASRCCLKSRC_SHIFT                                      8
#define     MRCR2_ASRC_RESET                                                  4

/* if set, the user can externally shut down the DSP root clock (gated by CMU) */
#define PSU_DSP_IDLE BIT(25)
/* if set, only the DSP Internal core clock is gated */
#define PSU_DSP_CORE_IDLE BIT(24)

#define DSP_STATUS_EXT_CTL_DSP_WAIT_EN          	  (1 << 0)
#define DSP_STATUS_EXT_CTL_DSP_EXTERNAL_WAIT          (1 << 1)

#define DSP_MAILBOX_REG_BASE   0x2FF1A000
#define DSP_M2D_MAILBOX_REGISTER_BASE       (DSP_MAILBOX_REG_BASE + 0x00)
#define DSP_D2M_MAILBOX_REGISTER_BASE       (DSP_MAILBOX_REG_BASE + 0x10)
#define DSP_USER_REGION_REGISTER_BASE       (DSP_MAILBOX_REG_BASE + 0x20)
#define DSP_DEBUG_REGION_REGISTER_BASE      (DSP_MAILBOX_REG_BASE + 0x40)

#define DSP_OUTOUT_STATUS_REGISTER_BASE     (DSP_MAILBOX_REG_BASE + 0x70)

#define DSP_SYNC_CLOCK_STATUS_BASE          (DSP_MAILBOX_REG_BASE + 0x78)
#define DSP_SYNC_CLOCK_CYCLES_BASE          (DSP_MAILBOX_REG_BASE + 0x7C)
#define DSP_APP_INFO_BASE                   (DSP_MAILBOX_REG_BASE + 0x80)

#define DTCM_AND_PTCM 0
#define ALL_EXT_MEM   1

#define CODE_ADDR 1
#define DATA_ADDR 0

#define DTCM_SIZE      0x2A000
#define CPU_DTCM_BASE  0x2FF30000
#define DSP_DTCM_BASE  0x00000000

#define PTCM_SIZE	   0x4000
#define CPU_PTCM_BASE  0x30058000
#define DSP_PTCM_BASE  0x00000000

#define DSP_SHARE_MEM_SIZE  0x8000
#define CPU_SHARE_BASE  0x2FF18000
#define DSP_SHARE_BASE  0x40100000
#define CPU_SHARE_BASE_ON_BTCPU  0x1068000
#define BTCPU_SHARE_OFFSET (CPU_SHARE_BASE - CPU_SHARE_BASE_ON_BTCPU)

#ifdef CONFIG_SOC_TESTCHIP
#define BTCPU_RAM_SIZE  0xFFFF
#else
#define BTCPU_RAM_SIZE  0x17FFF
#endif
#define BTCPU_RAM_BASE  0x2FF20000
#define BTCPU_RAM_BASE_ON_BTCPU  0x100000
#define BTCPU_RAM_OFFSET   (BTCPU_RAM_BASE - BTCPU_RAM_BASE_ON_BTCPU)

#define DSP_ROM_PTCM_SIZE  0x7FFFF
#define CPU_ROM_PTCM_BASE  0xFF000000
#define DSP_ROM_PTCM_BASE  0x21280000

#define EXT_MEM_SIZE  0x40000
#define CPU_EXT_BASE  0x21028000
#define DSP_EXT_BASE  0x40000000

#define EXT_MEM_SIZE2  0x28000
#define CPU_EXT_BASE2  0x21000000
#define DSP_EXT_BASE2  0x40020000

#define EXT_MEM_SIZE3  0x8000
#define CPU_EXT_BASE3  0x20FF8000
#define DSP_EXT_BASE3  0x40104000

//#define CODE_BANK_BASE 0x35000

#define IMG_BANK_INNER_ADDR(addr) (addr & 0x4007FFFF)

static inline unsigned int mcu_to_dsp_address(unsigned int mcu_addr, uint8_t addr_type)
{
	int dsp_addr = 0;

	/** ptcm */
	if (mcu_addr >= CPU_PTCM_BASE && mcu_addr < CPU_PTCM_BASE + PTCM_SIZE && addr_type == CODE_ADDR) {
		dsp_addr = DSP_PTCM_BASE + (mcu_addr - CPU_PTCM_BASE) / 2;
	} else
	/** dtcm */
	if(mcu_addr >= CPU_DTCM_BASE && mcu_addr < CPU_DTCM_BASE + DTCM_SIZE && addr_type == DATA_ADDR) {
		dsp_addr = DSP_DTCM_BASE + (mcu_addr - CPU_DTCM_BASE) / 2;
	} else
	/** ext mem  */
	if(mcu_addr >= CPU_EXT_BASE && mcu_addr < CPU_EXT_BASE + EXT_MEM_SIZE) {
		dsp_addr = DSP_EXT_BASE + (mcu_addr - CPU_EXT_BASE) / 2;
	} else
	/** ext mem2  */
	if(mcu_addr >= CPU_EXT_BASE2 && mcu_addr < CPU_EXT_BASE2 + EXT_MEM_SIZE2) {
		dsp_addr = DSP_EXT_BASE2 + (mcu_addr - CPU_EXT_BASE2) / 2;
	} else
	/** ext mem3  */
	if(mcu_addr >= CPU_EXT_BASE3 && mcu_addr < CPU_EXT_BASE3 + EXT_MEM_SIZE3) {
		dsp_addr = DSP_EXT_BASE3 + (mcu_addr - CPU_EXT_BASE3) / 2;
	} else
	/** share ram */
	if (mcu_addr >= CPU_SHARE_BASE && mcu_addr < CPU_SHARE_BASE + DSP_SHARE_MEM_SIZE) {
		dsp_addr = DSP_SHARE_BASE + (mcu_addr - CPU_SHARE_BASE) / 2;
	}

	//printk("mcu_addr %x dsp_addr %x addr_type %d \n",mcu_addr,dsp_addr,addr_type);
	return dsp_addr;
}

static inline unsigned int mcu_to_btmcu_address(unsigned int mcu_addr, uint8_t addr_type)
{
	int btmcu_addr = 0;

	/** share ram */
	if (mcu_addr >= CPU_SHARE_BASE && mcu_addr < CPU_SHARE_BASE + DSP_SHARE_MEM_SIZE) {
		btmcu_addr = mcu_addr - BTCPU_SHARE_OFFSET;
	}

	/** btcpu ram */
	if (mcu_addr >= BTCPU_RAM_BASE && mcu_addr <= BTCPU_RAM_BASE + BTCPU_RAM_SIZE) {
		btmcu_addr = mcu_addr - BTCPU_RAM_OFFSET;
	}

	//printk("mcu_addr %x btmcu_addr %x addr_type %d \n",mcu_addr,btmcu_addr,addr_type);
	return btmcu_addr;
}

static inline unsigned int dsp_to_mcu_address(unsigned int dsp_addr, uint8_t addr_type)
{
	int mcu_addr = -1;

	/** ptcm */
	if (dsp_addr >= DSP_PTCM_BASE && dsp_addr < DSP_PTCM_BASE + PTCM_SIZE / 2 && addr_type == CODE_ADDR) {
		mcu_addr = CPU_PTCM_BASE + (dsp_addr - DSP_PTCM_BASE) * 2;
	} else
	/** dtcm */
	if(dsp_addr >= DSP_DTCM_BASE && dsp_addr < DSP_DTCM_BASE + DTCM_SIZE / 2 && addr_type == DATA_ADDR) {
		mcu_addr = CPU_DTCM_BASE + (dsp_addr - DSP_DTCM_BASE) * 2;
	} else
	/** ext mem  */
	if(dsp_addr >= DSP_EXT_BASE && dsp_addr < DSP_EXT_BASE + EXT_MEM_SIZE / 2) {
		mcu_addr = CPU_EXT_BASE + (dsp_addr - DSP_EXT_BASE) * 2;
	} else
	/** ext mem2  */
	if(dsp_addr >= DSP_EXT_BASE2 && dsp_addr < DSP_EXT_BASE2 + EXT_MEM_SIZE2 / 2) {
		mcu_addr = CPU_EXT_BASE2 + (dsp_addr - DSP_EXT_BASE2) * 2;
	} else
	/** ext mem3  */
	if(dsp_addr >= DSP_EXT_BASE3 && dsp_addr < DSP_EXT_BASE3 + EXT_MEM_SIZE3 / 2) {
		mcu_addr = CPU_EXT_BASE3 + (dsp_addr - DSP_EXT_BASE3) * 2;
	} else
	/** share ram */
	if (dsp_addr >= DSP_SHARE_BASE && dsp_addr < DSP_SHARE_BASE + DSP_SHARE_MEM_SIZE / 2) {
		mcu_addr = CPU_SHARE_BASE + (dsp_addr - DSP_SHARE_BASE) * 2;
	} else {
		dsp_addr = IMG_BANK_INNER_ADDR(dsp_addr);
		/** bank ram */
		if (dsp_addr >= 0x0 && dsp_addr <= EXT_MEM_SIZE / 2) {
			mcu_addr = CPU_EXT_BASE + dsp_addr * 2;
		}
	}
	//printk("dsp_addr %x mcu_addr %x addr_type %d \n",dsp_addr,mcu_addr,addr_type);
	return mcu_addr;
}

static inline int is_valid_dsp_data_address(unsigned int dsp_addr)
{
	/** dtcm */
	if(dsp_addr >= DSP_DTCM_BASE && dsp_addr < DSP_DTCM_BASE + DTCM_SIZE / 2) {
		return true;
	} else
	/** ext mem  */
	if(dsp_addr >= DSP_EXT_BASE && dsp_addr < DSP_EXT_BASE + EXT_MEM_SIZE / 2) {
		return true;
	} else
	/** ext mem2  */
	if(dsp_addr >= DSP_EXT_BASE2 && dsp_addr < DSP_EXT_BASE2 + EXT_MEM_SIZE2 / 2) {
		return true;
	} else
	/** ext mem3  */
	if(dsp_addr >= DSP_EXT_BASE3 && dsp_addr < DSP_EXT_BASE3 + EXT_MEM_SIZE3 / 2) {
		return true;
	} else
	/** share ram */
	if (dsp_addr >= DSP_SHARE_BASE && dsp_addr < DSP_SHARE_BASE + DSP_SHARE_MEM_SIZE / 2) {
		return true;
	}
	return false;
}

static inline int is_32bit_sram(unsigned int dsp_addr)
{
	/** ext mem2  */
	if(dsp_addr >= DSP_EXT_BASE2 && dsp_addr < DSP_EXT_BASE2 + EXT_MEM_SIZE2 / 2) {
		return true;
	} else
	/** ext mem3  */
	if(dsp_addr >= DSP_EXT_BASE3 && dsp_addr < DSP_EXT_BASE3 + EXT_MEM_SIZE3 / 2) {
		return true;
	}
	return false;
}

static inline unsigned int mcu_to_dsp_data_address(unsigned int mcu_addr)
{
	return mcu_to_dsp_address(mcu_addr, DATA_ADDR);
}

static inline int get_hw_idle(void)
{
	return sys_read32(DSP_STATUS_EXT_CTL) & PSU_DSP_IDLE;
}


static inline void dsp_do_wait(void)
{
    sys_write32(sys_read32(DSP_STATUS_EXT_CTL) 
					| BIT(DSP_STATUS_EXT_CTL_DSP_WAIT_EN)
					| BIT(DSP_STATUS_EXT_CTL_DSP_EXTERNAL_WAIT),
					DSP_STATUS_EXT_CTL);
}

static inline void dsp_undo_wait(void)
{
    sys_write32(sys_read32(DSP_STATUS_EXT_CTL) 
					& ~(BIT(DSP_STATUS_EXT_CTL_DSP_WAIT_EN)
					| BIT(DSP_STATUS_EXT_CTL_DSP_EXTERNAL_WAIT)),
					DSP_STATUS_EXT_CTL);
}

static inline void clear_dsp_pageaddr(void)
{
    sys_write32(0, DSP_PAGE_ADDR0);
    sys_write32(0, DSP_PAGE_ADDR0 + 4);
    sys_write32(0, DSP_PAGE_ADDR0 + 8);
    sys_write32(0, DSP_PAGE_ADDR0 + 12);
}

static inline void dsp_init_clk(void)
{
#if 0
    uint32_t reg_val = sys_read32(CMU_REGDSPACCEN);

    reg_val &= ~(BIT(CMU_REGDSPACCEN_AUDIOPLL0_ACCEN) | BIT(CMU_REGDSPACCEN_AUDDSPCLK_ACCEN));
	sys_write32(reg_val, CMU_REGDSPACCEN);

	soc_udelay(1);
	sys_write32(0x2000001, CMU_AUDDSPCLK);

    reg_val |= BIT(CMU_REGDSPACCEN_AUDIOPLL0_ACCEN) | BIT(CMU_REGDSPACCEN_AUDDSPCLK_ACCEN));
	sys_write32(reg_val, CMU_REGDSPACCEN);
#else
    sys_write32(sys_read32(CMU_REGDSPACCEN) | BIT(CMU_REGDSPACCEN_AUDIOPLL0_ACCEN), CMU_REGDSPACCEN);
#endif
}

static inline void dsp_deinit_clk(void)
{
#if 0
	sys_write32(sys_read32(CMU_REGDSPACCEN) & ~(BIT(CMU_REGDSPACCEN_AUDIOPLL0_ACCEN) | BIT(CMU_REGDSPACCEN_AUDDSPCLK_ACCEN)), CMU_REGDSPACCEN);
	soc_udelay(1);
	sys_write32(0x1, CMU_AUDDSPCLK);
	//soc_udelay(1);
	//sys_write32(0x205, DSPPLL_CTL);
#else
    sys_write32(sys_read32(CMU_REGDSPACCEN) & ~(BIT(CMU_REGDSPACCEN_AUDIOPLL0_ACCEN)), CMU_REGDSPACCEN);
#endif
}

static inline int dsp_check_hw_idle(void)
{
	return sys_read32(DSP_STATUS_EXT_CTL) & PSU_DSP_IDLE;
}

/*only switch between cpu&dsp*/
#ifdef CONFIG_COMMON_RAM
#define DSPRAM_CLK_SRC0_MASK  ((0x1 << 4) | (0x1 << 5) | (0x1 << 6) | (0x1 << 7) | (0x1 << 8) | (0x3 << 9) | (0x3 << 11) | (0x3 << 13) | (0x3 << 15) | (0x3 << 17))
#define DSPRAM_CLK_SRC0  ((0x1 << 4) | (0x1 << 5) | (0x1 << 6) | (0x1 << 7) | (0x1 << 8) | (0x1 << 9) | (0x1 << 11) | (0x1 << 13) | (0x1 << 15) | (0x1 << 17))
#else
#define DSPRAM_CLK_SRC0_MASK  ((0x1 << 5) | (0x1 << 6) | (0x1 << 7) | (0x1 << 8) | (0x3 << 9) | (0x3 << 11) | (0x3 << 13) | (0x3 << 15) | (0x3 << 17))
#define DSPRAM_CLK_SRC0  ((0x1 << 5) | (0x1 << 6) | (0x1 << 7) | (0x1 << 8) | (0x1 << 9) | (0x1 << 11) | (0x1 << 13) | (0x1 << 15) | (0x1 << 17))
#endif
#define DSPRAM_CLK_SRC1_MASK  ((0x1 << 0))
#define DSPRAM_CLK_SRC1  ((0x1 << 0))


static inline int dsp_soc_request_addr(int cpu_addr)
{
	sys_write32((sys_read32(CMU_MEMCLKSRC0) & ~DSPRAM_CLK_SRC0_MASK) | DSPRAM_CLK_SRC0, CMU_MEMCLKSRC0);
	return 0;
}

static inline int dsp_soc_release_addr(int cpu_addr)
{
	sys_write32(sys_read32(CMU_MEMCLKSRC0) & (~(DSPRAM_CLK_SRC0_MASK)), CMU_MEMCLKSRC0);
	return 0;
}

static inline int dsp_soc_request_mem(int type)
{
	sys_write32((sys_read32(CMU_MEMCLKSRC0) & ~DSPRAM_CLK_SRC0_MASK) | DSPRAM_CLK_SRC0, CMU_MEMCLKSRC0);
	sys_write32((sys_read32(CMU_MEMCLKSRC1) & ~DSPRAM_CLK_SRC1_MASK) | DSPRAM_CLK_SRC1, CMU_MEMCLKSRC1);
	return 0;
}

static inline int dsp_soc_release_mem(int type)
{
	sys_write32(sys_read32(CMU_MEMCLKSRC0) & (~(DSPRAM_CLK_SRC0_MASK)), CMU_MEMCLKSRC0);
	sys_write32(sys_read32(CMU_MEMCLKSRC1) & (~(DSPRAM_CLK_SRC1_MASK)), CMU_MEMCLKSRC1);
	return 0;
}

static inline void mem_controller_dsp_pageaddr_set(uint32_t index, uint32_t value)
{
    sys_write32(value, DSP_PAGE_ADDR0 + index * 4);
}

static void inline set_dsp_vector_addr(unsigned int dsp_addr)
{
    sys_write32(dsp_addr, DSP_VCT_ADDR);
}

static inline void clear_dsp_irq_pending(unsigned int irq)
{
	sys_write32(0x1, PENDING_FROM_DSP);
}

static inline void clear_dsp_irq1_pending(unsigned int irq)
{
	sys_write32(0x2, PENDING_FROM_DSP);
}

static inline void clear_dsp_all_irq_pending(void)
{
    sys_write32(0x3, PENDING_FROM_DSP);
}

static inline void dsp_powergate_enable(void)
{
    //sys_write32(sys_read32(PWRGATE_DIG) | (0x1 << 2), PWRGATE_DIG);
}

static inline void dsp_powergate_disable(void)
{
    //sys_write32(sys_read32(PWRGATE_DIG) & ~(0x1 << 2), PWRGATE_DIG);
}

static inline int do_request_dsp(int in_user)
{
    //clear info
    sys_write32(in_user, INFO_TO_DSP);

    // info
 	sys_write32(0, INT_TO_DSP);

	for (volatile int i = 0; i < 20; i ++) {
		;
	}

    sys_write32(1, INT_TO_DSP);

    return 0;
}

static inline void mcu_trigger_irq_to_dsp(void)
{
    // info
 	sys_write32(0, INT_TO_DSP);

	for (volatile int i = 0; i < 20; i ++) {
		;
	}
    sys_write32(1, INT_TO_DSP);
}

static inline void mcu_untrigger_irq_to_dsp(void)
{
    // info
    //sys_write32(0, INT_TO_DSP);
}

static inline int dsp_dump_info(void)
{
	int i = 0;

	printk("DSP_PAGE_ADDR0 0x%x \n",sys_read32(DSP_PAGE_ADDR0));
	printk("DSP_PAGE_ADDR1 0x%x \n",sys_read32(DSP_PAGE_ADDR0 + 4));
	printk("DSP_PAGE_ADDR2 0x%x \n",sys_read32(DSP_PAGE_ADDR0 + 8));
	printk("DSP_PAGE_ADDR3 0x%x \n",sys_read32(DSP_PAGE_ADDR0 + 12));
	printk("DSP_VCT_ADDR 0x%x \n",sys_read32(DSP_VCT_ADDR));
	printk("PENDING_FROM_DSP 0x%x \n",sys_read32(PENDING_FROM_DSP));
	printk("INFO_TO_DSP 0x%x \n",sys_read32(INFO_TO_DSP));

	printk("MRCR0 0x%x \n",sys_read32(MRCR0));
	printk("MRCR1 0x%x \n",sys_read32(MRCR1));
	printk("MRCR2 0x%x \n",sys_read32(MRCR2));
	printk("CMU_DEVCLKEN0 0x%x \n",sys_read32(CMU_DEVCLKEN0));
	printk("CMU_DEVCLKEN1 0x%x \n",sys_read32(CMU_DEVCLKEN1));
	printk("CMU_DEVCLKEN2 0x%x \n",sys_read32(CMU_DEVCLKEN2));
	printk("CMU_MEMCLKEN0 0x%x \n",sys_read32(CMU_MEMCLKEN0));
	printk("CMU_MEMCLKEN1 0x%x \n",sys_read32(CMU_MEMCLKEN1));
	printk("CMU_MEMCLKSRC0 0x%x \n",sys_read32(CMU_MEMCLKSRC0));
	printk("CMU_MEMCLKSRC1 0x%x \n",sys_read32(CMU_MEMCLKSRC1));
	printk("MEMORYCTL 0x%x \n",sys_read32(MEMORY_CTL));

	printk("PWRGATE_DIG 0x%x \n",sys_read32(PWRGATE_DIG));
	printk("CMU_AUDDSPCLK 0x%x \n",sys_read32(CMU_AUDDSPCLK));
	printk("COREPLL_CTL 0x%x \n",sys_read32(COREPLL_CTL));
	printk("CMU_SYSCLK 0x%x \n",sys_read32(CMU_SYSCLK));
	printk("AVDDLDO_CTL 0x%x \n",sys_read32(AVDDLDO_CTL));

	dsp_soc_release_mem(0);

	printk("debug info  -----------------\n");
	for( i = 0 ; i < 32; i++){
			if(i % 4 == 0 && i != 0){
				printk("\n");
			}
			printk(" 0x%08x ",*(uint32_t *)(DSP_DEBUG_REGION_REGISTER_BASE + i * 4));
	}
	printk("\n");

	printk("cmd buffer  -----------------\n");
	for( i = 0 ; i < 6; i++){
			if(i % 4 == 0 && i != 0){
				printk("\n");
			}
			printk(" 0x%08x ",*(uint32_t *)(DSP_MAILBOX_REG_BASE + i * 4));
	}
	printk("PTCM -----------------\n");
	for(i = 0 ; i < 128; i++){
			if(i % 3 == 0 && i != 0){
				printk("\n");
			}
			printk(" 0x%08x ",*(uint32_t *)(CPU_EXT_BASE + i * 4));
	}
	printk("\n");
	printk("DTCM -----------------\n");
	for(i = 0 ; i < 128; i++){
			if(i % 3 == 0 && i != 0){
				 printk("\n");
			}
			printk(" 0x%08x ",*(uint32_t *)(CPU_DTCM_BASE + i * 4));
	}
	printk("\n");
	printk("DSP BANK start -----------------\n");
	for(i = 0 ; i < 128; i++){
			printk(" 0x%08x ",*(uint32_t *)(CPU_EXT_BASE + i * 4));
			if(i % 3 == 0 && i != 0){
				printk("\n");
			}
	}
	return 0;
}
#endif /* SOC_DSP_H_ */
