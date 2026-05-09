/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file peripheral clock configuration macros for Actions SoC
 */

#ifndef	_ACTIONS_SOC_CLOCK_H_
#define	_ACTIONS_SOC_CLOCK_H_

#define SUPPORT_CLOCK_DEV_NUM (36)
#define CORE_CLOCK_DEFAULT_NOT_IN_DTS (MHZ(24))
#define SPINOR_CLOCK_DEFAULT_NOT_IN_DTS (MHZ(60))
#define SHARERAM_CLOCK_DEFAULT_NOT_IN_DTS (MHZ(24))

#define CONFIG_CMU_COREPLL_STEP (8)

/* Device Clock ID */
#define CLOCK_ID_DMA                0

#define CLOCK_ID_SD0                4
#define CLOCK_ID_SD1                5
#define CLOCK_ID_SPI0               6

#define CLOCK_ID_SPI2               8
#define CLOCK_ID_SPI3               9

#define CLOCK_ID_SPI0CACHE          12

#define CLOCK_ID_USB0				14
#define CLOCK_ID_USB0H				15
#define CLOCK_ID_USB1				16
#define CLOCK_ID_USB1H				17
#define CLOCK_ID_LCD                18
#define CLOCK_ID_SEGLED				19

#define CLOCK_ID_SE                 22

#define CLOCK_ID_BTHUB_CK32K768     24
#define CLOCK_ID_BTHUB_RC4M         25
#define CLOCK_ID_BTHUB_HOSC         26
#define CLOCK_ID_BTHUB_RC32K        28
#define CLOCK_ID_BTHUB_SPLLM        29

#define CLOCK_ID_PWM0               (0+32)
#define CLOCK_ID_PWM1               (1+32)
#define CLOCK_ID_PWM2               (2+32)
#define CLOCK_ID_PWM3               (3+32)
#define CLOCK_ID_PWM4               (4+32)
#define CLOCK_ID_PWM5               (5+32)

#define CLOCK_ID_TIMER0             (8+32)
#define CLOCK_ID_TIMER1             (9+32)
#define CLOCK_ID_TIMER2             (10+32)
#define CLOCK_ID_TIMER3             (11+32)
#define CLOCK_ID_TIMER4             (12+32)
#define CLOCK_ID_TIMER5             (13+32)

#define CLOCK_ID_UART0              (16+32)
#define CLOCK_ID_UART1              (17+32)
#define CLOCK_ID_UART2              (18+32)

#define CLOCK_ID_I2C0               (20+32)
#define CLOCK_ID_I2C1               (21+32)

#define CLOCK_ID_FM                 (23+32)
#define CLOCK_ID_EFUSE              (24+32)
#define CLOCK_ID_LRADC              (25+32)
#define CLOCK_ID_LRADC2             (26+32)
#define CLOCK_ID_AVS                (27+32)
#define CLOCK_ID_IRC                (28+32)
#define CLOCK_ID_GPIO               (29+32)
#define CLOCK_ID_32MOUT             (30+32)
#define CLOCK_ID_32KOUT             (31+32)

#define CLOCK_ID_DSP                (0+64)
#define CLOCK_ID_DSP_DMA            (1+64)
#define CLOCK_ID_DSP_TIMER6         (2+64)
#define CLOCK_ID_DSP_TIMER7         (3+64)
#define CLOCK_ID_ASRC               (4+64)
#define CLOCK_ID_DAC                (5+64)
#define CLOCK_ID_ADC                (6+64)

#define CLOCK_ID_I2STX0             (8+64)
#define CLOCK_ID_I2STX1             (9+64)

#define CLOCK_ID_I2SRX0             (16+64)
#define CLOCK_ID_I2SRX1             (17+64)

#define CLOCK_ID_SPDIFTX            (24+64)
#define CLOCK_ID_SPDIFRX            (25+64)
#define CLOCK_ID_SPDIFRXSRD         (26+64)

#define CLOCK_ID_CEC                (28+64)

#define CLOCK_ID_MAX_ID             (31+64)

/* Memory ID */
#define MEMORY_ID_BASE           				(CLOCK_ID_MAX_ID + 1)				/* 96 */
#define MEMORY_ID_ROM 							(MEMORY_ID_BASE + 0)				/* 96 */
#define MEMORY_ID_RAM0							(MEMORY_ID_BASE + 1)				/* 97 */
#define MEMORY_ID_RAM1							(MEMORY_ID_BASE + 2)				/* 98 */
#define MEMORY_ID_RAM2							(MEMORY_ID_BASE + 3)
#define MEMORY_ID_RAM3							(MEMORY_ID_BASE + 4)
#define MEMORY_ID_RAM4							(MEMORY_ID_BASE + 5)
#define MEMORY_ID_RAM5							(MEMORY_ID_BASE + 6)
#define MEMORY_ID_RAM6							(MEMORY_ID_BASE + 7)
#define MEMORY_ID_RAM7							(MEMORY_ID_BASE + 8)
#define MEMORY_ID_RAM8							(MEMORY_ID_BASE + 9)
#define MEMORY_ID_RAM9							(MEMORY_ID_BASE + 11)
#define MEMORY_ID_RAM10							(MEMORY_ID_BASE + 13)
#define MEMORY_ID_RAM11							(MEMORY_ID_BASE + 15)
#define MEMORY_ID_RAM12							(MEMORY_ID_BASE + 17)
#define MEMORY_ID_RAM13							(MEMORY_ID_BASE + 19)
#define MEMORY_ID_SHARERAM						(MEMORY_ID_BASE + 25)
#define MEMORY_ID_SPI0CACHE  					(MEMORY_ID_BASE + 30)

#define MEMORY_ID_AUDDSPROM						(MEMORY_ID_BASE + 32)
#define MEMORY_ID_ASRCROM0						(MEMORY_ID_BASE + 32 + 6)
#define MEMORY_ID_ASRCROM1						(MEMORY_ID_BASE + 32 + 7)
#define MEMORY_ID_BT0ROMRAM						(MEMORY_ID_BASE + 32 + 8)
#define MEMORY_ID_USB0RAM						(MEMORY_ID_BASE + 32 + 16)
#define MEMORY_ID_USB1RAM						(MEMORY_ID_BASE + 32 + 24)

#define MEMORY_ID_MAX_ID (MEMORY_ID_BASE + 63)

/* ClockSRC ID */
#define CLOCKSRC_ID_BASE 							(MEMORY_ID_MAX_ID + 1)
#define CLOCKSRC_ID_CPU								(CLOCKSRC_ID_BASE + 0) /* 160 */
#define CLOCKSRC_ID_CK32K768						(CLOCKSRC_ID_BASE + 1)
#define CLOCKSRC_ID_RC32K							(CLOCKSRC_ID_BASE + 2)
#define CLOCKSRC_ID_RC4M							(CLOCKSRC_ID_BASE + 3)
#define CLOCKSRC_ID_HOSC 							(CLOCKSRC_ID_BASE + 4)
#define CLOCKSRC_ID_RC64M 							(CLOCKSRC_ID_BASE + 5)
#define CLOCKSRC_ID_COREPLL 						(CLOCKSRC_ID_BASE + 6)
#define CLOCKSRC_ID_AUDIOPLL0 						(CLOCKSRC_ID_BASE + 9)
#define CLOCKSRC_ID_SPLL                            (CLOCKSRC_ID_BASE + 11)
#define CLOCKSRC_ID_SPLL48M                         (CLOCKSRC_ID_BASE + 12)

#define CLOCKSRC_ID_MAX_ID CLOCKSRC_ID_SPLL48M

#define CLOCK_ID_CPU 255

/******************************************************************************************
*		CMU Analog Register Define 
*******************************************************************************************
**/

//--------------Bits Location------------------------------------------//
#define     HOSC_CTL_HOSC_CAPTUNE_DONE                                        30
#define     HOSC_CTL_HOSC_GMTUNE_DONE                                         29
#define     HOSC_CTL_HOSC_READY                                               28
#define     HOSC_CTL_HOSC_READY_TIME_SET_e                                    27
#define     HOSC_CTL_HOSC_READY_TIME_SET_SHIFT                                26
#define     HOSC_CTL_HOSC_READY_TIME_SET_MASK                                 (0x3<<26)
#define     HOSC_CTL_HOSC_READY_EN                                            25
#define     HOSC_CTL_HOSC_CAP_e                                               24
#define     HOSC_CTL_HOSC_CAP_SHIFT                                           17
#define     HOSC_CTL_HOSC_CAP_MASK                                            (0xFF<<17)
#define     HOSC_CTL_HOSC_CAPTUNE_EN                                          16
#define     HOSC_CTL_HOSC_AMPLMT_e                                            14
#define     HOSC_CTL_HOSC_AMPLMT_SHIFT                                        13
#define     HOSC_CTL_HOSC_AMPLMT_MASK                                         (0x3<<13)
#define     HOSC_CTL_HOSC_AMPLMT_EN                                           12
#define     HOSC_CTL_HOSC_GM_e                                                11
#define     HOSC_CTL_HOSC_GM_SHIFT                                            9
#define     HOSC_CTL_HOSC_GM_MASK                                             (0x7<<9)
#define     HOSC_CTL_HOSC_GMTUNE_EN                                           8
#define     HOSC_CTL_HOSC_VDD_SEL                                             5
#define     HOSC_CTL_HOSC_BUF_SEL                                             4
#define     HOSC_CTL_HOSC_GMTUNE_TIME_SET_e                                   3
#define     HOSC_CTL_HOSC_GMTUNE_TIME_SET_SHIFT                               2
#define     HOSC_CTL_HOSC_GMTUNE_TIME_SET_MASK                                (0x3<<2)
#define     HOSC_CTL_OSCVDD0_PMOD                                             1

#define     HOSCLDO_CTL_OSCVDD0_PD_BIASSET                                    5
#define     HOSCLDO_CTL_OSCVDD0_PD                                            4
#define     HOSCLDO_CTL_OSCVDD0_VSET_e                                        3
#define     HOSCLDO_CTL_OSCVDD0_VSET_SHIFT                                    2
#define     HOSCLDO_CTL_OSCVDD0_VSET_MASK                                     (0x3<<2)
#define     HOSCLDO_CTL_OSCVDD0_EN                                            0

#define     RC4M_CTL_RC4M_OPTION_e                                            31
#define     RC4M_CTL_RC4M_OPTION_SHIFT                                        9
#define     RC4M_CTL_RC4M_OPTION_MASK                                         (0x7FFFFF<<9)
#define     RC4M_CTL_RC4M_IBIAS_e                                             8
#define     RC4M_CTL_RC4M_IBIAS_SHIFT                                         7
#define     RC4M_CTL_RC4M_IBIAS_MASK                                          (0x3<<7)
#define     RC4M_CTL_RC4M_FRQSET_e                                            6
#define     RC4M_CTL_RC4M_FRQSET_SHIFT                                        1
#define     RC4M_CTL_RC4M_FRQSET_MASK                                         (0x3F<<1)

#define     AVDDLDO_CTL_AVDD_PD_BIASSET                                       5
#define     AVDDLDO_CTL_AVDD_PD_EN                                            4
#define     AVDDLDO_CTL_AVDD_VSET_e                                           3
#define     AVDDLDO_CTL_AVDD_VSET_SHIFT                                       2
#define     AVDDLDO_CTL_AVDD_VSET_MASK                                        (0x3<<2)
#define     AVDDLDO_CTL_AVDD_EN                                               0

#define     COREPLL_CTL_COREPLLPMD                                            BIT(8)
#define     COREPLL_CTL_COREPLLEN                                             BIT(7)
#define     COREPLL_CTL_COREPLLSCORE_e                                        6
#define     COREPLL_CTL_COREPLLSCORE_SHIFT                                    0
#define     COREPLL_CTL_COREPLLSCORE_MASK                                     (0x7F<<0)

#define     SPLL_CTL_SPLL_LOCK                                                BIT(8)
#define     SPLL_CTL_SPLL48M_EN                                               BIT(1)
#define     SPLL_CTL_SPLL_EN                                                  BIT(0)

#define     AUDIOPLL0_CTL_BCLKSRC_e                                           15
#define     AUDIOPLL0_CTL_BCLKSRC_SHIFT                                       13
#define     AUDIOPLL0_CTL_BCLKSRC_MASK                                        (0x7<<13)
#define     AUDIOPLL0_CTL_AUDIOPLLSRC                                         12
#define     AUDIOPLL0_CTL_AUDPLL_LOCK                                         8
#define     AUDIOPLL0_CTL_AUDPLLEN                                            7
#define     AUDIOPLL0_CTL_AUDPLL_MODE                                         6
#define     AUDIOPLL0_CTL_AUDPLL_APS_e                                        5
#define     AUDIOPLL0_CTL_AUDPLL_APS_SHIFT                                    0
#define     AUDIOPLL0_CTL_AUDPLL_APS_MASK                                     (0x3F<<0)

#define     COREPLL_DEBUG_COREPLL_FORCE_VC                                    31
#define     COREPLL_DEBUG_COREPLL_SET_VC_e                                    30
#define     COREPLL_DEBUG_COREPLL_SET_VC_SHIFT                                29
#define     COREPLL_DEBUG_COREPLL_SET_VC_MASK                                 (0x3<<29)
#define     COREPLL_DEBUG_COREPLL_POSTDIV_e                                   28
#define     COREPLL_DEBUG_COREPLL_POSTDIV_SHIFT                               26
#define     COREPLL_DEBUG_COREPLL_POSTDIV_MASK                                (0x7<<26)
#define     COREPLL_DEBUG_COREPLL_VCOV2I_CTL_e                                25
#define     COREPLL_DEBUG_COREPLL_VCOV2I_CTL_SHIFT                            24
#define     COREPLL_DEBUG_COREPLL_VCOV2I_CTL_MASK                             (0x3<<24)
#define     COREPLL_DEBUG_COREPLL_KINCTRL_e                                   23
#define     COREPLL_DEBUG_COREPLL_KINCTRL_SHIFT                               21
#define     COREPLL_DEBUG_COREPLL_KINCTRL_MASK                                (0x7<<21)
#define     COREPLL_DEBUG_COREPLL_CALEN                                       20
#define     COREPLL_DEBUG_COREPLL_REFDIV_e                                    19
#define     COREPLL_DEBUG_COREPLL_REFDIV_SHIFT                                18
#define     COREPLL_DEBUG_COREPLL_REFDIV_MASK                                 (0x3<<18)
#define     COREPLL_DEBUG_COREPLL_VCTESTEN                                    17
#define     COREPLL_DEBUG_COREPLL_BYPASS                                      16
#define     COREPLL_DEBUG_COREPLL_SAFETUNE_EN                                 15
#define     COREPLL_DEBUG_SSC_EN                                              14
#define     COREPLL_DEBUG_SSC_CAL                                             13
#define     COREPLL_DEBUG_SDM_ORDER                                           12
#define     COREPLL_DEBUG_HNUM_e                                              11
#define     COREPLL_DEBUG_HNUM_SHIFT                                          9
#define     COREPLL_DEBUG_HNUM_MASK                                           (0x7<<9)
#define     COREPLL_DEBUG_FSTEP_e                                             6
#define     COREPLL_DEBUG_FSTEP_SHIFT                                         1
#define     COREPLL_DEBUG_FSTEP_MASK                                          (0x3F<<1)
#define     COREPLL_DEBUG_FCODE_EXT_EN                                        0

#define     SPLL_DEBUG_SPLL_IB_e                                              14
#define     SPLL_DEBUG_SPLL_IB_SHIFT                                          13
#define     SPLL_DEBUG_SPLL_IB_MASK                                           (0x3<<13)
#define     SPLL_DEBUG_SPLL_ICPS_e                                            12
#define     SPLL_DEBUG_SPLL_ICPS_SHIFT                                        11
#define     SPLL_DEBUG_SPLL_ICPS_MASK                                         (0x3<<11)
#define     SPLL_DEBUG_SPLL_RS_e                                              10
#define     SPLL_DEBUG_SPLL_RS_SHIFT                                          9
#define     SPLL_DEBUG_SPLL_RS_MASK                                           (0x3<<9)
#define     SPLL_DEBUG_SPLL_BYPASS                                            8
#define     SPLL_DEBUG_SPLL_CHP_CTL_e                                         7
#define     SPLL_DEBUG_SPLL_CHP_CTL_SHIFT                                     6
#define     SPLL_DEBUG_SPLL_CHP_CTL_MASK                                      (0x3<<6)
#define     SPLL_DEBUG_SPLL_VCO_CTL_e                                         5
#define     SPLL_DEBUG_SPLL_VCO_CTL_SHIFT                                     4
#define     SPLL_DEBUG_SPLL_VCO_CTL_MASK                                      (0x3<<4)
#define     SPLL_DEBUG_SPLL_SET_VC_e                                          3
#define     SPLL_DEBUG_SPLL_SET_VC_SHIFT                                      2
#define     SPLL_DEBUG_SPLL_SET_VC_MASK                                       (0x3<<2)
#define     SPLL_DEBUG_SPLL_FORCE_VC                                          1
#define     SPLL_DEBUG_SPLL_VCTEST_EN                                         0

#define     AUDIOPLL0_DEBUG_AUDPLL_IB_e                                       18
#define     AUDIOPLL0_DEBUG_AUDPLL_IB_SHIFT                                   17
#define     AUDIOPLL0_DEBUG_AUDPLL_IB_MASK                                    (0x3<<17)
#define     AUDIOPLL0_DEBUG_AUDPLL_SDM_BYPASS                                 16
#define     AUDIOPLL0_DEBUG_AUDPLL_SDM_ORDER                                  15
#define     AUDIOPLL0_DEBUG_AUDPLL_FRAC_MODE                                  14
#define     AUDIOPLL0_DEBUG_AUDPLL_ICPI_EN                                    13
#define     AUDIOPLL0_DEBUG_AUDPLL_CS_e                                       12
#define     AUDIOPLL0_DEBUG_AUDPLL_CS_SHIFT                                   11
#define     AUDIOPLL0_DEBUG_AUDPLL_CS_MASK                                    (0x3<<11)
#define     AUDIOPLL0_DEBUG_AUDPLL_R3_e                                       10
#define     AUDIOPLL0_DEBUG_AUDPLL_R3_SHIFT                                   9
#define     AUDIOPLL0_DEBUG_AUDPLL_R3_MASK                                    (0x3<<9)
#define     AUDIOPLL0_DEBUG_AUDPLL_RS_e                                       8
#define     AUDIOPLL0_DEBUG_AUDPLL_RS_SHIFT                                   7
#define     AUDIOPLL0_DEBUG_AUDPLL_RS_MASK                                    (0x3<<7)
#define     AUDIOPLL0_DEBUG_AUDPLL_ICPS_e                                     6
#define     AUDIOPLL0_DEBUG_AUDPLL_ICPS_SHIFT                                 5
#define     AUDIOPLL0_DEBUG_AUDPLL_ICPS_MASK                                  (0x3<<5)
#define     AUDIOPLL0_DEBUG_AUDPLL_BYPASS                                     4
#define     AUDIOPLL0_DEBUG_AUDPLL_SET_VC_e                                   3
#define     AUDIOPLL0_DEBUG_AUDPLL_SET_VC_SHIFT                               2
#define     AUDIOPLL0_DEBUG_AUDPLL_SET_VC_MASK                                (0x3<<2)
#define     AUDIOPLL0_DEBUG_AUDPLL_FORCE_VC                                   1
#define     AUDIOPLL0_DEBUG_AUDPLL_VCTEST_EN                                  0

#define     RC32K_CTL_RC32K_IBIAS_e                                           8
#define     RC32K_CTL_RC32K_IBIAS_SHIFT                                       7
#define     RC32K_CTL_RC32K_IBIAS_MASK                                        (0x3<<7)
#define     RC32K_CTL_RC32K_FRQSET_e                                          6
#define     RC32K_CTL_RC32K_FRQSET_SHIFT                                      1
#define     RC32K_CTL_RC32K_FRQSET_MASK                                       (0x3F<<1)

#define     RC32K_CAL_CALCYCLE_e                                              23
#define     RC32K_CAL_CALCYCLE_SHIFT                                          8
#define     RC32K_CAL_CALCYCLE_MASK                                           (0xFFFF<<8)
#define     RC32K_CAL_CALDONE                                                 BIT(4)
#define     RC32K_CAL_CALSRC                                                  BIT(1)
#define     RC32K_CAL_CALEN                                                   BIT(0)

#define     RC32K_COUNT_CALCOUNT_e                                            31
#define     RC32K_COUNT_CALCOUNT_SHIFT                                        0
#define     RC32K_COUNT_CALCOUNT_MASK                                         (0xFFFFFFFF<<0)

#define     HOSCOK_CTL_OSCVDD_OK                                              17
#define     HOSCOK_CTL_HOSC_OK                                                16
#define     HOSCOK_CTL_16M_COUNT_DELAY_e                                      12
#define     HOSCOK_CTL_16M_COUNT_DELAY_SHIFT                                  10
#define     HOSCOK_CTL_16M_COUNT_DELAY_MASK                                   (0x7<<10)
#define     HOSCOK_CTL_16M_COUNT_INTERVAL_e                                   9
#define     HOSCOK_CTL_16M_COUNT_INTERVAL_SHIFT                               8
#define     HOSCOK_CTL_16M_COUNT_INTERVAL_MASK                                (0x3<<8)
#define     HOSCOK_CTL_16M_COUNT_REPEAT_e                                     7
#define     HOSCOK_CTL_16M_COUNT_REPEAT_SHIFT                                 6
#define     HOSCOK_CTL_16M_COUNT_REPEAT_MASK                                  (0x3<<6)
#define     HOSCOK_CTL_16M_COUNT_DIFFER_e                                     5
#define     HOSCOK_CTL_16M_COUNT_DIFFER_SHIFT                                 4
#define     HOSCOK_CTL_16M_COUNT_DIFFER_MASK                                  (0x3<<4)
#define     HOSCOK_CTL_HOSCOK_DELAY_e                                         3
#define     HOSCOK_CTL_HOSCOK_DELAY_SHIFT                                     2
#define     HOSCOK_CTL_HOSCOK_DELAY_MASK                                      (0x3<<2)
#define     HOSCOK_CTL_HOSCOK_SRC_e                                           1
#define     HOSCOK_CTL_HOSCOK_SRC_SHIFT                                       0
#define     HOSCOK_CTL_HOSCOK_SRC_MASK                                        (0x3<<0)

#define     HCL200K_CTL_HCL_SC_VALUE_e                                        31
#define     HCL200K_CTL_HCL_SC_VALUE_SHIFT                                    18
#define     HCL200K_CTL_HCL_SC_VALUE_MASK                                     (0x3FFF<<18)
#define     HCL200K_CTL_HCL_BUSY                                              17
#define     HCL200K_CTL_HCL_TIMEOUT_STA                                       16
#define     HCL200K_CTL_HCL_TIMEOUT_SEL_e                                     15
#define     HCL200K_CTL_HCL_TIMEOUT_SEL_SHIFT                                 14
#define     HCL200K_CTL_HCL_TIMEOUT_SEL_MASK                                  (0x3<<14)
#define     HCL200K_CTL_HCL_HC_VALUE_e                                        13
#define     HCL200K_CTL_HCL_HC_VALUE_SHIFT                                    8
#define     HCL200K_CTL_HCL_HC_VALUE_MASK                                     (0x3F<<8)
#define     HCL200K_CTL_HCL_INTERVAL_e                                        7
#define     HCL200K_CTL_HCL_INTERVAL_SHIFT                                    4
#define     HCL200K_CTL_HCL_INTERVAL_MASK                                     (0xF<<4)
#define     HCL200K_CTL_HCL_TIME_e                                            3
#define     HCL200K_CTL_HCL_TIME_SHIFT                                        2
#define     HCL200K_CTL_HCL_TIME_MASK                                         (0x3<<2)
#define     HCL200K_CTL_HCL_SC_MODE                                           1
#define     HCL200K_CTL_HCL_HC_EN                                             0

#define     HGLFCLK_CTL_CK32K768SRC                                           1
#define     HGLFCLK_CTL_HGLFCLKEN                                             0

#define     CMU_ANADEBUG_CLK_COUNT_SRC_e                                      23
#define     CMU_ANADEBUG_CLK_COUNT_SRC_SHIFT                                  20
#define     CMU_ANADEBUG_CLK_COUNT_SRC_MASK                                   (0xF<<20)
#define     CMU_ANADEBUG_CLK_COUNT_PREDIV                                     19
#define     CMU_ANADEBUG_CLK_COUNT_EN                                         18
#define     CMU_ANADEBUG_DBG_TST_EN                                           16
#define     CMU_ANADEBUG_CMU_TST_A0D1                                         15
#define     CMU_ANADEBUG_DBG_TST_DIV_e                                        14
#define     CMU_ANADEBUG_DBG_TST_DIV_SHIFT                                    12
#define     CMU_ANADEBUG_DBG_TST_DIV_MASK                                     (0x7<<12)
#define     CMU_ANADEBUG_CMU_TST_SEL_e                                        11
#define     CMU_ANADEBUG_CMU_TST_SEL_SHIFT                                    8
#define     CMU_ANADEBUG_CMU_TST_SEL_MASK                                     (0xF<<8)
#define     CMU_ANADEBUG_TST_ANA_SEL_e                                        7
#define     CMU_ANADEBUG_TST_ANA_SEL_SHIFT                                    5
#define     CMU_ANADEBUG_TST_ANA_SEL_MASK                                     (0x7<<5)
#define     CMU_ANADEBUG_CMU_DEBUG_SEL_e                                      4
#define     CMU_ANADEBUG_CMU_DEBUG_SEL_SHIFT                                  0
#define     CMU_ANADEBUG_CMU_DEBUG_SEL_MASK                                   (0x1F<<0)

/******************************************************************************************
*		CMU Digital Register Define 
*******************************************************************************************
**/

#define     CMU_SYSCLK_CORE_DEEPSLP_DIS                                       25
#define     CMU_SYSCLK_AHBCLKDIV_e                                            9
#define     CMU_SYSCLK_AHBCLKDIV_SHIFT                                        8
#define     CMU_SYSCLK_AHBCLKDIV_MASK                                         (0x3<<8)
#define     CMU_SYSCLK_CPUCLKDIV_e                                            7
#define     CMU_SYSCLK_CPUCLKDIV_SHIFT                                        4
#define     CMU_SYSCLK_CPUCLKDIV_MASK                                         (0xF<<4)
#define     CMU_SYSCLK_CORECLKSRC_e                                           2
#define     CMU_SYSCLK_CORECLKSRC_SHIFT                                       0
#define     CMU_SYSCLK_CORECLKSRC_MASK                                        (0x7<<0)

#define     CMU_DEVCLKEN0_BTHUB_SPLLMEN                                       29
#define     CMU_DEVCLKEN0_BTHUB_RC32KEN                                       28
#define     CMU_DEVCLKEN0_BTHUB_HOSCEN                                        26
#define     CMU_DEVCLKEN0_BTHUB_RC4MEN                                        25
#define     CMU_DEVCLKEN0_BTHUB_CK32K768EN                                    24
#define     CMU_DEVCLKEN0_SECLKEN                                             22
#define     CMU_DEVCLKEN0_SEGLEDCLKEN                                         19
#define     CMU_DEVCLKEN0_LCDCLKEN                                            18
#define     CMU_DEVCLKEN0_USB1HCLKEN                                          17
#define     CMU_DEVCLKEN0_USB1CLKEN                                           16
#define     CMU_DEVCLKEN0_USB0HCLKEN                                          15
#define     CMU_DEVCLKEN0_USB0CLKEN                                           14
#define     CMU_DEVCLKEN0_SPI0CACHECLKEN                                      12
#define     CMU_DEVCLKEN0_SPI3CLKEN                                           9
#define     CMU_DEVCLKEN0_SPI2CLKEN                                           8
#define     CMU_DEVCLKEN0_SPI0CLKEN                                           6
#define     CMU_DEVCLKEN0_SD1CLKEN                                            5
#define     CMU_DEVCLKEN0_SD0CLKEN                                            4
#define     CMU_DEVCLKEN0_DMACLKEN                                            0

#define     CMU_DEVCLKEN1_CLK32KOUTEN                                         31
#define     CMU_DEVCLKEN1_CLK32MOUTEN                                         30
#define     CMU_DEVCLKEN1_GPIOCLKEN                                           29
#define     CMU_DEVCLKEN1_IRCLKEN                                             28
#define     CMU_DEVCLKEN1_AVSCLKEN                                            27
#define     CMU_DEVCLKEN1_LRADC2CLKEN                                         26
#define     CMU_DEVCLKEN1_LRADCCLKEN                                          25
#define     CMU_DEVCLKEN1_EFUSECLKEN                                          24
#define     CMU_DEVCLKEN1_FMCLKEN                                             23
#define     CMU_DEVCLKEN1_I2C1CLKEN                                           21
#define     CMU_DEVCLKEN1_I2C0CLKEN                                           20
#define     CMU_DEVCLKEN1_UART2CLKEN                                          18
#define     CMU_DEVCLKEN1_UART1CLKEN                                          17
#define     CMU_DEVCLKEN1_UART0CLKEN                                          16
#define     CMU_DEVCLKEN1_TIMER5CLKEN                                         13
#define     CMU_DEVCLKEN1_TIMER4CLKEN                                         12
#define     CMU_DEVCLKEN1_TIMER3CLKEN                                         11
#define     CMU_DEVCLKEN1_TIMER2CLKEN                                         10
#define     CMU_DEVCLKEN1_TIMER1CLKEN                                         9
#define     CMU_DEVCLKEN1_TIMER0CLKEN                                         8
#define     CMU_DEVCLKEN1_PWM5CLKEN                                           5
#define     CMU_DEVCLKEN1_PWM4CLKEN                                           4
#define     CMU_DEVCLKEN1_PWM3CLKEN                                           3
#define     CMU_DEVCLKEN1_PWM2CLKEN                                           2
#define     CMU_DEVCLKEN1_PWM1CLKEN                                           1
#define     CMU_DEVCLKEN1_PWM0CLKEN                                           0

#define     CMU_DEVCLKEN2_CECCLKEN                                            28
#define     CMU_DEVCLKEN2_SPDIFSRDCLKEN                                       26
#define     CMU_DEVCLKEN2_SPDIFRXCLKEN                                        25
#define     CMU_DEVCLKEN2_SPDIFTXCLKEN                                        24
#define     CMU_DEVCLKEN2_I2SRX1CLKEN                                         17
#define     CMU_DEVCLKEN2_I2SRX0CLKEN                                         16
#define     CMU_DEVCLKEN2_I2STX1CLKEN                                         9
#define     CMU_DEVCLKEN2_I2STX0CLKEN                                         8
#define     CMU_DEVCLKEN2_ADCCLKEN                                            6
#define     CMU_DEVCLKEN2_DACCLKEN                                            5
#define     CMU_DEVCLKEN2_ASRCCLKEN                                           4
#define     CMU_DEVCLKEN2_AUDDSPTIMER7CLKEN                                   3
#define     CMU_DEVCLKEN2_AUDDSPTIMER6CLKEN                                   2
#define     CMU_DEVCLKEN2_AUDDSPDMACLKEN                                      1
#define     CMU_DEVCLKEN2_AUDDSPCLKEN                                         0

#define     CMU_SD0CLK_SD0CLKSRC_e                                            9
#define     CMU_SD0CLK_SD0CLKSRC_SHIFT                                        8
#define     CMU_SD0CLK_SD0CLKSRC_MASK                                         (0x3<<8)
#define     CMU_SD0CLK_SD0CLKPOSTDIV                                          6
#define     CMU_SD0CLK_SD0CLKDIV_e                                            3
#define     CMU_SD0CLK_SD0CLKDIV_SHIFT                                        0
#define     CMU_SD0CLK_SD0CLKDIV_MASK                                         (0xF<<0)

#define     CMU_SD1CLK_SD1CLKSRC_e                                            9
#define     CMU_SD1CLK_SD1CLKSRC_SHIFT                                        8
#define     CMU_SD1CLK_SD1CLKSRC_MASK                                         (0x3<<8)
#define     CMU_SD1CLK_SD1CLKPOSTDIV                                          6
#define     CMU_SD1CLK_SD1CLKDIV_e                                            3
#define     CMU_SD1CLK_SD1CLKDIV_SHIFT                                        0
#define     CMU_SD1CLK_SD1CLKDIV_MASK                                         (0xF<<0)

#define     CMU_SPI0CLK_SPI0MODE                                              12
#define     CMU_SPI0CLK_SPI0CLKSRC_e                                          9
#define     CMU_SPI0CLK_SPI0CLKSRC_SHIFT                                      8
#define     CMU_SPI0CLK_SPI0CLKSRC_MASK                                       (0x3<<8)
#define     CMU_SPI0CLK_SPI0CLKPREDIV                                         6
#define     CMU_SPI0CLK_SPI0CLKDIV_e                                          3
#define     CMU_SPI0CLK_SPI0CLKDIV_SHIFT                                      0
#define     CMU_SPI0CLK_SPI0CLKDIV_MASK                                       (0xF<<0)

#define     CMU_SPI2CLK_SPI2CLKSRC_e                                          9
#define     CMU_SPI2CLK_SPI2CLKSRC_SHIFT                                      8
#define     CMU_SPI2CLK_SPI2CLKSRC_MASK                                       (0x3<<8)
#define     CMU_SPI2CLK_SPI2CLKPREDIV                                         6
#define     CMU_SPI2CLK_SPI2CLKDIV_e                                          3
#define     CMU_SPI2CLK_SPI2CLKDIV_SHIFT                                      0
#define     CMU_SPI2CLK_SPI2CLKDIV_MASK                                       (0xF<<0)

#define     CMU_SPI3CLK_SPI3CLKSRC_e                                          9
#define     CMU_SPI3CLK_SPI3CLKSRC_SHIFT                                      8
#define     CMU_SPI3CLK_SPI3CLKSRC_MASK                                       (0x3<<8)
#define     CMU_SPI3CLK_SPI3CLKPREDIV                                         6
#define     CMU_SPI3CLK_SPI3CLKDIV_e                                          3
#define     CMU_SPI3CLK_SPI3CLKDIV_SHIFT                                      0
#define     CMU_SPI3CLK_SPI3CLKDIV_MASK                                       (0xF<<0)

#define     CMU_LCDCLK_LCDCLKSRC_e                                            9
#define     CMU_LCDCLK_LCDCLKSRC_SHIFT                                        8
#define     CMU_LCDCLK_LCDCLKSRC_MASK                                         (0x3<<8)
#define     CMU_LCDCLK_LCDCLKPREDIV                                           4
#define     CMU_LCDCLK_LCDCLKDIV_e                                            3
#define     CMU_LCDCLK_LCDCLKDIV_SHIFT                                        0
#define     CMU_LCDCLK_LCDCLKDIV_MASK                                         (0xF<<0)

#define     CMU_SEGLEDCLK_SEGLEDCLKSRC_e                                      9
#define     CMU_SEGLEDCLK_SEGLEDCLKSRC_SHIFT                                  8
#define     CMU_SEGLEDCLK_SEGLEDCLKSRC_MASK                                   (0x3<<8)
#define     CMU_SEGLEDCLK_SEGLEDCLKPREDIV                                     4
#define     CMU_SEGLEDCLK_SEGLEDCLKDIV_e                                      3
#define     CMU_SEGLEDCLK_SEGLEDCLKDIV_SHIFT                                  0
#define     CMU_SEGLEDCLK_SEGLEDCLKDIV_MASK                                   (0xF<<0)

#define     CMU_SECCLK_SECCLKSRC_e                                            9
#define     CMU_SECCLK_SECCLKSRC_SHIFT                                        8
#define     CMU_SECCLK_SECCLKSRC_MASK                                         (0x3<<8)
#define     CMU_SECCLK_SECCLKDIV_e                                            1
#define     CMU_SECCLK_SECCLKDIV_SHIFT                                        0
#define     CMU_SECCLK_SECCLKDIV_MASK                                         (0x3<<0)

#define     CMU_PWM0CLK_PWM0CLKSRC_e                                          10
#define     CMU_PWM0CLK_PWM0CLKSRC_SHIFT                                      9
#define     CMU_PWM0CLK_PWM0CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM0CLK_PWM0CLKDIV_e                                          8
#define     CMU_PWM0CLK_PWM0CLKDIV_SHIFT                                      0
#define     CMU_PWM0CLK_PWM0CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_PWM1CLK_PWM1CLKSRC_e                                          10
#define     CMU_PWM1CLK_PWM1CLKSRC_SHIFT                                      9
#define     CMU_PWM1CLK_PWM1CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM1CLK_PWM1CLKDIV_e                                          8
#define     CMU_PWM1CLK_PWM1CLKDIV_SHIFT                                      0
#define     CMU_PWM1CLK_PWM1CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_PWM2CLK_PWM2CLKSRC_e                                          10
#define     CMU_PWM2CLK_PWM2CLKSRC_SHIFT                                      9
#define     CMU_PWM2CLK_PWM2CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM2CLK_PWM2CLKDIV_e                                          8
#define     CMU_PWM2CLK_PWM2CLKDIV_SHIFT                                      0
#define     CMU_PWM2CLK_PWM2CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_PWM3CLK_PWM3CLKSRC_e                                          10
#define     CMU_PWM3CLK_PWM3CLKSRC_SHIFT                                      9
#define     CMU_PWM3CLK_PWM3CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM3CLK_PWM3CLKDIV_e                                          8
#define     CMU_PWM3CLK_PWM3CLKDIV_SHIFT                                      0
#define     CMU_PWM3CLK_PWM3CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_PWM4CLK_PWM4CLKSRC_e                                          10
#define     CMU_PWM4CLK_PWM4CLKSRC_SHIFT                                      9
#define     CMU_PWM4CLK_PWM4CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM4CLK_PWM4CLKDIV_e                                          8
#define     CMU_PWM4CLK_PWM4CLKDIV_SHIFT                                      0
#define     CMU_PWM4CLK_PWM4CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_PWM5CLK_PWM5CLKSRC_e                                          10
#define     CMU_PWM5CLK_PWM5CLKSRC_SHIFT                                      9
#define     CMU_PWM5CLK_PWM5CLKSRC_MASK                                       (0x3<<9)
#define     CMU_PWM5CLK_PWM5CLKDIV_e                                          8
#define     CMU_PWM5CLK_PWM5CLKDIV_SHIFT                                      0
#define     CMU_PWM5CLK_PWM5CLKDIV_MASK                                       (0x1FF<<0)

#define     CMU_TIMER0CLK_TIMER0CLKSRC_e                                      2
#define     CMU_TIMER0CLK_TIMER0CLKSRC_SHIFT                                  0
#define     CMU_TIMER0CLK_TIMER0CLKSRC_MASK                                   (0x7<<0)

#define     CMU_TIMER1CLK_TIMER1CLKSRC_e                                      2
#define     CMU_TIMER1CLK_TIMER1CLKSRC_SHIFT                                  0
#define     CMU_TIMER1CLK_TIMER1CLKSRC_MASK                                   (0x7<<0)

#define     CMU_TIMER2CLK_TIMER2CLKSRC_e                                      2
#define     CMU_TIMER2CLK_TIMER2CLKSRC_SHIFT                                  0
#define     CMU_TIMER2CLK_TIMER2CLKSRC_MASK                                   (0x7<<0)

#define     CMU_TIMER3CLK_TIMER3CLKSRC_e                                      2
#define     CMU_TIMER3CLK_TIMER3CLKSRC_SHIFT                                  0
#define     CMU_TIMER3CLK_TIMER3CLKSRC_MASK                                   (0x7<<0)

#define     CMU_TIMER4CLK_TIMER4CLKSRC_e                                      2
#define     CMU_TIMER4CLK_TIMER4CLKSRC_SHIFT                                  0
#define     CMU_TIMER4CLK_TIMER4CLKSRC_MASK                                   (0x7<<0)

#define     CMU_TIMER5CLK_TIMER5CLKSRC_e                                      2
#define     CMU_TIMER5CLK_TIMER5CLKSRC_SHIFT                                  0
#define     CMU_TIMER5CLK_TIMER5CLKSRC_MASK                                   (0x7<<0)

#define     CMU_DSPTIMER6CLK_TIMER6CLKSRC_e                                   2
#define     CMU_DSPTIMER6CLK_TIMER6CLKSRC_SHIFT                               0
#define     CMU_DSPTIMER6CLK_TIMER6CLKSRC_MASK                                (0x7<<0)

#define     CMU_DSPTIMER7CLK_TIMER7CLKSRC_e                                   2
#define     CMU_DSPTIMER7CLK_TIMER7CLKSRC_SHIFT                               0
#define     CMU_DSPTIMER7CLK_TIMER7CLKSRC_MASK                                (0x7<<0)

#define     CMU_I2C0CLK_I2C0CLKDIV_e                                          1
#define     CMU_I2C0CLK_I2C0CLKDIV_SHIFT                                      0
#define     CMU_I2C0CLK_I2C0CLKDIV_MASK                                       (0x3<<0)

#define     CMU_I2C1CLK_I2C1CLKDIV_e                                          1
#define     CMU_I2C1CLK_I2C1CLKDIV_SHIFT                                      0
#define     CMU_I2C1CLK_I2C1CLKDIV_MASK                                       (0x3<<0)

#define     CMU_PMUWKUPCLK_PMUWKUPCLKSRC                                      0

#define     CMU_LRADC1CLK_LRADCCLKSRC_e                                       6
#define     CMU_LRADC1CLK_LRADCCLKSRC_SHIFT                                   4
#define     CMU_LRADC1CLK_LRADCCLKSRC_MASK                                    (0x7<<4)
#define     CMU_LRADC1CLK_LRADCCLKDIV_e                                       1
#define     CMU_LRADC1CLK_LRADCCLKDIV_SHIFT                                   0
#define     CMU_LRADC1CLK_LRADCCLKDIV_MASK                                    (0x3<<0)

#define     CMU_LRADC2CLK_LRADCCLKSRC_e                                       6
#define     CMU_LRADC2CLK_LRADCCLKSRC_SHIFT                                   4
#define     CMU_LRADC2CLK_LRADCCLKSRC_MASK                                    (0x7<<4)
#define     CMU_LRADC2CLK_LRADCCLKDIV_e                                       1
#define     CMU_LRADC2CLK_LRADCCLKDIV_SHIFT                                   0
#define     CMU_LRADC2CLK_LRADCCLKDIV_MASK                                    (0x3<<0)

#define     CMU_FMCLK_FMCLKSRC                                                4
#define     CMU_FMCLK_FMCLKDIV_e                                              1
#define     CMU_FMCLK_FMCLKDIV_SHIFT                                          0
#define     CMU_FMCLK_FMCLKDIV_MASK                                           (0x3<<0)

#define     CMU_WDCLK_CPUDS_WDCLKEN                                           1
#define     CMU_WDCLK_WDCLKSRC                                                0

#define     CMU_GPIOCLK_GPIOCLKSRC                                            0
#define     CMU_GPIOCLK_GPIOCLKSRC_SHIFT                                      0
#define     CMU_GPIOCLK_GPIOCLKSRC_MASK                                       (1<<CMU_GPIOCLK_GPIOCLKSRC_SHIFT)
#define     CMU_GPIOCLK_GPIOCLKSRC_SEL(x)                                     (x<<CMU_GPIOCLK_GPIOCLKSRC_SHIFT)
#define     CMU_GPIOCLK_GPIOCLKSRC_RC32K                                      CMU_GPIOCLK_GPIOCLKSRC_SEL(0)	
#define     CMU_GPIOCLK_GPIOCLKSRC_RC4M                                       CMU_GPIOCLK_GPIOCLKSRC_SEL(1)	

#define     CMU_IRCLK_IRCLKSWITCH                                             1
#define     CMU_IRCLK_IRCLKSRC                                                0

#define     CMU_AUDDSPCLK_DSPTIMERCLKEN                                       25
#define     CMU_AUDDSPCLK_DSPRIEN                                             24
#define     CMU_AUDDSPCLK_DSPAPBCLKDIV_e                                      9
#define     CMU_AUDDSPCLK_DSPAPBCLKDIV_SHIFT                                  8
#define     CMU_AUDDSPCLK_DSPAPBCLKDIV_MASK                                   (0x3<<8)
#define     CMU_AUDDSPCLK_DSPCLKDIV_e                                         7
#define     CMU_AUDDSPCLK_DSPCLKDIV_SHIFT                                     4
#define     CMU_AUDDSPCLK_DSPCLKDIV_MASK                                      (0xF<<4)
#define     CMU_AUDDSPCLK_DSPCLKSRC_e                                         2
#define     CMU_AUDDSPCLK_DSPCLKSRC_SHIFT                                     0
#define     CMU_AUDDSPCLK_DSPCLKSRC_MASK                                      (0x7<<0)

#define     CMU_ASRCCLK_ASRCCLKSRC_e                                          9
#define     CMU_ASRCCLK_ASRCCLKSRC_SHIFT                                      8
#define     CMU_ASRCCLK_ASRCCLKSRC_MASK                                       (0x3<<8)
#define     CMU_ASRCCLK_ASRCCLKDIV_e                                          3
#define     CMU_ASRCCLK_ASRCCLKDIV_SHIFT                                      0
#define     CMU_ASRCCLK_ASRCCLKDIV_MASK                                       (0xF<<0)

#define     CMU_CECCLK_CECCLKDIV_e                                            1
#define     CMU_CECCLK_CECCLKDIV_SHIFT                                        0
#define     CMU_CECCLK_CECCLKDIV_MASK                                         (0x3<<0)

#define     CMU_REGDSPACCEN_AUDIOPLL0_ACCEN                                   3
#define     CMU_REGDSPACCEN_COREPLL_ACCEN                                     2
#define     CMU_REGDSPACCEN_AUDDSPCLK_ACCEN                                   0

#define     CMU_MEMCLKEN0_SPI0CACHERAMCLKEN                                   30
#define     CMU_MEMCLKEN0_SRAMCLKEN                                           25
#define     CMU_MEMCLKEN0_RAM13CLKEN                                          19
#define     CMU_MEMCLKEN0_RAM12CLKEN_e                                        18
#define     CMU_MEMCLKEN0_RAM12CLKEN_SHIFT                                    17
#define     CMU_MEMCLKEN0_RAM12CLKEN_MASK                                     (0x3<<17)
#define     CMU_MEMCLKEN0_RAM11CLKEN_e                                        16
#define     CMU_MEMCLKEN0_RAM11CLKEN_SHIFT                                    15
#define     CMU_MEMCLKEN0_RAM11CLKEN_MASK                                     (0x3<<15)
#define     CMU_MEMCLKEN0_RAM10CLKEN_e                                        14
#define     CMU_MEMCLKEN0_RAM10CLKEN_SHIFT                                    13
#define     CMU_MEMCLKEN0_RAM10CLKEN_MASK                                     (0x3<<13)
#define     CMU_MEMCLKEN0_RAM9CLKEN_e                                         12
#define     CMU_MEMCLKEN0_RAM9CLKEN_SHIFT                                     11
#define     CMU_MEMCLKEN0_RAM9CLKEN_MASK                                      (0x3<<11)
#define     CMU_MEMCLKEN0_RAM8CLKEN_e                                         10
#define     CMU_MEMCLKEN0_RAM8CLKEN_SHIFT                                     9
#define     CMU_MEMCLKEN0_RAM8CLKEN_MASK                                      (0x3<<9)
#define     CMU_MEMCLKEN0_RAM7CLKEN                                           8
#define     CMU_MEMCLKEN0_RAM6CLKEN                                           7
#define     CMU_MEMCLKEN0_RAM5CLKEN                                           6
#define     CMU_MEMCLKEN0_RAM4CLKEN                                           5
#define     CMU_MEMCLKEN0_RAM3CLKEN                                           4
#define     CMU_MEMCLKEN0_RAM2CLKEN                                           3
#define     CMU_MEMCLKEN0_RAM1CLKEN                                           2
#define     CMU_MEMCLKEN0_RAM0CLKEN                                           1
#define     CMU_MEMCLKEN0_ROMCLKEN                                            0

#define     CMU_MEMCLKEN1_USB1RAMCLKEN                                        24
#define     CMU_MEMCLKEN1_USBRAMCLKEN                                         16
#define     CMU_MEMCLKEN1_BTROMRAMCLKEN                                       8
#define     CMU_MEMCLKEN1_ASRCROM1CLKEN                                       7
#define     CMU_MEMCLKEN1_ASRCROM0CLKEN                                       6
#define     CMU_MEMCLKEN1_AUDDSPROMCLKEN                                      0

#define     CMU_MEMCLKSRC0_SRAMCLKDIV_e                                       29
#define     CMU_MEMCLKSRC0_SRAMCLKDIV_SHIFT                                   28
#define     CMU_MEMCLKSRC0_SRAMCLKDIV_MASK                                    (0x3<<28)
#define     CMU_MEMCLKSRC0_SRAMCLKSRC_e                                       27
#define     CMU_MEMCLKSRC0_SRAMCLKSRC_SHIFT                                   25
#define     CMU_MEMCLKSRC0_SRAMCLKSRC_MASK                                    (0x7<<25)
#define     CMU_MEMCLKSRC0_RAM13CLKSRC                                        19
#define     CMU_MEMCLKSRC0_RAM12CLKSRC_e                                      18
#define     CMU_MEMCLKSRC0_RAM12CLKSRC_SHIFT                                  17
#define     CMU_MEMCLKSRC0_RAM12CLKSRC_MASK                                   (0x3<<17)
#define     CMU_MEMCLKSRC0_RAM11CLKSRC_e                                      16
#define     CMU_MEMCLKSRC0_RAM11CLKSRC_SHIFT                                  15
#define     CMU_MEMCLKSRC0_RAM11CLKSRC_MASK                                   (0x3<<15)
#define     CMU_MEMCLKSRC0_RAM10CLKSRC_e                                      14
#define     CMU_MEMCLKSRC0_RAM10CLKSRC_SHIFT                                  13
#define     CMU_MEMCLKSRC0_RAM10CLKSRC_MASK                                   (0x3<<13)
#define     CMU_MEMCLKSRC0_RAM9CLKSRC_e                                       12
#define     CMU_MEMCLKSRC0_RAM9CLKSRC_SHIFT                                   11
#define     CMU_MEMCLKSRC0_RAM9CLKSRC_MASK                                    (0x3<<11)
#define     CMU_MEMCLKSRC0_RAM8CLKSRC_e                                       10
#define     CMU_MEMCLKSRC0_RAM8CLKSRC_SHIFT                                   9
#define     CMU_MEMCLKSRC0_RAM8CLKSRC_MASK                                    (0x3<<9)
#define     CMU_MEMCLKSRC0_RAM7CLKSRC                                         8
#define     CMU_MEMCLKSRC0_RAM6CLKSRC                                         7
#define     CMU_MEMCLKSRC0_RAM5CLKSRC                                         6
#define     CMU_MEMCLKSRC0_RAM4CLKSRC                                         5
#define     CMU_MEMCLKSRC0_RAM3CLKSRC                                         4
#define     CMU_MEMCLKSRC0_RAM2CLKSRC                                         3
#define     CMU_MEMCLKSRC0_RAM1CLKSRC                                         2
#define     CMU_MEMCLKSRC0_RAM0CLKSRC                                         1

#define     CMU_MEMCLKSRC1_USB1RAMPRECLKDIV_e                                 29
#define     CMU_MEMCLKSRC1_USB1RAMPRECLKDIV_SHIFT                             28
#define     CMU_MEMCLKSRC1_USB1RAMPRECLKDIV_MASK                              (0x3<<28)
#define     CMU_MEMCLKSRC1_USB1RAMPRECLKSRC_e                                 27
#define     CMU_MEMCLKSRC1_USB1RAMPRECLKSRC_SHIFT                             25
#define     CMU_MEMCLKSRC1_USB1RAMPRECLKSRC_MASK                              (0x7<<25)
#define     CMU_MEMCLKSRC1_USB1RAMCLKSRC                                      24
#define     CMU_MEMCLKSRC1_USBRAMPRECLKDIV_e                                  21
#define     CMU_MEMCLKSRC1_USBRAMPRECLKDIV_SHIFT                              20
#define     CMU_MEMCLKSRC1_USBRAMPRECLKDIV_MASK                               (0x3<<20)
#define     CMU_MEMCLKSRC1_USBRAMPRECLKSRC_e                                  19
#define     CMU_MEMCLKSRC1_USBRAMPRECLKSRC_SHIFT                              17
#define     CMU_MEMCLKSRC1_USBRAMPRECLKSRC_MASK                               (0x7<<17)
#define     CMU_MEMCLKSRC1_USBRAMCLKSRC                                       16
#define     CMU_MEMCLKSRC1_BTRAMPRECLKDIV_e                                   13
#define     CMU_MEMCLKSRC1_BTRAMPRECLKDIV_SHIFT                               12
#define     CMU_MEMCLKSRC1_BTRAMPRECLKDIV_MASK                                (0x3<<12)
#define     CMU_MEMCLKSRC1_BTRAMPRECLKSRC_e                                   11
#define     CMU_MEMCLKSRC1_BTRAMPRECLKSRC_SHIFT                               9
#define     CMU_MEMCLKSRC1_BTRAMPRECLKSRC_MASK                                (0x7<<9)
#define     CMU_MEMCLKSRC1_BTRAMCLKSRC                                        8
#define     CMU_MEMCLKSRC1_ASRCROM1CLKSRC                                     7
#define     CMU_MEMCLKSRC1_ASRCROM0CLKSRC                                     6
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKDIV_e                             5
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKDIV_SHIFT                         4
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKDIV_MASK                          (0x3<<4)
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKSRC_e                             3
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKSRC_SHIFT                         1
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMPRECLKSRC_MASK                          (0x7<<1)
#define     CMU_MEMCLKSRC1_AUDDSPTCRAMCLKSRC                                  0

#define     CMU_S1CLKCTL_HOSC_S1EN                                            BIT(1)
#define     CMU_S1CLKCTL_RC4M_S1EN                                            BIT(0)

#define     CMU_S1BTCLKCTL_HOSC_S1BTEN                                        BIT(1)
#define     CMU_S1BTCLKCTL_RC4M_S1BTEN                                        BIT(0)

#define     CMU_S3CLKCTL_S3SRAMCLKON                                          BIT(3)
#define     CMU_S3CLKCTL_HOSC_S3EN                                            BIT(1)
#define     CMU_S3CLKCTL_RC4M_S3EN                                            BIT(0)

#define     CMU_DIGITALDEBUG_DBGEN                                            31
#define     CMU_DIGITALDEBUG_DEGSEL_e                                         7
#define     CMU_DIGITALDEBUG_DEGSEL_SHIFT                                     0
#define     CMU_DIGITALDEBUG_DEGSEL_MASK                                      (0xFF<<0)

#define     CMU_TST_CTL_AUDIOPLL0_TESTCTL                                     9
#define     CMU_TST_CTL_SPLL48M_TESTCTL                                       8
#define     CMU_TST_CTL_SPLL96M_TESTCTL                                       7
#define     CMU_TST_CTL_COREPLL_TESTCTL                                       5
#define     CMU_TST_CTL_RC4M_TESTCTL                                          1
#define     CMU_TST_CTL_RC32K_TESTCTL                                         0

#ifndef _ASMLANGUAGE

void acts_clock_peripheral_enable(uint8_t clock_id);
void acts_clock_peripheral_disable(uint8_t clock_id);
int clk_rate_get_corepll(void);
int clk_rate_get_devpll(void);
int clk_set_rate(int clock_id,  uint32_t rate_hz);
int clk_get_rate(int clock_id, uint32_t *rate);
int soc_freq_get_cpu_freq(uint32_t *rate_hz);
int soc_freq_set_cpu_clk(uint32_t cpu_mhz);
int soc_freq_set_dsp_clk(uint32_t dsp_mhz);
int soc_freq_set_shareram_clk(uint32_t shareram_mhz);
__ramfunc void clk_set_ahb_div(uint32_t div);
__ramfunc void clk_set_dsp_ahb_div(uint32_t div);

#endif /* _ASMLANGUAGE */

#endif /* _ACTIONS_SOC_CLOCK_H_	*/
