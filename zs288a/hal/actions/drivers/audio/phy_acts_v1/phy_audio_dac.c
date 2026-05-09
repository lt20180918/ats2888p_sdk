/**
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio DAC physical channel implementation
 */

/*
 * Features:
 *    - Build in a 24 bits input sigma-delta DAC.
 *    - 16 * 2 * 24 bits FIFO.
 *    - Support digital volume with zero cross detection.
 *    - Sample rate support 8k/12k/11.025k/16k/22.05k/24k/32k/44.1k/48k/88.2k/96k.
 *  - Support antipop to restrain noise.
 */

/*
 * Signal List
 *   - AVCC: Analog power
 *  - AGND: Analog ground
 *  - PAGND: Ground for PA
 *  - AOUTL/AOUTLP: Left output of PA / Left Positive output of PA
 *  - AOUTR/AOUTLN: Right output of PA / Left Negative output of PA
 *  - AOUTRP/VRO: Right Positive output of PA / Virtual Ground for PA
 *  - AOUTRN/VROS: Right Negative output of PA / VRO Sense for PA
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <ksched.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_out.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/gpio.h>
LOG_MODULE_REGISTER(dac0, LOG_LEVEL_INF);

/**********************************dts configs*****************************************/
#define PROP(prop)     DT_PROP(DACNODE, prop)
#define HAS_PROP(prop) DT_NODE_HAS_PROP(DACNODE, prop)

#define REG_BASE          DT_REG_ADDR(DACNODE)
#define CLK_ID            PROP(clock_id)
#define RST_ID            PROP(reset_id)
#define DAC_DATA_SRC(idx) DT_PROP_OR(DACNODE, dac##idx##_data_src, 0)

#define DAC_POWER_PREFERRED       DT_PROP_OR(DACNODE, dac_powerperf, 1)
/**
 * The DAC working mode in dedicated PCB layout.
 * - 0: single-end(non-direct drive) mode
 * - 1: single-end(direct drive VRO) mode,eagle can't support
 * - 2: differential mode
 */
#define CONFIG_AUDIO_DAC_0_LAYOUT (2)

/* If 1 to enable DAC high performance which only works in differential layout */
#define CONFIG_AUDIO_DAC_HIGH_PERFORMACE_DIFF_EN (1)

#if (CONFIG_AUDIO_DAC_HIGH_PERFORMACE_DIFF_EN == 1)
#define CONFIG_AUDIO_DAC_HIGH_PERFORMANCE_SHCL_PW      (0xc8)
#define CONFIG_AUDIO_DAC_HIGH_PERFORMANCE_SHCL_SET     (0xe1)
#define CONFIG_AUDIO_DAC_HIGH_PERFORMANCE_SHCL_CURBIAS (0)
#endif

/**
 * The EAGLE DAC PA gain setting as below:
 * PA gain    DIFF out(rms)
 *   12          6dbv
 *   11          5dbv
 *   10          3dbv
 *   9           3dbv
 *   8           2dbv
 *   7           1dbv
 *   6           0dbv
 *   5          -1dbv
 *   4          -2dbv
 *   3          -3dbv
 *   2          -4dbv
 *   1          -5dbv
 *   0          -6dbv
 */
#define CONFIG_AUDIO_DAC_0_PA_VOL (12)

/* Enable DAC left and right channels mix function. */
#define CONFIG_AUDIO_DAC_0_LR_MIX (0)

/* Enable DAC SDM(noise detect mute) function. */
#define CONFIG_AUDIO_DAC_0_NOISE_DETECT_MUTE (1)

/* SDM mute counter configuration. */
#define CONFIG_AUDIO_DAC_0_SDM_CNT (0x1000)

/* SDM noise dectection threshold */
#define CONFIG_AUDIO_DAC_0_SDM_THRES (0x800)

/* Enable DAC automute function when continuously output 512x(configurable) samples 0 data. */
#define CONFIG_AUDIO_DAC_0_AUTOMUTE (0)

#define CONFIG_AUDIO_DAC_0_L_AUTOMUTE_LINK (1)
#define CONFIG_AUDIO_DAC_0_R_AUTOMUTE_LINK (1)
#define CONFIG_AUDIO_DAC_0_M_AUTOMUTE_LINK (1)

/* Enable ADC loopback to DAC function. */
#define CONFIG_AUDIO_DAC_0_LOOPBACK (0)

/* If 1 to mute the DAC left channel. */
#define CONFIG_AUDIO_DAC_0_LEFT_MUTE (0)

/* If 1 to mute the DAC right channel. */
#define CONFIG_AUDIO_DAC_0_RIGHT_MUTE (0)

/* If 1 to mute the DAC middle channel. */
#define CONFIG_AUDIO_DAC_0_MIDDLE_MUTE (0)

/* Auto mute counter configuration. */
#define CONFIG_AUDIO_DAC_0_AM_CNT (0x1000)

/* Auto noise dectection threshold */
#define CONFIG_AUDIO_DAC_0_AM_THRES (0x20)

/* If 1 to enable DAC automute IRQ function. */
#define CONFIG_AUDIO_DAC_0_AM_IRQ (0)

/* The threshold to generate half empty IRQ signal. */
#define CONFIG_AUDIO_DAC_0_PCMBUF_HE_THRES (0xe0)

/* The threshold to generate half full IRQ signal. */
#define CONFIG_AUDIO_DAC_0_PCMBUF_HF_THRES (0xf0)

/* The threshold to generate half empty IRQ signal. */
#define CONFIG_AUDIO_DAC_1_PCMBUF_HE_THRES (0x70)

/* The threshold to generate half full IRQ signal. */
#define CONFIG_AUDIO_DAC_1_PCMBUF_HF_THRES (0x80)

/* If 1 to open external PA when power on */
#define CONFIG_POWERON_OPEN_EXTERNAL_PA (0)

/* If 1 to enable DAC power perfered  */

/* If 1 to wait for writting PCMBUF completly */
#define CONFIG_AUDIO_DAC_WAIT_WRITE_PCMBUF_FINISH (1)

/* The timeout out of writing PCMBUF in microsecond */
#define CONFIG_AUDIO_DAC_WAIT_WRITE_PCMBUF_TIMEOUT_US (1000000)

/* The sleep time in millisecond to of writing PCMBUF */
#define CONFIG_AUDIO_DAC_WAIT_WRITE_PCMBUF_SLEEP_MS (0)

#if (CONFIG_AUDIO_DAC_WAIT_WRITE_PCMBUF_FINISH != 0)
/* Wait until next time writing pcmbuf to write previous one completely */
#define CONFIG_AUDIO_DAC_WAIT_WRITE_PCMBUF_NEXT_TIME (0)
#endif

/*************************************************************************************/
/*
 * DAC_DIGCTL
 */
#define DAC_DIGCTL_US_FILTER_MODE_SHIFT (29)
#define DAC_DIGCTL_US_FILTER_MODE_MASK  (0x7 << DAC_DIGCTL_US_FILTER_MODE_SHIFT)
#define DAC_DIGCTL_US_FILTER_MODE(x)    (x << DAC_DIGCTL_US_FILTER_MODE_SHIFT)
#define DAC_DIGCTL_PHASE_ALIGN          BIT(28)
#define DAC_DIGCTL_SDM_MODE_SEL         BIT(25)
#define DAC_DIGCTL_SDM_DITH_EN          BIT(24)
#define DAC_DIGCTL_DAF1M2DAEN           BIT(18)
#define DAC_DIGCTL_DAF0M2DAEN           BIT(17)
#define DAC_DIGCTL_DADEN                BIT(15)
#define DAC_DIGCTL_DDDEN                BIT(14)
#define DAC_DIGCTL_DADCS_SHIFT          (12)
#define DAC_DIGCTL_DADCS_MASK           (0x3 << DAC_DIGCTL_DADCS_SHIFT)
#define DAC_DIGCTL_DADCS(X)             (X << DAC_DIGCTL_DADCS_SHIFT)
#define DAC_DIGCTL_MULT_DEVICE_SHIFT    (10)
#define DAC_DIGCTL_MULT_DEVICE_MASK     (0x3 << DAC_DIGCTL_MULT_DEVICE_SHIFT)
#define DAC_DIGCTL_MULT_DEVICE(X)       (X << DAC_DIGCTL_MULT_DEVICE_SHIFT)
#define DAC_DIGCTL_DALRMIX              BIT(9)
#define DAC_DIGCTL_DACHNUM              BIT(8)
#define DAC_DIGCTL_SR_SHIFT             (4)
#define DAC_DIGCTL_SR_MASK              (0xF << DAC_DIGCTL_SR_SHIFT)
#define DAC_DIGCTL_SR(X)                (X << DAC_DIGCTL_SR_SHIFT)
#define DAC_DIGCTL_CIC_RATE             BIT(3)
#define DAC_DIGCTL_ENDITH               BIT(2)

/*
 * DAC1_DIGCTL
 */
#define DAC1_DIGCTL_DA1MMIX_EN  BIT(22)
#define DAC1_DIGCTL_DA1RMIX_EN  BIT(21)
#define DAC1_DIGCTL_DA1LMIX_EN  BIT(20)
#define DAC1_DIGCTL_DA1F0M2DAEN BIT(17)

/*
 * DAC_FIFOCTL
 */
#define DAC_FIFOCTL_DRQ1_LEVEL_SHIFT  (27)
#define DAC_FIFOCTL_DRQ1_LEVEL_MASK   (0x1F << DAC_FIFOCTL_DRQ1_LEVEL_SHIFT)
#define DAC_FIFOCTL_DRQ1_LEVEL(x)     (x << DAC_FIFOCTL_DRQ1_LEVEL_SHIFT)
#define DAC_FIFOCTL_PCMBUF1IS_SHIFT   (24)
#define DAC_FIFOCTL_PCMBUF1IS_MASK    (0x7 << DAC_FIFOCTL_PCMBUF1IS_SHIFT)
#define DAC_FIFOCTL_PCMBUF1IS(x)      (x << DAC_FIFOCTL_PCMBUF1IS_SHIFT)
#define DAC_FIFOCTL_DACFIFO1_DMAWIDTH BIT(23)
#define DAC_FIFOCTL_DAF1_DDMA_DRQ     BIT(19)
#define DAC_FIFOCTL_DAF1EDE           BIT(17)
#define DAC_FIFOCTL_DAF1RT            BIT(16)
#define DAC_FIFOCTL_DRQ0_LEVEL_SHIFT  (11)
#define DAC_FIFOCTL_DRQ0_LEVEL_MASK   (0x1F << DAC_FIFOCTL_DRQ0_LEVEL_SHIFT)
#define DAC_FIFOCTL_DRQ0_LEVEL(x)     (x << DAC_FIFOCTL_DRQ0_LEVEL_SHIFT)
#define DAC_FIFOCTL_PCMBUF0IS_SHIFT   (8)
#define DAC_FIFOCTL_PCMBUF0IS_MASK    (0x7 << DAC_FIFOCTL_PCMBUF0IS_SHIFT)
#define DAC_FIFOCTL_PCMBUF0IS(x)      (x << DAC_FIFOCTL_PCMBUF0IS_SHIFT)
#define DAC_FIFOCTL_DACFIFO0_DMAWIDTH BIT(7)
#define DAC_FIFOCTL_DAF0IS_SHIFT      (4)
#define DAC_FIFOCTL_DAF0IS_MASK       (0x7 << DAC_FIFOCTL_DAF0IS_SHIFT)
#define DAC_FIFOCTL_DAF0IS(x)         (x << DAC_FIFOCTL_DAF0IS_SHIFT)
#define DAC_FIFOCTL_DAF0_DDMA_DRQ     BIT(3)
#define DAC_FIFOCTL_DAF0EDE           BIT(1)
#define DAC_FIFOCTL_DAF0RT            BIT(0)

/*
 * DAC1_FIFOCTL
 */
#define DAC1_FIFOCTL_DA1DRQ0_LEVEL_SHIFT 11
#define DAC1_FIFOCTL_DA1DRQ0_LEVEL_MASK  (0x1F << 11)
#define DAC1_FIFOCTL_DA1DRQ0_LEVEL(x)    (x << 11)
#define DAC1_FIFOCTL_DA1FIFO0_DMAWIDTH   BIT(7)
#define DAC1_FIFOCTL_DA1FIS_SHIFT        4
#define DAC1_FIFOCTL_DA1FIS_MASK         (0x7 << 4)
#define DAC1_FIFOCTL_DA1FIS(x)           (x << 4)
#define DAC1_FIFOCTL_DA1F0_DSPDMA_DRQ    BIT(3)
#define DAC1_FIFOCTL_DA1F0EDE            BIT(1)
#define DAC1_FIFOCTL_DA1F0RT             BIT(0)

/*
 * DAC_STAT
 */
#define DAC_STAT_DAF1S_SHIFT (8)
#define DAC_STAT_DAF1S_MASK  (0x3F << DAC_STAT_DAF1S_SHIFT)
#define DAC_STAT_DAF0S_SHIFT (0)
#define DAC_STAT_DAF0S_MASK  (0x3F << DAC_STAT_DAF0S_SHIFT)

/*
 * DAC1_STAT
 */
#define DAC1_STAT_DAF0S_SHIFT (0)
#define DAC1_STAT_DAF0S_MASK  (0x3F << DAC_STAT_DAF1S_SHIFT)

/*
 * DAC_DAT_FIFO0
 */
#define DAC_DAT_FIFO0_DAFDAT_SHIFT (8)
#define DAC_DAT_FIFO0_DAFDAT_MASK  (0xFFFFFF << DAC_DAT_FIFO0_DAFDAT_SHIFT)
#define DAC_DAT_FIFO0_DAFDAT(x)    (((x) & DAC_DAT_FIFO0_DAFDAT_MASK) >> DAC_DAT_FIFO0_DAFDAT_SHIFT)

/*
 * DAC_DAT_FIFO1
 */
#define DAC_DAT_FIFO1_DAFDAT_SHIFT (8)
#define DAC_DAT_FIFO1_DAFDAT_MASK  (0xFFFFFF << DAC_DAT_FIFO1_DAFDAT_SHIFT)
#define DAC_DAT_FIFO1_DAFDAT(x)    (((x) & DAC_DAT_FIFO1_DAFDAT_MASK) >> DAC_DAT_FIFO1_DAFDAT_SHIFT)

/*
 * DAC1_DAT_FIFO0
 */
#define DAC1_DAT_FIFO0_DAFDAT_SHIFT (8)
#define DAC1_DAT_FIFO0_DAFDAT_MASK  (0xFFFFFF << DAC1_DAT_FIFO0_DAFDAT_SHIFT)
#define DAC1_DAT_FIFO0_DAFDAT(x)    (((x) & DAC1_DAT_FIFO0_DAFDAT_MASK) >> DAC1_DAT_FIFO0_DAFDAT_SHIFT)

/*
 * VOL_LCH
 */
#define VOL_LCH_TO_CNT        BIT(20)
#define VOL_LCH_ADJ_CNT_SHIFT (12)
#define VOL_LCH_ADJ_CNT_MASK  (0xFF << VOL_LCH_ADJ_CNT_SHIFT) /* the same as sample rate */
#define VOL_LCH_ADJ_CNT(x)    ((x) << VOL_LCH_ADJ_CNT_SHIFT)
#define VOL_LCH_DONE_STA                                                                           \
    BIT(11) /* If 1 to indicate that DAC volume left channel soft stepping gain reach target done  \
             */
#define VOL_LCH_SOFT_STEP_EN BIT(10)
#define VOL_LCH_VOLLZCTOEN   BIT(9)
#define VOL_LCH_VOLLZCEN     BIT(8)
#define VOL_LCH_VOLL_SHIFT   (0)
#define VOL_LCH_VOLL_MASK    (0xFF << VOL_LCH_VOLL_SHIFT)
#define VOL_LCH_VOLL(x)      ((x) << VOL_LCH_VOLL_SHIFT)

#define VOL_LCH_SOFT_CFG_DEFAULT (VOL_LCH_VOLLZCEN | VOL_LCH_VOLLZCTOEN | VOL_LCH_SOFT_STEP_EN)

/*
 * VOL_RCH
 */
#define VOL_RCH_TO_CNT        BIT(20)
#define VOL_RCH_ADJ_CNT_SHIFT (12)
#define VOL_RCH_ADJ_CNT_MASK  (0xFF << VOL_RCH_ADJ_CNT_SHIFT)
#define VOL_RCH_ADJ_CNT(x)    ((x) << VOL_RCH_ADJ_CNT_SHIFT)
#define VOL_RCH_DONE_STA      BIT(11)
#define VOL_RCH_SOFT_STEP_EN  BIT(10)
#define VOL_RCH_VOLRZCTOEN    BIT(9)
#define VOL_RCH_VOLRZCEN      BIT(8)
#define VOL_RCH_VOLR_SHIFT    (0)
#define VOL_RCH_VOLR_MASK     (0xFF << VOL_RCH_VOLR_SHIFT)
#define VOL_RCH_VOLR(x)       ((x) << VOL_RCH_VOLR_SHIFT)

#define VOL_RCH_SOFT_CFG_DEFAULT (VOL_RCH_VOLRZCEN | VOL_RCH_VOLRZCTOEN | VOL_RCH_SOFT_STEP_EN)

/*
 * vol_mch
 */
#define VOL_MCH_TO_CNT        BIT(20)
#define VOL_MCH_ADJ_CNT_SHIFT (12)
#define VOL_MCH_ADJ_CNT_MASK  (0xFF << 12) /* the same as sample rate */
#define VOL_MCH_ADJ_CNT(x)    ((x) << 12)
#define VOL_MCH_DONE_STA                                                                           \
    BIT(11) /* If 1 to indicate that DAC volume left channel soft stepping gain reach target done  \
             */
#define VOL_MCH_SOFT_STEP_EN BIT(10)
#define VOL_MCH_VOLLZCTOEN   BIT(9)
#define VOL_MCH_VOLLZCEN     BIT(8)
#define VOL_MCH_VOLL_SHIFT   (0)
#define VOL_MCH_VOLL_MASK    (0xFF << 0)
#define VOL_MCH_VOLL(x)      ((x) << 0)

#define VOL_MCH_SOFT_CFG_DEFAULT (VOL_MCH_VOLLZCEN | VOL_MCH_VOLLZCTOEN | VOL_MCH_SOFT_STEP_EN)

/*
 * VOL1_LCH
 */
#define VOL1_LCH_TO_CNT        BIT(20)
#define VOL1_LCH_ADJ_CNT_SHIFT (12)
#define VOL1_LCH_ADJ_CNT_MASK  (0xFF << 12) /* the same as sample rate */
#define VOL1_LCH_ADJ_CNT(x)    ((x) << 12)
#define VOL1_LCH_DONE_STA                                                                          \
    BIT(11) /* If 1 to indicate that DAC volume left channel soft stepping gain reach target done  \
             */
#define VOL1_LCH_SOFT_STEP_EN BIT(10)
#define VOL1_LCH_VOLLZCTOEN   BIT(9)
#define VOL1_LCH_VOLLZCEN     BIT(8)
#define VOL1_LCH_VOLL_SHIFT   (0)
#define VOL1_LCH_VOLL_MASK    (0xFF << 0)
#define VOL1_LCH_VOLL(x)      ((x) << 0)

#define VOL1_LCH_SOFT_CFG_DEFAULT (VOL1_LCH_VOLLZCEN | VOL1_LCH_VOLLZCTOEN | VOL1_LCH_SOFT_STEP_EN)

/*
 * DAC_ALL_IRQ
 */
#define DAC_ALL_IRQ_OVDT_IRQ          BIT(31)
#define DAC_ALL_IRQ_FADOUT_IRQ_EN     BIT(30)
#define DAC_ALL_IRQ_AMM_IRQ_EN        BIT(24)
#define DAC_ALL_IRQ_AMR_IRQ_EN        BIT(23)
#define DAC_ALL_IRQ_AML_IRQ_EN        BIT(22)
// #define DAC_ALL_IRQ_SDM_CNT1_IE                     BIT(21)
#define DAC_ALL_IRQ_SDM_CNT_IE        BIT(20)
#define DAC_ALL_IRQ_PCM_CNT1_IE       BIT(19)
#define DAC_ALL_IRQ_PCM_CNT_IE        BIT(18)
// #define DAC_ALL_IRQ_VOLR1_IRQ_EN                    BIT(17)
// #define DAC_ALL_IRQ_VOLL1_IRQ_EN                    BIT(16)
#define DAC_ALL_IRQ_VOLM_IRQ_EN       BIT(16)
#define DAC_ALL_IRQ_VOLR_IRQ_EN       BIT(15)
#define DAC_ALL_IRQ_VOLL_IRQ_EN       BIT(14)
#define DAC_ALL_IRQ_FIFI1_MASK        (0x7 << 10)
#define DAC_ALL_IRQ_DAF1EIE           BIT(13)
#define DAC_ALL_IRQ_FIFO1_EPEN        BIT(12)
#define DAC_ALL_IRQ_FIFO1_FUEN        BIT(11)
#define DAC_ALL_IRQ_FIFO0_MASK        (0x7 << 8)
#define DAC_ALL_IRQ_DAF0EIE           BIT(10)
#define DAC_ALL_IRQ_FIFO0_EMEN        BIT(9)
#define DAC_ALL_IRQ_FIFO0_FUEN        BIT(8)
#define DAC_ALL_IRQ_PCM_BUF1_CTL_MASK (0xf << 4)
#define DAC_ALL_IRQ_PATH1_PCMBEPIE    BIT(7)
#define DAC_ALL_IRQ_PATH1_PCMBFUIE    BIT(6)
#define DAC_ALL_IRQ_PATH1_PCMBHEIE    BIT(5)
#define DAC_ALL_IRQ_PATH1_PCMBHFIE    BIT(4)
#define DAC_ALL_IRQ_PCM_BUF_CTL_MASK  (0xf << 0)
#define DAC_ALL_IRQ_PCMBEPIE          BIT(3)
#define DAC_ALL_IRQ_PCMBFUIE          BIT(2)
#define DAC_ALL_IRQ_PCMBHEIE          BIT(1)
#define DAC_ALL_IRQ_PCMBHFIE          BIT(0)

/*
 * DA1_ALL_IRQ
 */
#define DAC1_ALL_IRQ_VOL1_IRQ_EN BIT(14)
#define DAC1_ALL_IRQ_DA1F0_IE    BIT(10)
#define DAC1_ALL_IRQ_DA1F0_EPIE  BIT(9)
#define DAC1_ALL_IRQ_DA1F0_FUIE  BIT(8)

/*
 * DAC_ALL_PD
 */
#define DAC_ALL_PD_OVDT_PD           BIT(31)
#define DAC_ALL_PD_FADOUT_M_PD       BIT(29)
#define DAC_ALL_PD_FADOUT_R_PD       BIT(28)
#define DAC_ALL_PD_FADOUT_L_PD       BIT(27)
#define DAC_ALL_PD_AMM_OUT_PD        BIT(26)
#define DAC_ALL_PD_AMR_OUT_PD        BIT(25)
#define DAC_ALL_PD_AML_OUT_PD        BIT(24)
#define DAC_ALL_PD_AMM_IN_PD         BIT(23)
#define DAC_ALL_PD_AMR_IN_PD         BIT(22)
#define DAC_ALL_PD_AML_IN_PD         BIT(21)
// #define DAC_ALL_PD_SDM_CNT1_PD                      BIT(21)
#define DAC_ALL_PD_SDM_CNT_PD        BIT(20)
#define DAC_ALL_PD_PCM_CNT1_PD       BIT(19)
#define DAC_ALL_PD_PCM_CNT_PD        BIT(18)
// #define DAC_ALL_PD_VOL1_RCH_DONE_PD                 BIT(17)
#define DAC_ALL_PD_VOL_MCH_DONE_PD   BIT(16)
#define DAC_ALL_PD_VOL_RCH_DONE_PD   BIT(15)
#define DAC_ALL_PD_VOL_LCH_DONE_PD   BIT(14)
#define DAC_ALL_PD_FIFI1_MASK        (0x7 << 10)
#define DAC_ALL_PD_DAF1EIP           BIT(13)
#define DAC_ALL_PD_FIFO1_EMPTY_PD    BIT(12)
#define DAC_ALL_PD_FIFO1_FULL_PD     BIT(11)
#define DAC_ALL_PD_FIFO0_MASK        (0x7 << 8)
#define DAC_ALL_PD_DAF0EIP           BIT(10)
#define DAC_ALL_PD_FIFO0_EMPTY_PD    BIT(9)
#define DAC_ALL_PD_FIFO0_FULL_PD     BIT(8)
#define DAC_ALL_PD_PCM_BUF1_CTL_MASK (0xf << 4)
#define DAC_ALL_PD_PATH1_PCMBEIP     BIT(7)
#define DAC_ALL_PD_PATH1_PCMBFIP     BIT(6)
#define DAC_ALL_PD_PATH1_PCMBHEIP    BIT(5)
#define DAC_ALL_PD_PATH1_PCMBHFIP    BIT(4)
#define DAC_ALL_PD_PCM_BUF_CTL_MASK  (0xf << 0)
#define DAC_ALL_PD_PCMBEIP           BIT(3)
#define DAC_ALL_PD_PCMBFIP           BIT(2)
#define DAC_ALL_PD_PCMBHEIP          BIT(1)
#define DAC_ALL_PD_PCMBHFIP          BIT(0)

/*
 * DAC1_ALL_PD
 */
#define DAC1_ALL_PD_VOL1_DONE_PD   BIT(14)
#define DAC1_ALL_PD_DA1F0_EIP      BIT(10)
#define DAC1_ALL_PD_DA1F0_EMPTY_PD BIT(9)
#define DAC1_ALL_PD_DA1F0_FULL_PD  BIT(8)

/*
 * PCM_BUF_STAT
 */
#define PCM_BUF_STAT_PCMBS_SHIFT (0)
#define PCM_BUF_STAT_PCMBS_MASK                                                                    \
    (0x7FF << PCM_BUF_STAT_PCMBS_SHIFT) /* indicates the available samples to fill */

/*
 * PCM_BUF1_STAT
 */
#define PCM_BUF_STAT_PATH1_PCMBS_SHIFT (0)
#define PCM_BUF_STAT_PATH1_PCMBS_MASK                                                              \
    (0x3FF << PCM_BUF_STAT_PATH1_PCMBS_SHIFT) /* indicates the available samples to fill */

/*
 * PCM_BUF_THRES_HE
 */
#define PCM_BUF_THRES_HE_THRESHOLD_SHIFT (0)
#define PCM_BUF_THRES_HE_THRESHOLD_MASK  (0x7FF << PCM_BUF_THRES_HE_THRESHOLD_SHIFT)

/*
 * PCM_BUF1_THRES_HE
 */
#define PCM_BUF_THRES_HE_PATH1_THRESHOLD_SHIFT (0)
#define PCM_BUF_THRES_HE_PATH1_THRESHOLD_MASK  (0x3FF << PCM_BUF_THRES_HE_PATH1_THRESHOLD_SHIFT)

/*
 * PCM_BUF_THRES_HF
 */
#define PCM_BUF_THRES_HF_THRESHOLD_SHIFT (0)
#define PCM_BUF_THRES_HF_THRESHOLD_MASK  (0x7FF << PCM_BUF_THRES_HF_THRESHOLD_SHIFT)

/*
 * PCM_BUF1_THRES_HF
 */
#define PCM_BUF_THRES_HF_PATH1_THRESHOLD_SHIFT (0)
#define PCM_BUF_THRES_HF_PATH1_THRESHOLD_MASK  (0x3FF << PCM_BUF_THRES_HF_PATH1_THRESHOLD_SHIFT)

/*
 * PCM_BUF_CNT
 */
#define PCM_BUF_CNT_EN        BIT(16)
#define PCM_BUF_CNT_CNT_SHIFT (0)
#define PCM_BUF_CNT_CNT_MASK  (0xFFFF << PCM_BUF_CNT_CNT_SHIFT)

/*
 * PCM_BU1F_CNT
 */
#define PCM_BUF1_CNT_EN        BIT(16)
#define PCM_BUF1_CNT_CNT_SHIFT (0)
#define PCM_BUF1_CNT_CNT_MASK  (0xFFFF << PCM_BUF1_CNT_CNT_SHIFT)

/*
 * SDM_DITHER_CTL
 */
#define SDM_DITHER_CTL_SHIFT_BIT_SHIFT (1)
#define SDM_DITHER_CTL_SHIFT_BIT_MASK  (0xF << SDM_DITHER_CTL_SHIFT_BIT_SHIFT)
#define SDM_DITHER_CTL_SHIFT_BIT(x)    (x << SDM_DITHER_CTL_SHIFT_BIT_SHIFT)
#define SDM_DITHER_CTL_EN              BIT(0)

/*
 * AUTO_MUTE_CTL_L
 */
#define AUTO_MUTE_L_CTL_AMCNT_SHIFT   (16) /* auto mute counter */
#define AUTO_MUTE_L_CTL_AMCNT_MASK    (0xFFFF << AUTO_MUTE_L_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_L_CTL_AMCNT(x)      ((x) << AUTO_MUTE_L_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_L_CTL_AMTH_SHIFT    (4) /* auto mute threshold */
#define AUTO_MUTE_L_CTL_AMTH_MASK     (0xFFF << AUTO_MUTE_L_CTL_AMTH_SHIFT)
#define AUTO_MUTE_L_CTL_AMTH(x)       ((x) << AUTO_MUTE_L_CTL_AMTH_SHIFT)
#define AUTO_MUTE_L_CTL_MUTE_SDM      BIT(3)
#define AUTO_MUTE_L_CTL_AUMUTE_LINK   BIT(2)
#define AUTO_MUTE_L_CTL_AUMUTE_PA_CTL BIT(1)
#define AUTO_MUTE_L_CTL_AMEN          BIT(0)

/*
 * AUTO_MUTE_CTL_R
 */
#define AUTO_MUTE_R_CTL_AMCNT_SHIFT   (16) /* auto mute counter */
#define AUTO_MUTE_R_CTL_AMCNT_MASK    (0xFFFF << AUTO_MUTE_R_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_R_CTL_AMCNT(x)      ((x) << AUTO_MUTE_R_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_R_CTL_AMTH_SHIFT    (4) /* auto mute threshold */
#define AUTO_MUTE_R_CTL_AMTH_MASK     (0xFFF << AUTO_MUTE_R_CTL_AMTH_SHIFT)
#define AUTO_MUTE_R_CTL_AMTH(x)       ((x) << AUTO_MUTE_R_CTL_AMTH_SHIFT)
#define AUTO_MUTE_R_CTL_MUTE_SDM      BIT(3)
#define AUTO_MUTE_R_CTL_AUMUTE_LINK   BIT(2)
#define AUTO_MUTE_R_CTL_AUMUTE_PA_CTL BIT(1)
#define AUTO_MUTE_R_CTL_AMEN          BIT(0)

/*
 * AUTO_MUTE_CTL_M
 */
#define AUTO_MUTE_M_CTL_AMCNT_SHIFT   (16) /* auto mute counter */
#define AUTO_MUTE_M_CTL_AMCNT_MASK    (0xFFFF << AUTO_MUTE_M_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_M_CTL_AMCNT(x)      ((x) << AUTO_MUTE_M_CTL_AMCNT_SHIFT)
#define AUTO_MUTE_M_CTL_AMTH_SHIFT    (4) /* auto mute threshold */
#define AUTO_MUTE_M_CTL_AMTH_MASK     (0xFFF << AUTO_MUTE_M_CTL_AMTH_SHIFT)
#define AUTO_MUTE_M_CTL_AMTH(x)       ((x) << AUTO_MUTE_M_CTL_AMTH_SHIFT)
#define AUTO_MUTE_M_CTL_MUTE_SDM      BIT(3)
#define AUTO_MUTE_M_CTL_AUMUTE_LINK   BIT(2)
#define AUTO_MUTE_M_CTL_AUMUTE_PA_CTL BIT(1)
#define AUTO_MUTE_M_CTL_AMEN          BIT(0)

/*
 * SDM_SAMPLES_CN
 */
#define SDM_SAMPLES_CNT_EN        BIT(28) /* SDM sample counter enable */
#define SDM_SAMPLES_CNT_CNT_SHIFT (0)     /* SDM sample counter */
#define SDM_SAMPLES_CNT_MASK      (0xFFFFFFF << SDM_SAMPLES_CNT_CNT_SHIFT)

/*
 * SDM_SAMPLES_NUM
 */
#define SDM_SAMPLES_NUM_CNT_SHIFT (0) /* backup DAC_SDM_SAMPLES_CNT when tws/timer irq occured */
#define SDM_SAMPLES_NUM_CNT_MASK  (0xFFFFFFF << SDM_SAMPLES_NUM_CNT_SHIFT)

/*
 * HW_TRIGGER_DAC_CTL
 */
#define HW_TRIGGER_DAC_CTL_INT_DA1EN             BIT(20)
#define HW_TRIGGER_DAC_CTL_INT_DAEN_M            BIT(18)
#define HW_TRIGGER_DAC_CTL_INT_DAEN_R            BIT(17)
#define HW_TRIGGER_DAC_CTL_INT_DAEN_L            BIT(16)
#define HW_TRIGGER_DAC_CTL_INT_DSPDMA_DRQEN1     BIT(13)
#define HW_TRIGGER_DAC_CTL_INT_DSPDMA_DRQEN      BIT(12)
#define HW_TRIGGER_DAC_CTL_INT_DMA_DRQEN1        BIT(9)
#define HW_TRIGGER_DAC_CTL_INT_DMA_DRQ_EN        BIT(8)
#define HW_TRIGGER_DAC_CTL_INT_SDMCNT_EN         BIT(7) /* if 1 to enable SDM counter trigger */
// #define HW_TRIGGER_DAC_CTL_INT_TO_DACFIFO_EN        BIT(7) /* if 1 to enable external signal
// trigger DAC FIFO */
#define HW_TRIGGER_DAC_CTL_INT_SDM_CNT           BIT(6) /* enable to backup DAC_SDM_SAMPLES_CNT */
// #define HW_TRIGGER_DAC_CTL_INT_TO_DAC_EN_L          BIT(5) /* enable external irq signals to
// start DAC digital */ #define HW_TRIGGER_DAC_CTL_INT_TO_DAC_EN_R          BIT(4) /* enable
// external irq signals to start DAC digital */
#define HW_TRIGGER_DAC_CTL_INT_DAC_SHIFT         (4)
#define HW_TRIGGER_DAC_CTL_INT_DAC_MASK          (0x1FFFF << HW_TRIGGER_DAC_CTL_INT_DAC_SHIFT)
#define HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SEL_SHIFT (0) /* external irq source selection */
#define HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SRL_MASK  (0xF << HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SEL_SHIFT)
#define HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SRL(x)    ((x) << HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SEL_SHIFT)

/*
 * DC_REF_DAT_L
 */
#define DC_REF_DAT_L_DC_DAT_SHIFT (8)
#define DC_REF_DAT_L_DC_DAT_MASK  (0xFFFFFF << DC_REF_DAT_L_DC_DAT_SHIFT)

/*
 * DC_REF_DAT_R
 */
#define DC_REF_DAT_R_DC_DAT_SHIFT (8)
#define DC_REF_DAT_R_DC_DAT_MASK  (0xFFFFFF << DC_REF_DAT_R_DC_DAT_SHIFT)

/*
 * DC_REF_DAT_M
 */
#define DC_REF_DAT_M_DC_DAT_SHIFT (8)
#define DC_REF_DAT_M_DC_DAT_MASK  (0xFFFFFF << DC_REF_DAT_M_DC_DAT_SHIFT)

/*
 * DAC_FADEOUT_CTL
 */
#define DAC_FADEOUT_CTL_FADOUT_M_STA       BIT(18)
#define DAC_FADEOUT_CTL_FADOUT_R_STA       BIT(17)
#define DAC_FADEOUT_CTL_FADOUT_L_STA       BIT(16)
#define DAC_FADEOUT_CTL_FADOUT_M_EN        BIT(15)
#define DAC_FADEOUT_CTL_FADOUT_R_EN        BIT(14)
#define DAC_FADEOUT_CTL_FADOUT_L_EN        BIT(13)
#define DAC_FADEOUT_CTL_SDMDLY_LEVEL_SHIFT (8)
#define DAC_FADEOUT_CTL_SDMDLY_LEVEL_MASK  (0 << DAC_FADEOUT_CTL_SDMDLY_LEVEL_SHIFT)
#define DAC_FADEOUT_CTL_SDMDLY_LEVEL(x)    (x << DAC_FADEOUT_CTL_SDMDLY_LEVEL_SHIFT)
#define DAC_FADEOUT_CTL_PCMBEP_LEVEL_SHIFT (0)
#define DAC_FADEOUT_CTL_PCMBEP_LEVEL_MASK  (0 << DAC_FADEOUT_CTL_PCMBEP_LEVEL_SHIFT)
#define DAC_FADEOUT_CTL_PCMBEP_LEVEL(x)    (x << DAC_FADEOUT_CTL_PCMBEP_LEVEL_SHIFT)
/*
 * DAC_FADEMUTE_TH
 */
#define DAC_FADEMUTE_TH_FADMUTE_TH_SHIFT   0
#define DAC_FADEMUTE_TH_FADMUTE_TH_MASK    (0xFFFFFF << 0)
#define DAC_FADEMUTE_TH_FADMUTE_TH(x)      (x << 0)

/*
 * DAC_ANACTL0
 */
#define DAC_ANACTL0_OVFLAG         BIT(31)
#define DAC_ANACTL0_ATPPD          BIT(30)
#define DAC_ANACTL0_ATPSW2         BIT(29)
#define DAC_ANACTL0_ATPSW1         BIT(28)
#define DAC_ANACTL0_BCDISCH        BIT(27)
#define DAC_ANACTL0_ATPRC2EN       BIT(26)
#define DAC_ANACTL0_ATPRCEN        BIT(25)
#define DAC_ANACTL0_LP2EN          BIT(24)
#define DAC_ANACTL0_OVCSEL(x)      (x << 18)
#define DAC_ANACTL0_OVCSEL_SHIFT   18
#define DAC_ANACTL0_OVCSEL_MASK    (0x3F << 18)
#define DAC_ANACTL0_ILITSEL(x)     (x << 16)
#define DAC_ANACTL0_ILITSEL_SHIFT  16
#define DAC_ANACTL0_ILITSEL_MASK   (0x3 << 16)
#define DAC_ANACTL0_OVDISPASEL     BIT(15)
#define DAC_ANACTL0_OVDTEN         BIT(14)
#define DAC_ANACTL0_DFCEN          BIT(13)
#define DAC_ANACTL0_DARSEL         BIT(12)
#define DAC_ANACTL0_PAVOL(x)       (x << 8)
#define DAC_ANACTL0_PAVOL_SHIFT    8
#define DAC_ANACTL0_PAVOL_MASK     (0xF << 8)
#define DAC_ANACTL0_H_MODE(x)      (x << 6)
#define DAC_ANACTL0_H_MODE_SHIFT   6
#define DAC_ANACTL0_H_MODE_MASK    (0x3 << 6)
#define DAC_ANACTL0_H_DLYSEL(x)    (x << 4)
#define DAC_ANACTL0_H_DLYSEL_SHIFT 4
#define DAC_ANACTL0_H_DLYSEL_MASK  (0x3 << 4)
#define DAC_ANACTL0_ZERODT         BIT(3)
#define DAC_ANACTL0_PAOSEN         BIT(2)
#define DAC_ANACTL0_PAEN           BIT(1)
#define DAC_ANACTL0_DACEN          BIT(0)

/*
 * DAC_ANACTL1
 */
#define DAC_ANACTL1_PAIQS(x)     (x << 8)
#define DAC_ANACTL1_PAIQS_SHIFT  8
#define DAC_ANACTL1_PAIQS_MASK   (0x7 << 8)
#define DAC_ANACTL1_IPA(x)       (x << 4)
#define DAC_ANACTL1_IPA_SHIFT    4
#define DAC_ANACTL1_IPA_MASK     (0x7 << 4)
#define DAC_ANACTL1_IOPCM1(x)    (x << 0)
#define DAC_ANACTL1_IOPCM1_SHIFT 0
#define DAC_ANACTL1_IOPCM1_MASK  (0x3 << 0)

/*
 * DAC_COM_ANACTL0
 */
#define DAC_COM_ANACTL0_NFDBGEN          31
#define DAC_COM_ANACTL0_RAMDDGB          30
#define DAC_COM_ANACTL0_RAMPDSTEP_e      29
#define DAC_COM_ANACTL0_RAMPDSTEP_SHIFT  28
#define DAC_COM_ANACTL0_RAMPDSTEP_MASK   (0x3 << 28)
#define DAC_COM_ANACTL0_RAMPDINI         27
#define DAC_COM_ANACTL0_RAMPVOL_e        26
#define DAC_COM_ANACTL0_RAMPVOL_SHIFT    24
#define DAC_COM_ANACTL0_RAMPVOL_MASK     (0x7 << 24)
#define DAC_COM_ANACTL0_RAMPCLKSEL_e     23
#define DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT 22
#define DAC_COM_ANACTL0_RAMPCLKSEL_MASK  (0x3 << 22)
#define DAC_COM_ANACTL0_RAMPOPEN         21
#define DAC_COM_ANACTL0_RAMPDEN          20
#define DAC_COM_ANACTL0_BIASCTLH_e       19
#define DAC_COM_ANACTL0_BIASCTLH_SHIFT   18
#define DAC_COM_ANACTL0_BIASCTLH_MASK    (0x3 << 18)
#define DAC_COM_ANACTL0_IOPVB_e          17
#define DAC_COM_ANACTL0_IOPVB_SHIFT      16
#define DAC_COM_ANACTL0_IOPVB_MASK       (0x3 << 16)
#define DAC_COM_ANACTL0_IOPRAMP          15
#define DAC_COM_ANACTL0_ITC_e            14
#define DAC_COM_ANACTL0_ITC_SHIFT        12
#define DAC_COM_ANACTL0_ITC_MASK         (0x7 << 12)
#define DAC_COM_ANACTL0_NFCL_SET_e       11
#define DAC_COM_ANACTL0_NFCL_SET_SHIFT   8
#define DAC_COM_ANACTL0_NFCL_SET_MASK    (0xF << 8)
#define DAC_COM_ANACTL0_NFCL_PW_e        7
#define DAC_COM_ANACTL0_NFCL_PW_SHIFT    4
#define DAC_COM_ANACTL0_NFCL_PW_MASK     (0xF << 4)
#define DAC_COM_ANACTL0_NFCL_SEL_e       3
#define DAC_COM_ANACTL0_NFCL_SEL_SHIFT   2
#define DAC_COM_ANACTL0_NFCL_SEL_MASK    (0x3 << 2)
#define DAC_COM_ANACTL0_NF_EN            0

/*
 * DAC_COM_ANACTL1
 */
#define DAC_COM_ANACTL1_FLAG_SHUFF_EN        27
#define DAC_COM_ANACTL1_FLAG_SHIFT_EN        26
#define DAC_COM_ANACTL1_SEG_HIGH_EN          25
#define DAC_COM_ANACTL1_SEG_LOW_EN           24
#define DAC_COM_ANACTL1_DATA_COUNT_NUM_e     23
#define DAC_COM_ANACTL1_DATA_COUNT_NUM_SHIFT 8
#define DAC_COM_ANACTL1_DATA_COUNT_NUM_MASK  (0xFFFF << 8)
#define DAC_COM_ANACTL1_DATA_THR_e           7
#define DAC_COM_ANACTL1_DATA_THR_SHIFT       2
#define DAC_COM_ANACTL1_DATA_THR_MASK        (0x3F << 2)
#define DAC_COM_ANACTL1_THR_MUL1P5_CTL_EN    1

/*
 * DAC_ALLEN
 */
#define DAC_ALLEN_AD2DAM_SOUR_SHIFT BIT(29)
#define DAC_ALLEN_AD2DAM_SOUR_MASK  (0x7 << 29)
#define DAC_ALLEN_AD2DAM_SOUR(x)    (x << 29)
#define DAC_ALLEN_AD2DAM_EN         BIT(28)
#define DAC_ALLEN_AD2DAR_SOUR_SHIFT (25)
#define DAC_ALLEN_AD2DAR_SOUR_MASK  (0x7 << 25)
#define DAC_ALLEN_AD2DAR_SOUR(x)    (x << 25)
#define DAC_ALLEN_AD2DAR_EN         BIT(24)
#define DAC_ALLEN_AD2DAL_SOUR_SHIFT 21
#define DAC_ALLEN_AD2DAL_SOUR_MASK  (0x7 << 21)
#define DAC_ALLEN_AD2DAL_SOUR(x)    (x << 21)
#define DAC_ALLEN_AD2DAL_EN         BIT(20)
#define DAC_ALLEN_D1DEN             BIT(4)
#define DAC_ALLEN_DDEN_M            BIT(2)
#define DAC_ALLEN_DDEN_R            BIT(1)
#define DAC_ALLEN_DDEN_L            BIT(0)

/***************************************************************************************************
 * DAC_DEBUG
 */
#define DEBUGSEL             (0x40068410)
#define DEBUGIE0             (0x40068420)
#define DEBUGOE0             (0x40068430)
#define DEBUGSEL_DBGSE_SHIFT (0)
#define DEBUGSEL_DBGSE_MASK  (0x7F << DEBUGSEL_DBGSE_SHIFT)
#define DEBUGSEL_DBGSE(x)    ((x) << DEBUGSEL_DBGSE_SHIFT)
#define DBGSE_DAC            (0xc)

/*
 * ADC_DIGCTL
 */
#define ADC_DIGCTL_BASE          (0x4005c100)
#define ADC_DIGCTL_ADC_DIG_SHIFT (12)
#define ADC_DIGCTL_ADC_DIG_MASK  ((0xF) << ADC_DIGCTL_ADC_DIG_SHIFT)

/*
 * ANC_MIX_CTL
 */
#define ANC_MIX_CTL_BASE         (0x4005c200)
#define ANC_MIX_CTL_PLAY_MIX_REN BIT(9) /* ANC play source mix to DAC right channel */
#define ANC_MIX_CTL_PLAY_MIX_LEN BIT(8) /* ANC play source mix to DAC left channel */

/*
 * ALL_REG_ACCESS_SEL
 */
#define ALL_REG_ACCESS_SEL_BASE (0x4005c254)
#define ALL_REG_ACCESS_SEL_CPU_OR_DSP                                                              \
    BIT(0) /* 0: ANC registers access by CPU; 1: ANC registers access by ANCDSP */

/*
 * DAC FEATURES CONGIURATION
 */
#define DAC_FIFO_MAX_DRQ_LEVEL     (0x20)
#define DAC_FIFO_DRQ_LEVEL_DEFAULT (0x10) /* 16 level */

#define DAC_FIFO_MAX_VOL_LEVEL     (0xF)
#define DAC_FIFO_VOL_LEVEL_DEFAULT (0x3) /* 0db */

/* DAC volume soft step to_cnt default setting(0 : 8x; 1 : 128x).  */
#define DAC_VOL_TO_CNT_DEFAULT (0)

/* The minimal volume value to mute automatically */
#define VOL_MUTE_MIN_DB (-800000)

#define VOL_DB_TO_INDEX(x) (((x) + 374) / 375)
#define VOL_INDEX_TO_DB(x) ((x) * 375)

#define DAC_FIFO_INVALID_INDEX(x) (((x) != AOUT_FIFO_DAC0) && ((x) != AOUT_FIFO1_DAC0))

#define DAC_FIFO_MAX_LEVEL  (32)
#define DAC_FIFO_MAX_LEVEL2 (16)

#define DAC_WAIT_FIFO_EMPTY_TIMEOUT_MS (130) /* PCMBUF 2k samples spends 62.5ms in 16Kfs */

#define DAC_PCMBUF_MAX_CNT (0x400)

#define DAC_PCMBUF_DEFAULT_IRQ (PCM_BUF_CTL_PCMBHEIE)

#define DAC_CHANNEL_NUM_MAX (3)

#define DAC_FIFO_CNT_MAX_SAME_SAMPLES_TIME_US (100000)

#define DAC_FIFO_CNT_CLEAR_PENDING_TIME_US (200)

// #define DAC_ANALOG_DEBUG_IN_ENABLE

#ifdef CONFIG_SOC_SERIES_FALCON_FPGA
#define DAC_DIGITAL_DEBUG_OUT_ENABLE
#endif

#define DAC_DIGITAL_DEBUG_OUT_CHANNEL_SEL                                                          \
    (1) /* 1: debug left channel; others: debug right channel */

#define DAC_LDO_CAPACITOR_CHARGE_TIME_MS (10) /* Wait time for AOUT L/R capacitor charge full */

#define DAC_HIGH_PERFORMANCE_WAIT_SH_TIME_MS (3) /* Wait time for SH establish stable state */

#define ANC_MIX_TO_DAC_WAIT_STABLE_TIME_MS                                                         \
    (3) /* Wait time for DAC interpolation and sr stable for ANC */

#define PCMBUFF_IE_CONFIG_ALL 0
#define DAC_ANACTL1_DEFALT    0x00003335
/*
 * @struct acts_audio_dac
 * @brief DAC controller hardware register
 */
struct acts_audio_dac {
    volatile uint32_t digctl;    /* DAC digital and control */
    volatile uint32_t fifoctl;   /* DAC FIFO control */
    volatile uint32_t stat;      /* DAC state */
    volatile uint32_t fifo0_dat; /* DAC FIFO0 data */
    volatile uint32_t fifo1_dat; /* DAC FIFO1 data */
    volatile uint32_t vol_lch;   /* volume left channel control */
    volatile uint32_t vol_rch;   /* volume right channel control */
    volatile uint32_t vol_mch;   /* volume left channel control */
    volatile uint32_t dac_all_irq;
    volatile uint32_t dac_all_pd;
    volatile uint32_t pcm_buf_stat;       /* PCM buffer state */
    volatile uint32_t pcm_buf_thres_he;   /* PCM buffer half-empty threshold */
    volatile uint32_t pcm_buf_thres_hf;   /* PCM buffer half-full threshold */
    volatile uint32_t pcm_buf1_stat;      /* PCM buffer control */
    volatile uint32_t pcm_buf1_thres_he;  /* PCM buffer half-empty threshold */
    volatile uint32_t pcm_buf1_thres_hf;  /* PCM buffer half-full threshold */
    volatile uint32_t pcm_buf_cnt;        /* PCM buffer counter */
    volatile uint32_t pcm_buf1_cnt;       /* PCM buffer counter */
    volatile uint32_t sdm_dither_ctl;     /* SDM samples counter */
    volatile uint32_t auto_mute_lctl;     /* Auto mute control */
    volatile uint32_t auto_mute_rctl;     /* Auto mute control */
    volatile uint32_t auto_mute_mctl;     /* Auto mute control */
    volatile uint32_t sdm_samples_cnt;    /* SDM samples counter */
    volatile uint32_t sdm_samples_num;    /* SDM sample number */
    volatile uint32_t hw_trigger_dac_ctl; /* HW IRQ trigger DAC control */
    volatile uint32_t dc_ref_dat_l;
    volatile uint32_t dc_ref_dat_r;
    volatile uint32_t dc_ref_dat_m;
    volatile uint32_t reserve1[9];
    volatile uint32_t dac_fadeout_ctl;
    volatile uint32_t dac_fadmute_th;
    volatile uint32_t dac_start_asrcth;
    volatile uint32_t reserve2[5];
    volatile uint32_t dacl_anactl0; /* DAC analog control register 0 */
    volatile uint32_t dacl_anactl1; /* DAC analog control register 1 */
    volatile uint32_t dacr_anactl0; /* DAC analog control register 2 */
    volatile uint32_t dacr_anactl1; /* DAC analog control register 0 */
    volatile uint32_t dacm_anactl0; /* DAC analog control register 1 */
    volatile uint32_t dacm_anactl1; /* DAC analog control register 2 */
    volatile uint32_t reserve3;
    volatile uint32_t com0; /* DAC bias control */
    volatile uint32_t com1; /* DAC bias control */
    volatile uint32_t reserve4[2];
    volatile uint32_t dac_allen;
    volatile uint32_t dac_allirq_dsp;
    // volatile uint32_t dig1ctl;              /* DAC digital and control */
};

/*
 * @struct acts_audio_dac
 * @brief DAC1 controller hardware register
 */
struct acts_audio_dac1 {
    volatile uint32_t digctl;    /* DAC digital and control */
    volatile uint32_t fifoctl;   /* DAC FIFO control */
    volatile uint32_t stat;      /* DAC state */
    volatile uint32_t fifo0_dat; /* DAC FIFO0 data */
    volatile uint32_t reserve1;
    volatile uint32_t vol_lch; /* volume left channel control */
    volatile uint32_t reserve2[2];
    volatile uint32_t dac_all_irq;
    volatile uint32_t dac_all_pd;
    volatile uint32_t dac_allirq_dsp;
};

struct phy_dac_channel {
    uint32_t fifo_cnt;           /* DAC FIFO hardware counter max value is 0xFFFF */
    uint32_t fifo_cnt_timestamp; /* Record the timestamp of DAC FIFO counter overflow irq */
    uint32_t sdm_cnt;
    uint32_t sdm_cnt_timestamp;
    int (*callback)(void *cb_data, u32_t reason); /* PCM Buffer IRQs callback */
    void *cb_data;                                /* callback user data */
};

/**
 * struct phy_dac_drv_data
 * @brief The software related data that used by physical dac driver.
 */
struct phy_dac_drv_data {
    struct phy_dac_channel ch[DAC_CHANNEL_NUM_MAX]; /* dac channels infomation */
    unsigned int dac_efuse_val[3];
    uint32_t dac_l_offset; /* The left channel offset value */
    uint32_t dac_r_offset; /* The right channel offset value */
    uint32_t dac_m_offset; /* The middle channel offset value */
    uint8_t sample_rate;   /* The sample rate setting refer to enum audio_sr_sel_e */
    uint8_t lr_sel;    /* left and right channel selection to enable, refer to enum a_lr_chl_e */
    uint8_t layout;    /* DAC hardware layout */
    atomic_t refcount; /* DAC resources reference counter */
    uint8_t ch_fifo0_start: 1;  /* The fifo0 channel start indicator */
    uint8_t ch_fifo1_start: 1;  /* The fifo1 channel start indicator */
    uint8_t vol_set_mute: 1;    /* The flag of the volume setting less than #VOL_MUTE_MIN_DB event*/
    uint8_t is_anc_enable: 1;   /* If 1 to indicate that ANC has enabled */
    uint8_t audio_pll_index: 1; /* The index of audio pll */
    void (*dsp_audio_set_param)(uint8_t id, uint32_t param1, uint32_t param2);
};

/**
 * union phy_dac_features
 * @brief The infomation from DTS to control the DAC features to enable or nor.
 */
typedef union {
    uint32_t raw;
    struct {
        uint32_t layout: 2;            /* DAC working layout(0: single-end non-direct; 1: single-end
                                          direct(VRO); 2 differencial) */
        uint32_t dac_lr_mix: 1;        /* DAC left and right channels MIX */
        uint32_t noise_detect_mute: 1; /* noise detect mute */
        uint32_t automute: 1;          /* auto-mute */
        uint32_t l_automute_link: 1;   /* auto-mute link */
        uint32_t r_automute_link: 1;
        uint32_t m_automute_link: 1;
        uint32_t loopback: 1;    /* ADC => DAC loopback */
        uint32_t left_mute: 1;   /* DAC left mute */
        uint32_t right_mute: 1;  /* DAC left mute */
        uint32_t middle_mute: 1; /* DAC middle mute */
        uint32_t pa_vol: 4;      /* DAC PA gain config */
        uint32_t am_irq: 1;      /* if 1 to enable auto mute irq */
    } v;
} phy_dac_features;

/**
 * struct phy_dac_config_data
 * @brief The hardware related data that used by physical dac driver.
 */
struct phy_dac_config_data {
    uint32_t reg_base;             /* DAC controller register base address */
    uint32_t reg_base1;            /* DAC1 controller register base address */
    struct audio_dma_dt dma_fifo0; /* DMA resource for FIFO0 */
    struct audio_dma_dt dma_fifo1; /* DMA resource for FIFO1 */
    struct audio_dma_dt dma_fifo2; /* DMA resource for DAC1 FIFO0 */
    uint8_t clk_id;                /* DAC devclk id */
    uint8_t rst_id;                /* DAC reset id */
    struct gpio_dt_spec amp_enable_cfg;
    struct gpio_dt_spec ear_enable_cfg;
    void (*irq_config)(void);  /* IRQ configuration function */
    phy_dac_features features; /* DAC features */
};

// /*
//  * enum a_dac_fifo_e
//  * @brief DAC fifo index selection
//  */
typedef enum {
    DAC_FIFO_0 = 0,
    DAC_FIFO_1,
    DAC1_FIFO_0,
} a_dac_fifo_e;

typedef enum {
    DAC_FIR_MODE_A = 0,
    DAC_FIR_MODE_B,
    DAC_FIR_MODE_C,
    DAC_IIR_MODE_A,
    DAC_IIR_MODE_A_WITHOUT_PHASE,
} a_dac_fir_e;

/*
 * enum a_dac_sr_e
 * @brief DAC over sample rate
 */
typedef enum {
    DAC_SR_8k = 0,
    DAC_SR_11k, // 11.25k
    DAC_SR_12K,
    DAC_SR_16K,
    DAC_SR_22k, // 22.05k
    DAC_SR_24K,
    DAC_SR_32K,
    DAC_SR_44k, // 44.1k
    DAC_SR_48k,
    DAC_SR_88k, // 88.2k
    DAC_SR_96k,
} a_dac_sr_e;

/*
 * enum a_layout_e
 * @brief The DAC working layout
 */
typedef enum {
    SINGLE_END_MODE = 0,
    SINGLE_END_VOR_MODE,
    DIFFERENTIAL_MODE
} a_layout_e;

/* @brief get the base address of DAC register */
static inline struct acts_audio_dac *get_dac_reg_base(struct device *dev)
{
    const struct phy_dac_config_data *cfg = dev->config;
    return (struct acts_audio_dac *)cfg->reg_base;
}

/* @brief get the base address of DAC register */
static inline struct acts_audio_dac1 *get_dac1_reg_base(struct device *dev)
{
    const struct phy_dac_config_data *cfg = dev->config;
    return (struct acts_audio_dac1 *)cfg->reg_base1;
}

/* @brief dump dac controller register */
static void dac_dump_register(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    LOG_WRN("** dac contoller regster **");
    LOG_WRN("        RMU_MRCR2: %08x", sys_read32(RMU_MRCR2));
    LOG_WRN("    CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
    LOG_WRN("             BASE: %08x", (uint32_t)dac_reg);
    LOG_WRN("       DAC_DIGCTL: %08x", dac_reg->digctl);
    LOG_WRN("      DAC1_DIGCTL: %08x", dac1_reg->digctl);
    LOG_WRN("      DAC_FIFOCTL: %08x", dac_reg->fifoctl);
    LOG_WRN("     DAC1_FIFOCTL: %08x", dac1_reg->fifoctl);
    LOG_WRN("         DAC_STAT: %08x", dac_reg->stat);
    LOG_WRN("        DAC1_STAT: %08x", dac1_reg->stat);
    LOG_WRN("        FIFO0_DAT: %08x", dac_reg->fifo0_dat);
    LOG_WRN("        FIFO1_DAT: %08x", dac_reg->fifo1_dat);
    LOG_WRN("   DAC1_FIFO0_DAT: %08x", dac1_reg->fifo0_dat);
    LOG_WRN("          VOL_LCH: %08x", dac_reg->vol_lch);
    LOG_WRN("          VOL_RCH: %08x", dac_reg->vol_rch);
    LOG_WRN("          vol_mch: %08x", dac_reg->vol_mch);
    LOG_WRN("         vol1_Lch: %08x", dac1_reg->vol_lch);
    LOG_WRN("      DAC_ALL_IRQ: %08x", dac_reg->dac_all_irq);
    LOG_WRN("       DAC_ALL_PD: %08x", dac_reg->dac_all_pd);
    LOG_WRN("     DAC1_ALL_IRQ: %08x", dac1_reg->dac_all_irq);
    LOG_WRN("      DAC1_ALL_PD: %08x", dac1_reg->dac_all_pd);
    LOG_WRN("     PCM_BUF_STAT: %08x", dac_reg->pcm_buf_stat);
    LOG_WRN(" PCM_BUF_THRES_HE: %08x", dac_reg->pcm_buf_thres_he);
    LOG_WRN(" PCM_BUF_THRES_HF: %08x", dac_reg->pcm_buf_thres_hf);
    LOG_WRN("    pcm_buf1_stat: %08x", dac_reg->pcm_buf1_stat);
    LOG_WRN("pcm_buf1_thres_he: %08x", dac_reg->pcm_buf1_thres_he);
    LOG_WRN("pcm_buf1_thres_hf: %08x", dac_reg->pcm_buf1_thres_hf);
    LOG_WRN("      PCM_BUF_CNT: %08x", dac_reg->pcm_buf_cnt);
    LOG_WRN("     PCM_BUF1_CNT: %08x", dac_reg->pcm_buf1_cnt);
    LOG_WRN("   SDM_DITHER_CTL: %08x", dac_reg->sdm_dither_ctl);
    LOG_WRN("  AUTO_MUTE_L_CTL: %08x", dac_reg->auto_mute_lctl);
    LOG_WRN("  AUTO_MUTE_R_CTL: %08x", dac_reg->auto_mute_rctl);
    LOG_WRN("  AUTO_MUTE_M_CTL: %08x", dac_reg->auto_mute_mctl);
    LOG_WRN("  SDM_SAMPLES_CNT: %08x", dac_reg->sdm_samples_cnt);
    LOG_WRN("  SDM_SAMPLES_NUM: %08x", dac_reg->sdm_samples_num);
    LOG_WRN("   HW_TRIGGER_CTL: %08x", dac_reg->hw_trigger_dac_ctl);
    LOG_WRN("     DC_REF_DAT_L: %08x", dac_reg->dc_ref_dat_l);
    LOG_WRN("     DC_REF_DAT_R: %08x", dac_reg->dc_ref_dat_r);
    LOG_WRN("     DC_REF_DAT_M: %08x", dac_reg->dc_ref_dat_m);
    LOG_WRN("      DACL_ANALOG0: %08x", dac_reg->dacl_anactl0);
    LOG_WRN("      DACL_ANALOG1: %08x", dac_reg->dacl_anactl1);
    LOG_WRN("      DACR_ANALOG0: %08x", dac_reg->dacr_anactl0);
    LOG_WRN("      DACR_ANALOG1: %08x", dac_reg->dacr_anactl1);
    LOG_WRN("      DACM_ANALOG0: %08x", dac_reg->dacm_anactl0);
    LOG_WRN("      DACM_ANALOG1: %08x", dac_reg->dacm_anactl1);
    LOG_WRN("        dac_allen: %08x", dac_reg->dac_allen);
    LOG_WRN("    AUDIOPLL0_CTL: %08x", sys_read32(AUDIO_PLL0_CTL));
    LOG_WRN("  AUDIOPLL0_DEBUG: %08x", sys_read32(AUDIOPLL0_DEBUG));
    LOG_WRN("       CMU_DACCLK: %08x", sys_read32(CMU_DACCLK));
}

/* @brief DAC automute function configuration */
static void __dac_automute_cfg(struct device *dev, bool enable)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    uint16_t am_cnt = CONFIG_AUDIO_DAC_0_AM_CNT;
    uint16_t am_thres = CONFIG_AUDIO_DAC_0_AM_THRES;

    if (PHY_DEV_FEATURE(l_automute_link)) {
        dac_reg->auto_mute_lctl |= AUTO_MUTE_L_CTL_AUMUTE_LINK; /* join auto mute link */
    }
    if (PHY_DEV_FEATURE(r_automute_link)) {
        dac_reg->auto_mute_rctl |= AUTO_MUTE_R_CTL_AUMUTE_LINK;
    }
    if (PHY_DEV_FEATURE(m_automute_link)) {
        dac_reg->auto_mute_mctl |= AUTO_MUTE_M_CTL_AUMUTE_LINK;
    }
    dac_reg->auto_mute_lctl &= ~(AUTO_MUTE_L_CTL_AMCNT_MASK | AUTO_MUTE_L_CTL_AMTH_MASK);
    dac_reg->auto_mute_rctl &= ~(AUTO_MUTE_R_CTL_AMCNT_MASK | AUTO_MUTE_R_CTL_AMTH_MASK);
    dac_reg->auto_mute_mctl &= ~(AUTO_MUTE_M_CTL_AMCNT_MASK | AUTO_MUTE_M_CTL_AMTH_MASK);
    if (enable) {
        dac_reg->auto_mute_lctl |= AUTO_MUTE_L_CTL_AMCNT(am_cnt);
        dac_reg->auto_mute_lctl |= AUTO_MUTE_L_CTL_AMTH(am_thres);
        dac_reg->auto_mute_rctl |= AUTO_MUTE_R_CTL_AMCNT(am_cnt);
        dac_reg->auto_mute_rctl |= AUTO_MUTE_R_CTL_AMTH(am_thres);
        dac_reg->auto_mute_mctl |= AUTO_MUTE_M_CTL_AMCNT(am_cnt);
        dac_reg->auto_mute_mctl |= AUTO_MUTE_M_CTL_AMTH(am_thres);
        if (PHY_DEV_FEATURE(am_irq)) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_AML_IRQ_EN | DAC_ALL_IRQ_AMR_IRQ_EN |
                                    DAC_ALL_IRQ_AMM_IRQ_EN; /* enable auto mute IRQ */
        }
        /* Auto mute enable */
        dac_reg->auto_mute_lctl |= AUTO_MUTE_L_CTL_AUMUTE_PA_CTL | AUTO_MUTE_L_CTL_AMEN;
        dac_reg->auto_mute_rctl |= AUTO_MUTE_R_CTL_AUMUTE_PA_CTL | AUTO_MUTE_R_CTL_AMEN;
        dac_reg->auto_mute_mctl |= AUTO_MUTE_M_CTL_AUMUTE_PA_CTL | AUTO_MUTE_M_CTL_AMEN;
        LOG_INF("DAC automute function enable");
    } else {
        if (PHY_DEV_FEATURE(am_irq)) {
            dac_reg->dac_all_irq &= ~(DAC_ALL_IRQ_AML_IRQ_EN | DAC_ALL_IRQ_AMR_IRQ_EN |
                                      DAC_ALL_IRQ_AMM_IRQ_EN); /* disable auto mute IRQ */
        }
        /* Auto mute disable */
        dac_reg->auto_mute_lctl &= ~(AUTO_MUTE_L_CTL_AUMUTE_PA_CTL | AUTO_MUTE_L_CTL_AMEN);
        dac_reg->auto_mute_rctl &= ~(AUTO_MUTE_R_CTL_AUMUTE_PA_CTL | AUTO_MUTE_R_CTL_AMEN);
        dac_reg->auto_mute_mctl &= ~(AUTO_MUTE_M_CTL_AUMUTE_PA_CTL | AUTO_MUTE_M_CTL_AMEN);
        LOG_INF("DAC automute function disable");
    }
    return;
}

/* @brief disable DAC FIFO by specified FIFO index */
static void __dac_fifo_disable(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    /**
     * CMU_DACCLK_DACFIFO0CLKEN/CMU_DACCLK_DACFIFO1CLKEN is a clock gate for DAC FIFO read/write for
     * power consumption. When to access DAC_VOL or PA_VOL, shall enable those bits.
     */
    if (DAC_FIFO_0 == idx) {
        dac_reg->fifoctl &= ~DAC_FIFOCTL_DAF0IS_MASK;
        dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF0RT | DAC_FIFOCTL_DAF0EDE | DAC_FIFOCTL_DAF0_DDMA_DRQ);
        /* disable DAC FIFO0 to access clock */
        // sys_write32(sys_read32(CMU_DACCLK) & ~CMU_DACCLK_DACFIFO0CLKEN, CMU_DACCLK);
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE;
    } else if (DAC_FIFO_1 == idx) {
        dac_reg->fifoctl &= ~DAC_FIFOCTL_DAF0IS_MASK;
        dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF0RT | DAC_FIFOCTL_DAF0EDE | DAC_FIFOCTL_DAF0_DDMA_DRQ |
                              DAC_FIFOCTL_DAF1RT | DAC_FIFOCTL_DAF1EDE | DAC_FIFOCTL_DAF1_DDMA_DRQ);
        /* disable DAC FIFO1 to access clock */
        sys_write32(sys_read32(CMU_DACCLK) & ~CMU_DACCLK_DACFIFO1CLKEN, CMU_DACCLK);
    } else {
        dac1_reg->fifoctl &= ~DAC1_FIFOCTL_DA1FIS_MASK;
        dac1_reg->fifoctl &=
            ~(DAC1_FIFOCTL_DA1F0RT | DAC1_FIFOCTL_DA1F0EDE | DAC1_FIFOCTL_DA1F0_DSPDMA_DRQ);
        /* disable DAC1 FIFO0 to access clock */
        sys_write32(sys_read32(CMU_DACCLK) & ~CMU_DACCLK_TTSFIFO0CLKEN, CMU_DACCLK);
    }
    return;
}

/* @brief enable DAC FIFO0/FIFO1 */
static int __dac_fifo_enable(struct device *dev, audio_fifouse_sel_e sel, audio_dma_width_e wd,
                             uint8_t drq_level, uint8_t fifo_vol, a_dac_fifo_e idx,
                             a_tts_mix_path tts_mix_path, uint8_t lrm_align_en)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg = dac_reg->fifoctl;
    uint32_t reg1 = dac1_reg->fifoctl;

    if (drq_level > DAC_FIFO_MAX_DRQ_LEVEL) {
        drq_level = DAC_FIFO_MAX_DRQ_LEVEL;
    }

    if (fifo_vol > DAC_FIFO_MAX_VOL_LEVEL) {
        fifo_vol = DAC_FIFO_MAX_VOL_LEVEL;
    }

    if (FIFO_SEL_ASRC == sel) {
        printk("invalid fifo sel %d", sel);
        return -EINVAL;
    }
    /*sdm and cic clock enble*/
    // sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACSDMCLKEN
    //               |CMU_DACCLK_DACCICFIRCLKEN, CMU_DACCLK);
    if (DAC_FIFO_0 == idx) {
        reg &= ~0xFFFF; /* clear all FIFO0 fields */

        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE;
        if (FIFO_SEL_CPU == sel) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0_DDMA_DRQ; /* enable dsp drq */
        }

        reg |= DAC_FIFOCTL_DAF0IS(sel);

        if (DMA_WIDTH_16BITS == wd) {
            reg |= DAC_FIFOCTL_DACFIFO0_DMAWIDTH;
        }

        reg |= DAC_FIFOCTL_DRQ0_LEVEL(drq_level);

        reg |= DAC_FIFOCTL_DAF0RT;
        reg &= ~DAC_FIFOCTL_PCMBUF0IS_MASK; /* clear PCMBUF0IS bits */
        reg |= DAC_FIFOCTL_PCMBUF0IS(DAC_DATA_SRC(0));
        LOG_WRN("DAC FIFO0 data src: %d", DAC_DATA_SRC(0));
        dac_reg->fifoctl = reg;

        /* DAC FIFO0 MIX to DAC enable */
        dac_reg->digctl |= DAC_DIGCTL_DAF0M2DAEN;
        /* DAC align RL */
        dac_reg->digctl &= ~DAC_DIGCTL_PHASE_ALIGN;
        sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO0CLKEN, CMU_DACCLK);

    } else if (DAC_FIFO_1 == idx) { // FIFO1使用的时候依赖FIFO0，同时配置
        reg &= ~(0xFFFFFFFF);       /* clear all FIFO0 and FIFO1 fields */

        dac_reg->dac_all_irq &= ~(DAC_ALL_IRQ_DAF0EIE | DAC_ALL_IRQ_DAF1EIE);
        if (FIFO_SEL_CPU == sel) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE | DAC_ALL_IRQ_DAF1EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0EDE | DAC_FIFOCTL_DAF1EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0_DDMA_DRQ | DAC_FIFOCTL_DAF1_DDMA_DRQ; /* enable dsp drq */
        }

        reg |= DAC_FIFOCTL_DAF0IS(sel);     // control FIF1 and fifo0
        reg &= ~DAC_FIFOCTL_PCMBUF1IS_MASK; /* clear PCMBUF0IS bits */
        reg |= DAC_FIFOCTL_PCMBUF1IS(DAC_DATA_SRC(1));
        LOG_WRN("DAC FIFO1 data src: %d", DAC_DATA_SRC(1));
        if (DMA_WIDTH_16BITS == wd) {
            reg |= DAC_FIFOCTL_DACFIFO0_DMAWIDTH | DAC_FIFOCTL_DACFIFO1_DMAWIDTH;
        }

        reg |= DAC_FIFOCTL_DRQ0_LEVEL(drq_level) | DAC_FIFOCTL_DRQ1_LEVEL(drq_level);

        reg |= DAC_FIFOCTL_DAF0RT | DAC_FIFOCTL_DAF1RT;

        dac_reg->fifoctl = reg;
        /* DAC FIFO0 FIFO1 MIX to DAC enable */
        dac_reg->digctl |= DAC_DIGCTL_DAF0M2DAEN | DAC_DIGCTL_DAF1M2DAEN;
        /* DAC align RLM */
        if (lrm_align_en) {
            dac_reg->digctl |= DAC_DIGCTL_PHASE_ALIGN;
        }
        sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO1CLKEN | CMU_DACCLK_DACFIFO0CLKEN,
                    CMU_DACCLK);
    } else if (DAC1_FIFO_0 == idx) {
        reg1 &= ~0xFFFF; /* clear all FIFO0 fields */

        dac1_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE;
        if (FIFO_SEL_CPU == sel) {
            dac1_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg1 |= DAC_FIFOCTL_DAF0EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0_DDMA_DRQ; /* enable dsp drq */
        }

        reg1 |= DAC_FIFOCTL_DAF0IS(sel);

        if (DMA_WIDTH_16BITS == wd) {
            reg1 |= DAC_FIFOCTL_DACFIFO0_DMAWIDTH;
        }

        reg1 |= DAC_FIFOCTL_DRQ0_LEVEL(drq_level / 2);

        reg1 |= DAC_FIFOCTL_DAF0RT;

        dac1_reg->fifoctl = reg1;

        /* DAC FIFO0 MIX to DAC enable */
        dac1_reg->digctl |= DAC1_DIGCTL_DA1F0M2DAEN;
        if (tts_mix_path == MIX_TO_L) {
            dac1_reg->digctl |= DAC1_DIGCTL_DA1LMIX_EN;
        } else if (tts_mix_path == MIX_TO_R) {
            dac1_reg->digctl |= DAC1_DIGCTL_DA1RMIX_EN;
        } else if (tts_mix_path == MIX_TO_M) {
            dac1_reg->digctl |= DAC1_DIGCTL_DA1MMIX_EN;
        } else {
            LOG_WRN("tts_mix_path is not config");
        }
        sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_TTSFIFO0CLKEN | CMU_DACCLK_DACFIFO1CLKEN |
                        CMU_DACCLK_DACFIFO0CLKEN,
                    CMU_DACCLK);
    }
    return 0;
}

/* @brief update DAC FIFO0/FIFO1 src */
static int __dac_fifo_update_src(struct device *dev, dac_fifosrc_setting_t *fifosrc)
{
    struct phy_dac_drv_data *data = dev->data;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    uint32_t reg = dac_reg->fifoctl;
    uint32_t reg1 = dac1_reg->fifoctl;
    audio_fifouse_sel_e sel = (fifosrc->fifo_from_dsp) ? (FIFO_SEL_DSP_DMA) : (FIFO_SEL_DMA);
    a_dac_fifo_e idx = fifosrc->fifo_idx;
    printk("sel:%d, idx:%d\n", sel, idx);
    data->dsp_audio_set_param = fifosrc->dsp_audio_set_param;
    /* Enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);
    if (DAC_FIFO_0 == idx) {
        reg &= ~DAC_FIFOCTL_DAF0IS_MASK;
        reg |= DAC_FIFOCTL_DAF0IS(sel);

        if (sel == FIFO_SEL_DSP) {
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE; /* disable irq */
            reg &= ~DAC_FIFOCTL_DAF0EDE;                  /* disable drq */
            reg &= ~DAC_FIFOCTL_DAF0_DDMA_DRQ;            /* disable dsp dma drq */
        } else if (FIFO_SEL_CPU == sel) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE;          /* disable dac fifo irq */
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_BUF_CTL_MASK; /* disable dac pcmbuf irq */
            reg &= ~DAC_FIFOCTL_DAF0EDE;                           /* disable drq */
            reg |= DAC_FIFOCTL_DAF0_DDMA_DRQ;                      /* enable dsp dma drq */
        }
    } else if (DAC_FIFO_1 == idx) {
        reg &= ~DAC_FIFOCTL_DAF0IS_MASK;
        reg |= DAC_FIFOCTL_DAF0IS(sel);

        if (sel == FIFO_SEL_DSP) {
            dac_reg->dac_all_irq &= ~(DAC_ALL_IRQ_DAF0EIE | DAC_ALL_IRQ_DAF1EIE); /* disable irq */
            reg &= ~DAC_FIFOCTL_DAF1EDE;                                          /* disable drq */
            reg &=
                ~(DAC_FIFOCTL_DAF0_DDMA_DRQ | DAC_FIFOCTL_DAF1_DDMA_DRQ); /* disable dsp dma drq */
        } else if (FIFO_SEL_CPU == sel) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE | DAC_ALL_IRQ_DAF1EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg |= DAC_FIFOCTL_DAF0EDE | DAC_FIFOCTL_DAF1EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            dac_reg->dac_all_irq &= ~(DAC_ALL_IRQ_DAF0EIE | DAC_ALL_IRQ_DAF1EIE); /* disable irq */
            reg &= ~(DAC_FIFOCTL_DAF0EDE | DAC_FIFOCTL_DAF1EDE);                  /* disable drq */
            reg |= DAC_FIFOCTL_DAF0_DDMA_DRQ | DAC_FIFOCTL_DAF1_DDMA_DRQ; /* enable dsp dma drq */
        }
    } else {
        reg1 &= ~DAC_FIFOCTL_DAF0IS_MASK;
        reg1 |= DAC_FIFOCTL_DAF0IS(sel);

        if (sel == FIFO_SEL_DSP) {
            dac1_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE; /* disable irq */
            reg &= ~DAC_FIFOCTL_DAF0EDE;                   /* disable drq */
            reg &= ~DAC_FIFOCTL_DAF0_DDMA_DRQ;             /* disable dsp dma drq */
        } else if (FIFO_SEL_CPU == sel) {
            dac1_reg->dac_all_irq |= DAC_ALL_IRQ_DAF0EIE; /* enable irq */
        } else if (FIFO_SEL_DMA == sel) {
            reg1 |= DAC_FIFOCTL_DAF0EDE; /* enable drq */
        } else if (FIFO_SEL_DSP_DMA == sel) {
            dac1_reg->dac_all_irq &= ~DAC_ALL_IRQ_DAF0EIE;          /* disable dac fifo irq */
            dac1_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_BUF_CTL_MASK; /* disable dac pcmbuf irq */
            reg1 &= ~DAC_FIFOCTL_DAF0EDE;                           /* disable drq */
            reg1 |= DAC_FIFOCTL_DAF0_DDMA_DRQ;                      /* enable dsp dma drq */
        }
    }
    if (DAC1_FIFO_0 == idx) {
        dac1_reg->fifoctl = reg1;

        if (sel == FIFO_SEL_DSP || sel == FIFO_SEL_DSP_DMA) {
            irq_disable(IRQ_ID_DAC1);
        } else {
            irq_enable(IRQ_ID_DAC1);
        }
    } else {
        dac_reg->fifoctl = reg;

        if (sel == FIFO_SEL_DSP || sel == FIFO_SEL_DSP_DMA) {
            irq_disable(IRQ_ID_DAC0);
        } else {
            irq_enable(IRQ_ID_DAC0);
        }
    }

    return 0;
}

/*
 * @brief Check and wait the DAC FIFO is empty or not
 */
static void __wait_dac_fifo_empty(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);

    if (DAC_FIFO_0 == idx) {
        while (((dac_reg->stat & DAC_STAT_DAF0S_MASK) >> DAC_STAT_DAF0S_SHIFT) !=
               DAC_FIFO_MAX_LEVEL) {
            ;
        }
    } else if (DAC_FIFO_1 == idx) {
        while (((dac_reg->stat & DAC_STAT_DAF1S_MASK) >> DAC_STAT_DAF1S_SHIFT) !=
               DAC_FIFO_MAX_LEVEL2) {
            ;
        }
    } else if (DAC1_FIFO_0 == idx) {
        while (((dac1_reg->stat & DAC1_STAT_DAF0S_MASK) >> DAC1_STAT_DAF0S_SHIFT) !=
               DAC_FIFO_MAX_LEVEL2) {
            ;
        }
    }
}

/* @brief check if the specified FIFO is working or not */
static bool __is_dac_fifo_working(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);

    if (DAC_FIFO_0 == idx) {
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF0RT) {
            return true;
        }
    } else if (DAC_FIFO_1 == idx) {
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF1RT) {
            return true;
        }
    } else if (DAC1_FIFO_0 == idx) {
        if (dac1_reg->fifoctl & DAC1_FIFOCTL_DA1F0RT) {
            return true;
        }
    }

    return false;
}

/* @brief get the available samples to fill into PCM buffer */
static uint32_t __get_pcmbuf_avail_length(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t key, avail;
    avail = DAC_PCMBUF_MAX_CNT;
    key = irq_lock();
    if (DAC_FIFO_0 == idx) {
        avail = (dac_reg->pcm_buf_stat & PCM_BUF_STAT_PCMBS_MASK) >> PCM_BUF_STAT_PCMBS_SHIFT;
    }
    if (DAC_FIFO_1 == idx) {
        avail = (dac_reg->pcm_buf1_stat & PCM_BUF_STAT_PATH1_PCMBS_MASK) >>
                PCM_BUF_STAT_PATH1_PCMBS_SHIFT;
    }
    irq_unlock(key);
    LOG_DBG("PCMBUF_%d free space 0x%x samples", idx, avail);
    return avail;
}

/* @brief check if dac fifo empty */
static bool __is_dac_fifo_empty(struct device *dev, a_dac_fifo_e idx)
{
    if (DAC_FIFO_0 == idx) {
        if (DAC_PCMBUF_MAX_CNT == __get_pcmbuf_avail_length(dev, idx)) {
            return true;
        } else {
            return false;
        }
    }
    if (DAC_FIFO_1 == idx) {
        if ((DAC_PCMBUF_MAX_CNT >> 1) == __get_pcmbuf_avail_length(dev, idx)) {
            return true;
        } else {
            return false;
        }
    }
    return true;
}

/* @brief check if all DAC FIFO resources are free */
static bool __is_dac_fifo_all_free(struct device *dev, bool check_mix)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (check_mix) {
        if (dac_reg->digctl & DAC_DIGCTL_DAF0M2DAEN) {
            return false;
        }
        if (dac_reg->digctl & DAC_DIGCTL_DAF1M2DAEN) {
            return false;
        }
    } else {
        if (__is_dac_fifo_working(dev, DAC_FIFO_0)) {
            return false;
        }

        if (__is_dac_fifo_working(dev, DAC_FIFO_1)) {
            return false;
        }

        if (__is_dac_fifo_working(dev, DAC1_FIFO_0)) {
            return false;
        }
    }

    return true;
}

/* @brief check if there is error happened in given fifo index */
// static bool __check_dac_fifo_error(struct device *dev, a_dac_fifo_e idx)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

//     /* only in case of SPDIF use DAC_FIFO1  */
//     if (DAC_FIFO_1 == idx) {
//         if (dac_reg->stat & DAC_STAT_FIFO1_ER)
//             return true;
//     }

//     return false;
// }

/* @brief clear fifo error status */
// static void __dac_clear_fifo_error(struct device *dev, a_dac_fifo_e idx)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

//     if (DAC_FIFO_1 == idx) {
//         if (dac_reg->stat & DAC_STAT_FIFO1_ER)
//             dac_reg->stat |= DAC_STAT_FIFO1_ER;
//     }
// }

/* @brief Claim that there is spdif(128fs) under linkage mode. */
// static void __dac_digital_claim_128fs(struct device *dev, bool en)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

//     if (en)
//         dac_reg->digctl |= DAC_DIGCTL_AUDIO_128FS_256FS;
//     else
//         dac_reg->digctl &= ~DAC_DIGCTL_AUDIO_128FS_256FS;
// }

/* @brief enable the FIFO sample counter function and by default to enable overflow irq */
static void __dac_fifo_counter_enable(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (DAC_FIFO_0 == idx) {
        dac_reg->pcm_buf_cnt |= PCM_BUF_CNT_EN;
        /* By default to enbale pcm buf counter overflow IRQ */
        dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCM_CNT_IE;
        /* clear sample counter irq pending */
        dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT_PD;
    } else if (DAC_FIFO_1 == idx) {
        dac_reg->pcm_buf1_cnt |= PCM_BUF1_CNT_EN;
        dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCM_CNT1_IE;
        dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT1_PD;
    } else {
        LOG_WRN("fail enable beacause no PCM_BUFF");
    }
    return;
}

/* @brief disable the FIFO sample counter function */
static void __dac_fifo_counter_disable(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (DAC_FIFO_0 == idx) {
        dac_reg->pcm_buf_cnt &= ~PCM_BUF_CNT_EN;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_CNT_IE;
    } else if (DAC_FIFO_1 == idx) {
        dac_reg->pcm_buf1_cnt &= ~PCM_BUF1_CNT_EN;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_CNT1_IE;
    } else {
        LOG_WRN("fail disable beacause no PCM_BUFF");
    }
    return;
}

/* @brief reset the FIFO sample counter function */
static void __dac_fifo_counter_reset(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (DAC_FIFO_0 == idx) {
        dac_reg->pcm_buf_cnt &= ~PCM_BUF_CNT_EN;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_CNT_IE;
        dac_reg->pcm_buf_cnt |= PCM_BUF_CNT_EN;
        dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCM_CNT_IE;
    } else if (DAC_FIFO_1 == idx) {
        dac_reg->pcm_buf1_cnt &= ~PCM_BUF1_CNT_EN;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_CNT1_IE;
        dac_reg->pcm_buf1_cnt |= PCM_BUF1_CNT_EN;
        dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCM_CNT1_IE;
    } else {
        LOG_WRN("fail reset beacause no PCM_BUFF");
    }
    return;
}

/* @brief enable the DAC SDM sample counter function */
static void __dac_sdm_counter_enable(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    dac_reg->sdm_samples_cnt |= SDM_SAMPLES_CNT_EN;
    dac_reg->dac_all_irq |= DAC_ALL_IRQ_SDM_CNT_IE;
    dac_reg->dac_all_pd = DAC_ALL_PD_SDM_CNT_PD;
    return;
}

/* @brief disable DAC SDM sample counter function */
static void __dac_sdm_counter_disable(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    dac_reg->sdm_samples_cnt &= ~SDM_SAMPLES_CNT_EN;
    dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_SDM_CNT_IE;
    return;
}

/* @brief reset the DAC SDM sample counter function */
static void __dac_sdm_counter_reset(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    dac_reg->sdm_samples_cnt &= ~SDM_SAMPLES_CNT_EN;
    dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_SDM_CNT_IE;
    dac_reg->sdm_samples_cnt |= SDM_SAMPLES_CNT_EN;
    dac_reg->dac_all_irq |= DAC_ALL_IRQ_SDM_CNT_IE;
    return;
}

/* @brief read the DAC SDM sample counter */
static uint32_t __dac_read_sdm_counter(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t val = 0;

    val = dac_reg->sdm_samples_cnt & SDM_SAMPLES_CNT_MASK;
    return val;
}

/* @brief read the DAC SDM sample stable counter */
static uint32_t __dac_read_sdm_stable_counter(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t val = 0;

    if (DAC_FIFO_0 == idx) {
        val = dac_reg->sdm_samples_num & SDM_SAMPLES_NUM_CNT_MASK;
    } else {
        LOG_WRN("fail read_sdm beacause no sdm");
    }

    return val;
}

/* @brief set the DAC FIFO DRQ level */
static int __dac_fifo_drq_level_set(struct device *dev, a_dac_fifo_e idx, uint8_t level)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg = dac_reg->fifoctl;

    if (level > DAC_FIFO_MAX_DRQ_LEVEL) {
        return -EINVAL;
    }

    if ((DAC_FIFO_0 == idx) || (DAC1_FIFO_0 == idx)) {
        reg &= ~DAC_FIFOCTL_DRQ0_LEVEL_MASK;
        reg |= DAC_FIFOCTL_DRQ0_LEVEL(level);
    } else if (DAC_FIFO_1 == idx) {
        reg &= ~DAC_FIFOCTL_DRQ1_LEVEL_MASK;
        reg |= DAC_FIFOCTL_DRQ1_LEVEL(level);
    } else {
        LOG_ERR("fail set drq levev");
        return -EINVAL;
    }
    if (DAC1_FIFO_0 == idx) {
        dac1_reg->fifoctl = reg;
    } else {
        dac_reg->fifoctl = reg;
    }

    return 0;
}

/* @brief get the DAC FIFO DRQ level */
static int __dac_fifo_drq_level_get(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg = dac_reg->fifoctl;
    int level;

    if (DAC_FIFO_0 == idx) {
        level = (reg & DAC_FIFOCTL_DRQ0_LEVEL_MASK) >> DAC_FIFOCTL_DRQ0_LEVEL_SHIFT;
    } else if (DAC_FIFO_1 == idx) {
        level = (reg & DAC_FIFOCTL_DRQ1_LEVEL_MASK) >> DAC_FIFOCTL_DRQ1_LEVEL_SHIFT;
    } else if (DAC1_FIFO_0 == idx) {
        reg = dac1_reg->fifoctl;
        level = (reg & DAC1_FIFOCTL_DA1DRQ0_LEVEL_MASK) >> DAC1_FIFOCTL_DA1DRQ0_LEVEL_SHIFT;
    } else {
        level = -EINVAL;
    }

    return level;
}

/* @brief read the FIFO sample counter by specified FIFO index */
static uint32_t __dac_read_fifo_counter(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t val = 0;

    if (DAC_FIFO_0 == idx) {
        val = dac_reg->pcm_buf_cnt & PCM_BUF_CNT_CNT_MASK;
    } else if (DAC_FIFO_1 == idx) {
        val = dac_reg->pcm_buf1_cnt & PCM_BUF1_CNT_CNT_MASK;
    } else {
        LOG_WRN("fail read pcmbuff connt  beacause no pcmbuff");
    }

    return val;
}

/* @brief PCM BUF configuration */
static int __dac_pcmbuf_config(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

#if (DT_INST_PROP(0, pcmbuf_he_thres) >= DAC_PCMBUF_MAX_CNT)
#error "Error on PCMBUF HE threshold setting"
#endif

#if (DT_INST_PROP(0, pcmbuf_hf_thres) >= DAC_PCMBUF_MAX_CNT)
#error "Error on PCMBUF HF threshold setting"
#endif

    if (DAC_FIFO_0 == idx) {
        /* By default to enable PCMBUF half empty IRQs */
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_BUF_CTL_MASK;
        if (PCMBUFF_IE_CONFIG_ALL) {
            dac_reg->dac_all_irq |=
                DAC_ALL_IRQ_PCMBHEIE | DAC_ALL_IRQ_PCMBFUIE | DAC_ALL_IRQ_PCMBHFIE;
        } else {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCMBHEIE;
        }
        dac_reg->pcm_buf_thres_he &= ~PCM_BUF_THRES_HE_THRESHOLD_MASK;
        dac_reg->pcm_buf_thres_he = CONFIG_AUDIO_DAC_0_PCMBUF_HE_THRES
                                    << PCM_BUF_THRES_HE_THRESHOLD_SHIFT;
        dac_reg->pcm_buf_thres_hf &= PCM_BUF_THRES_HF_THRESHOLD_MASK;
        dac_reg->pcm_buf_thres_hf = CONFIG_AUDIO_DAC_0_PCMBUF_HF_THRES
                                    << PCM_BUF_THRES_HF_THRESHOLD_SHIFT;
        /* Clean all pcm buf irqs pending */
        dac_reg->dac_all_pd = DAC_ALL_PD_PCM_BUF_CTL_MASK;
        LOG_INF("dac_all_irq:0x%x, thres_he:0x%x thres_hf:0x%x", dac_reg->dac_all_irq,
                dac_reg->pcm_buf_thres_he, dac_reg->pcm_buf_thres_hf);
    } else if (DAC_FIFO_1 == idx) {
        /* By default to enable PCMBUF half empty IRQs */
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCM_BUF1_CTL_MASK;
        if (PCMBUFF_IE_CONFIG_ALL) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_PATH1_PCMBHEIE | DAC_ALL_IRQ_PATH1_PCMBFUIE |
                                    DAC_ALL_IRQ_PATH1_PCMBHFIE;
        } else {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_PATH1_PCMBHEIE;
        }
        dac_reg->pcm_buf1_thres_he &= ~PCM_BUF_THRES_HE_PATH1_THRESHOLD_MASK;
        dac_reg->pcm_buf1_thres_he |=
            (CONFIG_AUDIO_DAC_1_PCMBUF_HE_THRES << PCM_BUF_THRES_HE_PATH1_THRESHOLD_SHIFT);
        dac_reg->pcm_buf1_thres_hf &= ~PCM_BUF_THRES_HF_PATH1_THRESHOLD_MASK;
        dac_reg->pcm_buf1_thres_hf |=
            (CONFIG_AUDIO_DAC_1_PCMBUF_HF_THRES << PCM_BUF_THRES_HF_PATH1_THRESHOLD_SHIFT);
        /* Clean all pcm buf irqs pending */
        dac_reg->dac_all_pd = DAC_ALL_PD_PCM_BUF1_CTL_MASK;
        LOG_INF("dac_all_irq:0x%x, fifo1 thres_he:0x%x thres_hf:0x%x", dac_reg->dac_all_irq,
                dac_reg->pcm_buf1_thres_he, dac_reg->pcm_buf1_thres_hf);
    } else {
        LOG_WRN("fail config pcmbuff beacause no pcmbuff");
    }
    return 0;
}

static int __dac_pcmbuf_threshold_update(struct device *dev, dac_threshold_setting_t *thres,
                                         a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (!thres) {
        return -EINVAL;
    }

    if ((thres->hf_thres >= DAC_PCMBUF_MAX_CNT) || (thres->he_thres > thres->hf_thres)) {
        LOG_ERR("Invalid threshold hf:%d he:%d", thres->hf_thres, thres->he_thres);
        return -ENOEXEC;
    }
    if (idx == DAC_FIFO_0) {
        dac_reg->pcm_buf_thres_he = thres->he_thres;
        dac_reg->pcm_buf_thres_hf = thres->hf_thres;
    }
    if (idx == DAC_FIFO_1) {
        dac_reg->pcm_buf1_thres_he = thres->he_thres;
        dac_reg->pcm_buf1_thres_hf = thres->hf_thres;
    } else {
        LOG_WRN("fail update pcmbuff beacause no pcmbuff");
    }
    LOG_INF("fifo_%d new dac threshold => he:0x%x hf:0x%x", idx, dac_reg->pcm_buf_thres_he,
            dac_reg->pcm_buf_thres_hf);

    return 0;
}

/* @brief set the external trigger source for DAC digital start */
static int __dac_external_trigger_enable(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    if (trigger_src > 9) {
        LOG_ERR("Invalid DAC trigger source %d", trigger_src);
        return -EINVAL;
    }
    dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DAC_MASK;
    dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SRL_MASK;
    dac_reg->hw_trigger_dac_ctl |= HW_TRIGGER_DAC_CTL_TRIGGER_SRC_SRL(trigger_src);

    LOG_INF("set DAC external trigger_src:%d", trigger_src);

    return 0;
}

/* @breif control the DAC functions that can be triggered by external signals  */
static int __dac_external_trigger_control(struct device *dev, dac_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg = dac_reg->hw_trigger_dac_ctl;
    bool valid = false;

    // LOG_DBG("extern trigger ctl:0x%x",trigger_ctl->trigger_ctl);

    if (!trigger_ctl) {
        LOG_ERR("Invalid parameter");
        return -EINVAL;
    }

    if (trigger_ctl->t.sdm_cnt_trigger_en) {
        /* disable SDM CNT until external IRQ to trigger enable */
        if (dac_reg->sdm_samples_cnt & SDM_SAMPLES_CNT_EN) {
            __dac_sdm_counter_disable(dev);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_SDMCNT_EN;

        valid = true;
        LOG_INF("enable external trigger DAC SDM_CNT enable");
    }

    if (trigger_ctl->t.sdm_cnt_lock_en) {
        reg |= HW_TRIGGER_DAC_CTL_INT_SDM_CNT;

        valid = true;
        LOG_INF("enable external trigger DAC lock SDM_CNT");
    }

    if (trigger_ctl->t.dac_fifo_trigger_en) {
        // disable FIFO0 drq until external IRQ to trigger enable
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF0EDE) {
            dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF0EDE);
        }
        // disable FIFO1 drquntil external IRQ to trigger enable
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF1EDE) {
            dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF1EDE);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_DMA_DRQ_EN;

        valid = true;
        LOG_INF("enable external trigger DAC FIFO enable");
    }

    if (trigger_ctl->t.dac1_fifo_trigger_en) {
        // disable DAC1 FIFO0 drq until external IRQ to trigger enable
        if (dac1_reg->fifoctl & DAC1_FIFOCTL_DA1F0EDE) {
            dac1_reg->fifoctl &= ~(DAC1_FIFOCTL_DA1F0EDE);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_DMA_DRQEN1;

        valid = true;
        LOG_INF("enable external trigger DAC1 FIFO enable");
    }

    if (trigger_ctl->t.dac_dsp_drq_trigger_en) {
        // disable FIFO0 drq until external DSPDRQ to trigger enable
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF0_DDMA_DRQ) {
            dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF0_DDMA_DRQ);
        }
        // disable FIFO1 drq until external DSPDRQ to trigger enable
        if (dac_reg->fifoctl & DAC_FIFOCTL_DAF1_DDMA_DRQ) {
            dac_reg->fifoctl &= ~(DAC_FIFOCTL_DAF1_DDMA_DRQ);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_DSPDMA_DRQEN;

        valid = true;
        LOG_INF("enable external trigger DSPDRQ FIFO enable");
    }

    if (trigger_ctl->t.dac1_dsp_drq_trigger_en) {
        // disable dac1 FIFO0 drq until external DSPDRQ to trigger enable
        if (dac1_reg->fifoctl & DAC1_FIFOCTL_DA1F0_DSPDMA_DRQ) {
            dac1_reg->fifoctl &= ~(DAC1_FIFOCTL_DA1F0_DSPDMA_DRQ);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_DSPDMA_DRQEN1;

        valid = true;
        LOG_INF("enable external trigger DSPDRQ DAC1 FIFO enable");
    }

    if (trigger_ctl->t.dac_digital_trigger_en) {
        /* disable DAC digital until external IRQ to trigger start */
        // disable dac0
        if (dac_reg->dac_allen & DAC_ALLEN_DDEN_R) {
            dac_reg->dac_allen &= ~DAC_ALLEN_DDEN_R;
        }
        if (dac_reg->dac_allen & DAC_ALLEN_DDEN_L) {
            dac_reg->dac_allen &= ~DAC_ALLEN_DDEN_L;
        }
        if (dac_reg->dac_allen & DAC_ALLEN_DDEN_M) {
            dac_reg->dac_allen &= ~DAC_ALLEN_DDEN_M;
        }
        // disable dac1
        if (dac_reg->dac_allen & DAC_ALLEN_D1DEN) {
            dac_reg->dac_allen &= ~DAC_ALLEN_D1DEN;
        }
        // SAM restart cnt
        if (dac_reg->sdm_samples_cnt & SDM_SAMPLES_CNT_EN) {
            __dac_sdm_counter_reset(dev);
        }

        reg |= HW_TRIGGER_DAC_CTL_INT_DAEN_R | HW_TRIGGER_DAC_CTL_INT_DAEN_L |
               HW_TRIGGER_DAC_CTL_INT_DAEN_M;
        //  HW_TRIGGER_DAC_CTL_INT_DA1EN;

        valid = true;
        LOG_INF("enable external trigger DAC digital start");
    }
    if (valid) {
        dac_reg->hw_trigger_dac_ctl = reg;
    }

    return 0;
}

/* @brief disable the external irq signal to start DAC digital function */
static void __dac_external_trigger_disable(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    // disable dac1 fifo0 hw drq
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DMA_DRQEN1) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DMA_DRQEN1;
    }
    // disable fifo0 and fifo1 hw drq
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DMA_DRQ_EN) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DMA_DRQ_EN;
    }
    // disable digital enable
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DAEN_L) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DAEN_L;
    }
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DAEN_R) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DAEN_R;
    }
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DAEN_M) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DAEN_M;
    }
    if (dac_reg->hw_trigger_dac_ctl & HW_TRIGGER_DAC_CTL_INT_DA1EN) {
        dac_reg->hw_trigger_dac_ctl &= ~HW_TRIGGER_DAC_CTL_INT_DA1EN;
    }
    return;
}

/* @brief force DAC digital module to start */
static void __dac_digital_force_start(struct device *dev, dac_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);

    if (trigger_ctl->t.dac_fifo_trigger_en) {
        dac_reg->fifoctl |= DAC_FIFOCTL_DAF0RT;
        dac_reg->fifoctl |= DAC_FIFOCTL_DAF0EDE;
        dac_reg->fifoctl |= DAC_FIFOCTL_DAF1RT;
        dac_reg->fifoctl |= DAC_FIFOCTL_DAF1EDE;
        dac1_reg->fifoctl |= DAC1_FIFOCTL_DA1F0RT;
        dac1_reg->fifoctl |= DAC1_FIFOCTL_DA1F0EDE;
        LOG_INF("force enable DAC FIFO");
    }

    if (trigger_ctl->t.dac_digital_trigger_en) {
        dac_reg->dac_allen |=
            DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M | DAC_ALLEN_D1DEN;
        LOG_INF("force start DAC digital");
    }

    if (trigger_ctl->t.sdm_cnt_trigger_en) {
        __dac_sdm_counter_reset(dev);
        LOG_INF("force start DAC SDM_CNT");
    }
    return;
}

/* @brief enable DAC mono mode */
static void __dac_digital_enable_mono(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    dac_reg->digctl |= DAC_DIGCTL_DACHNUM;
}

/* @brief enable DAC digital function */
static int __dac_digital_enable(struct device *dev, a_dac_sr_e sr, audio_ch_mode_e type,
                                uint32_t channel_type, a_dac_fifo_e idx, uint8_t trigger_en)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    uint32_t reg;
    /* disable left/right channel volume soft step function */
    dac_reg->vol_lch &= ~VOL_LCH_SOFT_CFG_DEFAULT;
    dac_reg->vol_rch &= ~VOL_RCH_SOFT_CFG_DEFAULT;
    reg = dac_reg->digctl;
    /* clear num/SR/digital_en etc. */
    reg &= ~(DAC_DIGCTL_DACHNUM | DAC_DIGCTL_SR_MASK | DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R |
             DAC_ALLEN_D1DEN);
    if ((STEREO_MODE != type) && (MONO_MODE != type)) {
        LOG_ERR("CH num config err");
        return -EINVAL;
    }
    if ((MONO_MODE == type) && (DAC_FIFO_0 == idx)) {
        reg |= DAC_DIGCTL_DACHNUM;
    }
    reg |= DAC_DIGCTL_SR(sr);
    /* mono does not support DAC LR MIX */
    if (PHY_DEV_FEATURE(dac_lr_mix) && (STEREO_MODE == type)) {
        printk("DAC LR MIX enable");
        reg |= DAC_DIGCTL_DALRMIX;
    }
    if (channel_type & AUDIO_CHANNEL_I2STX1) {
        LOG_INF("Enable DAC linkage with I2STX1");
        reg |= DAC_DIGCTL_MULT_DEVICE(1);
    }
    // dac_reg->dac_allen |= DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R;//depend dac0 digtal
    reg |= DAC_DIGCTL_ENDITH;
    dac_reg->digctl = reg;
    if (!trigger_en) {
        /* digital chx enable */
        if (DAC_FIFO_0 == idx) {
            dac_reg->dac_allen |= DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R;
        } else if (DAC_FIFO_1 == idx) {
            dac_reg->dac_allen |= DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M;
        } else {
            dac_reg->dac_allen |= DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_D1DEN; // tts ch
        }
    }
    return 0;
}

/* @brief disable digital fifo usage */
static void __dac_digital_disable_fifo(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    if (DAC_FIFO_0 == idx) {
        dac_reg->digctl &= ~DAC_DIGCTL_DAF0M2DAEN; /* disable DAC_FIFO0 MIX to PCMBUF */
    } else if (DAC_FIFO_1 == idx) {
        dac_reg->digctl &= ~DAC_DIGCTL_DAF1M2DAEN; /* disable DAC_FIFO1 MIX to PCMBUF */
    } else if (DAC1_FIFO_0 == idx) {
        dac1_reg->digctl &= ~DAC1_DIGCTL_DA1F0M2DAEN;
    }
    return;
}

/* @brief disable DAC digital function */
static void __dac_digital_disable(struct device *dev, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    /* clear mult-linkage function */
    dac_reg->digctl &= ~DAC_DIGCTL_MULT_DEVICE_MASK;

    /* disable external irq signal to start DAC */
    if (dac_reg->hw_trigger_dac_ctl &
        (HW_TRIGGER_DAC_CTL_INT_DAEN_L | HW_TRIGGER_DAC_CTL_INT_DAEN_R |
         HW_TRIGGER_DAC_CTL_INT_DAEN_M | HW_TRIGGER_DAC_CTL_INT_DA1EN)) {
        dac_reg->hw_trigger_dac_ctl &=
            ~(HW_TRIGGER_DAC_CTL_INT_DMA_DRQ_EN | HW_TRIGGER_DAC_CTL_INT_DMA_DRQEN1);
    }

    dac_reg->digctl &= ~DAC_DIGCTL_ENDITH;
    dac_reg->dac_allen &=
        ~(DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M | DAC_ALLEN_D1DEN);
    return;
}

/* @brief check if the DAC digital function is working */
static bool __dac_is_digital_working(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    // dac0 | dacm |tts is working
    if (dac_reg->dac_allen &
        (DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M | DAC_ALLEN_D1DEN)) {
        return true;
    }

    return false;
}

/* @brief DAC L/R channel volume setting */
static void __dac_volume_set(struct device *dev, uint8_t lr_sel, uint8_t left_v, uint8_t right_v,
                             a_dac_fifo_e idx)
{
    struct phy_dac_drv_data *data = dev->data;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg_l, reg_l_old, reg_r, reg_r_old;
    if (DAC_FIFO_0 == idx) {
        /* DAC left channel volume setting */
        if (lr_sel & LEFT_CHANNEL_SEL) {
            reg_l_old = reg_l = dac_reg->vol_lch;
            reg_l &= ~VOL_LCH_VOLL_MASK;
            reg_l |= VOL_LCH_VOLL(left_v);
            dac_reg->vol_lch = reg_l - data->dac_l_offset;
            LOG_INF("vol0 left volume: 0x%x => 0x%x", reg_l_old & 0xFF, dac_reg->vol_lch & 0xFF);
        }

        if (lr_sel & RIGHT_CHANNEL_SEL) {
            reg_r_old = reg_r = dac_reg->vol_rch;
            reg_r &= ~VOL_RCH_VOLR_MASK;
            reg_r |= VOL_RCH_VOLR(right_v);
            dac_reg->vol_rch = reg_r - data->dac_r_offset;
            LOG_INF("vol0 right volume: 0x%x => 0x%x", reg_r_old & 0xFF, dac_reg->vol_rch & 0xFF);
        }
    } else if (DAC_FIFO_1 == idx) {
        /* DAC M left channel volume setting */
        if (lr_sel & LEFT_CHANNEL_SEL) {
            reg_l_old = reg_l = dac_reg->vol_mch;
            reg_l &= ~VOL_MCH_VOLL_MASK;
            reg_l |= VOL_MCH_VOLL(left_v);
            dac_reg->vol_mch = reg_l - data->dac_m_offset;
            LOG_INF("volM left volume: 0x%x => 0x%x", reg_l_old & 0xFF, dac_reg->vol_mch & 0xFF);
        }
    } else {
        /* DAC1 left channel volume setting */
        if (lr_sel & LEFT_CHANNEL_SEL) {
            reg_l_old = reg_l = dac_reg->vol_lch;
            reg_l &= ~VOL1_LCH_VOLL_MASK;
            reg_l |= VOL1_LCH_VOLL(left_v);
            dac1_reg->vol_lch = reg_l;
            LOG_INF("vol1 left volume: 0x%x => 0x%x", reg_l_old & 0xFF, left_v);
        }
    }
    return;
}

/* @brief get the current dac L/R volume setting */
static uint8_t __dac_volume_get(struct device *dev, uint8_t lr_sel, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint8_t vol = 0;
    if (DAC_FIFO_0 == idx) {
        if (lr_sel & LEFT_CHANNEL_SEL) {
            vol = dac_reg->vol_lch & VOL_LCH_VOLL_MASK;
        } else {
            vol = dac_reg->vol_rch & VOL_RCH_VOLR_MASK;
        }
    } else if (DAC_FIFO_1 == idx) {
        if (lr_sel & LEFT_CHANNEL_SEL) {
            vol = dac_reg->vol_mch & VOL1_LCH_VOLL_MASK;
        } else {
            LOG_WRN("fifo1 no r_valume");
        }
    } else {
        if (lr_sel & LEFT_CHANNEL_SEL) {
            vol = dac1_reg->vol_lch & VOL1_LCH_VOLL_MASK;
        } else {
            LOG_WRN("TTS no r_valume");
        }
    }
    return vol;
}

/* @brief DAC SDM(noise detect mute) configuration */
// static void __dac_sdm_mute_cfg(struct device *dev, uint8_t sr)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
//     uint32_t reg = dac_reg->sdm_reset_ctl;
//     uint16_t sdm_cnt = CONFIG_AUDIO_DAC_0_SDM_CNT;
//     uint16_t sdm_thres = CONFIG_AUDIO_DAC_0_SDM_THRES;

//     reg &= ~(SDM_RESET_CTL_SDMNDTH_MASK | SDM_RESET_CTL_SDMCNT_MASK);

//     reg |= SDM_RESET_CTL_SDMCNT(sdm_cnt);
//     reg |= SDM_RESET_CTL_SDMNDTH(sdm_thres);

//     /* Reset SDM after has detected noise
//      * NOTE: When sample rate are 8k/11k/12k/16k shall enable this bit
//      */
//     reg |= SDM_RESET_CTL_SDMREEN;
//     dac_reg->sdm_reset_ctl = reg;
//     printk("DAC SDM function enable");
// }

/* @brief ADC loopback to DAC function configuration */
// static void __dac_loopback_cfg(struct device *dev, uint8_t lr_sel, bool dac_lr_mix)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
//     uint32_t reg = dac_reg->digctl;

//     /* Clear  L/R mix, ADCR loopback to DAC, ADCL loopback to DAC */
//     reg &= ~(DAC_DIGCTL_ADC01MIX | DAC_DIGCTL_AD2DALPENR | DAC_DIGCTL_AD2DALPENL);

//     /* ADC0 L to DAC L loopback */
//     if (lr_sel & LEFT_CHANNEL_SEL)
//         reg |= DAC_DIGCTL_AD2DALPENL;

//     /* ADC1 R to DAC R loopback */
//     if (lr_sel & RIGHT_CHANNEL_SEL)
//         reg |= DAC_DIGCTL_AD2DALPENR;

//     if (dac_lr_mix)
//         reg |= DAC_DIGCTL_ADC01MIX;
//     else
//         reg &= ~DAC_DIGCTL_ADC01MIX;

//     dac_reg->digctl = reg;

//     printk("ADDA loopback(lr:%d mix:%d) enable", lr_sel, dac_lr_mix);
// }

/* @brief dac left volume soft step setting and 'adj_cnt' is the same as 'sample_rate' */
static void __dac_volume_left_softstep(struct device *dev, uint8_t adj_cnt, bool irq_flag,
                                       a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct acts_audio_dac1 *dac1_reg = get_dac1_reg_base(dev);
    uint32_t reg;
    if (DAC_FIFO_0 == idx) {
        /* Clear soft step done IRQ pending */
        if (dac_reg->dac_all_pd & DAC_ALL_PD_VOL_LCH_DONE_PD) {
            dac_reg->dac_all_pd = DAC_ALL_PD_VOL_LCH_DONE_PD;
        }

        reg = dac_reg->vol_lch;

        /* Clear all VOL_LCH exclude VOLL */
        reg &= ~0x3FFF00;
        reg |= VOL_LCH_ADJ_CNT(adj_cnt);

        /* to_cnt setting */
        if (DAC_VOL_TO_CNT_DEFAULT) {
            reg |= VOL_LCH_TO_CNT;
        }

        if (irq_flag) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_VOLL_IRQ_EN;
        } else {
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_VOLL_IRQ_EN;
        }

        reg |= VOL_LCH_SOFT_CFG_DEFAULT;

        dac_reg->vol_lch = reg;
    } else if (DAC_FIFO_1 == idx) {
        /* Clear soft step done IRQ pending */
        if (dac_reg->dac_all_pd & DAC_ALL_PD_VOL_MCH_DONE_PD) {
            dac_reg->dac_all_pd = DAC_ALL_PD_VOL_MCH_DONE_PD;
        }

        reg = dac_reg->vol_mch;

        /* Clear all VOL_LCH exclude VOLL */
        reg &= ~0x3FFF00;
        reg |= VOL1_LCH_ADJ_CNT(adj_cnt);

        /* to_cnt setting */
        if (DAC_VOL_TO_CNT_DEFAULT) {
            reg |= VOL1_LCH_TO_CNT;
        }

        if (irq_flag) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_VOLM_IRQ_EN;
        } else {
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_VOLM_IRQ_EN;
        }

        reg |= VOL1_LCH_SOFT_CFG_DEFAULT;

        dac_reg->vol_mch = reg;
    } else {
        reg = dac_reg->vol_lch;

        /* Clear all VOL_LCH exclude VOLL */
        reg &= ~0x3FFF00;
        reg |= VOL1_LCH_ADJ_CNT(adj_cnt);

        /* to_cnt setting */
        if (DAC_VOL_TO_CNT_DEFAULT) {
            reg |= VOL1_LCH_TO_CNT;
        }

        reg |= VOL_LCH_SOFT_CFG_DEFAULT;

        dac1_reg->vol_lch = reg;
    }
    return;
}

/* @brief dac right volume soft step setting and 'adj_cnt' is the same as 'sample_rate' */
static void __dac_volume_right_softstep(struct device *dev, uint8_t adj_cnt, bool irq_flag,
                                        a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg;
    if (DAC_FIFO_0 == idx) {
        /* Clear soft step done IRQ pending */
        if (dac_reg->dac_all_pd & DAC_ALL_PD_VOL_RCH_DONE_PD) {
            dac_reg->dac_all_pd = DAC_ALL_PD_VOL_RCH_DONE_PD;
        }

        reg = dac_reg->vol_rch;

        /* Clear all VOL_LCH exclude VOLL */
        reg &= ~0x3FFF00;
        reg |= VOL_RCH_ADJ_CNT(adj_cnt);

        /* to_cnt setting */
        if (DAC_VOL_TO_CNT_DEFAULT) {
            reg |= VOL_RCH_TO_CNT;
        }

        if (irq_flag) {
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_VOLR_IRQ_EN;
        } else {
            dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_VOLR_IRQ_EN;
        }

        reg |= VOL_RCH_SOFT_CFG_DEFAULT;

        dac_reg->vol_lch = reg;
    } else {
        LOG_WRN("fifo%d can't config R vol", idx);
    }
    return;
}

/* @brief DAC enable mute or disable mute control. */
static void __dac_mute_control(struct device *dev, bool mute_en, a_dac_fifo_e idx)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    if (idx == DAC_FIFO_0) {
        if (mute_en) {
            dac_reg->dacl_anactl0 |= DAC_ANACTL0_ZERODT; /* DAC L/R channel will output zero data */
            dac_reg->dacr_anactl0 |= DAC_ANACTL0_ZERODT;
        } else {
            dac_reg->dacl_anactl0 &= ~DAC_ANACTL0_ZERODT;
            dac_reg->dacr_anactl0 &= ~DAC_ANACTL0_ZERODT;
        }
        dac_reg->dacl_anactl0 |= DAC_ANACTL0_DARSEL;
        dac_reg->dacr_anactl0 |= DAC_ANACTL0_DARSEL;
    } else if (idx == DAC_FIFO_1) { // MCH
        if (mute_en) {
            dac_reg->dacm_anactl0 |= DAC_ANACTL0_ZERODT; /* DAC L/R channel will output zero data */
        } else {
            dac_reg->dacm_anactl0 &= ~DAC_ANACTL0_ZERODT;
        }
        dac_reg->dacm_anactl0 |= DAC_ANACTL0_DARSEL;
    } else {
        LOG_WRN("other can't config mute");
    }
    return;
}

/* @brief Disable DAC analog by specified channels */
static int __dac_analog_disable(struct device *dev, uint8_t lr_sel)
{
    // struct phy_dac_drv_data *data = dev->data;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    if (LEFT_CHANNEL_SEL == lr_sel) {
        dac_reg->dacl_anactl0 &= ~DAC_ANACTL0_DACEN;
    } else if (RIGHT_CHANNEL_SEL == lr_sel) {
        dac_reg->dacr_anactl0 &= ~DAC_ANACTL0_DACEN;
    } else {
        dac_reg->dacm_anactl0 &= ~DAC_ANACTL0_DACEN;
    }
    return 0;
}

// #if (CONFIG_AUDIO_DAC_HIGH_PERFORMACE_DIFF_EN == 1)
// static void __dac_analog_diff_sh_cfg(struct device *dev, uint16_t shcl_pw,
//                 uint16_t shcl_set, bool curbias)
// {
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
//     uint32_t reg;

//     reg = dac_reg->anactl2;

//     reg &= ~DAC_ANACTL2_SHCL_SET_MASK;
//     reg &= ~DAC_ANACTL2_SHCL_PW_MASK;
//     reg &= ~DAC_ANACTL2_EN_CURBIAS;

//     /* DAC SH clock divisor setting step2 */
//     reg |= DAC_ANACTL2_SHCL_SET(shcl_set);

//     /* DAC SH clock divisor setting step1 */
//     reg |= DAC_ANACTL2_SHCL_PW(shcl_pw);

//     if (curbias)
//         reg |= DAC_ANACTL2_EN_CURBIAS;

//     /* DAC SH clock enable */
//     reg |= DAC_ANACTL2_SH_CLKEN;

//     dac_reg->anactl2 = reg;
// }
// #endif

/* @brief DAC works in differencial layout */
static int __dac_analog_diff_cfg(struct device *dev, uint8_t lr_sel)
{
    const struct phy_dac_config_data *cfg = dev->config;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg = dac_reg->dacl_anactl0;
    uint32_t reg1 = dac_reg->dacr_anactl0;
    uint32_t reg2 = dac_reg->dacm_anactl0;
    dac_reg->com1 = 0x0f800060;
    dac_reg->sdm_dither_ctl = 0xb;
    /* channel enable */
    if (lr_sel & LEFT_CHANNEL_SEL) {
        reg |= DAC_ANACTL0_DACEN;  // en dac ch
        reg |= DAC_ANACTL0_PAEN;   // en PA
        reg |= DAC_ANACTL0_PAOSEN; // en PA
        reg |= DAC_ANACTL0_H_DLYSEL(0x3) | DAC_ANACTL0_H_MODE(0x3) | DAC_ANACTL0_DFCEN;
        reg |= DAC_ANACTL0_PAVOL(PHY_DEV_FEATURE(pa_vol)); // pa swing and res

        dac_reg->dacl_anactl0 = reg;
        dac_reg->dacl_anactl1 = DAC_ANACTL1_DEFALT;
    }
    if (lr_sel & RIGHT_CHANNEL_SEL) {
        reg1 |= DAC_ANACTL0_DACEN;  // en dac ch
        reg1 |= DAC_ANACTL0_PAEN;   // en PA
        reg1 |= DAC_ANACTL0_PAOSEN; // en PA
        reg1 |= DAC_ANACTL0_H_DLYSEL(0x3) | DAC_ANACTL0_H_MODE(0x3) | DAC_ANACTL0_DFCEN;
        reg1 |= DAC_ANACTL0_PAVOL(PHY_DEV_FEATURE(pa_vol)); // pa swing and res

        dac_reg->dacr_anactl0 = reg1;
        dac_reg->dacr_anactl1 = DAC_ANACTL1_DEFALT;
    }
    if (lr_sel & MIDDLE_CHANNEL_SEL) {
        reg2 |= DAC_ANACTL0_DACEN;  // en dac ch
        reg2 |= DAC_ANACTL0_PAEN;   // en PA
        reg2 |= DAC_ANACTL0_PAOSEN; // en PA
        reg2 |= DAC_ANACTL0_H_DLYSEL(0x3) | DAC_ANACTL0_H_MODE(0x3) | DAC_ANACTL0_DFCEN;
        reg2 |= DAC_ANACTL0_PAVOL(PHY_DEV_FEATURE(pa_vol)); // pa swing and res

        dac_reg->dacm_anactl0 = reg2;
        dac_reg->dacm_anactl1 = DAC_ANACTL1_DEFALT;
    }
    return 0;
}

/* @brief Power control(enable or disable) by DAC LDO */
/* @brief Power control(enable or disable) by DAC LDO */
static void dac_ldo_power_control(struct device *dev, bool enable)
{
    ARG_UNUSED(dev);

    uint32_t reg = sys_read32(AUDIO_REF_LDO_CTL);
    if (enable) {
        /** FIXME: HW issue
         * ADC LDO shall be enabled when use DAC individually, otherwise VREF_ADD will get low volta
         *
         */
        acts_clock_peripheral_enable(CLOCK_ID_ADC);

        /* AULDO pull down current control */
        // reg &= ~ADC_REF_LDO_CTL_AULDO_PD_CTL_MASK;
        // reg |= ADC_REF_LDO_CTL_AULDO_PD_CTL(2);

        sys_write32(reg, AUDIO_REF_LDO_CTL);
        reg |= ADC_REF_LDO_CTL_DALDO_EN(3);

        // /* ADC/DAC VREF voltage enable */
        // reg |= ADC_REF_LDO_CTL_VREF_EN;

        // if (!(sys_read32(AUDIO_REF_LDO_CTL) & ADC_REF_LDO_CTL_VREF_EN)) {
        //     LOG_INF("DAC wait for capacitor charge full");

        //     sys_write32(sys_read32(AUDIO_REF_LDO_CTL) | ADC_REF_LDO_CTL_VREF_FU,
        //                 AUDIO_REF_LDO_CTL);

        //     if (!z_is_idle_thread_object(_current))
        //         k_sleep(K_MSEC(DAC_LDO_CAPACITOR_CHARGE_TIME_MS));
        //     else
        //         k_busy_wait(DAC_LDO_CAPACITOR_CHARGE_TIME_MS * 1000UL);

        //     /* disable LDO fast charge */
        //     sys_write32(sys_read32(AUDIO_REF_LDO_CTL) & ~ADC_REF_LDO_CTL_VREF_FU,
        //                 AUDIO_REF_LDO_CTL);
        // }

        /* Wait for AULDO stable */

        k_busy_wait(1000);

        /* reduce AULDO static power consume */
        sys_write32(reg, AUDIO_REF_LDO_CTL);
    } else {
        reg &= ~ADC_REF_LDO_CTL_DALDO_EN_MASK;

        // uint8_t is_busy = 0;
        // struct device *adc_dev = (struct device *)DEVICE_DT_GET(ADCNODE);
        // if (!adc_dev)
        //     printk("failed to bind adc device\n");

        // uint32_t key = irq_lock();

        // /* check ADC is busy */
        // phy_audio_control(adc_dev, PHY_CMD_IS_ADC_BUSY, &is_busy);

        // if (is_busy)
        //     LOG_INF("");

        // /* If ADC is idle to disable ADC LDO and VREF */
        // if (adc_dev && !is_busy) {
        //     reg &= ~ADC_REF_LDO_CTL_AULDO_EN_MASK;
        //     reg &= ~ADC_REF_LDO_CTL_VREF_EN;
        // }

        // irq_unlock(key);
        // adc_dac_power_regulator(enable);
        sys_write32(reg, AUDIO_REF_LDO_CTL);
    }
}

#ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
static int phy_dac_disable_pa(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    dac_reg->dacl_anactl0 = 0;
    dac_reg->dacr_anactl0 = 0;
    dac_reg->dacm_anactl0 = 0;

    dac_ldo_power_control(dev, false);

    acts_clock_peripheral_disable(cfg->clk_id);

    return 0;
}
#endif

#ifdef DAC_ANALOG_DEBUG_IN_ENABLE
static void __dac_analog_dbgi(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg = sys_read32(DEBUGSEL) & ~DEBUGSEL_DBGSE_MASK;
    reg |= DEBUGSEL_DBGSE(DBGSE_DAC);
    sys_write32(reg, DEBUGSEL);

    /* debug GPIO input pin13 ~ pin22 */
    sys_write32(0x7fe000, DEBUGIE0);

    reg = dac_reg->digctl & ~(DAC_DIGCTL_DADCS | DAC_DIGCTL_DADEN);
    reg |= DAC_DIGCTL_DADEN;

    dac_reg->digctl = reg;
}
#endif

#ifdef DAC_DIGITAL_DEBUG_OUT_ENABLE
static void __dac_digital_dbgo(struct device *dev, uint8_t lr_sel)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg = sys_read32(DEBUGSEL) & ~DEBUGSEL_DBGSE_MASK;
    reg |= DEBUGSEL_DBGSE(DBGSE_DAC);
    sys_write32(reg, DEBUGSEL);

    /* debug GPIO output pin13 ~ pin22 */
    sys_write32(0x7fe000, DEBUGOE0);

    reg = dac_reg->digctl & ~(DAC_DIGCTL_DADCS | DAC_DIGCTL_DDDEN);

    if (lr_sel & LEFT_CHANNEL_SEL) {
        reg &= ~DAC_DIGCTL_DADCS; /* left channel debug enable */
    } else {
        reg |= DAC_DIGCTL_DADCS; /* right channel debug enable */
    }

    reg |= DAC_DIGCTL_DDDEN;
    dac_reg->digctl = reg;
}
#endif

/* @brief Translate the volume in db format to DAC hardware volume level. */
static uint16_t dac_volume_db_to_level(int32_t vol)
{
    uint32_t level = 0;
    if (vol < 0) {
        vol = -vol;
        level = VOL_DB_TO_INDEX(vol);
        if (level > 0xBF) {
            level = 0;
        } else {
            level = 0xBF - level;
        }
    } else {
        level = VOL_DB_TO_INDEX(vol);
        if (level > 0x40) {
            level = 0xFF;
        } else {
            level = 0xBF + level;
        }
    }
    return level;
}

/* @brief Translate the DAC hardware volume level to volume in db format. */
static int32_t dac_volume_level_to_db(uint16_t level)
{
    int32_t vol = 0;
    if (level < 0xBF) {
        level = 0xBF - level;
        vol = VOL_INDEX_TO_DB(level);
        vol = -vol;
    } else {
        level = level - 0xBF;
        vol = VOL_INDEX_TO_DB(level);
    }
    return vol;
}

/* @brief DAC left/right channel volume setting */
static int dac_volume_set(struct device *dev, int32_t left_vol, int32_t right_vol, uint8_t sr,
                          int32_t fade, a_dac_fifo_e idx)
{
    const struct phy_dac_config_data *cfg = dev->config;
    struct phy_dac_drv_data *data = dev->data;

    uint8_t lr_sel = 0;
    uint16_t cur_vol_level, l_vol_level, r_vol_level;

    /* check left channel not mute and volume is valid */
    if (!PHY_DEV_FEATURE(left_mute) && (left_vol != AOUT_VOLUME_INVALID)) {
        lr_sel |= LEFT_CHANNEL_SEL;
    }

    /* check right channel not mute and volume is valid */
    if (!PHY_DEV_FEATURE(right_mute) && (right_vol != AOUT_VOLUME_INVALID)) {
        lr_sel |= RIGHT_CHANNEL_SEL;
    }
    if (idx == DAC_FIFO_0) {
        if ((left_vol <= VOL_MUTE_MIN_DB) && (right_vol <= VOL_MUTE_MIN_DB)) {
            printk("volume [%d, %d] less than mute level %d", left_vol, right_vol, VOL_MUTE_MIN_DB);
            __dac_mute_control(dev, true, idx);
            data->vol_set_mute = 1;
        } else {
            /* disable mute when volume become normal */
            if (data->vol_set_mute) {
                __dac_mute_control(dev, false, idx);
                data->vol_set_mute = 0;
            }
        }
    } else {
        if ((left_vol <= VOL_MUTE_MIN_DB)) {
            printk("volume [%d, %d] less than mute level %d", left_vol, right_vol, VOL_MUTE_MIN_DB);
            __dac_mute_control(dev, true, idx);
            data->vol_set_mute = 1;
        } else {
            /* disable mute when volume become normal */
            if (data->vol_set_mute) {
                __dac_mute_control(dev, false, idx);
                data->vol_set_mute = 0;
            }
        }
    }
    l_vol_level = dac_volume_db_to_level(left_vol);
    cur_vol_level = __dac_volume_get(dev, LEFT_CHANNEL_SEL, idx);
    if (cur_vol_level == l_vol_level) {
        LOG_INF("ignore same left volume:%d", cur_vol_level);
        lr_sel &= ~LEFT_CHANNEL_SEL;
    }

    r_vol_level = dac_volume_db_to_level(right_vol);
    cur_vol_level = __dac_volume_get(dev, RIGHT_CHANNEL_SEL, idx);
    if (cur_vol_level == r_vol_level) {
        LOG_INF("ignore same right volume:%d", cur_vol_level);
        lr_sel &= ~RIGHT_CHANNEL_SEL;
    }

    __dac_volume_set(dev, lr_sel, l_vol_level, r_vol_level, idx);

    printk("set vol:%d volume {db:[%d, %d] level:[%x, %x]}", idx, left_vol, right_vol, l_vol_level,
           r_vol_level);

    if (__get_pcmbuf_avail_length(dev, idx) >= DAC_PCMBUF_MAX_CNT) {
        LOG_INF("no data in pcmbuf can not enable soft step volume");
        return 0;
    }

    if (fade) {
        if (lr_sel & LEFT_CHANNEL_SEL) {
            __dac_volume_left_softstep(dev, sr, false, idx);
        }

        if (lr_sel & RIGHT_CHANNEL_SEL) {
            __dac_volume_right_softstep(dev, sr, false, idx);
        }
    }

    return 0;
}

/* @brief Configure the physical layout within DAC */
static int dac_physical_layout_cfg(struct device *dev)
{
    const struct phy_dac_config_data *cfg = dev->config;
    struct phy_dac_drv_data *data = dev->data;
    int ret = -1;
    uint8_t lr_sel = 0, layout = PHY_DEV_FEATURE(layout);

    if (!PHY_DEV_FEATURE(left_mute)) {
        lr_sel |= LEFT_CHANNEL_SEL;
    }
    if (!PHY_DEV_FEATURE(right_mute)) {
        lr_sel |= RIGHT_CHANNEL_SEL;
    }
    if (!PHY_DEV_FEATURE(middle_mute)) {
        lr_sel |= MIDDLE_CHANNEL_SEL;
    }

    if ((layout == DIFFERENTIAL_MODE) || (layout == SINGLE_END_MODE)) {
        ret = __dac_analog_diff_cfg(dev, lr_sel);
    } else {
        printk("eagal can't support mode");
        ret = -1;
    }

    if (!ret) {
        data->lr_sel = lr_sel;
        data->layout = layout;
    }

    return ret;
}

/* @brief Enable the features that supported by DAC */
static int dac_enable_features(struct device *dev, uint8_t sr)
{
    const struct phy_dac_config_data *cfg = dev->config;

    if (PHY_DEV_FEATURE(automute)) {
        __dac_automute_cfg(dev, true);
    }

    // if (PHY_DEV_FEATURE(noise_detect_mute))
    //     __dac_sdm_mute_cfg(dev, sr);

    // if (PHY_DEV_FEATURE(loopback))
    //     __dac_loopback_cfg(dev, LEFT_CHANNEL_SEL | RIGHT_CHANNEL_SEL, false);

    return dac_physical_layout_cfg(dev);
}

/* @brief DAC sr selection according to the sample rate */
static int dac_sample_rate_to_osr(struct device *dev, audio_sr_sel_e sample_rate)
{
    int sr = -1;

    ARG_UNUSED(dev);
    switch (sample_rate) {
    case SAMPLE_RATE_8KHZ:
        sr = DAC_SR_8k;
        break;
    case SAMPLE_RATE_11KHZ:
        sr = DAC_SR_11k;
        break;
    case SAMPLE_RATE_12KHZ:
        sr = DAC_SR_12K;
        break;
    case SAMPLE_RATE_16KHZ:
        sr = DAC_SR_16K;
        break;
    case SAMPLE_RATE_22KHZ:
        sr = DAC_SR_22k;
        break;
    case SAMPLE_RATE_24KHZ:
        sr = DAC_SR_24K;
        break;
    case SAMPLE_RATE_32KHZ:
        sr = DAC_SR_32K;
        break;
    case SAMPLE_RATE_44KHZ:
        sr = DAC_SR_44k;
        break;
    case SAMPLE_RATE_48KHZ:
        sr = DAC_SR_48k;
        break;
    case SAMPLE_RATE_64KHZ:
        sr = DAC_SR_11k;
        break;
    case SAMPLE_RATE_88KHZ:
        sr = DAC_SR_88k;
        break;
    case SAMPLE_RATE_96KHZ:
        sr = DAC_SR_96k;
        break;
    default:
        sr = DAC_SR_44k;
        break;
    }
    return sr;
}

/* @brief DAC sample rate config */
static int dac_sample_rate_set(struct device *dev, audio_sr_sel_e sr_khz)
{
    struct phy_dac_drv_data *data = dev->data;
    int ret;
    uint8_t div, fir_div, fir2x_div, cic_div, series, pll_index;
    uint32_t reg;

    ARG_UNUSED(dev);
    /* Get audio dac PLL setting  */
    ret = audio_get_pll_setting_dac_fifo0(sr_khz, &div, &fir_div, &fir2x_div, &cic_div, &series);
    if (ret) {
        // LOG_DBG("get pll setting error:%d", ret);
        return ret;
    }
    /* Check the pll usage and then config */
    ret = audio_pll_check_config(series, &pll_index);
    if (ret) {
        // LOG_DBG("check pll config error:%d", ret);
        return ret;
    }
    reg = sys_read32(CMU_DACCLK) & ~0x7FFF; // reset eagle fifo0 clk_config
    /*enable dac audio*/
    reg |= (CMU_DACCLK_DACSDMCLKEN | CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACFIFO0CLKEN);
    /* Select audio_clk_div*/
    // reg &= ~(0x1 << CMU_DACCLK_DACCLKSRC);
    // reg |= (pll_index & 0x1) << CMU_DACCLK_DACCLKSRC;
    /* set clk */
    reg &= ~CMU_DACCLK_DACFIR2XCLKDIV_MASK;
    reg &= ~CMU_DACCLK_DACCLKDIV_MASK;
    reg &= ~(1 << CMU_DACCLK_DACFIRCLKDIV);
    reg &= ~(1 << CMU_DACCLK_DACCICCLKDIV);
    reg |= (CMU_DACCLK_DACCLKDIV(div) | (fir_div << CMU_DACCLK_DACFIRCLKDIV) |
            CMU_DACCLK_DACFIR2XCLKDIV(fir2x_div) | (cic_div << CMU_DACCLK_DACCICCLKDIV));
    data->audio_pll_index = pll_index;
    sys_write32(reg, CMU_DACCLK);
    return 0;
}

/* @brief Get the sample rate from the DAC config */
static int dac_sample_rate_get(struct device *dev)
{
    uint8_t div, fir_div, fir2x_div, cic_div, pll_index;
    uint32_t reg = sys_read32(CMU_DACCLK);
    int sr;
    pll_index = 0;
    ARG_UNUSED(dev);
    div = (reg & CMU_DACCLK_DACCLKDIV_MASK);
    fir_div = ((reg & (1 << CMU_DACCLK_DACFIRCLKDIV)) >> CMU_DACCLK_DACFIRCLKDIV);
    fir2x_div = (reg & CMU_DACCLK_DACFIR2XCLKDIV_MASK) >> CMU_DACCLK_DACFIR2XCLKDIV_SHIFT;
    cic_div = ((reg & (1 << CMU_DACCLK_DACCICCLKDIV)) >> CMU_DACCLK_DACCICCLKDIV);
    sr = audio_get_pll_sample_rate_dac_fifo0(div, fir_div, fir2x_div, cic_div, pll_index);

    return sr;
}

/* @brief Get the AUDIO_PLL APS used by DAC */
static int dac_get_pll_aps(struct device *dev, audio_aps_mode_e mode)
{
    uint8_t pll_index;

    ARG_UNUSED(dev);

    pll_index = 0;

    return audio_pll_get_aps((a_pll_type_e)pll_index, mode);
}

/* @brief Set the AUDIO_PLL APS used by DAC */
static int dac_set_pll_aps(struct device *dev, audio_aps_mode_e mode, audio_aps_level_e level)
{
    uint8_t pll_index;

    ARG_UNUSED(dev);

    pll_index = 0;

    return audio_pll_set_aps((a_pll_type_e)pll_index, mode, level);
}

/* @brief Get the DAC DMA information */
static int dac_get_dma_info(struct device *dev, struct audio_out_dma_info *info)
{
    const struct phy_dac_config_data *cfg = dev->config;

    if (AOUT_FIFO_DAC0 == info->fifo_type) {
        info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo0.dma_id;
    } else if ((AOUT_FIFO1_DAC0 == info->fifo_type)) {
        info->dma_info.dma_chan = cfg->dma_fifo1.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo1.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo1.dma_id;
    } else if ((AOUT_FIFO_DAC1 == info->fifo_type)) {
        info->dma_info.dma_chan = cfg->dma_fifo2.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo2.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo2.dma_id;
    } else {
        return -ENOENT;
    }
    LOG_INF("fifo_type:%d get_dma slot_id:0x%0x", info->fifo_type, info->dma_info.dma_id);
    return 0;
}

extern int soc_atp_get_audio_calib(int id, unsigned int *calib_val);
static void dac_efuse_init(const struct device *dev)
{
    struct phy_dac_drv_data *data = dev->data;
    int efuse_flag = 0;
    soc_atp_get_audio_calib(3, &efuse_flag);
    if (efuse_flag == 0) {
        printk("efuse flag is 0, no need to read efuse\n");
        return;
    }
    for (size_t i = 0; i < 3; i++) {
        data->dac_efuse_val[i] = 0;
        if (!soc_atp_get_audio_calib(i, &data->dac_efuse_val[i])) {
            printk("dac_efuse_val_%d = %0x\n", i, data->dac_efuse_val[i]);
        } else {
            printk("read dac efuse err!:%d\n", i);
        }
    }
    return;
}

/* @brief prepare dac runtime resources such as clock etc. */
static int phy_dac_prepare_enable(struct device *dev, aout_param_t *out_param)
{
    dac_setting_t *dac_setting = out_param->dac_setting;
    const struct phy_dac_config_data *cfg = dev->config;
    struct phy_dac_drv_data *data = dev->data;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    if ((!out_param) || (!out_param->dac_setting) || (!out_param->sample_rate)) {
        printk("Invalid parameters");
        return -EINVAL;
    }

    if ((dac_setting->channel_mode != STEREO_MODE) && (dac_setting->channel_mode != MONO_MODE)) {
        printk("Invalid channel mode %d", dac_setting->channel_mode);
        return -EINVAL;
    }

    if (!(out_param->channel_type & AUDIO_CHANNEL_DAC)) {
        printk("Invalid channel type %d", out_param->channel_type);
        return -EINVAL;
    }

    if ((out_param->outfifo_type != AOUT_FIFO_DAC0) &&
        (out_param->outfifo_type != AOUT_FIFO1_DAC0) &&
        (out_param->outfifo_type != AOUT_FIFO_DAC1)) {
        printk("Invalid FIFO type %d", out_param->outfifo_type);
        return -EINVAL;
    }

    if (out_param->reload_setting) {
        printk("DAC FIFO does not support reload mode");
        return -EINVAL;
    }

    /* Enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);
    dac_reg->vol_lch -= data->dac_l_offset;
    dac_reg->vol_rch -= data->dac_r_offset;
    dac_reg->vol_mch -= data->dac_m_offset;
    if (dac_sample_rate_set(dev, out_param->sample_rate)) {
        printk("Failed to config sample rate %d", out_param->sample_rate);
        return -ESRCH;
    }

    return 0;
}

/* @brief ADC BIAS setting for power saving */
static void dac_bias_setting(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW1 | DAC_ANACTL0_DARSEL;
    dac_reg->dacl_anactl0 &= ~DAC_ANACTL0_ZERODT;
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW1 | DAC_ANACTL0_DARSEL;
    dac_reg->dacr_anactl0 &= ~DAC_ANACTL0_ZERODT;
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW1 | DAC_ANACTL0_DARSEL;
    dac_reg->dacm_anactl0 &= ~DAC_ANACTL0_ZERODT;
    return;
}

static void dac_set_fir(struct device *dev, a_dac_fir_e dac_fir)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg;
    reg = dac_reg->digctl;
    reg &= ~DAC_DIGCTL_US_FILTER_MODE_MASK;
    reg |= DAC_DIGCTL_US_FILTER_MODE(dac_fir);
    dac_reg->digctl = reg;
    return;
}

static void dac_phase_select(struct device *dev, bool select)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    uint32_t reg;
    reg = dac_reg->digctl;
    if (select) {
        reg |= DAC_DIGCTL_PHASE_ALIGN; // L&R&M three ch
    } else {
        reg &= ~DAC_DIGCTL_PHASE_ALIGN; // L&R ch
    }
    dac_reg->digctl = reg;
    return;
}

/* @brief Wait the DAC FIFO empty */
static int dac_wait_fifo_empty(struct device *dev, a_dac_fifo_e idx, uint32_t timeout_ms)
{
    uint32_t start_time;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);

    start_time = k_cycle_get_32();

    // LOG_DBG("wait DAC FIFO empty start time:%d", start_time);

    /* disable PCMBUF irqs to avoid user continuously writing data */
    if ((DAC_FIFO_0 == idx) || ((DAC_FIFO_1 == idx))) {
        if (PCMBUFF_IE_CONFIG_ALL) {
            dac_reg->dac_all_irq &=
                ~(DAC_ALL_IRQ_PCMBEPIE | DAC_ALL_IRQ_PATH1_PCMBEPIE | DAC_ALL_IRQ_PCMBFUIE |
                  DAC_ALL_IRQ_PCMBHFIE | DAC_ALL_IRQ_PATH1_PCMBFUIE | DAC_ALL_IRQ_PATH1_PCMBHFIE);
        } else {
            dac_reg->dac_all_irq &= ~(DAC_ALL_IRQ_PCMBEPIE | DAC_ALL_IRQ_PATH1_PCMBEPIE);
        }
    }

    while (!__is_dac_fifo_empty(dev, idx)) {
        if (k_cyc_to_us_floor32(k_cycle_get_32() - start_time) >= (timeout_ms * 1000)) {
            LOG_WRN("wait dac fifo(%d) empty(0x%x) timeout", idx,
                    __get_pcmbuf_avail_length(dev, idx));
            return -ETIMEDOUT;
        }
    }

    // LOG_DBG("wait DAC FIFO empty end time:%d and total use %dus",
    //  k_cycle_get_32(), k_cycle_get_32() - start_time);

    return 0;
}
// #ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
// static void dac_poweron_antipop_process(struct device *dev);
// #endif
static int phy_dac_enable(struct device *dev, void *param)
{
    struct phy_dac_drv_data *data = dev->data;
    aout_param_t *out_param = (aout_param_t *)param;
    dac_setting_t *dac_setting = out_param->dac_setting;
    int ret, sr = DAC_SR_44k;
    uint8_t fifo_idx;

    ret = phy_dac_prepare_enable(dev, out_param);
    if (ret) {
        printk("Failed to prepare enable dac err=%d", ret);
        return ret;
    }
    if (atomic_get(&data->refcount) == 0) {
        dac_ldo_power_control(dev, true);
        // #ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
        //   dac_poweron_antipop_process(dev);
        // #endif
    }
    fifo_idx = out_param->outfifo_type;
    if ((out_param->input_to == FIFO_SEL_DMA) || (out_param->input_to == FIFO_SEL_CPU)) {
        if (fifo_idx == DAC1_FIFO_0) {
            irq_enable(IRQ_ID_DAC1);
        } else {
            irq_enable(IRQ_ID_DAC0);
        }
    }
    /* check fifo status */
    if (__is_dac_fifo_working(dev, fifo_idx)) {
        LOG_ERR("The DAC FIFO@%d now is using", out_param->outfifo_type);
        return -EACCES;
    }

    ret = __dac_fifo_enable(dev, out_param->input_to,
                            (out_param->channel_width == CHANNEL_WIDTH_16BITS) ? DMA_WIDTH_16BITS
                                                                               : DMA_WIDTH_32BITS,
                            DAC_FIFO_DRQ_LEVEL_DEFAULT, DAC_FIFO_VOL_LEVEL_DEFAULT, fifo_idx,
                            dac_setting->tts_mix_path, out_param->lrm_align_en);
    if (ret) {
        return ret;
    }
    if ((AOUT_FIFO_DAC0 == out_param->outfifo_type) ||
        (AOUT_FIFO1_DAC0 == out_param->outfifo_type)) {
        __dac_pcmbuf_config(dev, fifo_idx);
    }

    sr = dac_sample_rate_to_osr(dev, out_param->sample_rate);
    if (sr < DAC_SR_8k) {
        printk("mapping sample rate:%d to sr error", out_param->sample_rate);
        ret = -EFAULT;
        goto err;
    }

    ret = __dac_digital_enable(dev, sr, dac_setting->channel_mode, out_param->channel_type,
                               fifo_idx, out_param->trigger_en);
    if (ret) {
        printk("Failed to enable DAC digital err=%d", ret);
        goto err;
    }

    dac_bias_setting(dev);

    ret = dac_enable_features(dev, out_param->sample_rate);
    if (ret) {
        printk("DAC enable features error %d", ret);
        goto err;
    }

    data->sample_rate = out_param->sample_rate;

    /* Record the PCM BUF data callback */
    data->ch[fifo_idx].callback = out_param->callback;
    data->ch[fifo_idx].cb_data = out_param->cb_data;

    // LOG_DBG("DAC ch@%d register callback %p cb_data %p",
    //  fifo_idx, data->ch[fifo_idx].callback, data->ch[fifo_idx].cb_data);

    // /* Clear FIFO ERROR */
    // __dac_clear_fifo_error(dev, fifo_idx);

#ifdef DAC_ANALOG_DEBUG_IN_ENABLE
    __dac_analog_dbgi(dev);
#endif

#ifdef DAC_DIGITAL_DEBUG_OUT_ENABLE
    __dac_digital_dbgo(dev, DAC_DIGITAL_DEBUG_OUT_CHANNEL_SEL);
#endif

    ret = dac_volume_set(dev, dac_setting->volume.left_volume, dac_setting->volume.right_volume,
                         out_param->sample_rate, 0, fifo_idx);
    if (ret) {
        goto err;
    }

    uint32_t key = irq_lock();
    /* set channel start flag */
    if (DAC_FIFO_0 == fifo_idx) {
        data->ch_fifo0_start = 1;
    } else if (DAC_FIFO_1 == fifo_idx) {
        data->ch_fifo1_start = 1;
    }

    atomic_inc(&data->refcount);
    irq_unlock(key);
    return ret;

err:
    __dac_fifo_disable(dev, fifo_idx);
    return ret;
}

#ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
#ifdef CONFIG_AUDIO_DAC_POP_LAYOUT // direct driver
static void dac_single_end_on_antipop(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    uint32_t tmp;
    /* enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);

    /* set sample rate 48K */
    dac_sample_rate_set(dev, SAMPLE_RATE_48KHZ);

    /* ldo enable */
    dac_ldo_power_control(dev, true);
    /* enable DAC digital function */

    sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO0CLKEN | CMU_DACCLK_DACFIFO1CLKEN |
                    CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACSDMCLKEN,
                CMU_DACCLK);
    __dac_digital_enable(dev, DAC_SR_48k, STEREO_MODE, AUDIO_CHANNEL_DAC, DAC_FIFO_1, 0);

    dac_reg->com1 |= (0xf << 24);

    // ramp step #0:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT);
    tmp |= 0x0 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT; // 28
    dac_reg->com0 = tmp;

    // ramp clksel #0:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    tmp |= (0x0 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    dac_reg->com0 = tmp;

    // zerodata:
    dac_reg->dacl_anactl0 |= (1 << 3);
    dac_reg->dacr_anactl0 |= (1 << 3);
    dac_reg->dacm_anactl0 |= (1 << 3);
    k_busy_wait(100); // 100us

    // 1 使能ATPPD；使能REAMPDEN，开启RAMPOPEN，使能RAMPDINI，设置RAMPVOL为0v，初始化ramp数据源头；
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPPD; // 30
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPPD; // 30
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPPD; // 30

    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDEN;       // 20
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPOPEN;      // 21
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDINI;      // 27
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPVOL_SHIFT; // 24
    // 2等100us，关闭RAMPDINI
    k_busy_wait(100);                                  // 100us
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDINI); // 27
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW1;       // 28
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW1;       // 28
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW1;       // 28

    // 3开启PAEN， LP2EN，ATPRCEN，ATPRC2EN，ATPSW2
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_PAEN;    // 1
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_LP2EN;   // 24
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_PAEN;    // 1
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_LP2EN;   // 24
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_PAEN;    // 1
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_LP2EN;   // 24
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25

    k_busy_wait(1000);

    // 4  设置RAMPVOL为PAVCC；等待xxx ms
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    tmp |= (0x5 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp;     // 24
    k_busy_wait(1000 * 120); // 200ms
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    tmp |= (0x6 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp;     // 24
    k_busy_wait(1000 * 400); // 200ms

    // 5  开启ATPSW1，开启PAOSEN;等待1ms
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    k_busy_wait(1000);

    // 6关闭LP2EN,ATPRCEN，ATPRC2EN，ATPSW2，ATPPD，RAMPOPEN，RAMPDEN
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_LP2EN);    // 24
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);  // 25
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN); // 26
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPSW2);   // 29
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPPD);    // 30

    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_LP2EN);    // 24
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);  // 25
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN); // 26
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPSW2);   // 29
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPPD);    // 30

    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_LP2EN);    // 24
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);  // 25
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN); // 26
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPSW2);   // 29
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPPD);    // 30

    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPOPEN); // 21
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDEN);  // 20
    // 7完成
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    k_busy_wait(4000);
    return;
}

static void dac_single_end_off_antipop(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    /* enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);

    /* set sample rate 48K */
    dac_sample_rate_set(dev, SAMPLE_RATE_48KHZ);

    __dac_digital_enable(dev, DAC_SR_48k, STEREO_MODE, AUDIO_CHANNEL_DAC, DAC_FIFO_1, 0);
    /* ldo enable */
    dac_ldo_power_control(dev, true);

    sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO0CLKEN | CMU_DACCLK_DACFIFO1CLKEN |
                    CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACSDMCLKEN,
                CMU_DACCLK);
    dac_reg->com1 |= (0xf << 24);
    uint32_t tmp;
    // ramp step #0:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT);
    tmp |= 0x0 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT; // 28
    dac_reg->com0 = tmp;
    // ramp clksel #1:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    tmp |= (0x1 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    dac_reg->com0 = tmp;

    // 1使能ATPPD；使能REAMPDEN，开启RAMPOPEN，使能RAMPDINI，设置RAMPVOL为0v，初始化ramp数据源头；
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDEN;  // 20
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPOPEN; // 21
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDINI; // 27
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT); // 24
    tmp |= (0x1 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp;

    // 2等100us，关闭RAMPDINI
    k_busy_wait(100);
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDINI); // 27

    // 3关闭PAOSEN，PAEN；
    dac_reg->dacl_anactl0 &= (DAC_ANACTL0_PAOSEN); // 2
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_PAEN);  // 1
    dac_reg->dacr_anactl0 &= (DAC_ANACTL0_PAOSEN); // 2
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_PAEN);  // 1
    dac_reg->dacm_anactl0 &= (DAC_ANACTL0_PAOSEN); // 2
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_PAEN);  // 1

    // 4开启ATPRCEN ，BCDISCH；
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_BCDISCH; // 27
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_BCDISCH; // 27
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRCEN; // 25
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_BCDISCH; // 27

    // 5设置RAMPVOL为PAVCC；等待xxx ms
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT); // 24
    tmp |= (0x4 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp;
    k_busy_wait(4000 * 100); // 400ms

    // 6关闭ATPRCEN，RAMPOPEN，RAMPDEN，BCDISCH，ATPPD；
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPOPEN); // 21
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDEN);  // 20
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_BCDISCH);   // 27
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_BCDISCH);   // 27
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_BCDISCH);   // 27
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_PAOSEN);    // 2
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_PAOSEN);    // 2
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_PAOSEN);    // 2
    // 7完成
    return;
}
#else
static void dac_single_end_on_antipop(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    /* enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);

    /* set sample rate 48K */
    dac_sample_rate_set(dev, SAMPLE_RATE_48KHZ);

    /* ldo enable */
    dac_ldo_power_control(dev, true);
    /* enable DAC digital function */

    sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO0CLKEN | CMU_DACCLK_DACFIFO1CLKEN |
                    CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACSDMCLKEN,
                CMU_DACCLK);
    __dac_digital_enable(dev, DAC_SR_48k, STEREO_MODE, AUDIO_CHANNEL_DAC, DAC_FIFO_1, 0);
    // sys_write32(0x002d2d70, AUDIO_REF_LDO_CTL);
    // k_busy_wait(5000);
    // sys_write32(0x002d2d73, AUDIO_REF_LDO_CTL);
    // k_busy_wait(2000);
    // sys_write32(0x002d2d71, AUDIO_REF_LDO_CTL);
    // k_busy_wait(1000);
    // dac_reg->sdm_dither_ctl =0xb;
    dac_reg->com1 |= (0xf << 24);
    // dac_reg->dac_allen |= (0<<4)|0x3;

    uint32_t tmp;
    // ramp step #1:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT);
    tmp |= 0x1 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT; // 28
    dac_reg->com0 = tmp;

    // ramp clksel #1:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    tmp |= (0x1 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    dac_reg->com0 = tmp;
    // zerodata:
    dac_reg->dacl_anactl0 |= (1 << 3);
    dac_reg->dacr_anactl0 |= (1 << 3);
    dac_reg->dacm_anactl0 |= (1 << 3);
    k_busy_wait(100);

    // 1、  使能ATPPD；
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPPD; // 30
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPPD; // 30
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPPD; // 30

    // 使能REAMPDEN:
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDEN; // 20
    // 开启RAMPOPEN:
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPOPEN; // 21
    // 使能RAMPDINI:
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDINI; // 27

    // 设置RAMPVOL为0v:
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    tmp |= (0x1 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp; // 24

    // 2、  等100us，关闭RAMPDINI；
    k_busy_wait(100);
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDINI); // 27

    // 3、  开启PAEN，ATPSW2，LP2EN，ATPRCEN，ATPRC2EN;
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_PAEN;     // 1
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW2;   // 29
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_LP2EN;    // 24
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_PAEN;     // 1
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW2;   // 29
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_LP2EN;    // 24
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_PAEN;     // 1
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW2;   // 29
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_LP2EN;    // 24
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26

    // 4、  设置RAMPVOL为PAVCC；等待xxx ms；
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    tmp |= (0x6 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp; // 24
    k_busy_wait(60000);

    // 5、  开启PAOSEN， ATPSW1; 等待1ms
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_PAOSEN; // 2
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW1; // 28
    k_busy_wait(1200);

    // 6、  关闭LP2EN,ATPRCEN，ATPSW2，ATPRC2EN ，ATPPD，RAMPOPEN，RAMPDEN；
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPOPEN); // 21
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDEN);  // 20
    // 7、  完成；
    dac_reg->dac_allen &= ~(DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M);
    return;
}

static void dac_single_end_off_antipop(struct device *dev)
{
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    const struct phy_dac_config_data *cfg = dev->config;
    /* enable DAC clock gate */
    acts_clock_peripheral_enable(cfg->clk_id);

    /* set sample rate 48K */
    dac_sample_rate_set(dev, SAMPLE_RATE_48KHZ);

    __dac_digital_enable(dev, DAC_SR_48k, STEREO_MODE, AUDIO_CHANNEL_DAC, DAC_FIFO_1, 0);
    /* ldo enable */
    dac_ldo_power_control(dev, true);

    sys_write32(sys_read32(CMU_DACCLK) | CMU_DACCLK_DACFIFO0CLKEN | CMU_DACCLK_DACFIFO1CLKEN |
                    CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACSDMCLKEN,
                CMU_DACCLK);
    dac_reg->com1 |= (0xf << 24);
    uint32_t tmp;
    // ramp step #1:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT);
    tmp |= 0x1 << DAC_COM_ANACTL0_RAMPDSTEP_SHIFT; // 28
    dac_reg->com0 = tmp;

    // ramp clksel #1:
    tmp = dac_reg->com0;
    tmp &= ~(0x3 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    tmp |= (0x1 << DAC_COM_ANACTL0_RAMPCLKSEL_SHIFT);
    dac_reg->com0 = tmp;

    // dac_reg->dacl_anactl0|= DAC_ANACTL0_ATPPD;  //30
    // dac_reg->dacr_anactl0|= DAC_ANACTL0_ATPPD;  //30
    // dac_reg->dacm_anactl0|= DAC_ANACTL0_ATPPD;  //30

    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDEN;  // 20
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPOPEN; // 21
    dac_reg->com0 |= 1 << DAC_COM_ANACTL0_RAMPDINI; // 27
    tmp = dac_reg->com0;
    tmp &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    tmp |= (0x6 << DAC_COM_ANACTL0_RAMPVOL_SHIFT);
    dac_reg->com0 = tmp; // 24

    // 2、  等100us，关闭RAMPDINI；
    k_busy_wait(100);
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDINI); // 27

    // 3、  开启ATPRCEN，ATPRC2EN；等待1ms
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRCEN;  // 25
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPRC2EN; // 26
    k_busy_wait(10 * 100);

    // 4、  关闭ATPSW1; 等待1ms
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPSW1); // 28
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPSW1); // 28
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPSW1); // 28
    k_busy_wait(10 * 100);

    // 5、  开启ATPSW2，LP2EN；等待1ms；
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_ATPSW2; // 29
    dac_reg->dacl_anactl0 |= DAC_ANACTL0_LP2EN;  // 24
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_ATPSW2; // 29
    dac_reg->dacr_anactl0 |= DAC_ANACTL0_LP2EN;  // 24
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_ATPSW2; // 29
    dac_reg->dacm_anactl0 |= DAC_ANACTL0_LP2EN;  // 24
    k_busy_wait(10 * 100);

    // 6、  关闭PAOSEN；等待1ms
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_PAOSEN); // 2
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_PAOSEN); // 2
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_PAOSEN); // 2
    k_busy_wait(10 * 100);

    // 7、  设置RAMPVOL为0；等待xxx ms；
    dac_reg->com0 &= ~(0x7 << DAC_COM_ANACTL0_RAMPVOL_SHIFT); // 24
    k_busy_wait(600 * 100);

    // 8、  关闭LP2EN, ATPRCEN，ATPSW2，ATPRC2EN，ATPPD，RAMPOPEN，RAMPDEN；
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacr_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_LP2EN);     // 24
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRCEN);   // 25
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPSW2);    // 29
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPRC2EN);  // 26
    dac_reg->dacm_anactl0 &= ~(DAC_ANACTL0_ATPPD);     // 30
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPOPEN); // 21
    dac_reg->com0 &= ~(1 << DAC_COM_ANACTL0_RAMPDEN);  // 20

    // 9、  完成
    return;
}
#endif

/* @brief DAC antipop process when system power up */
static void dac_poweron_antipop_process(struct device *dev)
{
    u32_t start_time;
    start_time = k_cycle_get_32();

    dac_single_end_on_antipop(dev);

    printk("poweron antipop process take %dus\n",
           k_cyc_to_us_floor32(k_cycle_get_32() - start_time));
}

/* @brief DAC antipop process when system power off */
static void dac_poweroff_antipop_process(struct device *dev)
{
    u32_t start_time;
    start_time = k_cycle_get_32();

    dac_single_end_off_antipop(dev);

    printk("poweroff antipop process take %dus\n",
           k_cyc_to_us_floor32(k_cycle_get_32() - start_time));
}
#endif

static int phy_dac_disable(struct device *dev, void *param);
static int phy_dac_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    const struct phy_dac_config_data *cfg = dev->config;
    struct phy_dac_drv_data *data = dev->data;
    int ret = 0;

    switch (cmd) {
    case PHY_CMD_DUMP_REGS: {
        dac_dump_register(dev);
        break;
    }
    case AOUT_CMD_GET_SAMPLERATE: {
        *(audio_sr_sel_e *)param = dac_sample_rate_get(dev);
        break;
    }
    case AOUT_CMD_SET_SAMPLERATE: {
        /* seting same sampling fifo0 and fifo1,
        You can set different requirements for the same family
        */
        audio_sr_sel_e val = *(audio_sr_sel_e *)param;
        ret = dac_sample_rate_set(dev, val);
        if (ret) {
            printk("Failed to set DAC sample rate err=%d", ret);
            return ret;
        }
        break;
    }
    case AOUT_CMD_OPEN_PA: {
#ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
        dac_poweron_antipop_process(dev);
#endif

        break;
    }
    case AOUT_CMD_CLOSE_PA: {
#ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
        dac_poweroff_antipop_process(dev);
        ret = phy_dac_disable_pa(dev);
#endif
        break;
    }
    case AOUT_CMD_OUT_MUTE: {
        uint8_t flag = *(uint8_t *)param;
        if (flag) {
            __dac_mute_control(dev, true, DAC_FIFO_0);
            __dac_mute_control(dev, true, DAC_FIFO_1);
        } else {
            __dac_mute_control(dev, false, DAC_FIFO_0);
            __dac_mute_control(dev, false, DAC_FIFO_1);
        }
        break;
    }
    case AOUT_CMD_GET_VOLUME: {
        uint16_t level;
        volume_setting_t *volume = (volume_setting_t *)param;
        uint8_t idx = 0;
        level = __dac_volume_get(dev, LEFT_CHANNEL_SEL, idx);
        volume->left_volume = dac_volume_level_to_db(level);
        level = __dac_volume_get(dev, RIGHT_CHANNEL_SEL, idx);
        volume->right_volume = dac_volume_level_to_db(level);
        printk("Get volume [%d, %d]", volume->left_volume, volume->right_volume);
        break;
    }
    case AOUT_CMD_SET_VOLUME: {
        volume_setting_t *volume = (volume_setting_t *)param;
        ret = dac_volume_set(dev, volume->left_volume, volume->right_volume, data->sample_rate, 1,
                             DAC_FIFO_0);
        if (ret) {
            printk("FIFO0 Volume set[%d, %d] error:%d", volume->left_volume, volume->right_volume,
                   ret);
            return ret;
        }
        break;
    }
    case AOUT_CMD_SET_FIFO1_VOLUME: {
        volume_setting_t *volume = (volume_setting_t *)param;
        ret = dac_volume_set(dev, volume->left_volume, volume->right_volume, data->sample_rate, 1,
                             DAC_FIFO_1);
        if (ret) {
            printk("FIFO1 Volume set[%d, %d] error:%d", volume->left_volume, volume->right_volume,
                   ret);
            return ret;
        }
        break;
    }
    case AOUT_CMD_GET_CHANNEL_STATUS: {
        uint8_t idx = *(uint8_t *)param;
        if (DAC_FIFO_INVALID_INDEX(idx)) {
            printk("invalid fifo index %d", idx);
            return -EINVAL;
        }
        // if (__check_dac_fifo_error(dev, idx))
        //     *(uint8_t *)param |= AUDIO_CHANNEL_STATUS_ERROR;

        if (!__is_dac_fifo_empty(dev, idx)) {
            *(uint8_t *)param |= AUDIO_CHANNEL_STATUS_BUSY;
        }

        *(uint8_t *)param = 0;
        break;
    }
    case AOUT_CMD_GET_FIFO_LEN: {
        *(uint32_t *)param = DAC_PCMBUF_MAX_CNT;
        break;
    }
    case AOUT_CMD_GET_FIFO_AVAILABLE_LEN: {
        *(uint32_t *)param = __get_pcmbuf_avail_length(dev, DAC_FIFO_0);
        break;
    }
    case AOUT_CMD_GET_FIFO1_AVAILABLE_LEN: {
        *(uint32_t *)param = __get_pcmbuf_avail_length(dev, DAC_FIFO_1);
        break;
    }
    case AOUT_CMD_GET_APS: {
        audio_aps_mode_e mode = *(audio_aps_mode_e *)param;
        ret = dac_get_pll_aps(dev, mode);
        if (ret < 0) {
            printk("Failed to get audio pll APS err=%d", ret);
            return ret;
        }
        *(audio_aps_level_e *)param = (audio_aps_level_e)ret;
        ret = 0;
        break;
    }
    case AOUT_CMD_SET_APS: {
        aps_seting_param aps_param = *(aps_seting_param *)param;
        audio_aps_mode_e mode = aps_param.aps_mode;
        audio_aps_level_e level = aps_param.aps_level;
        ret = dac_set_pll_aps(dev, mode, level);
        if (ret) {
            printk("Failed to set audio pll APS err=%d", ret);
            return ret;
        }
        // LOG_DBG("set new aps level %d", level);
        break;
    }
    case PHY_CMD_FIFO_GET: {
        struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
        aout_param_t *out_param = (aout_param_t *)param;
        uint8_t fifo_type = out_param->outfifo_type;
        a_tts_mix_path tts_mix_path = MIX_TO_L;
        int sr = 0;
        if (!out_param) {
            return -EINVAL;
        }

        if ((fifo_type != AOUT_FIFO_DAC0) && (fifo_type != AOUT_FIFO_DAC1) &&
            (fifo_type != AOUT_FIFO1_DAC0)) {
            printk("Invalid FIFO type %d", fifo_type);
            return -EINVAL;
        }

        if (__is_dac_fifo_working(dev, fifo_type)) {
            printk("DAC FIFO(%d) now is using", out_param->outfifo_type);
            return -EBUSY;
        }

        /* reset dac module */
        if (fifo_type == AOUT_FIFO_DAC0) {
            acts_reset_peripheral(cfg->rst_id);
        }

        /* enable dac clock */
        acts_clock_peripheral_enable(cfg->clk_id);
        if ((out_param->input_to == FIFO_SEL_DMA) || (out_param->input_to == FIFO_SEL_CPU)) {
            if (fifo_type == DAC1_FIFO_0) {
                irq_enable(IRQ_ID_DAC1);
            } else {
                irq_enable(IRQ_ID_DAC0);
            }
        }
        __dac_fifo_enable(dev, out_param->input_to,
                          (out_param->channel_width == CHANNEL_WIDTH_16BITS) ? DMA_WIDTH_16BITS
                                                                             : DMA_WIDTH_32BITS,
                          DAC_FIFO_DRQ_LEVEL_DEFAULT, DAC_FIFO_VOL_LEVEL_DEFAULT, fifo_type,
                          tts_mix_path, 0);
        sr = dac_sample_rate_to_osr(dev, out_param->sample_rate);
        dac_reg->digctl &= ~DAC_DIGCTL_SR_MASK;
        dac_reg->digctl |= DAC_DIGCTL_MULT_DEVICE(1) | DAC_DIGCTL_SR(sr) | DAC_DIGCTL_ENDITH;
        dac_reg->dac_allen |= DAC_ALLEN_DDEN_L | DAC_ALLEN_DDEN_R | DAC_ALLEN_DDEN_M;
        if ((AOUT_FIFO_DAC0 == out_param->outfifo_type) ||
            (AOUT_FIFO1_DAC0 == out_param->outfifo_type)) {
            __dac_pcmbuf_config(dev, out_param->outfifo_type);
            data->ch[fifo_type].fifo_cnt = 0;
            data->ch[fifo_type].fifo_cnt_timestamp = 0;
            /* Record the PCM BUF data callback */
            data->ch[fifo_type].callback = out_param->callback;
            data->ch[fifo_type].cb_data = out_param->cb_data;
            // LOG_DBG("Enable PCMBUF callback:%p", data->ch[fifo_type].callback);

            if (AOUT_FIFO_DAC0 == out_param->outfifo_type) {
                data->ch_fifo0_start = 1;
            } else {
                data->ch_fifo1_start = 1;
            }
        }

        dac_setting_t *dac_setting = out_param->dac_setting;
        if (dac_setting) {
            if (dac_setting->channel_mode == MONO_MODE) {
                __dac_digital_enable_mono(dev);
            }

            ret = dac_volume_set(dev, dac_setting->volume.left_volume,
                                 dac_setting->volume.right_volume, out_param->sample_rate, 1,
                                 out_param->outfifo_type);
        }

        break;
    }
    case PHY_CMD_FIFO_PUT: {
        struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
        uint8_t idx = *(uint8_t *)param;
        if (idx == AOUT_FIFO_DAC1_ONLY_SPDIF) {
            idx = AOUT_FIFO_DAC1;
        }
        if (__is_dac_fifo_working(dev, idx)) {
            dac_wait_fifo_empty(dev, (a_dac_fifo_e)idx, DAC_WAIT_FIFO_EMPTY_TIMEOUT_MS);
            __dac_fifo_disable(dev, idx);
            __dac_digital_disable_fifo(dev, idx);
            dac_reg->digctl &= ~DAC_DIGCTL_MULT_DEVICE_MASK;
            if (AOUT_FIFO_DAC0 == idx) {
                data->ch_fifo0_start = 0;
            } else {
                data->ch_fifo1_start = 0;
            }
        }
        break;
    }
    case PHY_CMD_DAC_FIFO_GET_SAMPLE_CNT: {
        uint32_t val;
        uint32_t idx = *(uint32_t *)param;

        if (DAC_FIFO_INVALID_INDEX(idx)) {
            printk("invalid fifo index %d", idx);
            return -EINVAL;
        }

        val = __dac_read_fifo_counter(dev, idx);

        if (AOUT_FIFO_DAC0 == idx) {
            *(uint32_t *)param = val + data->ch[0].fifo_cnt;
        } else {
            *(uint32_t *)param = val + data->ch[1].fifo_cnt;
        }

        // LOG_DBG("DAC FIFO counter: %d", *(uint32_t *)param);
        break;
    }
    case PHY_CMD_DAC_FIFO_RESET_SAMPLE_CNT: {
        uint8_t idx = *(uint8_t *)param;

        if (DAC_FIFO_INVALID_INDEX(idx)) {
            printk("invalid fifo index %d", idx);
            return -EINVAL;
        }

        uint32_t key = irq_lock();

        __dac_fifo_counter_reset(dev, idx);

        if (AOUT_FIFO_DAC0 == idx) {
            data->ch[0].fifo_cnt = 0;
            data->ch[0].fifo_cnt_timestamp = 0;
        } else {
            data->ch[1].fifo_cnt = 0;
            data->ch[1].fifo_cnt_timestamp = 0;
        }

        irq_unlock(key);

        break;
    }
    case PHY_CMD_DAC_FIFO_ENABLE_SAMPLE_CNT: {
        uint8_t idx = *(uint8_t *)param;

        if (DAC_FIFO_INVALID_INDEX(idx)) {
            printk("invalid fifo index %d", idx);
            return -EINVAL;
        }

        uint32_t key = irq_lock();
        __dac_fifo_counter_enable(dev, idx);
        irq_unlock(key);

        break;
    }
    case PHY_CMD_DAC_FIFO_DISABLE_SAMPLE_CNT: {
        uint8_t idx = *(uint8_t *)param;

        if (DAC_FIFO_INVALID_INDEX(idx)) {
            printk("invalid fifo index %d", idx);
            return -EINVAL;
        }

        uint32_t key = irq_lock();

        __dac_fifo_counter_disable(dev, idx);

        if (AOUT_FIFO_DAC0 == idx) {
            data->ch[0].fifo_cnt = 0;
            data->ch[0].fifo_cnt_timestamp = 0;
        } else {
            data->ch[1].fifo_cnt = 0;
            data->ch[1].fifo_cnt_timestamp = 0;
        }
        irq_unlock(key);

        break;
    }
    case PHY_CMD_FIFO_DRQ_LEVEL_GET: {
        uint32_t fifo_cmd = *(uint32_t *)param;
        uint8_t fifo_idx = PHY_GET_FIFO_CMD_INDEX(fifo_cmd);

        ret = __dac_fifo_drq_level_get(dev, fifo_idx);
        if (ret < 0) {
            printk("Get FIFO(%d) drq level error", fifo_idx);
            return ret;
        }

        *(uint32_t *)param = PHY_FIFO_CMD(fifo_idx, ret);
        ret = 0;

        break;
    }
    case PHY_CMD_FIFO_DRQ_LEVEL_SET: {
        uint32_t fifo_cmd = *(uint32_t *)param;
        uint8_t fifo_idx = PHY_GET_FIFO_CMD_INDEX(fifo_cmd);
        uint8_t level = PHY_GET_FIFO_CMD_VAL(fifo_cmd);

        ret = __dac_fifo_drq_level_set(dev, fifo_idx, level);

        break;
    }
    case PHY_CMD_DAC_WAIT_EMPTY: {
        uint8_t fifo_idx = *(uint8_t *)param;
        __wait_dac_fifo_empty(dev, fifo_idx);
        break;
    }
    // case PHY_CMD_CLAIM_WITH_128FS:
    // {
    //     acts_clock_peripheral_enable(cfg->clk_id);
    //     __dac_digital_claim_128fs(dev, true);
    //     break;
    // }
    // case PHY_CMD_CLAIM_WITHOUT_128FS:
    // {
    //     __dac_digital_claim_128fs(dev, false);
    //     break;
    // }
    case PHY_CMD_GET_AOUT_DMA_INFO: {
        ret = dac_get_dma_info(dev, (struct audio_out_dma_info *)param);
        break;
    }
    case AOUT_CMD_SET_DAC_THRESHOLD: {
        dac_threshold_setting_t *thres = (dac_threshold_setting_t *)param;
        ret = __dac_pcmbuf_threshold_update(dev, thres, DAC_FIFO_0);
        break;
    }
    case AOUT_CMD_SET_DAC_PCM1_THRESHOLD: {
        dac_threshold_setting_t *thres = (dac_threshold_setting_t *)param;
        ret = __dac_pcmbuf_threshold_update(dev, thres, DAC_FIFO_1);
        break;
    }
    case PHY_CMD_DAC_FIFO_GET_SDM_CNT: {
        uint32_t val;
        val = __dac_read_sdm_counter(dev);
        *(uint32_t *)param = val + data->ch[0].sdm_cnt;

        LOG_DBG("DAC SDM counter: %d", *(uint32_t *)param);
        break;
    }
    case PHY_CMD_DAC_FIFO_RESET_SDM_CNT: {

        uint32_t key = irq_lock();
        __dac_sdm_counter_reset(dev);
        data->ch[0].sdm_cnt = 0;
        data->ch[0].sdm_cnt_timestamp = 0;
        data->ch[1].sdm_cnt = 0;
        data->ch[1].sdm_cnt_timestamp = 0;
        irq_unlock(key);

        break;
    }
    case PHY_CMD_DAC_FIFO_ENABLE_SDM_CNT: {
        uint32_t key = irq_lock();
        __dac_sdm_counter_enable(dev);
        irq_unlock(key);
        break;
    }
    case PHY_CMD_DAC_FIFO_DISABLE_SDM_CNT: {

        uint32_t key = irq_lock();
        __dac_sdm_counter_disable(dev);

        data->ch[0].sdm_cnt = 0;
        data->ch[0].sdm_cnt_timestamp = 0;
        data->ch[1].sdm_cnt = 0;
        data->ch[1].sdm_cnt_timestamp = 0;
        irq_unlock(key);
        break;
    }
    case AOUT_CMD_GET_DAC_SDM_STABLE_SAMPLE_CNT: {
        *(uint32_t *)param = __dac_read_sdm_stable_counter(dev, DAC_FIFO_0);
        break;
    }
    case AOUT_CMD_GET_DAC_SDM1_STABLE_SAMPLE_CNT: {
        *(uint32_t *)param = __dac_read_sdm_stable_counter(dev, DAC_FIFO_1);
        break;
    }
    case AOUT_CMD_SET_DAC_TRIGGER_SRC: {
        uint8_t src = *(uint8_t *)param;
        ret = __dac_external_trigger_enable(dev, src);
        break;
    }
    case AOUT_CMD_SELECT_DAC_ENABLE_CHANNEL: {
        uint8_t lr_sel = *(uint8_t *)param;
        /* Select both left and right channels to enable */
        if (lr_sel == (LEFT_CHANNEL_SEL | RIGHT_CHANNEL_SEL)) {
            if (data->lr_sel != lr_sel) {
                printk("DAC DTS lr sel:%d conflict", data->lr_sel);
                ret = -EPERM;
            }
        } else if (lr_sel == LEFT_CHANNEL_SEL) { /* Only select left channel to enable */
            if (data->lr_sel & RIGHT_CHANNEL_SEL) {
                ret = __dac_analog_disable(dev, RIGHT_CHANNEL_SEL);
            }
        } else if (lr_sel == RIGHT_CHANNEL_SEL) { /* Only select right channel to enable */
            if (data->lr_sel & LEFT_CHANNEL_SEL) {
                ret = __dac_analog_disable(dev, LEFT_CHANNEL_SEL);
            }
        } else {
            printk("invalid lr sel:%d", lr_sel);
            ret = -EINVAL;
        }

        break;
    }
    case AOUT_CMD_DAC_FORCE_START: {
        dac_ext_trigger_ctl_t *trigger_ctl = (dac_ext_trigger_ctl_t *)param;
        __dac_digital_force_start(dev, trigger_ctl);
        break;
    }
    case AOUT_CMD_EXTERNAL_PA_CONTROL: {
        ret = -ENOTSUP;
        break;
    }
    case AOUT_CMD_SET_FIFO_SRC: {
        dac_fifosrc_setting_t *fifosrc = (dac_fifosrc_setting_t *)param;
        ret = __dac_fifo_update_src(dev, fifosrc);
        break;
    }
    case AOUT_CMD_DAC_TRIGGER_CONTROL: {
        dac_ext_trigger_ctl_t *trigger_ctl = (dac_ext_trigger_ctl_t *)param;
        ret = __dac_external_trigger_control(dev, trigger_ctl);
        break;
    }
    case AOUT_CMD_ANC_CONTROL: {
        dac_anc_ctl_t *anc_ctl = (dac_anc_ctl_t *)param;

        if (!anc_ctl) {
            printk("invalid anc ctl");
            return -EINVAL;
        }

        if (anc_ctl->is_open_anc) {

            if (data->is_anc_enable) {
                printk("DAC ANC already enabled");
                return -EACCES;
            }

            data->is_anc_enable = 1;

            /* check if DAC session has been opened normally */
            uint32_t key = irq_lock();
            if (!__dac_is_digital_working(dev)) {
                irq_unlock(key);
                aout_param_t aout_setting = {0};
                dac_setting_t dac_setting = {0};

                aout_setting.sample_rate = SAMPLE_RATE_48KHZ;
                aout_setting.channel_type = AUDIO_CHANNEL_DAC;
                aout_setting.channel_width = CHANNEL_WIDTH_16BITS;
                aout_setting.outfifo_type = AOUT_FIFO_DAC0;
                dac_setting.channel_mode = STEREO_MODE;
                aout_setting.dac_setting = &dac_setting;
                ret = phy_dac_enable(dev, &aout_setting);
            } else {
                atomic_inc(&data->refcount);
                irq_unlock(key);
            }
            printk("Enable ANC<=>DAC");
        } else {

            if (!data->is_anc_enable) {
                printk("DAC does not enable yet");
                return -EACCES;
            }

            data->is_anc_enable = 0;
            uint8_t fifo_idx = AOUT_FIFO_DAC0;
            ret = phy_dac_disable(dev, &fifo_idx);
            printk("Disable ANC<=>DAC");
        }
        break;
    }
    case AOUT_CMD_SET_DAC_US_FILTER_MODE: {
        a_dac_fir_e dac_fir = (a_dac_fir_e)(*(uint8_t *)param);
        dac_set_fir(dev, dac_fir);
        break;
    }
    case AOUT_CMD_GET_APLL_TYPE: {
        *(uint32_t *)param = data->audio_pll_index;
        break;
    }
    case AOUT_CMD_CTL_EX_PA_TYPE: {
        bool status = *(bool *)param;
        if (cfg->amp_enable_cfg.port != NULL) {
            gpio_pin_set_dt(&cfg->amp_enable_cfg, status);
        } else {
            LOG_WRN("dts Unsupport EX_PA_pin %d", status);
        }
        break;
    }
    case AOUT_CMD_CTL_EX_EAR_TYPE: {
        bool status = *(bool *)param;
        if (cfg->ear_enable_cfg.port != NULL) {
            gpio_pin_set_dt(&cfg->ear_enable_cfg, status);
        } else {
            LOG_WRN("dts Unsupport EX_EAR_pin %d", status);
        }
        break;
    }
    case AOUT_CMD_CTL_DAC_PHASE_ALIG: {
        bool select = *(bool *)param;
        dac_phase_select(dev, select);
        break;
    }
    default:
        printk("Unsupport command %d", cmd);
        ret = -ENOTSUP;
    }

    return ret;
}

static int phy_dac_disable(struct device *dev, void *param)
{
#if DAC_POWER_PREFERRED
    const struct phy_dac_config_data *cfg = dev->config;
#endif
    struct phy_dac_drv_data *data = dev->data;
    uint8_t fifo_idx = *(uint8_t *)param;

    if ((fifo_idx != AOUT_FIFO_DAC0) && (fifo_idx != AOUT_FIFO1_DAC0) &&
        (fifo_idx != AOUT_FIFO_DAC1)) {
        printk("Invalid FIFO index %d", fifo_idx);
        return -EINVAL;
    }

    uint32_t key = irq_lock();
    /* Timeout to wait DAC FIFO empty */
    if (__dac_is_digital_working(dev)) {
        dac_wait_fifo_empty(dev, fifo_idx, DAC_WAIT_FIFO_EMPTY_TIMEOUT_MS);
    }

    if (AOUT_FIFO_DAC0 == fifo_idx) {
        data->ch_fifo0_start = 0;
        memset(&data->ch[0], 0, sizeof(struct phy_dac_channel));
    } else {
        data->ch_fifo1_start = 0;
        memset(&data->ch[1], 0, sizeof(struct phy_dac_channel));
    }
    __dac_digital_disable_fifo(dev, fifo_idx);
    __dac_fifo_disable(dev, fifo_idx);
    __dac_fifo_counter_disable(dev, fifo_idx);
    atomic_dec(&data->refcount);
    if (atomic_get(&data->refcount) != 0) {
        printk("DAC disable refcount:%ld\n", data->refcount);
        irq_unlock(key);
        return 0;
    }
    __dac_mute_control(dev, true, fifo_idx);
    __dac_digital_disable(dev, fifo_idx);
    irq_unlock(key);
    irq_disable(IRQ_ID_DAC0);
    irq_disable(IRQ_ID_DAC1);
    /* check if all dac fifos are free */
    if (__is_dac_fifo_all_free(dev, true)) {
        data->sample_rate = 0;
        __dac_external_trigger_disable(dev);
        __dac_sdm_counter_disable(dev);

#if DAC_POWER_PREFERRED
        struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
        // #ifdef CONFIG_AUDIO_ANTIPOP_PROCESS
        //   dac_poweroff_antipop_process(dev);
        // #endif
        dac_reg->dacl_anactl0 = 0;
        dac_reg->dacl_anactl1 = 0;
        dac_reg->dacr_anactl0 = 0;
        dac_reg->dacr_anactl1 = 0;
        dac_reg->dacm_anactl0 = 0;
        dac_reg->dacm_anactl1 = 0;
        dac_ldo_power_control(dev, false);
        acts_clock_peripheral_disable(cfg->clk_id);

        audio_pll_unset(data->audio_pll_index);
#endif
    }

    return 0;
}

const struct phy_audio_driver_api phy_dac_drv_api = {
    .audio_enable = phy_dac_enable, .audio_disable = phy_dac_disable, .audio_ioctl = phy_dac_ioctl};

/* dump dac device tree infomation */
static void __dac_dt_dump_info(const struct phy_dac_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    printk("**     DAC BASIC INFO     **\n");
    printk("     BASE: %08x\n", cfg->reg_base);
    printk("   CLK-ID: %08x\n", cfg->clk_id);
    printk("   RST-ID: %08x\n", cfg->rst_id);
    printk("  DMA0-NAME: %s\n", cfg->dma_fifo0.dma_dev_name);
    printk("  DMA0-ID: %08x\n", cfg->dma_fifo0.dma_id);
    printk("  DMA0-CH: %08x\n", cfg->dma_fifo0.dma_chan);
    printk("  DMA1-NAME: %s\n", cfg->dma_fifo1.dma_dev_name);
    printk("  DMA1-ID: %08x\n", cfg->dma_fifo1.dma_id);
    printk("  DMA1-CH: %08x\n", cfg->dma_fifo1.dma_chan);

    printk("**   DAC FEATURES   **\n");
    printk("    LAYOUT: %d\n", PHY_DEV_FEATURE(layout));
    printk("    LR-MIX: %d\n", PHY_DEV_FEATURE(dac_lr_mix));
    printk("       SDM: %d\n", PHY_DEV_FEATURE(noise_detect_mute));
    printk("  AUTOMUTE: %d\n", PHY_DEV_FEATURE(automute));
    printk("  LOOPBACK: %d\n", PHY_DEV_FEATURE(loopback));
    printk(" LEFT-MUTE: %d\n", PHY_DEV_FEATURE(left_mute));
    printk("RIGHT-MUTE: %d\n", PHY_DEV_FEATURE(right_mute));
    printk("    AM-IRQ: %d\n", PHY_DEV_FEATURE(am_irq));
#endif
}

/** @brief DAC digital IRQ routine
 * DAC digital IRQ source as below:
 *  - PCMBUF full IRQ/PD
 *  - PCMBUF half full IRQ/PD
 *  - PCMBUF half empty IRQ/PD
 *  - PCMBUF empty IRQ/PD
 *  - DACFIFO0 half empty IRQ/PD
 *  - DACFIFO1 half empty IRQ/PD
 */
static void phy_dac_fifo_isr(const void *arg)
{
    struct device *dev = (struct device *)arg;
    struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
    struct phy_dac_drv_data *data = dev->data;
    uint32_t stat, pending = 0;
    uint32_t pending1 = 0;
    // audio_debug_trace_start();

    stat = dac_reg->dac_all_pd & dac_reg->dac_all_irq;

    // LOG_DBG("pcmbuf ctl:0x%x stat:0x%x", dac_reg->pcm_buf_ctl, stat);

    /* PCMBUF FULL IRQ pending */
    if (stat & DAC_ALL_PD_PCMBFIP) {
        pending |= AOUT_DAC_PCM_AF;
    }

    /* PCMBUF HARF FULL IRQ pending */
    if (stat & DAC_ALL_PD_PCMBHFIP) {
        pending |= AOUT_DAC_PCM_HF;
    }

    /* PCMBUF empty IRQ pending */
    if (stat & DAC_ALL_PD_PCMBEIP) {
        pending |= AOUT_DMA_IRQ_TC;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PCMBEPIE;
    }

    /* PCMBUF half empty IRQ pending */
    if (stat & DAC_ALL_PD_PCMBHEIP) {
        pending |= AOUT_DMA_IRQ_HF;
        /* Wait until there is half empty irq happen and then start to detect empty irq */
        if (!(dac_reg->dac_all_irq & DAC_ALL_IRQ_PCMBEPIE)) {
            dac_reg->dac_all_pd |= DAC_ALL_PD_PCMBEIP;
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_PCMBEPIE;
        }
    }

    /* PCMBUF1 FULL IRQ pending */
    if (stat & DAC_ALL_PD_PATH1_PCMBFIP) {
        pending1 |= AOUT_DAC_PCM_AF;
    }

    /* PCMBUF1 HARF FULL IRQ pending */
    if (stat & DAC_ALL_PD_PATH1_PCMBHFIP) {
        pending1 |= AOUT_DAC_PCM_HF;
    }

    /* PCMBUF1 empty IRQ pending */
    if (stat & DAC_ALL_PD_PATH1_PCMBEIP) {
        pending1 |= AOUT_DMA_IRQ_TC;
        dac_reg->dac_all_irq &= ~DAC_ALL_IRQ_PATH1_PCMBEPIE;
    }

    /* PCMBUF1 half empty IRQ pending */
    if (stat & DAC_ALL_PD_PATH1_PCMBHEIP) {
        pending1 |= AOUT_DMA_IRQ_HF;
        /* Wait until there is half empty irq happen and then start to detect empty irq */
        if (!(dac_reg->dac_all_irq & DAC_ALL_IRQ_PATH1_PCMBEPIE)) {
            dac_reg->dac_all_pd |= DAC_ALL_PD_PATH1_PCMBEIP;
            dac_reg->dac_all_irq |= DAC_ALL_IRQ_PATH1_PCMBEPIE;
        }
    }
    // clean PCMBUF PD
    if (stat & (DAC_ALL_IRQ_PCM_BUF_CTL_MASK | DAC_ALL_IRQ_PCM_BUF1_CTL_MASK)) {
        dac_reg->dac_all_pd = stat;
    }

    if (pending) {
        if ((dac_reg->digctl & DAC_DIGCTL_DAF0M2DAEN) && data->ch[0].callback &&
            data->ch_fifo0_start) {
            data->ch[0].callback(data->ch[0].cb_data, pending);
        }
    }

    if (pending1) {
        if ((dac_reg->digctl & DAC_DIGCTL_DAF1M2DAEN) && data->ch[1].callback &&
            data->ch_fifo1_start) {
            data->ch[1].callback(data->ch[1].cb_data, pending1);
        }
    }

    // audio_debug_trace_end();
}

/** @brief DAC FIFO IRQ routine
 * DAC FIFO IRQ source as below:
 *  - VOLL set IRQ/PD
 *  - VOLR IRQ/PD
 *  - FIFO1 CNT OF IRQ/PD
 *  - PCMBUF CNT OF IRQ/PD
 *  - SDM_SAMPLES CNT OF IRQ/PD
 *  - AUTO_MUTE_CTL[0].AMEN IRQ/PD
 *  - DAC_DIGCTL[30].SMC IRQ/PD
 */
// static void phy_dac_digital_isr(const void *arg)
// {
//     struct device *dev = (struct device *)arg;
//     struct acts_audio_dac *dac_reg = get_dac_reg_base(dev);
//     struct phy_dac_drv_data *data = dev->data;
//     uint32_t timestamp;

//     //LOG_DBG("pcmbuf_cnt:0x%x pcm_buf1_cnt 0x%x sdm_cnt 0x%x, sdm1_cnt 0x%x\n",
//             // dac_reg->pcm_buf_cnt, dac_reg->pcm_buf1_cnt,
//             // dac_reg->sdm_samples_cnt,dac_reg->sdm1_samples_cnt);

//     /* DAC auto mute detect pending */
//     if (dac_reg->dac_all_pd & (DAC_ALL_PD_AML_IN_PD | DAC_ALL_PD_AMR_IN_PD)) {
//         uint32_t reg_digctl = dac_reg->digctl;
//         uint32_t reg_anactl0 = dac_reg->dacl_anactl0;
//         int need_mannul = 1;
//         uint32_t anactl_pa_mask = (DAC_ANACTL0_PALEN | DAC_ANACTL0_PALOSEN |
//                                 DAC_ANACTL0_PAREN | DAC_ANACTL0_PAROSEN |
//                                 DAC_ANACTL0_ZERODTL | DAC_ANACTL0_ZERODTR);
//         uint32_t anactl_pa_selected = DAC_ANACTL0_ZERODTR | DAC_ANACTL0_ZERODTL;
//         if (dac_reg->auto_mute_lctl & AUTO_MUTE_L_CTL_AUMUTE_PA_CTL) {
//             if ((reg_anactl0 & anactl_pa_mask) != anactl_pa_selected) {
//                 int try_count = 1;
//                 do {
//                     k_busy_wait(10);
//                     reg_anactl0 = dac_reg->dacl_anactl0;
//                     #ifdef AUTOMUTE_DEBUG
//                     reg_anactl0 |= try_count<<24;
//                     #endif
//                     if ((reg_anactl0 & anactl_pa_mask) == anactl_pa_selected) {
//                         need_mannul = 0;
//                         break;
//                     }
//                 } while (try_count++ < 10);
//             } else {
//                 need_mannul = 0;
//             }
//         }
//         if (need_mannul) {
//             anactl_pa_selected = 0;
//             if (reg_digctl & DAC_DIGCTL_DDEN_L) {
//                 anactl_pa_selected |= (DAC_ANACTL0_PALEN | DAC_ANACTL0_PALOSEN);
//                 dac_reg->dacl_anactl0 |= DAC_ANACTL0_ZERODTL;
//             }
//             if (reg_digctl & DAC_DIGCTL_DDEN_R) {
//                 anactl_pa_selected |= (DAC_ANACTL0_PAREN | DAC_ANACTL0_PAROSEN);
//                 dac_reg->dacl_anactl0 |= DAC_ANACTL0_ZERODTR;
//             }
//             k_busy_wait(10);
//             dac_reg->dacl_anactl0 &= ~anactl_pa_selected;
//             reg_anactl0 = dac_reg->dacl_anactl0;
//             #ifdef AUTOMUTE_DEBUG
//             reg_anactl0 |= (1<<31);
//             #endif
//         }
//         // dac_reg->dac_all_pd = ((dac_reg->dac_all_pd & ~(DAC_ALL_PD_AML_OUT_PD |
//         DAC_ALL_PD_AMR_OUT_PD)) |
//         //                          (DAC_ALL_PD_AML_IN_PD | DAC_ALL_PD_AMR_IN_PD));
//         dac_reg->dac_all_pd = (DAC_ALL_PD_AML_IN_PD | DAC_ALL_PD_AMR_IN_PD);
//         printk("automute in:%x,need_mannul:%d\n", reg_anactl0, need_mannul);
//     } else if (dac_reg->dac_all_pd & (DAC_ALL_PD_AML_OUT_PD | DAC_ALL_PD_AMR_OUT_PD)) {
//         uint32_t reg_digctl = dac_reg->digctl;
//         uint32_t reg_anactl0 = dac_reg->dacl_anactl0;
//         int need_mannul = 1;
//         uint32_t anactl_pa_mask = (DAC_ANACTL0_PALEN | DAC_ANACTL0_PALOSEN |
//                                     DAC_ANACTL0_PAREN | DAC_ANACTL0_PAROSEN |
//                                     DAC_ANACTL0_ZERODTL | DAC_ANACTL0_ZERODTR);
//         uint32_t anactl_pa_selected = 0;
//         if (reg_digctl & DAC_DIGCTL_DDEN_L) {
//             anactl_pa_selected |= (DAC_ANACTL0_PALEN | DAC_ANACTL0_PALOSEN);
//         }
//         if (reg_digctl & DAC_DIGCTL_DDEN_R) {
//             anactl_pa_selected |= (DAC_ANACTL0_PAREN | DAC_ANACTL0_PAROSEN);
//         }
//         if (dac_reg->auto_mute_lctl & AUTO_MUTE_L_CTL_AUMUTE_PA_CTL) {
//             if ((reg_anactl0 & anactl_pa_mask) != anactl_pa_selected) {
//                 int try_count = 1;
//                 do {
//                     k_busy_wait(10);
//                     reg_anactl0 = dac_reg->dacl_anactl0;
//                     #ifdef AUTOMUTE_DEBUG
//                     reg_anactl0 |= try_count<<24;
//                     #endif
//                     if ((reg_anactl0 & anactl_pa_mask) == anactl_pa_selected) {
//                         need_mannul = 0;
//                         break;
//                     }
//                 } while (try_count++ < 10);
//             } else {
//                 need_mannul = 0;
//             }
//         }
//         if (need_mannul) {
//             anactl_pa_selected = 0;
//             if (reg_digctl & DAC_DIGCTL_DDEN_L) {
//                 anactl_pa_selected |= (DAC_ANACTL0_PALEN | DAC_ANACTL0_PALOSEN);
//             }
//             if (reg_digctl & DAC_DIGCTL_DDEN_R) {
//                 anactl_pa_selected |= (DAC_ANACTL0_PAREN | DAC_ANACTL0_PAROSEN);
//             }
//             dac_reg->dacl_anactl0 |= anactl_pa_selected;
//             k_busy_wait(10);
//             dac_reg->dacl_anactl0 &= ~(DAC_ANACTL0_ZERODTL | DAC_ANACTL0_ZERODTR);
//             reg_anactl0 = dac_reg->dacl_anactl0;
//             #ifdef AUTOMUTE_DEBUG
//             reg_anactl0 |= (1<<31);
//             #endif
//         }
//         // dac_reg->dac_all_pd = ((dac_reg->dac_all_pd & ~(DAC_ALL_PD_AML_IN_PD  |
//         DAC_ALL_PD_AMR_IN_PD)) |
//         //                          (DAC_ALL_PD_AML_OUT_PD | DAC_ALL_PD_AMR_OUT_PD));
//         dac_reg->dac_all_pd = (DAC_ALL_PD_AML_OUT_PD | DAC_ALL_PD_AMR_OUT_PD);
//         printk("automute out:%x, need_mannul:%d\n", reg_anactl0, need_mannul);
//     }
//     // /* DAC playback soft-mute done pending */
//     // if (dac_reg->digctl & DAC_DIGCTL_SMC_DONE_PD)
//     //     dac_reg->digctl |= DAC_DIGCTL_SMC_DONE_PD;

//     /* PCMBUF sample counter overflow irq pending */
//     if (dac_reg->dac_all_pd & DAC_ALL_PD_PCM_CNT_PD) {
//         data->ch[0].fifo_cnt += (AOUT_FIFO_CNT_MAX + 1);

//         dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT_PD;

//         if (data->ch[0].fifo_cnt_timestamp) {
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - data->ch[0].fifo_cnt_timestamp)
//                 < DAC_FIFO_CNT_MAX_SAME_SAMPLES_TIME_US) {
//                 __dac_fifo_counter_reset(dev, DAC_FIFO_0);
//                 data->ch[0].fifo_cnt_timestamp = 0;
//             }
//         }
//         data->ch[0].fifo_cnt_timestamp = k_cycle_get_32();

//         timestamp = k_cycle_get_32();
//         while (dac_reg->dac_all_pd & DAC_ALL_PD_PCM_CNT_PD) {
//             dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT_PD;
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - timestamp)
//                 > DAC_FIFO_CNT_CLEAR_PENDING_TIME_US) {
//                 printk("failed to clear DAC FIFO0 PD:0x%x", dac_reg->pcm_buf_cnt);
//                 __dac_fifo_counter_reset(dev, DAC_FIFO_0);
//             }
//         }
//     }

//     /* FIFO1 sample counter overflow irq pending */
//     if (dac_reg->dac_all_pd & DAC_ALL_PD_PCM_CNT1_PD) {
//         data->ch[1].fifo_cnt += (AOUT_FIFO_CNT_MAX + 1);

//         dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT1_PD;

//         if (data->ch[1].fifo_cnt_timestamp) {
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - data->ch[1].fifo_cnt_timestamp)
//                 < DAC_FIFO_CNT_MAX_SAME_SAMPLES_TIME_US) {
//                 __dac_fifo_counter_reset(dev, DAC_FIFO_1);
//                 data->ch[1].fifo_cnt_timestamp = 0;
//             }
//         }
//         data->ch[1].fifo_cnt_timestamp = k_cycle_get_32();

//         timestamp = k_cycle_get_32();
//         while (dac_reg->dac_all_pd & DAC_ALL_PD_PCM_CNT1_PD) {
//             dac_reg->dac_all_pd = DAC_ALL_PD_PCM_CNT1_PD;
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - timestamp)
//                 > DAC_FIFO_CNT_CLEAR_PENDING_TIME_US) {
//                 printk("failed to clear DAC FIFO1 PD:0x%x", dac_reg->pcm_buf1_cnt);
//                 __dac_fifo_counter_reset(dev, DAC_FIFO_1);
//             }
//         }
//     }

//     /* SDM sample counter overflow irq pending */
//     if (dac_reg->dac_all_pd & DAC_ALL_PD_SDM_CNT_PD) {
//         data->ch[0].sdm_cnt += (AOUT_SDM_CNT_MAX + 1);

//         dac_reg->dac_all_pd = DAC_ALL_PD_SDM_CNT_PD;

//         timestamp = k_cycle_get_32();
//         while (dac_reg->dac_all_pd & DAC_ALL_PD_SDM_CNT_PD) {
//             dac_reg->dac_all_pd = DAC_ALL_PD_SDM_CNT_PD;
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - timestamp
//                 > DAC_FIFO_CNT_CLEAR_PENDING_TIME_US)) {
//                 printk("failed to clear SDM CNT:0x%x", dac_reg->sdm_samples_cnt);
//                 __dac_sdm_counter_reset(dev);
//             }
//         }

//         if (data->ch[0].sdm_cnt_timestamp) {
//             if (k_cyc_to_us_floor32(k_cycle_get_32() - data->ch[0].sdm_cnt_timestamp)
//                 < DAC_FIFO_CNT_MAX_SAME_SAMPLES_TIME_US) {
//                 __dac_sdm_counter_reset(dev);
//                 data->ch[0].sdm_cnt_timestamp = 0;
//             }
//         }
//         data->ch[0].sdm_cnt_timestamp = k_cycle_get_32();
//     }
// }

#ifdef CONFIG_PM_DEVICE
static int audio_dac_pm_control(const struct device *device, enum pm_device_action action)
{
    int ret = 0;
    switch (action) {
    case PM_DEVICE_ACTION_RESUME:
        adc_dac_power_regulator(true);
        LOG_INF("audio dac power resume");
        break;
    case PM_DEVICE_ACTION_SUSPEND:
        LOG_INF("audio dac power suspend");
        break;
    default:
        ret = 0;
    }

    return ret;
}
#else
#define audio_dac_pm_control NULL
#endif

/* physical dac initialization */
static int phy_dac_init(const struct device *dev)
{
    const struct phy_dac_config_data *cfg = dev->config;
    struct phy_dac_drv_data *data = dev->data;
    int err;
    __dac_dt_dump_info(cfg);

    /* reset DAC controller */
    acts_reset_peripheral(cfg->rst_id);

    memset(data, 0, sizeof(struct phy_dac_drv_data));
    dac_efuse_init(dev);
    data->dac_l_offset = data->dac_efuse_val[0];
    data->dac_r_offset = data->dac_efuse_val[1];
    data->dac_m_offset = data->dac_efuse_val[2];
    LOG_INF("l_offset:%d, r_offset:%d, m_offset:%d", data->dac_l_offset, data->dac_r_offset,
            data->dac_m_offset);
    atomic_set(&data->refcount, 0);

    if (cfg->irq_config) {
        cfg->irq_config();
    }
    if (cfg->amp_enable_cfg.port != NULL) {
        if (!gpio_is_ready_dt(&cfg->amp_enable_cfg)) {
            LOG_ERR("can not access gpio port %s\n", cfg->amp_enable_cfg.port->name);
            return -ENODEV;
        }
        err = gpio_pin_configure_dt(&cfg->amp_enable_cfg, GPIO_OUTPUT);
        if (err < 0) {
            LOG_ERR("Couldn't configure amp_enable_cfg pin; (%d)", err);
            return err;
        }
    }
    if (cfg->ear_enable_cfg.port != NULL) {
        if (!gpio_is_ready_dt(&cfg->ear_enable_cfg)) {
            LOG_ERR("can not access gpio port %s\n", cfg->ear_enable_cfg.port->name);
            return -ENODEV;
        }
        err = gpio_pin_configure_dt(&cfg->ear_enable_cfg, GPIO_OUTPUT);
        if (err < 0) {
            LOG_ERR("Couldn't configure ear_enable_cfg pin; (%d)", err);
            return err;
        }
    }
    printk("EAGLE DAC init successfully\n");
    return 0;
}

static void phy_dac_irq_config(void);

/* physical dac driver data */
static struct phy_dac_drv_data phy_dac_drv_data0;

/* physical dac config data */
static const struct phy_dac_config_data phy_dac_config_data0 = {
    .reg_base = AUDIO_DAC_REG_BASE,
    .reg_base1 = AUDIO_DAC1_REG_BASE,
    AUDIO_DMA_FIFO_DEF(DAC, 0),
    AUDIO_DMA_FIFO_DEF(DAC, 1),
    AUDIO_DMA_FIFO_DEF(DAC, 2),
    .clk_id = 69,
    .rst_id = 69,
    .irq_config = phy_dac_irq_config,
    .amp_enable_cfg = GPIO_DT_SPEC_GET_OR(DACNODE, amp_gpios, {0}),
    .ear_enable_cfg = GPIO_DT_SPEC_GET_OR(DACNODE, ear_gpios, {0}),
    PHY_DEV_FEATURE_DEF(layout) = CONFIG_AUDIO_DAC_0_LAYOUT,
    PHY_DEV_FEATURE_DEF(dac_lr_mix) = CONFIG_AUDIO_DAC_0_LR_MIX,
    PHY_DEV_FEATURE_DEF(noise_detect_mute) = CONFIG_AUDIO_DAC_0_NOISE_DETECT_MUTE,
    PHY_DEV_FEATURE_DEF(automute) = CONFIG_AUDIO_DAC_0_AUTOMUTE,
    PHY_DEV_FEATURE_DEF(l_automute_link) = CONFIG_AUDIO_DAC_0_L_AUTOMUTE_LINK,
    PHY_DEV_FEATURE_DEF(r_automute_link) = CONFIG_AUDIO_DAC_0_R_AUTOMUTE_LINK,
    PHY_DEV_FEATURE_DEF(m_automute_link) = CONFIG_AUDIO_DAC_0_M_AUTOMUTE_LINK,
    PHY_DEV_FEATURE_DEF(loopback) = CONFIG_AUDIO_DAC_0_LOOPBACK,
    PHY_DEV_FEATURE_DEF(left_mute) = CONFIG_AUDIO_DAC_0_LEFT_MUTE,
    PHY_DEV_FEATURE_DEF(right_mute) = CONFIG_AUDIO_DAC_0_RIGHT_MUTE,
    PHY_DEV_FEATURE_DEF(middle_mute) = CONFIG_AUDIO_DAC_0_MIDDLE_MUTE,
    PHY_DEV_FEATURE_DEF(pa_vol) = CONFIG_AUDIO_DAC_0_PA_VOL,
    PHY_DEV_FEATURE_DEF(am_irq) = CONFIG_AUDIO_DAC_0_AM_IRQ,
};

#if DT_NODE_HAS_STATUS(DACNODE, okay)
PM_DEVICE_DT_DEFINE(DACNODE, audio_dac_pm_control);
DEVICE_DT_DEFINE(DACNODE, &phy_dac_init, PM_DEVICE_DT_GET(DACNODE), &phy_dac_drv_data0,
                 &phy_dac_config_data0, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS,
                 &phy_dac_drv_api);
#endif

static void phy_dac_irq_config(void)
{
    /* Connect and enable DAC digital IRQ */
    // IRQ_CONNECT(IRQ_ID_DAC1, CONFIG_AUDIO_DAC_0_IRQ_PRI,
    //         phy_dac_digital_isr,
    //         DEVICE_DT_GET(DACNODE), 0);

    /* Connect and enable DAC FIFO IRQ */
    IRQ_CONNECT(IRQ_ID_DAC0, CONFIG_AUDIO_DAC_0_IRQ_PRI, //
                phy_dac_fifo_isr, DEVICE_DT_GET(DACNODE), 0);
}
