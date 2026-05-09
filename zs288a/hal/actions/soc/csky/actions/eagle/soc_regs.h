/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file register address define for Actions SoC
 */

#ifndef	_ACTIONS_SOC_REGS_H_
#define	_ACTIONS_SOC_REGS_H_

#include "brom_interface.h"
#include <eagle.h>

/************************************************************
**		Register Base Define
*************************************************************
**/



#define RMU_REG_BASE				0xC0000000
#define UID_REG_BASE				0xC00000A0
#define CMUD_REG_BASE				0xC0001000
#define CMUA_REG_BASE				0xC0000100
#define PMU_REG_BASE				0xC0004000
#define GPIO_REG_BASE				0xC0068000
#define DMA_REG_BASE				0xC001c000


#define UART0_REG_BASE				0xC0038000
#define UART1_REG_BASE				0xC003C000
#define UART2_REG_BASE				0xC0040000


#define MEM_REG_BASE                0xC0010000
#define SE_REG_BASE                 0xC0020000

#define I2C0_REG_BASE				0xC0044000
#define I2C1_REG_BASE				0xC0048000


#define SPI0_REG_BASE				0xC0028000
//#define SPI1_REG_BASE				0xC002c000
#define SPI2_REG_BASE				0xC0030000


#define LCDC_REG_BASE               0xC0064000
#define IRC_REG_BASE				0xC008C000
#define BTC_REG_BASE                0x01100000
#define SD0_REG_BASE				0xC0054000
#define SD1_REG_BASE				0xC0058000
#define PWM_REG_BASE                0xC0060000
#define PWM_CLK0_BASE               (CMUD_REG_BASE+0x40)


/************************************************************
**		Register For CMU Analog
*************************************************************
**/
#define HOSC_CTL					(CMUA_REG_BASE + 0x00)
#define HOSCLDO_CTL					(CMUA_REG_BASE + 0x04)

#define RC4M_CTL					(CMUA_REG_BASE + 0x10)

#define AVDDLDO_CTL					(CMUA_REG_BASE + 0x20)
#define COREPLL_CTL					(CMUA_REG_BASE + 0x24)

#define SPLL_CTL					(CMUA_REG_BASE + 0x34)
#define AUDIO_PLL0_CTL				(CMUA_REG_BASE + 0x38)

#define COREPLL_DEBUG				(CMUA_REG_BASE + 0x44)

#define SPLL_DEBUG					(CMUA_REG_BASE + 0x54)
#define AUDIOPLL0_DEBUG				(CMUA_REG_BASE + 0x58)

#define RC32K_CTL					(CMUA_REG_BASE + 0x64)
#define RC32K_CAL					(CMUA_REG_BASE + 0x68)
#define RC32K_COUNT					(CMUA_REG_BASE + 0x6C)
#define HOSCOK_CTL					(CMUA_REG_BASE + 0x70)
#define HCL200K_CTL					(CMUA_REG_BASE + 0x74)
#define HGLFCLK_CTL					(CMUA_REG_BASE + 0x7C)

#define CMU_ANADEBUG				(CMUA_REG_BASE + 0x80)

#define UID0						(UID_REG_BASE + 0x0000)
#define UID1						(UID_REG_BASE + 0x0004)

/************************************************************
**		Register For CMU Digital
*************************************************************
**/
#define CMU_SYSCLK                                                        (CMUD_REG_BASE+0x0000)
#define CMU_DEVCLKEN0                                                     (CMUD_REG_BASE+0x0004)
#define CMU_DEVCLKEN1                                                     (CMUD_REG_BASE+0x0008)
#define CMU_DEVCLKEN2                                                     (CMUD_REG_BASE+0x000C)
#define CMU_SD0CLK                                                        (CMUD_REG_BASE+0x0010)
#define CMU_SD1CLK                                                        (CMUD_REG_BASE+0x0014)
#define CMU_SPI4CLK                                                       (CMUD_REG_BASE+0x001C)
#define CMU_SPI0CLK                                                       (CMUD_REG_BASE+0x0020)
#define CMU_SPI1CLK                                                       (CMUD_REG_BASE+0x0024)
#define CMU_SPI2CLK                                                       (CMUD_REG_BASE+0x0028)
#define CMU_SPI3CLK                                                       (CMUD_REG_BASE+0x002C)
#define CMU_LCDCLK                                                        (CMUD_REG_BASE+0x0030)
#define CMU_SEGLEDCLK                                                     (CMUD_REG_BASE+0x0034)
#define CMU_SECCLK                                                        (CMUD_REG_BASE+0x0048)
#define CMU_PWM0CLK                                                       (CMUD_REG_BASE+0x0050)
#define CMU_PWM1CLK                                                       (CMUD_REG_BASE+0x0054)
#define CMU_PWM2CLK                                                       (CMUD_REG_BASE+0x0058)
#define CMU_PWM3CLK                                                       (CMUD_REG_BASE+0x005C)
#define CMU_PWM4CLK                                                       (CMUD_REG_BASE+0x0060)
#define CMU_PWM5CLK                                                       (CMUD_REG_BASE+0x0064)
#define CMU_TIMER0CLK                                                     (CMUD_REG_BASE+0x0070)
#define CMU_TIMER1CLK                                                     (CMUD_REG_BASE+0x0074)
#define CMU_TIMER2CLK                                                     (CMUD_REG_BASE+0x0078)
#define CMU_TIMER3CLK                                                     (CMUD_REG_BASE+0x007c)
#define CMU_TIMER4CLK                                                     (CMUD_REG_BASE+0x0080)
#define CMU_TIMER5CLK                                                     (CMUD_REG_BASE+0x0084)
#define CMU_DSPTIMER6CLK                                                  (CMUD_REG_BASE+0x0088)
#define CMU_DSPTIMER7CLK                                                  (CMUD_REG_BASE+0x008C)
#define CMU_I2C0CLK                                                       (CMUD_REG_BASE+0x0090)
#define CMU_I2C1CLK                                                       (CMUD_REG_BASE+0x0094)
#define CMU_PMUWKUPCLK                                                    (CMUD_REG_BASE+0x00A0)
#define CMU_LRADC1CLK                                                     (CMUD_REG_BASE+0x00A4)
#define CMU_LRADC2CLK                                                     (CMUD_REG_BASE+0x00A8)
#define CMU_FMCLK                                                         (CMUD_REG_BASE+0x00AC)
#define CMU_WDCLK                                                         (CMUD_REG_BASE+0x00B0)
#define CMU_GPIOCLK                                                       (CMUD_REG_BASE+0x00B4)
#define CMU_IRCLK                                                         (CMUD_REG_BASE+0x00B8)
#define CMU_AUDDSPCLK                                                     (CMUD_REG_BASE+0x00BC)
#define CMU_ASRCCLK                                                       (CMUD_REG_BASE+0x00C0)
#define CMU_DACCLK                                                        (CMUD_REG_BASE+0x00C4)
#define CMU_ADCCLK                                                        (CMUD_REG_BASE+0x00C8)
#define CMU_DMICCLK                                                       (CMUD_REG_BASE+0x00CC)
#define CMU_I2SG0CLK                                                      (CMUD_REG_BASE+0x00D0)
#define CMU_I2SG1CLK                                                      (CMUD_REG_BASE+0x00D4)
#define CMU_I2SG2CLK                                                      (CMUD_REG_BASE+0x00D8)
#define CMU_I2SG3CLK                                                      (CMUD_REG_BASE+0x00DC)

#define CMU_I2STXCLK                                                      (CMUD_REG_BASE+0x00E8)
#define CMU_I2SRXCLK                                                      (CMUD_REG_BASE+0x00EC)
#define CMU_SPDIFTXCLK                                                    (CMUD_REG_BASE+0x00F0)
#define CMU_SPDIFRXCLK                                                    (CMUD_REG_BASE+0x00F4)
#define CMU_CECCLK                                                        (CMUD_REG_BASE+0x00F8)
#define CMU_REGDSPACCEN                                                   (CMUD_REG_BASE+0x00FC)
#define CMU_MEMCLKEN0                                                     (CMUD_REG_BASE+0x0100)
#define CMU_MEMCLKEN1                                                     (CMUD_REG_BASE+0x0104)

#define CMU_MEMCLKSRC0                                                    (CMUD_REG_BASE+0x0110)
#define CMU_MEMCLKSRC1                                                    (CMUD_REG_BASE+0x0114)

#define CMU_S1CLKCTL                                                      (CMUD_REG_BASE+0x0120)
#define CMU_S1BTCLKCTL                                                    (CMUD_REG_BASE+0x0124)
#define CMU_S3CLKCTL                                                      (CMUD_REG_BASE+0x0130)

#define CMU_DIGITALDEBUG                                                  (CMUD_REG_BASE+0x0180)
#define CMU_TST_CTL                                                       (CMUD_REG_BASE+0x0184)

/************************************************************
**		Register For RMU
*************************************************************
**/
#define RMU_MRCR0					(RMU_REG_BASE + 0x00)
#define RMU_MRCR1					(RMU_REG_BASE + 0x04)
#define RMU_MRCR2					(RMU_REG_BASE + 0x08)
#define RMU_RST_CTL					(RMU_REG_BASE + 0x10)

#define DSP_VCT_ADDR                (RMU_REG_BASE+0x00000080)
#define DSP_STATUS_EXT_CTL          (RMU_REG_BASE+0x00000084)


/************************************************************
**		Register For INTC
*************************************************************
**/
#define INTC_BASE					0xC0003000
#define INT_TO_DSP					(INTC_BASE+0x00000000)
#define INFO_TO_DSP					(INTC_BASE+0x00000004)
#define INT_TO_BT_CPU				(INTC_BASE+0x00000010)
#define INT_TO_BT1_CPU				(INTC_BASE+0x00000020)
#define PENDING_FROM_DSP			(INTC_BASE+0x00000014)
#define PENDING_FROM_BT_CPU         (INTC_BASE+0x0000001C)
#define PENDING_FROM_BT1_CPU        (INTC_BASE+0x00000024)
#define WAKE_UP_EN0  				(INTC_BASE+0x00000040)
#define WAKE_UP_EN1   				(INTC_BASE+0x00000044)
#define WAKE_UP_EN2   				(INTC_BASE+0x00000048)


/************************************************************
**		Register For MemoryCtrl
*************************************************************
**/
#define MEMORY_CTL					(MEM_REG_BASE)
/*fix build err, not exist*/
#define DSP_PAGE_ADDR0				(MEM_REG_BASE+0x00000080)
#define DSP_PAGE_ADDR1				(MEM_REG_BASE+0x00000084)
#define DSP_PAGE_ADDR2              (MEM_REG_BASE+0x00000088)
#define DSP_PAGE_ADDR3              (MEM_REG_BASE+0x0000008c)

/************************************************************
**		Register For WIO
*************************************************************
**/
#define WIO0_CTL					(GPIO_REG_BASE + 0x300)
#define WIO1_CTL					(GPIO_REG_BASE + 0x304)
#define WIO2_CTL					(GPIO_REG_BASE + 0x308)
#define WIO3_CTL					(GPIO_REG_BASE + 0x30c)
#define WIO4_CTL					(GPIO_REG_BASE + 0x310)


// brom api address
#define SPINOR_API_ADDR				(p_brom_api->p_spinor_api)


//--------------SPICACHE_Control_Register-------------------------------------------//
//--------------Register Address---------------------------------------//
#define     SPICACHE_Control_Register_BASE                                    0xC0014000
#define     SPICACHE_CTL                                                      (SPICACHE_Control_Register_BASE+0x0000)
#define     SPICACHE_INVALIDATE                                               (SPICACHE_Control_Register_BASE+0x0004)
#define     SPICACHE_TOTAL_MISS_COUNT                                         (SPICACHE_Control_Register_BASE+0x0010)
#define     SPICACHE_TOTAL_HIT_COUNT                                          (SPICACHE_Control_Register_BASE+0x0014)
#define     SPICACHE_PROFILE_INDEX_START                                      (SPICACHE_Control_Register_BASE+0x0018)
#define     SPICACHE_PROFILE_INDEX_END                                        (SPICACHE_Control_Register_BASE+0x001C)
#define     SPICACHE_RANGE_INDEX_MISS_COUNT                                   (SPICACHE_Control_Register_BASE+0x0020)
#define     SPICACHE_RANGE_INDEX_HIT_COUNT                                    (SPICACHE_Control_Register_BASE+0x0024)
#define     SPICACHE_PROFILE_ADDR_START                                       (SPICACHE_Control_Register_BASE+0x0028)
#define     SPICACHE_PROFILE_ADDR_END                                         (SPICACHE_Control_Register_BASE+0x002C)
#define     SPICACHE_RANGE_ADDR_MISS_COUNT                                    (SPICACHE_Control_Register_BASE+0x0030)
#define     SPICACHE_RANGE_ADDR_HIT_COUNT                                     (SPICACHE_Control_Register_BASE+0x0034)
#define     SPICACHE_DMA_READ_COUNT                                           (SPICACHE_Control_Register_BASE+0x0038)
#define     SPICACHE_SDMA_READ_COUNT                                          (SPICACHE_Control_Register_BASE+0x003C)
#define     SPICACHE_DE_READ_COUNT                                            (SPICACHE_Control_Register_BASE+0x0040)
#define     MAPPING_MISS_ADDR                                                 (SPICACHE_Control_Register_BASE+0x0060)



//--------------PMUVDD-------------------------------------------//
//--------------Register Address---------------------------------------//
#define     PMUVDD_BASE                                                       0xC0004000
#define     VOUT_CTL0                                                         (PMUVDD_BASE+0x00)
#define     VOUT_CTL1_S1                                                      (PMUVDD_BASE+0x04)
#define     VOUT_CTL1_S1M                                                     (PMUVDD_BASE+0x08)
#define     VOUT_CTL1_S3                                                      (PMUVDD_BASE+0X0C)
#define     PMU_DET                                                           (PMUVDD_BASE+0x10)
#define     PMU_INTMASK                                                       (PMUVDD_BASE+0x14)
#define     DCDC_VC18_CTL                                                     (PMUVDD_BASE+0x20)
#define     DCDC_VD12_CTL                                                     (PMUVDD_BASE+0x24)

#define     PWRGATE_DIG                                                       (PMUVDD_BASE+0x30)
#define     PWRGATE_DIG_ACK                                                   (PMUVDD_BASE+0x34)
#define		RAM_SHUTDOWN                               					      (PMUVDD_BASE+0x38)
#define 	RAM_DEEPSLEEP                              					      (PMUVDD_BASE+0x3C)
#define 	RAM_LIGHTSLEEP                              					  (PMUVDD_BASE+0x40)


//--------------PMUSVCC-------------------------------------------//
//--------------Register Address---------------------------------------//
#define     PMUSVCC_BASE                                                      PMUVDD_BASE
#define     BDG_CTL_SVCC                                                      (PMUSVCC_BASE+0x104)
#define     SYSTEM_SET_SVCC                                                   (PMUSVCC_BASE+0x108)
#define     POWER_CTL_SVCC                                                    (PMUSVCC_BASE+0x10C)
#define     WKEN_CTL_SVCC                                                     (PMUSVCC_BASE+0x110)
#define     WAKE_PD_SVCC                                                      (PMUSVCC_BASE+0x114)
#define     COUNTER8HZ_SVCC                                                   (PMUSVCC_BASE+0x118)
#define     ALARM8HZ_SVCC                                                     (PMUSVCC_BASE+0x11C)
#define     REG_BKUP_SVCC                                                     (PMUSVCC_BASE+0x120)


#define     PMUADC_BASE                                                      PMUVDD_BASE
#define 	PMUADC_CTL 	  													(PMUADC_BASE+0x200)
#define 	PMUADC_CTL1 	  												(PMUADC_BASE+0x200)
#define     PMUADCDIG_CTL1                                                  (PMUADC_BASE+0x204)
#define 	PMUADC_CTL2 	  												(PMUADC_BASE+0x208)
#define     PMUADCDIG_CTL2                                                  (PMUADC_BASE+0x20C)
#define     PMUADC_INTMASK                                                  (PMUADC_BASE+0x210)
#define     PMUADC_PD                                                       (PMUADC_BASE+0x214)
#define     BATADC_DATA                                                     (PMUADC_BASE+0x220)
#define     DC5VADC_DATA                                                    (PMUADC_BASE+0x224)
#define     VCCADC_DATA                                                     (PMUADC_BASE+0x228)
#define     SENSADC_DATA                                                    (PMUADC_BASE+0x22C)
#define     SVCCADC_DATA                                                    (PMUADC_BASE+0x230)
#define     LRADC1_DATA                                                     (PMUADC_BASE+0x234)
#define     LRADC2_DATA                                                     (PMUADC_BASE+0x238)
#define     LRADC3_DATA                                                     (PMUADC_BASE+0x23C)
#define     LRADC4_DATA                                                     (PMUADC_BASE+0x240)
#define     LRADC5_DATA                                                     (PMUADC_BASE+0x244)
#define     LRADC6_DATA                                                     (PMUADC_BASE+0x248)
#define     LRADC7_DATA                                                     (PMUADC_BASE+0x24C)
#define     LRADC8_DATA                                                     (PMUADC_BASE+0x250)
#define     LRADC9_DATA                                                     (PMUADC_BASE+0x254)
#define     LRADC10_DATA                                                    (PMUADC_BASE+0x258)
#define     LRADC11_DATA                                                    (PMUADC_BASE+0x26C)
#define     LRADC12_DATA                                                    (PMUADC_BASE+0x260)
#define     LRADC13_DATA                                                    (PMUADC_BASE+0x264)
#define     LRADC14_DATA                                                    (PMUADC_BASE+0x268)
#define     LRADC15_DATA                                                    (PMUADC_BASE+0x26C)


//#define     TCIP_BASE                                                         0xE000E000
#define     CORET_CSR                                                         (TCIP_BASE+0x00000010)
#define     CORET_RVR                                                         (TCIP_BASE+0x00000014)
#define     CORET_CVR                                                         (TCIP_BASE+0x00000018)
#define     CORE_CALIB                                                        (TCIP_BASE+0x0000001c)
#define     VIC_ISER0                                                         (TCIP_BASE+0x00000100)
#define     VIC_ISER1                                                         (TCIP_BASE+0x00000104)
#define     VIC_IWER0                                                         (TCIP_BASE+0x00000140)
#define     VIC_IWER1                                                         (TCIP_BASE+0x00000144)
#define     VIC_ICER0                                                         (TCIP_BASE+0x00000180)
#define     VIC_ICER1                                                         (TCIP_BASE+0x00000184)
#define     VIC_IWDR0                                                         (TCIP_BASE+0x000001c0)
#define     VIC_IWDR1                                                         (TCIP_BASE+0x000001c4)
#define     VIC_ISPR0                                                         (TCIP_BASE+0x00000200)
#define     VIC_ISPR1                                                         (TCIP_BASE+0x00000204)
#define     VIC_ICPR0                                                         (TCIP_BASE+0x00000280)
#define     VIC_ICPR1                                                         (TCIP_BASE+0x00000284)
#define     VIC_IABR0                                                         (TCIP_BASE+0x00000300)
#define     VIC_IABR1                                                         (TCIP_BASE+0x00000304)
#define     VIC_IPR0                                                          (TCIP_BASE+0x00000400)
#define     VIC_IPR1                                                          (TCIP_BASE+0x00000404)
#define     VIC_IPR2                                                          (TCIP_BASE+0x00000408)
#define     VIC_IPR3                                                          (TCIP_BASE+0x0000040c)
#define     VIC_IPR4                                                          (TCIP_BASE+0x00000410)
#define     VIC_IPR5                                                          (TCIP_BASE+0x00000414)
#define     VIC_IPR6                                                          (TCIP_BASE+0x00000418)
#define     VIC_IPR7                                                          (TCIP_BASE+0x0000041c)
#define     VIC_IPR8                                                          (TCIP_BASE+0x00000420)
#define     VIC_IPR9                                                          (TCIP_BASE+0x00000424)
#define     VIC_IPR10                                                         (TCIP_BASE+0x00000428)
#define     VIC_IPR11                                                         (TCIP_BASE+0x0000042c)
#define     VIC_IPR12                                                         (TCIP_BASE+0x00000430)
#define     VIC_IPR13                                                         (TCIP_BASE+0x00000434)
#define     VIC_IPR14                                                         (TCIP_BASE+0x00000438)
#define     VIC_IPR15                                                         (TCIP_BASE+0x0000043c)
#define     VIC_ISR                                                           (TCIP_BASE+0x00000c00)
#define     VIC_IPTR                                                          (TCIP_BASE+0x00000c04)


#define     TIMER_REGISTER_BASE                                               0xC000C100

/* For sys tick used */
#define     T0_CTL                                                            (TIMER_REGISTER_BASE+0x00)
#define     T0_VAL                                                            (TIMER_REGISTER_BASE+0x04)
#define     T0_CNT                                                            (TIMER_REGISTER_BASE+0x08)

/* For hrtimer used */
#define     T1_CTL                                                            (TIMER_REGISTER_BASE+0x20)
#define     T1_VAL                                                            (TIMER_REGISTER_BASE+0x24)
#define     T1_CNT                                                            (TIMER_REGISTER_BASE+0x28)

/* For system cycle used */
#define     T2_CTL                                                            (TIMER_REGISTER_BASE+0x40)
#define     T2_VAL                                                            (TIMER_REGISTER_BASE+0x44)
#define     T2_CNT                                                            (TIMER_REGISTER_BASE+0x48)

/* For T3 used */
#define     T3_CTL                                                            (TIMER_REGISTER_BASE+0x60)
#define     T3_VAL                                                            (TIMER_REGISTER_BASE+0x64)
#define     T3_CNT                                                            (TIMER_REGISTER_BASE+0x68)

/* For tws used */
#define     T4_CTL                                                            (TIMER_REGISTER_BASE+0x80)
#define     T4_VAL                                                            (TIMER_REGISTER_BASE+0x84)
#define     T4_CNT                                                            (TIMER_REGISTER_BASE+0x88)

#define     T5_CTL                                                            (TIMER_REGISTER_BASE+0xA0)
#define     T5_VAL                                                            (TIMER_REGISTER_BASE+0xA4)
#define     T5_CNT                                                            (TIMER_REGISTER_BASE+0xA8)

#define     RTC_REG_BASE      												  0xC000C000
#define     WD_CTL        													  (RTC_REG_BASE+0x20)
#define     HCL_CTL                                                           (RTC_REG_BASE+0x1D0)
#define     RTC_REMAIN0                                                       (RTC_REG_BASE+0x30)
#define     RTC_REMAIN1                                                       (RTC_REG_BASE+0x34)
#define     RTC_REMAIN2                                                       (RTC_REG_BASE+0x38)
#define     RTC_REMAIN3                                                       (RTC_REG_BASE+0x3C)
#define     RTC_REMAIN4                                                       (RTC_REG_BASE+0x40)
#define     RTC_REMAIN5                                                       (RTC_REG_BASE+0x44)

/* DAC control register */
#define     AUDIO_DAC_REG_BASE                                                0xC005C000
#define     AUDIO_DAC1_REG_BASE                                               0xC005C100

/* ADC control register  */
#define     AUDIO_ADC_REG_BASE                                                0xC005C300
/*fix build err, not exist*/
#define     ADC_REF_LDO_CTL                                                   (AUDIO_ADC_REG_BASE + 0x80)

/* I2STX control register */
#define     AUDIO_I2STX0_REG_BASE                                             0xC005C400

/* I2SRX control register */
#define     AUDIO_I2SRX0_REG_BASE                                             0xC005C900

/*spi0*/
#define     SPI0_REGISTER_BASE                                                SPI0_REG_BASE
#define     SPI0_CTL                                                          (SPI0_REGISTER_BASE+0x0000)
#define     SPI0_DELAYCHAIN                                                   (SPI0_REGISTER_BASE+0x0024)



/* uart */
#define UART0_CTL			(UART0_REG_BASE+0x00)
#define UART0_RXDAT			(UART0_REG_BASE+0x04)
#define UART0_TXDAT			(UART0_REG_BASE+0x08)
#define UART0_STA			(UART0_REG_BASE+0x0c)
#define UART0_BR			(UART0_REG_BASE+0x10)
#define UART0_CTL2			(UART0_REG_BASE+0x14)


#define UART1_CTL			(UART1_REG_BASE+0x00)
#define UART1_RXDAT			(UART1_REG_BASE+0x04)
#define UART1_TXDAT			(UART1_REG_BASE+0x08)
#define UART1_STA			(UART1_REG_BASE+0x0c)
#define UART1_BR			(UART1_REG_BASE+0x10)
#define UART1_CTL2			(UART1_REG_BASE+0x14)


#define UART2_CTL			(UART2_REG_BASE+0x00)
#define UART2_RXDAT			(UART2_REG_BASE+0x04)
#define UART2_TXDAT			(UART2_REG_BASE+0x08)
#define UART2_STA			(UART2_REG_BASE+0x0c)
#define UART2_BR			(UART2_REG_BASE+0x10)
#define UART2_CTL2			(UART2_REG_BASE+0x14)


// Interaction RAM
#define INTER_RAM_ADDR				(0x2FF18000)
#define DSP_SHARE_RAM_START_ADDR	(0x2FF1A000)		/* Confirm with DSP, not reflect in linker.ld, can't change */

#define INTER_RAM_SIZE				(DSP_SHARE_RAM_START_ADDR - INTER_RAM_ADDR)


#endif /* _ACTIONS_SOC_REGS_H_	*/
