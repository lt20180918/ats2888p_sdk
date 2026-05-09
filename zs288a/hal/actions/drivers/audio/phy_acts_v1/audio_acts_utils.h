/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Common utils for in/out audio drivers
 */
#ifndef __AUDIO_ACTS_UTILS_H__
#define __AUDIO_ACTS_UTILS_H__

#include <drivers/audio/audio_common.h>
#include <zephyr/shell/shell_uart.h>

#define     AUDIO_I2STX0_FIFO_REG_BASE        0xc005C404
#define     AUDIO_I2STX1_FIFO_REG_BASE        0xc005C484
#define     AUDIO_I2STX2_FIFO_REG_BASE        0xc005C504
#define     AUDIO_I2STX3_FIFO_REG_BASE        0xc005C584
#define     AUDIO_I2STX4_FIFO_REG_BASE        0xc005C604
#define     AUDIO_I2SRX0_FIFO_REG_BASE        0xc005C904
#define     AUDIO_I2SRX1_FIFO_REG_BASE        0xc005C984
#define     AUDIO_I2SRX2_FIFO_REG_BASE        0xc005CA04
#define     AUDIO_I2SRX3_FIFO_REG_BASE        0xc005CA84
#define     AUDIO_I2SRX4_FIFO_REG_BASE        0xc005CB04
#define     AUDIO_I2SEN_REG_BASE              0xc005C800
#define     AUDIO_I2STXMAP0_REG_BASE          0xc005C804
#define     AUDIO_I2SRXMAP0_REG_BASE          0xc005C808
#define     AUDIO_I2SRDx_CTL_REG_BASE         0xc005CC00
#define     AUDIO_I2SRDx_STA_REG_BASE         0xc005CC04

#define     AUDIO_REF_LDO_CTL                 0xc005C380
#define     AUDIO_SPDIFTX_REG_BASE            0xc005CF00
#define     AUDIO_SPDIFRX_REG_BASE            0xc005CF80

/*
 * AUDIO_REF_LDO_CTL
 */
#define ADC_REF_LDO_CTL_IB_DGB                   BIT(24)
#define ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT       (22) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_PD_CTL_MASK        (0x3 << ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_PD_CTL(x)          ((x) << ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_VOL_SHIFT          (20) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_VOL_MASK           (0x3 << ADC_REF_LDO_CTL_AULDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_VOL(x)             ((x) << ADC_REF_LDO_CTL_AULDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_EN_SHIFT           (18) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_EN_MASK            (0x3 << ADC_REF_LDO_CTL_AULDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_EN(x)              ((x) << ADC_REF_LDO_CTL_AULDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_IB_ADLDO_SHIFT           (16) /* AUDIO I bias control */
#define ADC_REF_LDO_CTL_IB_ADLDO_MASK            (0x3 << ADC_REF_LDO_CTL_IB_ADLDO_SHIFT)
#define ADC_REF_LDO_CTL_IB_ADLDO(x)              ((x) << ADC_REF_LDO_CTL_IB_ADLDO_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT       (14) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_PD_CTL_MASK        (0x3 << ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_PD_CTL(x)          ((x) << ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_VOL_SHIFT          (12) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_VOL_MASK           (0x3 << ADC_REF_LDO_CTL_DALDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_VOL(x)             ((x) << ADC_REF_LDO_CTL_DALDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_EN_SHIFT           (10) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_EN_MASK            (0x3 << ADC_REF_LDO_CTL_DALDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_EN(x)              ((x) << ADC_REF_LDO_CTL_DALDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_IB_DALD0_SHIFT           (8) /* AULDO enable for ADC */
#define ADC_REF_LDO_CTL_IB_DALD0_MASK            (0x3 << ADC_REF_LDO_CTL_IB_DALD0_SHIFT)
#define ADC_REF_LDO_CTL_IB_DALD0(x)              ((x) << ADC_REF_LDO_CTL_IB_DALD0_SHIFT)
#define ADC_REF_LDO_CTL_VREF_VOL_SHIFT           (4)
#define ADC_REF_LDO_CTL_VREF_VOL_MASK            (0xf << ADC_REF_LDO_CTL_IB_VREF_SHIFT)
#define ADC_REF_LDO_CTL_VREF_VOL(x)              ((x) << ADC_REF_LDO_CTL_IB_VREF_SHIFT)
#define ADC_REF_LDO_CTL_VREF_PD                  BIT(3) /* VREF fastup control */
#define ADC_REF_LDO_CTL_IB_VREF                  BIT(2) /* VREF enable control */
#define ADC_REF_LDO_CTL_VREF_FU                  BIT(1) /* VREF fastup control */
#define ADC_REF_LDO_CTL_VREF_EN                  BIT(0) /* VREF enable control */
/*
 * CMU_DACCLK
 */
#define CMU_DACCLK_TTSFIFO0CLKEN              BIT(22)
#define CMU_DACCLK_DACFIFO1CLKEN              BIT(15)
#define CMU_DACCLK_DACFIFO0CLKEN              BIT(14)
#define CMU_DACCLK_DACCICFIRCLKEN             BIT(13)
#define CMU_DACCLK_DACSDMCLKEN                BIT(12)
#define CMU_DACCLK_DACFIR2XCLKDIV_SHIFT       (10)
#define CMU_DACCLK_DACFIR2XCLKDIV_MASK        ((0x3) << CMU_DACCLK_DACFIR2XCLKDIV_SHIFT)
#define CMU_DACCLK_DACFIR2XCLKDIV(x)          ((x) << CMU_DACCLK_DACFIR2XCLKDIV_SHIFT)
#define CMU_DACCLK_DACFIRCLKDIV               (9)
#define CMU_DACCLK_DACCICCLKDIV               (8)
#define CMU_DACCLK_DACCLKDIV_SHIFT            (0)
#define CMU_DACCLK_DACCLKDIV_MASK             (0x3 << CMU_DACCLK_DACCLKDIV_SHIFT)
#define CMU_DACCLK_DACCLKDIV(x)               (x << CMU_DACCLK_DACCLKDIV_SHIFT)

/*
 * CMU_ADCCLK
 */
#define CMU_ADCCLK_FIRCLKDIV_SHIFT            (28)
#define CMU_ADCCLK_FIRCLKDIV_MASK             (0xF << CMU_ADCCLK_FIRCLKDIV_SHIFT)
#define CMU_ADCCLK_FIRCLKDIV(x)               (x << CMU_ADCCLK_FIRCLKDIV_SHIFT)
#define CMU_ADCCLK_FIRCLKRVS                  BIT(27)
#define CMU_ADCCLK_FIRCLKEN                   BIT(26)
#define CMU_ADCCLK_ADCCLKDIV_SHIFT            (6)
#define CMU_ADCCLK_ADCCLKDIV_MASK             (0x3 << CMU_ADCCLK_ADCCLKDIV_SHIFT)
#define CMU_ADCCLK_ADCCLKDIV(x)               (x << CMU_ADCCLK_ADCCLKDIV_SHIFT)
#define CMU_ADCCLK_AMICLKRVS                  BIT(5)
#define CMU_ADCCLK_AMICCLKEN                  BIT(4)
#define CMU_ADCCLK_ADCFIFO1CLKEN              BIT(2)
#define CMU_ADCCLK_ADCFIFO0CLKEN              BIT(1)
#define CMU_ADCCLK_ADCCLKSRC                  (0)

/*
 * CMU_DMICCLK
 */
#define CMU_DMICCLK_DMIC23CLKDIV_SHIFT        10
#define CMU_DMICCLK_DMIC23CLKDIV_MASK         (0x3<<10)
#define CMU_DMICCLK_DMIC23CLKDIV(x)            (x<<10)
#define CMU_DMICCLK_DMIC23CLKRVS              BIT(9)
#define CMU_DMICCLK_DMIC23CLKEN               BIT(8)
#define CMU_DMICCLK_DMIC01CLKDIV_SHIFT        6
#define CMU_DMICCLK_DMIC01CLKDIV_MASK         (0x3<<6)
#define CMU_DMICCLK_DMIC01CLKDIV(x)            (x<<6)
#define CMU_DMICCLK_DMIC01CLKRVS              BIT(5)
#define CMU_DMICCLK_DMIC01CLKEN               BIT(4)
#define CMU_DMICCLK_DMICCLKPREDIV             BIT(3)
#define CMU_DMICCLK_DMICOVFS_SHIFT            1
#define CMU_DMICCLK_DMICOVFS_MASK             (0x3<<1)
#define CMU_DMICCLK_DMICOVFS(x)                (x<<1)
#define CMU_DMICCLK_DMICCLKEN                 BIT(0)

/*
* cmu_I2SGX_CLK:X=0|1|2|3|4
*/
#define CMU_I2SGXCLK_SRDCLKSRC_SHIFT          (30)
#define CMU_I2SGXCLK_SRDCLKSRC_MASK           (0x3 << CMU_I2SGXCLK_SRDCLKSRC_SHIFT)
#define CMU_I2SGXCLK_SRDCLKSRC(x)             (x << CMU_I2SGXCLK_SRDCLKSRC_SHIFT)
#define CMU_I2SGXCLK_SRDCLKEN                 BIT(29)
#define CMU_I2SGXCLK_BCLKORVS                 BIT(27)
#define CMU_I2SGXCLK_LRCLKOEN                 BIT(26)
#define CMU_I2SGXCLK_BCLKOEN                  BIT(25)
#define CMU_I2SGXCLK_MCLKOEN                  BIT(24)
#define CMU_I2SGXCLK_LRCLKDEBTHRD_SHIFT       (22)
#define CMU_I2SGXCLK_LRCLKDEBTHRD_MASK        (0x3 << CMU_I2SGXCLK_LRCLKDEBTHRD_SHIFT)
#define CMU_I2SGXCLK_LRCLKDEBTHRD(x)          (x << CMU_I2SGXCLK_LRCLKDEBTHRD_SHIFT)
#define CMU_I2SGXCLK_LRCLKDEBEN               BIT(21)
#define CMU_I2SGXCLK_LRCLKPROC_SHIFT          (19)
#define CMU_I2SGXCLK_LRCLKPROC_MASK           (0x3 << CMU_I2SGXCLK_LRCLKPROC_SHIFT)
#define CMU_I2SGXCLK_LRCLKPROC(x)             (x << CMU_I2SGXCLK_LRCLKPROC_SHIFT)
#define CMU_I2SGXCLK_LRCLKDIV_SHIFT           (16)
#define CMU_I2SGXCLK_LRCLKDIV_MASK            (0x7<< CMU_I2SGXCLK_LRCLKDIV_SHIFT)
#define CMU_I2SGXCLK_LRCLKDIV(x)              (x << CMU_I2SGXCLK_LRCLKDIV_SHIFT)
#define CMU_I2SGXCLK_BCLKDIV_SHIFT            (14)
#define CMU_I2SGXCLK_BCLKDIV_MASK             (0x3<< CMU_I2SGXCLK_BCLKDIV_SHIFT)
#define CMU_I2SGXCLK_BCLKDIV(x)               (x << CMU_I2SGXCLK_BCLKDIV_SHIFT)
#define CMU_I2SGXCLK_BCLKEXTREV               BIT(13)
#define CMU_I2SGXCLK_BLRCLKSRC                BIT(12)
#define CMU_I2SGXCLK_BCLKDEBEN                BIT(11)
#define CMU_I2SGXCLK_MCLKEXTREV               BIT(10)
#define CMU_I2SGXCLK_MCLKSRC_SHIFT            (8)
#define CMU_I2SGXCLK_MCLKSRC_MASK              (0x3<< CMU_I2SGXCLK_MCLKSRC_SHIFT)
#define CMU_I2SGXCLK_MCLKSRC(x)               (x << CMU_I2SGXCLK_MCLKSRC_SHIFT)
#define CMU_I2SGXCLK_G0CLKEN                  BIT(7)
#define CMU_I2SGXCLK_BCLKDEBTHRD_SHIFT        (5)
#define CMU_I2SGXCLK_BCLKDEBTHRD_MASK         (0x3<< CMU_I2SGXCLK_BCLKDEBTHRD_SHIFT)
#define CMU_I2SGXCLK_BCLKDEBTHRD(x)           (x << CMU_I2SGXCLK_BCLKDEBTHRD_SHIFT)
#define CMU_I2SGXCLK_G0CLKSRC                 BIT(4)
#define CMU_I2SGXCLK_G0CLKDIV_SHIFT           (0)
#define CMU_I2SGXCLK_G0CLKDIV_MASK            (0xF << CMU_I2SGXCLK_G0CLKDIV_SHIFT)
#define CMU_I2SGXCLK_G0CLKDIV(x)              (x << CMU_I2SGXCLK_G0CLKDIV_SHIFT)

/*
 * CMU_I2STXCLK
 */
#define CMU_I2STXCLK_I2STX4FIFOCLKEN          BIT(19)
#define CMU_I2STXCLK_I2STX4CLKSRC_SHIFT       (16)
#define CMU_I2STXCLK_I2STX4CLKSRC_MASK        (0x7 << CMU_I2STXCLK_I2STX4CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX4CLKSRC(x)          (x << CMU_I2STXCLK_I2STX4CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX3FIFOCLKEN          BIT(15)
#define CMU_I2STXCLK_I2STX3CLKSRC_SHIFT       (12)
#define CMU_I2STXCLK_I2STX3CLKSRC_MASK        (0x7 << CMU_I2STXCLK_I2STX3CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX3CLKSRC(x)          (x << CMU_I2STXCLK_I2STX3CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX2FIFOCLKEN          BIT(11)
#define CMU_I2STXCLK_I2STX2CLKSRC_SHIFT       (8)
#define CMU_I2STXCLK_I2STX2CLKSRC_MASK        (0x7 << CMU_I2STXCLK_I2STX2CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX2CLKSRC(x)          (x << CMU_I2STXCLK_I2STX2CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX1FIFOCLKEN          BIT(7)
#define CMU_I2STXCLK_I2STX1CLKSRC_SHIFT       (4)
#define CMU_I2STXCLK_I2STX1CLKSRC_MASK        (0x7 << CMU_I2STXCLK_I2STX1CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX1CLKSRC(x)          (x << CMU_I2STXCLK_I2STX1CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX0FIFOCLKEN          BIT(3)
#define CMU_I2STXCLK_I2STX0CLKSRC_SHIFT       (0)
#define CMU_I2STXCLK_I2STX0CLKSRC_MASK         (0x7<< CMU_I2STXCLK_I2STX0CLKSRC_SHIFT)
#define CMU_I2STXCLK_I2STX0CLKSRC(x)          (x << CMU_I2STXCLK_I2STX0CLKSRC_SHIFT)

/*
 * CMU_I2SRXCLK
 */
#define CMU_I2SRXCLK_I2SRX4FIFOCLKEN          BIT(19)
#define CMU_I2SRXCLK_I2SRX4CLKSRC_SHIFT       (16)
#define CMU_I2SRXCLK_I2SRX4CLKSRC_MASK        (0x7<< CMU_I2SRXCLK_I2SRX4CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX4CLKSRC(x)          (x << CMU_I2SRXCLK_I2SRX4CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX3FIFOCLKEN          BIT(15)
#define CMU_I2SRXCLK_I2SRX3CLKSRC_SHIFT       (12)
#define CMU_I2SRXCLK_I2SRX3CLKSRC_MASK        (0x7<< CMU_I2SRXCLK_I2SRX3CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX3CLKSRC(x)          (x << CMU_I2SRXCLK_I2SRX3CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX2FIFOCLKEN          BIT(11)
#define CMU_I2SRXCLK_I2SRX2CLKSRC_SHIFT       (8)
#define CMU_I2SRXCLK_I2SRX2CLKSRC_MASK        (0x7<< CMU_I2SRXCLK_I2SRX2CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX2CLKSRC(x)          (x << CMU_I2SRXCLK_I2SRX2CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX1FIFOCLKEN          BIT(7)
#define CMU_I2SRXCLK_I2SRX1CLKSRC_SHIFT       (4)
#define CMU_I2SRXCLK_I2SRX1CLKSRC_MASK         (0x7<< CMU_I2SRXCLK_I2SRX1CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX1CLKSRC(x)          (x << CMU_I2SRXCLK_I2SRX1CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX0FIFOCLKEN          BIT(3)
#define CMU_I2SRXCLK_I2SRX0CLKSRC_SHIFT       (0)
#define CMU_I2SRXCLK_I2SRX0CLKSRC_MASK        (0x7<< CMU_I2SRXCLK_I2SRX0CLKSRC_SHIFT)
#define CMU_I2SRXCLK_I2SRX0CLKSRC(x)          (x << CMU_I2SRXCLK_I2SRX0CLKSRC_SHIFT)

/*
 *I2S enable
*/
#define     I2S_EN_LPEN4                      BIT(20)
#define     I2S_EN_LPEN3                      BIT(19)
#define     I2S_EN_LPEN2                      BIT(18)
#define     I2S_EN_LPEN1                      BIT(17)
#define     I2S_EN_LPEN0                      BIT(16)
#define     I2S_EN_RX4_EN                     BIT(12)
#define     I2S_EN_RX3_EN                     BIT(11)
#define     I2S_EN_RX2_EN                     BIT(10)
#define     I2S_EN_RX1_EN                     BIT(9)
#define     I2S_EN_RX0_EN                     BIT(8)
#define     I2S_EN_TX5_EN                     BIT(5)
#define     I2S_EN_TX4_EN                     BIT(4)
#define     I2S_EN_TX3_EN                     BIT(3)
#define     I2S_EN_TX2_EN                     BIT(2)
#define     I2S_EN_TX1_EN                     BIT(1)
#define     I2S_EN_TX0_EN                     BIT(0)
#define     I2S_EN_ID(x)                      (1 << x)

/*
 *I2STX MAP
*/
#define     I2ST0_D0_MPE                      BIT(31)
#define     I2ST0_D1_MPE                      BIT(30)
#define     I2ST0_D2_MPE                      BIT(29)
#define     I2ST0_D3_MPE                      BIT(28)
#define     I2ST0_D4_MPE                      BIT(27)
#define     I2ST0_D5_MPE                      BIT(26)
#define     I2ST0_D6_MPE                      BIT(25)
#define     I2ST0_D7_MPE                      BIT(24)
#define     I2ST1_D0_MPE                      BIT(23)
#define     I2ST1_D1_MPE                      BIT(22)
#define     I2ST1_D2_MPE                      BIT(21)
#define     I2ST1_D3_MPE                      BIT(20)
#define     I2ST1_D4_MPE                      BIT(19)
#define     I2ST1_D5_MPE                      BIT(18)
#define     I2ST1_D6_MPE                      BIT(17)
#define     I2ST1_D7_MPE                      BIT(16)

/*
 *I2SRX MAP
*/
#define     I2SR0_I0_MPE                      BIT(31)
#define     I2SR0_I1_MPE                      BIT(30)
#define     I2SR0_I2_MPE                      BIT(29)
#define     I2SR0_I3_MPE                      BIT(28)
#define     I2SR0_I4_MPE                      BIT(27)
#define     I2SR0_I5_MPE                      BIT(26)
#define     I2SR0_I6_MPE                      BIT(25)
#define     I2SR0_I7_MPE                      BIT(24)
#define     I2SR1_I0_MPE                      BIT(23)
#define     I2SR1_I1_MPE                      BIT(22)
#define     I2SR1_I2_MPE                      BIT(21)
#define     I2SR1_I3_MPE                      BIT(20)
#define     I2SR1_I4_MPE                      BIT(19)
#define     I2SR1_I5_MPE                      BIT(18)
#define     I2SR1_I6_MPE                      BIT(17)
#define     I2SR1_I7_MPE                      BIT(16)
/*
 *I2S SRD CTL
*/
#define     I2SRDX_CTL_SENDDSP_INTEN          BIT(31)
#define     I2SRDX_CTL_SENDCPU_INTEN          BIT(30)
#define     I2SRDX_CTL_CHW_TH_SHIFT           16
#define     I2SRDX_CTL_CHW_TH_MASK            (0x3 << I2SRDX_CTL_CHW_TH_SHIFT)
#define     I2SRDX_CTL_CHW_TH(x)              (x << I2SRDX_CTL_CHW_TH_SHIFT)
#define     I2SRDX_CTL_TO_MUTE                BIT(14)
#define     I2SRDX_CTL_SRC_MUTE               BIT(13)
#define     I2SRDX_CTL_CHW_MUTE               BIT(12)
#define     I2SRDX_CTL_TO_IE                  BIT(11)
#define     I2SRDX_CTL_SRC_IE                 BIT(10)
#define     I2SRDX_CTL_CHW_IE                 BIT(8)
#define     I2SRDX_CTL_CNT_TIM_SHIFT          BIT(4)
#define     I2SRDX_CTL_CNT_TIM_MASK           (0x3 << I2SRDX_CTL_CNT_TIM_SHIFT)
#define     I2SRDX_CTL_CNT_TIM(x)             (x << I2SRDX_CTL_CNT_TIM_SHIFT)
#define     I2SRDX_CTL_SRD_TH_SHIFT           1
#define     I2SRDX_CTL_SRD_TH_MASK            (0x7 << I2SRDX_CTL_SRD_TH_SHIFT)
#define     I2SRDX_CTL_SRD_TH(x)              (x << I2SRDX_CTL_SRD_TH_SHIFT)
#define     I2SRDX_CTL_SRD_EN                 BIT(0)

/*
 * SRD DATA
*/
#define     I2SRDX_STA_TO_PD                  BIT(31)
#define     I2SRDX_STA_SRC_PD                 BIT(30)
#define     I2SRDX_STA_CHW_PD                 BIT(29)
#define     I2SRDX_STA_SRC_CNT_SHIFT          12
#define     I2SRDX_STA_SRC_CNT_MASK           (0x1FFF << I2SRDX_STA_SRC_CNT_SHIFT)
#define     I2SRDX_STA_SRC_CNT(x)             (x << I2SRDX_STA_SRC_CNT_SHIFT)
#define     I2SRDX_STA_CHW_CNT_SHIFT          0
#define     I2SRDX_STA_CHW_CNT_MASK           (0x3FF << I2SRDX_STA_CHW_CNT_SHIFT)
#define     I2SRDX_STA_CHW_CNT(x)             (x << I2SRDX_STA_CHW_CNT_SHIFT)

/*
 * CMU_SPDIFTXCLK
 */
#define CMU_SPDIFTXCLK_SPDIFTXFIFOCLKEN       BIT(15)
#define CMU_SPDIFTXCLK_SPDTXCLKSR_SHIFT       (12)
#define CMU_SPDIFTXCLK_SPDTXCLKSR_MASK        (0x7 << CMU_SPDIFTXCLK_SPDTXCLKSR_SHIFT)
#define CMU_SPDIFTXCLK_SPDTXCLKSR(x)          (x << CMU_SPDIFTXCLK_SPDTXCLKSR_SHIFT)
#define CMU_SPDIFTXCLK_SPDTXCLKDIV_SHIFT      (8)
#define CMU_SPDIFTXCLK_SPDTXCLKDIV_MASK       (0x3 << CMU_SPDIFTXCLK_SPDTXCLKDIV_SHIFT)
#define CMU_SPDIFTXCLK_SPDTXCLKDIV(x)         (x << CMU_SPDIFTXCLK_SPDTXCLKDIV_SHIFT)
#define CMU_SPDIFTXCLK_SPDTXMCLKSRC           BIT(4)
#define CMU_SPDIFTXCLK_SPDTXMCLKDIV_SHIFT     (0)
#define CMU_SPDIFTXCLK_SPDTXMCLKDIV_MASK      (0x7 << CMU_SPDIFTXCLK_SPDTXMCLKDIV_SHIFT)
#define CMU_SPDIFTXCLK_SPDTXMCLKDIV(x)        (x << CMU_SPDIFTXCLK_SPDTXMCLKDIV_SHIFT)

/*
 * CMU_SPDIFRXCLK
 */
#define CMU_SPDIFRXCLK_SPDIFRXFIFOCLKEN       BIT(11)
#define CMU_SPDIFRXCLK_SPDIFRXCLKSRC_SHIFT    (8)
#define CMU_SPDIFRXCLK_SPDIFRXCLKSRC_MASK     (0x3<< CMU_SPDIFRXCLK_SPDIFRXCLKSRC_SHIFT)
#define CMU_SPDIFRXCLK_SPDIFRXCLKSRC(x)       (x << CMU_SPDIFRXCLK_SPDIFRXCLKSRC_SHIFT)
#define CMU_SPDIFRXCLK_SPDIFRXCLKDIV_SHIFT    (0)
#define CMU_SPDIFRXCLK_SPDIFRXCLKDIV_MASK     (0x3<< CMU_SPDIFRXCLK_SPDIFRXCLKDIV_SHIFT)
#define CMU_SPDIFRXCLK_SPDIFRXCLKDIV(x)       (x << CMU_SPDIFRXCLK_SPDIFRXCLKDIV_SHIFT)

#define I2S_CTL_RXEN                          BIT(0) /* I2S FIFIO enable */

#define I2SGX_SRD_FS_CHANGE  (1 << 0)
#define I2SGX_SRD_WL_CHANGE  (1 << 1)
#define I2SGX_SRD_TIMEOUT    (1 << 2)

#define SRD_CH_NUM_MAX 4

typedef enum srd_user_type {
  SRD_USER_TYPE_CLOSE,
  SRD_USER_TYPE_I2STX0,
  SRD_USER_TYPE_I2STX1,
  SRD_USER_TYPE_I2STX2,
  SRD_USER_TYPE_I2STX3,
  SRD_USER_TYPE_I2STX4,
  SRD_USER_TYPE_I2SRX0,
  SRD_USER_TYPE_I2SRX1,
  SRD_USER_TYPE_I2SRX2,
  SRD_USER_TYPE_I2SRX3,
  SRD_USER_TYPE_I2SRX4,
}srd_user_type_e;

typedef struct phy_srd_channel{
  int (*srd_callback)(void *cb_data, uint32_t cmd, void *param);
  void *cb_data;
}phy_srd_channel_t;

/*
 * enum a_pll_series_e
 * @brief The series of audio pll
 */
typedef enum {
  AUDIOPLL_44KSR = 0, /* 44.1K sample rate seires */
  AUDIOPLL_48KSR /* 48K sample rate series */
} a_pll_series_e;

/*
 * enum a_pll_type_e
 * @brief The audio pll type selection
 */
typedef enum {
  AUDIOPLL_TYPE_0 = 0, /* AUDIO_PLL0 */
  AUDIOPLL_TYPE_1, /* AUDIO_PLL1 */
} a_pll_type_e;

/*
 * enum a_mclk_type_e
 * @brief The rate of MCLK in the multiple of sample rate
 * @note DAC MCLK is always 256FS, and the I2S MCLK depends on BCLK (MCLK = 4BCLK)
 */
typedef enum {
  MCLK_64FS = 64,
  MCLK_96FS = 96,
  MCLK_128FS = 128,
  MCLK_192FS = 192,
  MCLK_256FS = 256,
  MCLK_384FS = 384,
  MCLK_512FS = 512,
  MCLK_768FS = 768,
  MCLK_1024FS = 1024,
  MCLK_1536FS = 1536,
  MCLK_2048FS = 2048,
  MCLK_3072FS = 3072,
  MCLK_4096FS = 4096,
  MCLK_6144FS = 6144,
} a_mclk_type_e;

/*
 * enum a_i2sg0_mclk_clksrc_e
 * @brief The MCLK clock source of i2s selection
 */
typedef enum {
    CLK_SRC_I2SGX = 0,   /* I2SX clock source from I2SX MCLK */
    CLK_SRC_DAC_256FS,   /* I2SX clock source from DAC 256FS */
    CLK_SRC_I2SGX_EXT,   /* I2SX clock source from I2STX extern MCLK */
} a_i2s_gx_mclk_clksrc_e;

typedef enum {
    I2SCLK_ID_0,
    I2SCLK_ID_1,
    I2SCLK_ID_2,
    I2SCLK_ID_3,
    I2SCLK_ID_4,
} a_i2sclk_id_e;

typedef enum {
    I2S_TX_DIRECT,
    I2S_RX_DIRECT,
    I2S_LOOP_DIRECT,
} a_i2s_direct_e;
/**
 * union phy_i2s_gclk1234_features
 * @brief The infomation from DTS to control the I2SRX features to enable or nor.
 */
typedef union {
    uint32_t raw;
    struct {
        uint32_t i2sgx_clk_src: 1;/*0:pll0 m1pll1*/
        uint32_t gx_clk_div : 4; /* mclk是多少倍blck */
        uint32_t mclk_src: 2;/*0 i2sgx 1:dac,2:ext*/
        uint32_t b_lr_clk_src: 1; /* 0:gx，1:ext */
        uint32_t bclk_div : 2; /* mclk是多少倍blck */
        uint32_t lr_div : 3; /* bclk是多少倍lrlck */
        uint32_t lrclk_proc : 2; /* LRCLK process */
        uint32_t i2sclk_pad: 1; /* master mode or slaver mode; 0: master 1: slaver */
        uint32_t srd_clk_src: 2;
        uint32_t srd_clk_en: 1;

    } v;
} phy_i2s_gclk1234_features;


#define AUDIO_DUMP_MEM(data, len) \
  { \
    uint32_t i; \
    for (i = 0; i < len; i += 4) { \
      LOG_INF("0x%08x ", *(uint32_t *)&data[i]); \
    } \
  }
void adc_reset_control(bool enable);
void adc_dac_power_regulator(int enable);
void i2s_en(uint8_t id, a_i2s_direct_e direct);
void i2s_en_disable(uint8_t id, a_i2s_direct_e direct);
void i2sgx_srd_init(phy_srd_channel_t *srd_config, a_i2sclk_id_e id,
                  bool en, srd_user_type_e srd_user_type);
void i2sgx_clk_cfg(phy_i2s_gclk1234_features i2s_gx_features, a_i2sclk_id_e id, bool en);
uint32_t audio_sr_khz_to_hz(audio_sr_sel_e sr_khz);
audio_sr_sel_e audio_sr_hz_to_Khz(uint32_t sr_hz);
int audio_get_pll_sample_rate_dac_fifo0(uint8_t div, uint8_t fir_div,
          uint8_t fir2x_div, uint8_t cic_div, a_pll_type_e index);
int audio_get_pll_setting_dac_fifo0(audio_sr_sel_e sr_khz,uint8_t *div,
  uint8_t *fir_div,uint8_t *fir2x_div, uint8_t *cic_div,uint8_t *series);
int audio_get_pll_sample_rate_dac_fifo1(uint8_t tts_root_div, uint8_t fir_div,
  uint8_t fir2x_div, a_pll_type_e index);
int audio_get_pll_setting_dac_fifo1(audio_sr_sel_e sr_khz,uint8_t *tts_root_div,
  uint8_t *fir_div,uint8_t *fir2x_div, uint8_t *series);
int audio_get_pll_setting(audio_sr_sel_e sr_khz, a_mclk_type_e mclk,
  uint8_t *div, uint8_t *fir_div, uint8_t *dmic_div,
  uint8_t *amic_ovfs, uint8_t *dmic_ovfs, uint8_t *series);
int audio_get_pll_setting_i2s(uint16_t sr_khz, a_mclk_type_e mclk,
  uint8_t *div, uint8_t *series);
int audio_pll_check_config(a_pll_series_e series, uint8_t *index);
int audio_get_pll_sample_rate(a_mclk_type_e mclk, uint8_t div, uint8_t fir_div,
      uint8_t dmic_div, uint8_t amic_ovfs, uint8_t dmic_ovfs, a_pll_type_e index);
int audio_get_pll_sample_rate_i2s(a_mclk_type_e mclk, uint8_t clk_div, a_pll_type_e index);
int audio_get_pll_sample_rate_spdiftx(uint8_t clk_div, uint8_t main_clk_div,
  uint8_t fir2x_div, a_pll_type_e index);
int audio_get_pll_setting_spdiftx(uint16_t sr_khz,
  uint8_t *clk_div, uint8_t *main_clk_div, uint8_t *series);
int audio_pll_get_aps(a_pll_type_e index, audio_aps_mode_e aps_mode);
int audio_pll_set_aps(a_pll_type_e index, audio_aps_mode_e aps_mode,
                        audio_aps_level_e level);
void audio_pll_set(a_pll_type_e index, a_pll_series_e series);
void audio_pll_unset(a_pll_type_e index);

#endif /* __AUDIO_ACTS_UTILS_H__ */
