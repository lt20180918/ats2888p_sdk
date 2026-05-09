/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio ADC physical implementation
 */

/*
 * Features
 *  - Support 4 independent channels with high performance ADC.
 *  - ADC0/ADC1 support ANC
 *    - 1 x  FIFOs (ADC0/ADC1 uses FIFO0(4 * 16 level * 24bits))
 *    - Support single ended and full differential input
 *    - Support 4 DMIC input
 *  - Programmable HPF
 *  - Support 3 different kinds of frequency response curves
 *    - Sample rate support 8k/12k/11.025k/16k/22.05k/24k/32k/44.1k/48k/88.2k/96k
 */

/*
 * Signal List
 *   - AVCC: Analog power
 *  - AGND: Analog ground
 *  - INPUT0P: Analog input for ADC0 or differential input ADC0 INPUT0N
 *  - INPUT0N: Analog input to ADC1 or differential input ADC0 INPUT0P
 *  - INPUT1P: Analog input to ADC0/1 or differential input ADC1 INPUT1N
 *  - INPUT1N: Analog input to ADC1 or differential input ADC1 INPUT1P
 *  - INPUT2P: Analog input to ADC0/2 or differential input ADC2 INPUT2N
 *  - INPUT2N: Analog input to ADC1/2 or differential input ADC2 INPUT2P
 *  - INPUT3P: Analog input to ADC3 or differential input ADC3 INPUT3P
 *  - INPUT3N: Analog input to ADC3 or differential input ADC3 INPUT3P
 *  - DMIC_CLK: DMIC clk output
 *  - DMIC_DATA: DMIC data input
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <ksched.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_in.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(adc0, CONFIG_LOG_DEFAULT_LEVEL);
/********************************** ADC CONFIGURATION **********************************/
#define PROP(prop)  DT_PROP(ADCNODE, prop)
#define HAS_PROP(prop)  DT_NODE_HAS_PROP(ADCNODE, prop)

#define REG_BASE DT_REG_ADDR(ADCNODE)
#define CLK_ID PROP(clock_id)
#define RST_ID PROP(reset_id)
#define CH0_INPUT PROP(ch0_input)
#define CH1_INPUT PROP(ch1_input)
#define CH2_INPUT PROP(ch2_input)
#define CH3_INPUT PROP(ch3_input)
#define ADC0_PRSU PROP(adc0prsu_en)
#define ADC1_PRSU PROP(adc1prsu_en)
#define ADC2_PRSU PROP(adc2prsu_en)
#define ADC3_PRSU PROP(adc3prsu_en)
#define VMIC0_USE PROP(vmic0_use)
#define ADC_DATA_SRC(idx) \
     DT_PROP_OR(ADCNODE, adc##idx##_data_src, 0)
#define DMIC_CH01_FLIP DT_PROP_OR(ADCNODE, dmic01_flip, 0)
#define DMIC_CH23_FLIP DT_PROP_OR(ADCNODE, dmic23_flip, 0)
PINCTRL_DT_DEFINE(ADCNODE);
/**
 * ADC0 channel HPF auto-set time selection.
 *   - 0: 1.3ms in 48kfs
 *   - 1: 5ms in 48kfs
 *   - 2: 10ms in 48kfs
 *   - 3: 20ms in 48kfs
 */
#define CONFIG_AUDIO_ADC_0_CH0_HPF_TIME         (1)

/* ADC channel0 frequency which range from 0 ~ 111111b. */
#define CONFIG_AUDIO_ADC_0_CH0_FREQUENCY        (0)

/* If 1 to enable ADC channel0 HPF high frequency range. */
#define CONFIG_AUDIO_ADC_0_CH0_HPF_FC_HIGH      (0)

/**
 * ADC channel1 HPF auto-set time selection.
 *   - 0: 1.3ms in 48kfs
 *   - 1: 5ms in 48kfs
 *   - 2: 10ms in 48kfs
 *   - 3: 20ms in 48kfs
 */
#define CONFIG_AUDIO_ADC_0_CH1_HPF_TIME         (1)

/* ADC channel1 frequency which range from 0 ~ 111111b. */
#define CONFIG_AUDIO_ADC_0_CH1_FREQUENCY        (0)

/* If 1 to enable ADC channel1 HPF high frequency range. */
#define CONFIG_AUDIO_ADC_0_CH1_HPF_FC_HIGH      (0)

/**
 * ADC channel2 HPF auto-set time selection.
 *   - 0: 1.3ms in 48kfs
 *   - 1: 5ms in 48kfs
 *   - 2: 10ms in 48kfs
 *   - 3: 20ms in 48kfs
 */
#define CONFIG_AUDIO_ADC_0_CH2_HPF_TIME         (1)

/* ADC channel2 frequency which range from 0 ~ 111111b. */
#define CONFIG_AUDIO_ADC_0_CH2_FREQUENCY        (0)

/* If 1 to enable ADC channel2 HPF high frequency range. */
#define CONFIG_AUDIO_ADC_0_CH2_HPF_FC_HIGH      (0)

/**
 * ADC channel3 HPF auto-set time selection.
 *   - 0: 1.3ms in 48kfs
 *   - 1: 5ms in 48kfs
 *   - 2: 10ms in 48kfs
 *   - 3: 20ms in 48kfs
 */
#define CONFIG_AUDIO_ADC_0_CH3_HPF_TIME         (1)

/* ADC channel3 frequency which range from 0 ~ 111111b. */
#define CONFIG_AUDIO_ADC_0_CH3_FREQUENCY        (0)

/* If 1 to enable ADC channel3 HPF high frequency range. */
#define CONFIG_AUDIO_ADC_0_CH3_HPF_FC_HIGH      (0)

/**
 * Audio ADC0 VMIC0_VOL output voltage selection.
 *   - 0x0: 1.1v
 *   - 0x1: 1.2v
 *   - 0x2: 1.3v
 *   - 0x3: 1.4v
 *   - 0x4: 1.5v
 *   - 0x5: 1.6v
 *   - 0x6: 1.7v
 *   - 0x7: 1.8v
 */
#define CONFIG_AUDIO_ADC_0_VMIC0_VOLTAGE          (0x7)

/**
 * Audio LDO output voltage selection.
 *   - 0: 1.6v
 *   - 1: 1.7v
 *   - 2: 1.8v
 *   - 3: 1.9v
 */
#define CONFIG_AUDIO_ADC_0_LDO_VOLTAGE          (1)

/*
 * Audio VMIC control MIC power as <vmic-ctl0, vmic-ctl1, vmic-ctl2>.
 *   - 0x: disable VMIC OP
 *   - 2: bypass VMIC OP
 *   - 3: enable VMIC OP
 */
#define CONFIG_AUDIO_ADC_0_VMIC_CTL_ARRAY       {3, 3, 3}

/**
 * Audio VMIC control the MIC voltage as <vmic-vol0, vmic-vol1>.
 *   - 0: 0.8 AVCC
 *   - 1: 0.85 AVCC
 *   - 2: 0.9 AVCC
 *   - 3: 0.95 AVCC
 */
#define CONFIG_AUDIO_ADC_0_VMIC_VOLTAGE_ARRAY   {2, 2, 2}

/**
 * ADC data source selection.
 *   - 0: ADC FIFO
 *   - 1: ASRC0
 *   - 2: ASRC1
 *   - 3: ASRC2
 *   - 4: ASRC3
 */
#define CONFIG_AUDIO_ADC_DATA_SRC 0

/* Enable ADC fast capacitor charge function. */
#define CONFIG_AUDIO_ADC_0_FAST_CAP_CHARGE      (0)


#define VOL_DB_TO_INDEX(x)                                     ((x+374)/ 375)

#define INPUT_BYPASS  /* 高性能模式 */
#ifndef INPUT_BYPASS
  #define INPUT_AMP  /* AMP能模式 */
#endif


/**
 * Audio ADC input res select>.
 *   - 0: disable
 *   - 1: small
 *   - 2: medium
 *   - 3: large
 *  res/dar   0      1
 *  01x        18db   24db
 *  100        12db   18db
 *  101        6db    12db
 *  110        0db    6db
 *  111       -6db    0db
 */
#ifdef INPUT_BYPASS
#define CONFIG_AUDIO_ADC_0_INPUT_RES_SE      (2)
#define CONFIG_AUDIO_ADC_0_DRSET             (0)
#endif

#ifdef INPUT_AMP
#define CONFIG_AUDIO_ADC_0_INPUT_RES_SE      (2)
#define CONFIG_AUDIO_ADC_0_PRE_INR_DIFF      (1)
#define CONFIG_AUDIO_ADC_0_PRE_INR           (2)
#endif

int board_audio_device_mapping(audio_input_map_t *input_map)
{
    if (!input_map)
        return -EINVAL;
    input_map->ch0_input = ADC_CH_DISABLE;
    input_map->ch1_input = ADC_CH_DISABLE;
    input_map->ch2_input = ADC_CH_DISABLE;
    input_map->ch3_input = ADC_CH_DISABLE;
    if(input_map->audio_dev & ADC0_INPUT)
         input_map->ch0_input = CH0_INPUT;
    if(input_map->audio_dev & ADC1_INPUT)
         input_map->ch1_input = CH1_INPUT;
    if(input_map->audio_dev & ADC2_INPUT)
         input_map->ch2_input = CH2_INPUT;
    if(input_map->audio_dev & ADC3_INPUT)
         input_map->ch3_input = CH3_INPUT;
    return 0;
}

/*
 * ADC_DIGCTL
 */
#define     ADC_DIGCTL_FILTER_MD_SEL_SHIFT       25
#define     ADC_DIGCTL_FILTER_MD_SEL_MASK        (0xF<<25)
#define     ADC_DIGCTL_FILTER_MD_SEL(x)          ((x) << ADC_DIGCTL_FILTER_MD_SEL_SHIFT)
#define     ADC_DIGCTL_DMIC_OVFS_SHIFT           22
#define     ADC_DIGCTL_DMIC_OVFS_MASK            (0x7<<22)
#define     ADC_DIGCTL_DMIC_OVFS(x)              ((x) << ADC_DIGCTL_DMIC_OVFS_SHIFT)
#define     ADC_DIGCTL_AMIC_OVFS_SHIFT           19
#define     ADC_DIGCTL_AMIC_OVFS_MASK            (0x7<<19)
#define     ADC_DIGCTL_ADC_DIG_SHIFT             (19)
#define     ADC_DIGCTL_ADC_DIG_MASK              ((0xFF) << ADC_DIGCTL_ADC_DIG_SHIFT)
#define     ADC_DIGCTL_AMIC_OVFS(x)              ((x) << ADC_DIGCTL_AMIC_OVFS_SHIFT)
#define     ADC_DIGCTL_ADC3_DIG_EN               BIT(14)
#define     ADC_DIGCTL_ADC2_DIG_EN               BIT(13)
#define     ADC_DIGCTL_ADC1_DIG_EN               BIT(12)
#define     ADC_DIGCTL_ADC0_DIG_EN               BIT(11)
#define     ADC_DIGCTL_DMIC_PRE_GAIN_SHIFT       8
#define     ADC_DIGCTL_DMIC_PRE_GAIN_MASK        (0x7<<8)
#define     ADC_DIGCTL_DMIC_PRE_GAIN(x)          ((x) << ADC_DIGCTL_DMIC_PRE_GAIN_SHIFT)
#define     ADC_DIGCTL_DMIC23_CHS                BIT(5)
#define     ADC_DIGCTL_DMIC01_CHS                BIT(4)
#define     ADC_DIGCTL_ADDEN                     BIT(3)
#define     ADC_DIGCTL_AADEN                     BIT(2)
#define     ADC_DIGCTL_ADDCS                     BIT(1)

/*
 * CH0_DIGCTL
 */
#define CH0_DIGCTL_ADOS_SHIFT                    (18)
#define CH0_DIGCTL_ADOS_MASK                     (0x7<< CH0_DIGCTL_ADOS_SHIFT)
#define CH0_DIGCTL_ADOS(x)                       (x << CH0_DIGCTL_ADOS_SHIFT)
#define CH0_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH0_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH0_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH0_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH0_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH0_DIGCTL_HPF_AS_TS_SHIFT)
#define CH0_DIGCTL_HPF_AS_TS(x)                  ((x) << CH0_DIGCTL_HPF_AS_TS_SHIFT)
#define CH0_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH0_DIGCTL_HPFEN                         BIT(11)
#define CH0_DIGCTL_HPF_S                         BIT(10)
#define CH0_DIGCTL_HPF_N_SHIFT                   (4)
#define CH0_DIGCTL_HPF_N_MASK                    (0x3F << CH0_DIGCTL_HPF_N_SHIFT)
#define CH0_DIGCTL_HPF_N(x)                      ((x) << CH0_DIGCTL_HPF_N_SHIFT)

/*
 * CH1_DIGCTL
 */
#define CH1_DIGCTL_ADOS_SHIFT                    (18)
#define CH1_DIGCTL_ADOS_MASK                     (0x7<< CH1_DIGCTL_ADOS_SHIFT)
#define CH1_DIGCTL_ADOS(x)                       (x << CH1_DIGCTL_ADOS_SHIFT)
#define CH1_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH1_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH1_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH1_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH1_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH1_DIGCTL_HPF_AS_TS_SHIFT)
#define CH1_DIGCTL_HPF_AS_TS(x)                  ((x) << CH1_DIGCTL_HPF_AS_TS_SHIFT)
#define CH1_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH1_DIGCTL_HPFEN                         BIT(11)
#define CH1_DIGCTL_HPF_S                         BIT(10)
#define CH1_DIGCTL_HPF_N_SHIFT                   (4)
#define CH1_DIGCTL_HPF_N_MASK                    (0x3F << CH1_DIGCTL_HPF_N_SHIFT)
#define CH1_DIGCTL_HPF_N(x)                      ((x) << CH1_DIGCTL_HPF_N_SHIFT)

/*
 * CH2_DIGCTL
 */
#define CH2_DIGCTL_ADOS_SHIFT                    (18)
#define CH2_DIGCTL_ADOS_MASK                     (0x7<< CH2_DIGCTL_ADOS_SHIFT)
#define CH2_DIGCTL_ADOS(x)                       (x << CH2_DIGCTL_ADOS_SHIFT)
#define CH2_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH2_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH2_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH2_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH2_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH2_DIGCTL_HPF_AS_TS_SHIFT)
#define CH2_DIGCTL_HPF_AS_TS(x)                  ((x) << CH2_DIGCTL_HPF_AS_TS_SHIFT)
#define CH2_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH2_DIGCTL_HPFEN                         BIT(11)
#define CH2_DIGCTL_HPF_S                         BIT(10)
#define CH2_DIGCTL_HPF_N_SHIFT                   (4)
#define CH2_DIGCTL_HPF_N_MASK                    (0x3F << CH2_DIGCTL_HPF_N_SHIFT)
#define CH2_DIGCTL_HPF_N(x)                      ((x) << CH2_DIGCTL_HPF_N_SHIFT)

/*
 * CH3_DIGCTL
 */
#define CH3_DIGCTL_ADOS_SHIFT                    (18)
#define CH3_DIGCTL_ADOS_MASK                     (0x7<< CH3_DIGCTL_ADOS_SHIFT)
#define CH3_DIGCTL_ADOS(x)                       (x << CH3_DIGCTL_ADOS_SHIFT)
#define CH3_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH3_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH3_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH3_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH3_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH3_DIGCTL_HPF_AS_TS_SHIFT)
#define CH3_DIGCTL_HPF_AS_TS(x)                  ((x) << CH3_DIGCTL_HPF_AS_TS_SHIFT)
#define CH3_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH3_DIGCTL_HPFEN                         BIT(11)
#define CH3_DIGCTL_HPF_S                         BIT(10)
#define CH3_DIGCTL_HPF_N_SHIFT                   (4)
#define CH3_DIGCTL_HPF_N_MASK                    (0x3F << CH3_DIGCTL_HPF_N_SHIFT)
#define CH3_DIGCTL_HPF_N(x)                      ((x) << CH3_DIGCTL_HPF_N_SHIFT)

/*
 * CH0_GAIN
 */
#define CH0_GAIN_DONE_PD                         BIT(31)
#define CH0_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH0_GAIN_GAIN_STATE                      BIT(29)
#define CH0_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH0_GAIN_TIMEOUT_EN                      BIT(26)
#define CH0_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH0_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH0_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH0_GAIN_PERIOD_MASK                     (0xFF << CH0_GAIN_PERIOD_SHIFT)
#define CH0_GAIN_PERIOD(x)                       (x << CH0_GAIN_PERIOD_SHIFT)
#define CH0_GAIN_GAIN_SHIFT                      0
#define CH0_GAIN_GAIN_MASK                       (0x3FF << CH0_GAIN_GAIN_SHIFT)
#define CH0_GAIN_GAIN(x)                         (x << CH0_GAIN_GAIN_SHIFT)

/*
 * CH1_GAIN
 */
#define CH1_GAIN_DONE_PD                         BIT(31)
#define CH1_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH1_GAIN_GAIN_STATE                      BIT(29)
#define CH1_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH1_GAIN_TIMEOUT_EN                      BIT(26)
#define CH1_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH1_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH1_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH1_GAIN_PERIOD_MASK                     (0xFF << CH1_GAIN_PERIOD_SHIFT)
#define CH1_GAIN_PERIOD(x)                       (x << CH1_GAIN_PERIOD_SHIFT)
#define CH1_GAIN_GAIN_SHIFT                      0
#define CH1_GAIN_GAIN_MASK                       (0x3FF << CH1_GAIN_GAIN_SHIFT)
#define CH1_GAIN_GAIN(x)                         (x << CH1_GAIN_GAIN_SHIFT)

/*
 * CH2_GAIN
 */
#define CH2_GAIN_DONE_PD                         BIT(31)
#define CH2_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH2_GAIN_GAIN_STATE                      BIT(29)
#define CH2_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH2_GAIN_TIMEOUT_EN                      BIT(26)
#define CH2_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH2_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH2_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH2_GAIN_PERIOD_MASK                     (0xFF << CH2_GAIN_PERIOD_SHIFT)
#define CH2_GAIN_PERIOD(x)                       (x << CH2_GAIN_PERIOD_SHIFT)
#define CH2_GAIN_GAIN_SHIFT                      0
#define CH2_GAIN_GAIN_MASK                       (0x3FF << CH2_GAIN_GAIN_SHIFT)
#define CH2_GAIN_GAIN(x)                         (x << CH2_GAIN_GAIN_SHIFT)

/*
 * CH3_GAIN
 */  
#define CH3_GAIN_DONE_PD                         BIT(31)
#define CH3_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH3_GAIN_GAIN_STATE                      BIT(29)
#define CH3_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH3_GAIN_TIMEOUT_EN                      BIT(26)
#define CH3_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH3_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH3_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH3_GAIN_PERIOD_MASK                     (0xFF << CH3_GAIN_PERIOD_SHIFT)
#define CH3_GAIN_PERIOD(x)                       (x << CH3_GAIN_PERIOD_SHIFT)
#define CH3_GAIN_GAIN_SHIFT                      0
#define CH3_GAIN_GAIN_MASK                       (0x3FF << CH3_GAIN_GAIN_SHIFT)
#define CH3_GAIN_GAIN(x)                         (x << CH3_GAIN_GAIN_SHIFT)

/*
 * ADC_FIFOCTL
 */
#define ADC_FIFOCTL_INT_SEL                      BIT(15)
#define ADC_FIFOCTL_DRQ_LEVEL_SHIFT              (8)
#define ADC_FIFOCTL_DRQ_LEVEL_MASK               (0x7F << ADC_FIFOCTL_DRQ_LEVEL_SHIFT)
#define ADC_FIFOCTL_DRQ_LEVEL(x)                 ((x) << ADC_FIFOCTL_DRQ_LEVEL_SHIFT)
#define ADC_FIFOCTL_ADCFIFO0_DMAWIDTH            BIT(7)
#define ADC_FIFOCTL_ADF0OS_SHIFT                 (4)
#define ADC_FIFOCTL_ADF0OS_MASK                  (0x7 << ADC_FIFOCTL_ADF0OS_SHIFT)
#define ADC_FIFOCTL_ADF0OS(x)                    ((x) << ADC_FIFOCTL_ADF0OS_SHIFT)
#define ADC_FIFOCTL_ADF0FDDE                     BIT(3)
#define ADC_FIFOCTL_ADF0FIE                      BIT(2)
#define ADC_FIFOCTL_ADF0FDE                      BIT(1)
#define ADC_FIFOCTL_ADF0RT                       BIT(0)

/*
 * ADC_STAT
 */
#define ADC_STAT_FIFO0_EMPTY_ERIRQ               BIT(12)
#define ADC_STAT_FIFO0_FULL_ERIRQ                BIT(11)
#define ADC_STAT_FIFO0_EMPTY_ERPD                BIT(10)
#define ADC_STAT_FIFO0_FULL_ERPD                 BIT(9)
#define ADC_STAT_ADF0EF                          BIT(8)
#define ADC_STAT_ADF0IP                          BIT(7)
#define ADC_STAT_ADF0S_SHIFT                     (0)
#define ADC_STAT_ADF0S_MASK                      (0x7F << ADC_STAT_ADF0S_SHIFT)

/*
 * ADC_FIFO0_DAT
 */
#define ADC_FIFO0_DAT_ADDAT_SHIFT                (8)
#define ADC_FIFO0_DAT_ADDAT_MASK                 (0xFFFFFF << ADC_FIFO0_DAT_ADDAT_SHIFT)
#define ADC_FIFO0_DAT_ADDAT(x)                   ((x) << ADC_FIFO0_DAT_ADDAT_SHIFT)

/*
 * HW_TRIGGER_ADC_CTL
 */
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC3_EN        BIT(7)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC2_EN        BIT(6)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC1_EN        BIT(5)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC0_EN        BIT(4)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC_SHIFT      (4)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC_MASK       (0xff << HW_TRIGGER_ADC_CTL_INT_TO_ADC_SHIFT)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT (0)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_MASK  (0xF << HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL(x)    ((x) << HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT)

/*
 * ADCx_CTL
 */
#define ADCx_CTL_ADC_PA2ADINV                    BIT(31)
#define ADCx_CTL_ADC_PA2ADFDSE                   BIT(30)
#define ADCx_CTL_ADC_PA2ADPD                     BIT(29)
#define ADCx_CTL_ADC_PA2ADEN                     BIT(28)
#define ADCx_CTL_DTERR_DBG_EN                    BIT(25)
#define ADCx_CTL_CMPCLK_DBG_EN                   BIT(24)
#define ADCx_CTL_ADC_PREAMPEN                    BIT(19)
#define ADCx_CTL_ADC_PREINR_SHIFT                16
#define ADCx_CTL_ADC_PREINR_MASK                 (0x7<< 16)
#define ADCx_CTL_ADC_PREINR(x)                   (x << 16)
#define ADCx_CTL_ADC_ID_SEL                      BIT(15)
#define ADCx_CTL_ADC_INMODE                      BIT(14)
#define ADCx_CTL_ADC_QUAN_DLY_SHIFT              12
#define ADCx_CTL_ADC_QUAN_DLY_MASK               (0x3 << 12)
#define ADCx_CTL_ADC_QUAN_DLY(x)                 (x << 12)
#define ADCx_CTL_ADC_PESU_FUNC                   BIT(11)
#define ADCx_CTL_ADC_INRSEL_SHIFT                8
#define ADCx_CTL_ADC_INRSEL_MASK                 (0x7 << ADCx_CTL_ADC_INRSEL_SHIFT)
#define ADCx_CTL_ADC_INRSEL(x)                   (x << ADCx_CTL_ADC_INRSEL_SHIFT)
#define ADCx_CTL_ADC_EQU_CONS_SHIFT              4
#define ADCx_CTL_ADC_EQU_CONS_MASK               (0x7 << ADCx_CTL_ADC_EQU_CONS_SHIFT)
#define ADCx_CTL_ADC_EQU_CONS(x)                 (x << ADCx_CTL_ADC_EQU_CONS_SHIFT)
#define ADCx_CTL_ADC_DEMEN                       BIT(2)
#define ADCx_CTL_ADC_EN                          BIT(1)
#define ADCx_CTL_DAC_EN                          BIT(0)

/*
 * ADCx_BIAS
 */
#define ADCx_BIAS_ADC_CLK_SEL                   BIT(30)
#define ADCx_BIAS_IS_OPCM1_SHIFT                 28
#define ADCx_BIAS_IS_OPCM1_MASK                  (0x3 << ADCx_BIAS_IS_OPCM1_SHIFT)
#define ADCx_BIAS_IS_OPCM1(x)                    (x << ADCx_BIAS_IS_OPCM1_SHIFT)
#define ADCx_BIAS_INPUT_CLAMP_RES_SHIFT          26
#define ADCx_BIAS_INPUT_CLAMP_RES_MASK           (0x3 << ADCx_BIAS_INPUT_CLAMP_RES_SHIFT)
#define ADCx_BIAS_INPUT_CLAMP_RES(x)             (x << ADCx_BIAS_INPUT_CLAMP_RES_SHIFT)
#define ADCx_BIAS_INPUTN_CLAMP                   BIT(25)
#define ADCx_BIAS_INPUTP_CLAMP                   BIT(24)
#define ADCx_BIAS_PREOP_IQSH_SHIFT               21
#define ADCx_BIAS_PREOP_IQSH_MASK                (0x7 << ADCx_BIAS_PREOP_IQSH_SHIFT)
#define ADCx_BIAS_OPBUF_ODSCH                    BIT(20)
#define ADCx_BIAS_OPBUF_IQSH_SHIFT               18
#define ADCx_BIAS_OPBUF_IQSH_MASK                (0x3 << ADCx_BIAS_OPBUF_IQSH_SHIFT)
#define ADCx_BIAS_OPBUF_IQSH(x)                  (x << ADCx_BIAS_OPBUF_IQSH_SHIFT)
#define ADCx_BIAS_IS_ABIAS_SHIFT                 16
#define ADCx_BIAS_IS_ABIAS_MASK                  (0x3 << ADCx_BIAS_IS_ABIAS_SHIFT)
#define ADCx_BIAS_IS_ABIAS(x)                    (x << ADCx_BIAS_IS_ABIAS_SHIFT)
#define ADCx_BIAS_IS_PREOP_SHIFT                 12
#define ADCx_BIAS_IS_PREOP_MASK                  (0xF << ADCx_BIAS_IS_PREOP_SHIFT)
#define ADCx_BIAS_IS_PREOP(x)                    (x << ADCx_BIAS_IS_PREOP_SHIFT)
#define ADCx_BIAS_IS_BUFOP_SHIFT                 9
#define ADCx_BIAS_IS_BUFOP_MASK                  (0x7 << ADCx_BIAS_IS_BUFOP_SHIFT)
#define ADCx_BIAS_IS_BUFOP(x)                    (x << ADCx_BIAS_IS_BUFOP_SHIFT)
#define ADCx_BIAS_IS_DLY_SHIFT                   6
#define ADCx_BIAS_IS_DLY_MASK                    (0x7 << ADCx_BIAS_IS_DLY_SHIFT)
#define ADCx_BIAS_IS_DLY(x)                      (x << ADCx_BIAS_IS_DLY_SHIFT)
#define ADCx_BIAS_IS_OP2_SHIFT                   3
#define ADCx_BIAS_IS_OP2_MASK                    (0x7 << ADCx_BIAS_IS_OP2_SHIFT)
#define ADCx_BIAS_IS_OP2(x)                      (x << ADCx_BIAS_IS_OP2_SHIFT)
#define ADCx_BIAS_IS_OP1_SHIFT                   0
#define ADCx_BIAS_IS_OP1_MASK                    (0x7<< ADCx_BIAS_IS_OP1_SHIFT)
#define ADCx_BIAS_IS_OP1(x)                      (x << ADCx_BIAS_IS_OP1_SHIFT)

/*
 * ADC_COM0_CTL
 */
#define ADC_COM0_CTL_ODSC_FSUP                   BIT(23)
#define ADC_COM0_CTL_IS_OPFSUP_SHIFT             20
#define ADC_COM0_CTL_IS_OPFSUP_MASK              (0x7 << ADC_COM0_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM0_CTL_IS_OPFSUP(x)                (x << ADC_COM0_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM0_CTL_IS_OPVB_SHIFT               16
#define ADC_COM0_CTL_IS_OPVB_MASK                (0x7 << ADC_COM0_CTL_IS_OPVB_SHIFT)
#define ADC_COM0_CTL_IS_OPVB(x)                  (x << ADC_COM0_CTL_IS_OPVB_SHIFT)
#define ADC_COM0_CTL_IS_VBIAS_SHIFT              12
#define ADC_COM0_CTL_IS_VBIAS_MASK               (0xF << ADC_COM0_CTL_IS_VBIAS_SHIFT)
#define ADC_COM0_CTL_IS_VBIAS(x)                 (x << ADC_COM0_CTL_IS_VBIAS_SHIFT)
#define ADC_COM0_CTL_SHCL_SET_SHIFT              8
#define ADC_COM0_CTL_SHCL_SET_MASK               (0xF << ADC_COM0_CTL_SHCL_SET_SHIFT)
#define ADC_COM0_CTL_SHCL_SET(x)                 (x << ADC_COM0_CTL_SHCL_SET_SHIFT)
#define ADC_COM0_CTL_SHCL_PW_SHIFT               4
#define ADC_COM0_CTL_SHCL_PW_MASK                (0XF << ADC_COM0_CTL_SHCL_PW_SHIFT)
#define ADC_COM0_CTL_SHCL_PW(x)                  (x << ADC_COM0_CTL_SHCL_PW_SHIFT)
#define ADC_COM0_CTL_SHCL_SEL                    BIT(3)
#define ADC_COM0_CTL_NDBFM                       BIT(2)
#define ADC_COM0_CTL_DARSEL_SHIFT                0
#define ADC_COM0_CTL_DARSEL_MASK                 (3<<0)
#define ADC_COM0_CTL_DARSEL(x)                   (x << ADC_COM0_CTL_DARSEL_SHIFT)

/*
 * ADC_COM1_CTL
 */
#define ADC_COM1_CTL_ODSC_FSUP                   BIT(23)
#define ADC_COM1_CTL_IS_OPFSUP_SHIFT             20
#define ADC_COM1_CTL_IS_OPFSUP_MASK              (0x7<<20)
#define ADC_COM1_CTL_IS_OPFSUP(x)                (x << ADC_COM1_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM1_CTL_IS_OPVB_SHIFT               16
#define ADC_COM1_CTL_IS_OPVB_MASK                (0x7 << ADC_COM1_CTL_IS_OPVB_SHIFT)
#define ADC_COM1_CTL_IS_OPVB(x)                  (x << ADC_COM1_CTL_IS_OPVB_SHIFT)
#define ADC_COM1_CTL_IS_VBIAS_SHIFT              12
#define ADC_COM1_CTL_IS_VBIAS_MASK               (0xF<<12)
#define ADC_COM1_CTL_IS_VBIAS(x)                 (x << ADC_COM1_CTL_IS_VBIAS_SHIFT)
#define ADC_COM1_CTL_SHCL_SET_SHIFT              8
#define ADC_COM1_CTL_SHCL_SET_MASK               (0xF<<8)
#define ADC_COM1_CTL_SHCL_SET(x)                 (x << ADC_COM1_CTL_SHCL_SET_SHIFT)
#define ADC_COM1_CTL_SHCL_PW_SHIFT               4
#define ADC_COM1_CTL_SHCL_PW_MASK                (0XF<<4)
#define ADC_COM1_CTL_SHCL_PW(x)                  (x << ADC_COM1_CTL_SHCL_PW_SHIFT)
#define ADC_COM1_CTL_SHCL_SEL                    BIT(3)
#define ADC_COM1_CTL_NDBFM                       BIT(2)
#define ADC_COM1_CTL_DARSEL_SHIFT                0
#define ADC_COM1_CTL_DARSEL_MASK                 (3<<0)
#define ADC_COM1_CTL_DARSEL(x)                   (x << ADC_COM1_CTL_DARSEL_SHIFT)

/*
 * ADC_VMIC_CTL
 */
#define ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT         (8)
#define ADC_VMIC_CTL_VMIC_BIAS_CTL_MASK          (0x3 << ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT)
#define ADC_VMIC_CTL_VMIC_BIAS_CTL(x)            ((x) << ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_SOFTUP_EN             BIT(7)
#define ADC_VMIC_CTL_VMIC0_VOL_SHIFT             (4) /* VMIC0 output voltage control */
#define ADC_VMIC_CTL_VMIC0_VOL_MASK              (0x3 << ADC_VMIC_CTL_VMIC0_VOL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_VOL(x)                ((x) << ADC_VMIC_CTL_VMIC0_VOL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_RESL                  BIT(3)
#define ADC_VMIC_CTL_VMIC0_FILTER                BIT(2)
#define ADC_VMIC_CTL_VMIC0_EN_SHIFT              (0)
#define ADC_VMIC_CTL_VMIC0_EN_MASK               (0x3 << ADC_VMIC_CTL_VMIC0_EN_SHIFT)
#define ADC_VMIC_CTL_VMIC0_EN(x)                 ((x) << ADC_VMIC_CTL_VMIC0_EN_SHIFT)

/*
 * ADC_DEBUG
 */
#define DEBUGSEL                                 (0x40068410)
#define DEBUGIE0                                 (0x40068420)
#define DEBUGOE0                                 (0x40068430)
#define DEBUGSEL_DBGSE_SHIFT                     (0)
#define DEBUGSEL_DBGSE_MASK                      (0x7F << DEBUGSEL_DBGSE_SHIFT)
#define DEBUGSEL_DBGSE(x)                        ((x) << DEBUGSEL_DBGSE_SHIFT)
#define DBGSE_ADC                                (0xd)

/*
 * ADC FEATURES CONGIURATION
 */
#define ADC_FIFO_MAX_NUMBER                      (1)

#define ADC_FIFO_MAX_DRQ_LEVEL                   (127)
#define ADC_FIFO_DRQ_LEVEL_DEFAULT               (16) /* 32 level */

#define ADC_OSR_DEFAULT                          (1) /* ADC_OSR_128FS */

#define ADC_DIGITAL_CH_GAIN_MAX                  (0x28f) /* 53.625dB */
#define ADC_DIGITAL_DMIC_GAIN_MAX                (0x7) /* 63x */

#define ADC_FEEDBACK_RES_INVALID                 (0xFF) /* invalid ADC feedback resistor */

#define ADC_MAX_CHANNELS_NUMBER                  (4) /* max ADC channels number */

#define ADC_HPF_HIGH_FREQ_HZ                     (500) /* 500Hz for high frequency */

#define ADC_HPF_FAST_STABLE_MS                   (50) /* 10 milliseconds for HFP fast stable */

#define ADC_FAST_CAP_CHARGE_TIME_MS              (80) /* 80 milliseconds for CAP charging */

#define ADC_LDO_CAPACITOR_CHARGE_TIME_MS         (5) /* Wait time for ADC input capacitor charge full */

#define ADC_BIAS_CONFIG                         0x3B7A76DB
#define ADC_COMx_MASK                           0x00000ffc
#define ADC_COMx_CONFIG                         0x00000c20

//#define ADC_ANALOG_DEBUG_OUT_ENABLE

#ifdef CONFIG_SOC_SERIES_FALCON_FPGA
#define ADC_DIGITAL_DEBUG_IN_ENABLE
#endif

#define ADC_CHx_DIGCTL_REG(base, x)                             ((uint32_t)&((base)->ch0_digctl)+ ((x) << 2))
#define ADC_CHx_GAIN_REG(base, x)                               ((uint32_t)&((base)->ch0_gain) + ((x) << 2))
#define ADCx_CTL_REG(base, x)                                   ((uint32_t)&((base)->adc0_ctl) + ((x) << 3))
#define ADCx_BIAS_REG(base, x)                                  ((uint32_t)&((base)->adc0_bias) + ((x) << 3))
#define ADCx_ANA_GAIN_CTL_REG(base, x)                          ((uint32_t)&((base)->adc0_ana_gain_ctl) + ((x) << 2))

/* @brief the macro to configure the ADC channels */
#define ADC_CHANNEL_CFG(n, en) \
    { \
        if (ADC_CH_DISABLE != ch##n##_input) { \
            if (ADC_CH_DMIC == ch##n##_input) { \
                adc_hpf_config(dev, n, en); \
                __adc_digital_channel_cfg(dev, ADC_CHANNEL_##n, ADC_DMIC, en); \
            } else { \
                adc_hpf_config(dev, n, en); \
                __adc_digital_channel_cfg(dev, ADC_CHANNEL_##n, ADC_AMIC, en); \
            } \
        } \
    }

/* @brief the macro to control ADC channels to enable or disable */
#define ADC_CHANNELS_CTL(en) \
    { \
        if (en) { \
            ADC_CHANNEL_CFG(0, true); \
            ADC_CHANNEL_CFG(1, true); \
            ADC_CHANNEL_CFG(2, true); \
            ADC_CHANNEL_CFG(3, true); \
        } else { \
            ADC_CHANNEL_CFG(0, false); \
            ADC_CHANNEL_CFG(1, false); \
            ADC_CHANNEL_CFG(2, false); \
            ADC_CHANNEL_CFG(3, false); \
        }\
    }

/* @brief the macro to set the DMIC gain */
#define ADC_DMIC_GAIN_CFG(n) \
    { \
        uint8_t dmic_gain; \
        if ((ADC_CH_DMIC == ch##n##_input) && (ADC_GAIN_INVALID != ch##n##_gain)) { \
            if (adc_dmic_gain_translate(ch##n##_gain, &dmic_gain, &dig_gain)) { \
                return -EFAULT; \
            } \
            __adc_digital_gain_set(dev, ADC_CHANNEL_##n, dig_gain); \
            __adc_dmic_gain_set(dev, dmic_gain); \
        } \
    }

/**
 * @struct acts_audio_adc
 * @brief ADC controller hardware register
 */
struct acts_audio_adc {
    volatile uint32_t adc_digctl;    /* ADC digital control */
    volatile uint32_t ch0_digctl;    /* channel0 digital control */
    volatile uint32_t ch1_digctl;    /* channel1 digital control */
    volatile uint32_t ch2_digctl;    /* channel2 digital control */
    volatile uint32_t ch3_digctl;    /* channel3 digital control */
    volatile uint32_t ch0_gain;        /* channel0 gain control */
    volatile uint32_t ch1_gain;        /* channel1 gain control */
    volatile uint32_t ch2_gain;        /* channel2 gain control */
    volatile uint32_t ch3_gain;        /* channel3 gain control */
    volatile uint32_t fifoctl;      /* ADC fifo control */
    volatile uint32_t stat;        /* ADC stat */
    volatile uint32_t fifo0_dat;    /* ADC FIFO0 data */
    volatile uint32_t hw_trigger_ctl;  /* ADC HW trigger ADC control */
    volatile uint32_t adc0_ctl;      /* ADC0 control */
    volatile uint32_t adc0_bias;    /* ADC0 bias */
    volatile uint32_t adc1_ctl;      /* ADC1 control */
    volatile uint32_t adc1_bias;    /* ADC1 bias */
    volatile uint32_t adc2_ctl;      /* ADC2 control */
    volatile uint32_t adc2_bias;    /* ADC2 bias */
    volatile uint32_t adc3_ctl;      /* ADC3 control */
    volatile uint32_t adc3_bias;    /* ADC3 bias */
    volatile uint32_t adc_com0_ctl;    /* ADC com0 */
    volatile uint32_t adc_com1_ctl;    /* ADC com1 */
    volatile uint32_t vmic_ctl;        /* VMIC control */
    volatile uint32_t ref_ldo_ctl;    /* ADC reference LDO control */
};

/**
 * struct phy_adc_drv_data
 * @brief The software related data that used by physical adc driver.
 */
struct phy_adc_drv_data {
    uint8_t hw_trigger_en : 1; /* If 1 to enable hw IRQ signal to trigger ADC digital start */
    uint8_t anc_en : 1; /* If 1 to indicate ANC has been enabled */
  uint8_t audio_pll_index : 1; /* The index of audio pll */
};

/**
 * union phy_adc_features
 * @brief The infomation from DTS to control the ADC features to enable or nor.
 */
typedef union {
    uint64_t raw;
    struct {
        uint64_t adc0_hpf_time : 2; /* ADC0 HPF auto-set time */
        uint64_t adc1_hpf_time : 2; /* ADC1 HPF auto-set time */
        uint64_t adc2_hpf_time : 2; /* ADC2 HPF auto-set time */
        uint64_t adc3_hpf_time : 2; /* ADC3 HPF auto-set time */
        uint64_t adc0_hpf_fc_high: 1; /* ADC0 HPF use high frequency range */
        uint64_t adc1_hpf_fc_high: 1; /* ADC1 HPF use high frequency range */
        uint64_t adc2_hpf_fc_high: 1; /* ADC2 HPF use high frequency range */
        uint64_t adc3_hpf_fc_high: 1; /* ADC3 HPF use high frequency range */
        uint64_t adc0_frequency : 6; /* ADC0 HFP frequency */
        uint64_t adc1_frequency : 6; /* ADC1 HFP frequency */
        uint64_t adc2_frequency : 6; /* ADC2 HFP frequency */
        uint64_t adc3_frequency : 6; /* ADC2 HFP frequency */
        uint64_t ldo_voltage : 2; /* AUDIO LDO voltage */
        uint64_t fast_cap_charge : 1; /* Fast CAP charge function */
        uint64_t adc0_prsu_en : 1;
        uint64_t adc1_prsu_en : 1;
        uint64_t adc2_prsu_en : 1;
        uint64_t adc3_prsu_en : 1;
    } v;
} phy_adc_features;

/**
 * struct phy_adc_config_data
 * @brief The hardware related data that used by physical adc driver.
 */
struct phy_adc_config_data {
    uint32_t reg_base; /* ADC controller register base address */
    struct audio_dma_dt dma_fifo0; /* DMA resource for FIFO0 */
    uint8_t clk_id; /* ADC devclk id */
    uint8_t rst_id; /* ADC reset id */
    phy_adc_features features; /* ADC features */
    uint8_t vmic0_use;
    const struct pinctrl_dev_config *pcfg;
};

struct adc_amic_aux_gain_setting {
    int16_t gain;
    uint8_t inr_sel;//adc_ctl 8:9,setting:1
    uint8_t dar_gain;//cmos01: 0:1  0x:0db，10:6d,11:12db
    uint16_t digital_gain;
};

struct adc_amic_aux_gain_setting_diff {
    int16_t gain;
    uint8_t input_res;//config 0x01 for Minimal noise for optimal performance
    uint8_t analog_gain;
    uint16_t digital_gain;
};

struct adc_dmic_gain_setting {
    int16_t gain;
    uint8_t dmic_pre_gain;
    uint16_t digital_gain;
};

struct adc_anc_clk_setting {
    uint8_t sample_rate;
    uint16_t root_clk_div; /* a_mclk_type_e */
    uint8_t ovfs_clk_div; /* 0: div1; 1: div2; 2: div4 */
    uint8_t fir_clk_div; /* 0: div1; 1: div3 */
};

#ifdef CONFIG_ADC_DMIC
/* dB = 20 x log(dmic_pre_gain) + digital_gain */
static const struct adc_dmic_gain_setting dmic_gain_mapping[] = {
    {-1, 0, 0x0},//mute dmic
    {0, 0, 0x200},
    {60, 1, 0x200},
    {120, 2, 0x200},
    {180, 3, 0x200},
    {240, 4, 0x200},
    {300, 5, 0x200},
    {360, 6, 0x200},
    {390, 6, 0x208},
    {420, 6, 0x210},
    {450, 6, 0x218},
    {480, 6, 0x220},
    {510, 6, 0x228},
    {540, 6, 0x230},
    {570, 6, 0x238},
    {600, 6, 0x240},
    {630, 6, 0x248},
    {660, 6, 0x240},
    {690, 6, 0x248},
    {720, 6, 0x250},
    {750, 6, 0x258},
    {780, 6, 0x260},
    {810, 6, 0x268},
    {840, 6, 0x260},
    {870, 6, 0x268},
    {900, 6, 0x270},
    {930, 6, 0x278},
    {960, 6, 0x280},
    {990, 6, 0x288},
};
#endif

/**
 * enum a_adc_fifo_e
 * @brief ADC fifo index selection
 */
typedef enum {
    ADC_FIFO_0 = 0,
} a_adc_fifo_e;

/**
 * enum a_adc_ovfs_e
 * @brief ADC CIC over sample rate selection
 */
typedef enum {
    ADC_OVFS_192FS = 0,
    ADC_OVFS_128FS,
    ADC_OVFS_96FS,
    ADC_OVFS_64FS
} a_adc_ovfs_e;

/**
 * enum a_adc_fir_e
 * @brief ADC frequency response (FIR) mode selection
 */
typedef enum {
    ADC_FIR_MODE_A = 0,
    ADC_FIR_MODE_B,
    ADC_FIR_MODE_C,
    ADC_FIR_MODE_D,
    ADC_IIR_MODE_A = 8,
    ADC_IIR_MODE_B = 9,
    ADC_IIR_MODE_C = 10,
    ADC_IIR_MODE_D = 11,
} a_adc_fir_e;

/**
 * enum a_adc_ch_e
 * @beief ADC channels selection
 */
typedef enum {
    ADC_CHANNEL_0 = 0,
    ADC_CHANNEL_1,
    ADC_CHANNEL_2,
    ADC_CHANNEL_3,
} a_adc_ch_e;

typedef enum {
    ADC_AMIC = 0, /* analog mic */
    ADC_DMIC /* digital mic */
} a_adc_ch_type_e;

/*
 * enum a_hpf_time_e
 * @brief HPF(High Pass Filter) auto setting time selection
 */
typedef enum {
    HPF_TIME_0 = 0, /* 1.3ms at 48kfs*/
    HPF_TIME_1, /* 5ms at 48kfs */
    HPF_TIME_2, /* 10ms  at 48kfs*/
    HPF_TIME_3 /* 20ms at 48kfs */
} a_hpf_time_e;

/*
 * enum a_input_lr_e
 * @brief ADC input left and right selection
 */
typedef enum {
    INPUT_POSITIVE_SEL = (1 << 0), /* INPUTxP selection */
    INPUT_NEGATIVE_SEL = (1 << 1) /* INPUTxN selection */
} a_input_lr_e;

typedef struct {
    int16_t gain;
    uint8_t fb_res;
    uint8_t input_res;
} adc_gain_input_t;

/* @brief  Get the ADC controller base address */
static inline struct acts_audio_adc *get_adc_reg_base(struct device *dev)
{
    const struct phy_adc_config_data *cfg = dev->config;
    return (struct acts_audio_adc *)cfg->reg_base;
}

static void adc_set_fir(struct device *dev, a_adc_fir_e adc_fir)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg;
    reg = adc_reg->adc_digctl;
    reg &= ~ADC_DIGCTL_FILTER_MD_SEL_MASK;
    reg |= ADC_DIGCTL_FILTER_MD_SEL(adc_fir);
    adc_reg->adc_digctl = reg;
    return;
}

/* @brief Dump the ADC relative registers */
static void adc_dump_register(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);

    LOG_WRN("** adc contoller regster **");
    LOG_WRN("        RMU_MRCR2: %08x", sys_read32(RMU_MRCR2));
    LOG_WRN("    CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
    LOG_WRN("          BASE: %08x", (uint32_t)adc_reg);
    LOG_WRN("    ADC_DIGCTL: %08x", adc_reg->adc_digctl);
    LOG_WRN("    CH0_DIGCTL: %08x", adc_reg->ch0_digctl);
    LOG_WRN("    CH1_DIGCTL: %08x", adc_reg->ch1_digctl);
    LOG_WRN("    CH2_DIGCTL: %08x", adc_reg->ch2_digctl);
    LOG_WRN("    CH3_DIGCTL: %08x", adc_reg->ch3_digctl);
    LOG_WRN("      ch0_gain: %08x", adc_reg->ch0_gain);
    LOG_WRN("      ch1_gain: %08x", adc_reg->ch1_gain);
    LOG_WRN("      ch2_gain: %08x", adc_reg->ch2_gain);
    LOG_WRN("      ch3_gain: %08x", adc_reg->ch3_gain);
    LOG_WRN("   ADC_FIFOCTL: %08x", adc_reg->fifoctl);
    LOG_WRN("      ADC_STAT: %08x", adc_reg->stat);
    LOG_WRN(" ADC_FIFO0_DAT: %08x", adc_reg->fifo0_dat);
    LOG_WRN("HW_TRIGGER_CTL: %08x", adc_reg->hw_trigger_ctl);
    LOG_WRN("      adc0_ctl: %08x", adc_reg->adc0_ctl);
    LOG_WRN("     adc0_bias: %08x", adc_reg->adc0_bias);
    LOG_WRN("      adc1_ctl: %08x", adc_reg->adc1_ctl);
    LOG_WRN("     adc1_bias: %08x", adc_reg->adc1_bias);
    LOG_WRN("      adc2_ctl: %08x", adc_reg->adc2_ctl);
    LOG_WRN("     adc2_bias: %08x", adc_reg->adc2_bias);
    LOG_WRN("      adc3_ctl: %08x", adc_reg->adc3_ctl);
    LOG_WRN("     adc3_bias: %08x", adc_reg->adc3_bias);
    LOG_WRN("  adc_com0_ctl: %08x", adc_reg->adc_com0_ctl);
    LOG_WRN("  adc_com1_ctl: %08x", adc_reg->adc_com1_ctl);
    LOG_WRN("      VMIC_CTL: %08x", adc_reg->vmic_ctl);
    LOG_WRN("ADC_REF_LDO_CTL: %08x", sys_read32(ADC_REF_LDO_CTL));
    LOG_WRN(" AUDIOPLL0_CTL: %08x", sys_read32(AUDIO_PLL0_CTL));
    LOG_WRN(" AUDIOPLL0_DEBUG: %08x", sys_read32(AUDIOPLL0_DEBUG));
    LOG_WRN("    CMU_ADCCLK: %08x", sys_read32(CMU_ADCCLK));
    LOG_WRN("      CMU_DMIC: %08x", sys_read32(CMU_DMICCLK));
    LOG_WRN("     dma19_ctl: %08x", sys_read32(0xC001c000+0x100*19));
    LOG_WRN("   dma19_start: %08x", sys_read32(0xC001c004+0x100*19));
    LOG_WRN("   dma19_sadd0: %08x", sys_read32(0xC001c008+0x100*19));
    LOG_WRN("   dma19_dadd0: %08x", sys_read32(0xC001c010+0x100*19));
    LOG_WRN("      dma19_bc: %08x", sys_read32(0xC001c018+0x100*19));
    LOG_WRN("      dma19_rc: %08x", sys_read32(0xC001c01c+0x100*19));
}

/* @brief disable ADC FIFO by specified FIFO index */
static void __adc_fifo_disable(struct device *dev, a_adc_fifo_e idx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);

    if (ADC_FIFO_0 == idx) {
        adc_reg->fifoctl &= ~(ADC_FIFOCTL_ADF0RT | ADC_FIFOCTL_ADF0FDE | ADC_FIFOCTL_ADF0FIE);
        /* disable ADC FIFO0 access clock */
        sys_write32(sys_read32(CMU_ADCCLK) & ~CMU_ADCCLK_ADCFIFO0CLKEN, CMU_ADCCLK);
    }
}

/* @brief check all ADC FIFOs are idle */
static inline bool __adc_check_fifo_all_disable(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);

    if (adc_reg->fifoctl & ADC_FIFOCTL_ADF0RT)
        return false;

    return true;
}

/* @brief enable ADC FIFO by specified FIFO index */
static int __adc_fifo_enable(struct device *dev, audio_fifouse_sel_e sel,
                            audio_dma_width_e wd, uint8_t drq_level, a_adc_fifo_e idx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->fifoctl;

    if ((drq_level > ADC_FIFO_MAX_DRQ_LEVEL) || (drq_level == 0))
        drq_level = ADC_FIFO_DRQ_LEVEL_DEFAULT;

    if (FIFO_SEL_ASRC == sel) {
        printk("invalid fifo sel %d", sel);
        return -EINVAL;
    }

    if (ADC_FIFO_0 == idx) {
        reg &= ~0x3FFF; /* clear FIFO0 fields */

        if (FIFO_SEL_CPU == sel) /* enable IRQ */
            reg |= (ADC_FIFOCTL_ADF0FIE);
        else if (FIFO_SEL_DMA == sel) /* enable DRQ */
            reg |= (ADC_FIFOCTL_ADF0FDE);
        else if (FIFO_SEL_DSP_DMA == sel) /* enable dsp DRQ */
            reg |= (ADC_FIFOCTL_ADF0FDDE);

        reg |= ADC_FIFOCTL_ADF0OS(sel) | ADC_FIFOCTL_ADF0RT;
        if (DMA_WIDTH_16BITS == wd) /* width 0:32bits; 1:16bits */
            reg |= ADC_FIFOCTL_ADCFIFO0_DMAWIDTH;
        reg |= ADC_FIFOCTL_DRQ_LEVEL(drq_level);

        adc_reg->fifoctl = reg;

        /* enable ADC FIFO to access ADC CLOCK */
        sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_ADCFIFO0CLKEN, CMU_ADCCLK);
    }

    return 0;
}

/* @brief set the ADC FIFO DRQ level */
static int __adc_fifo_drq_level_set(struct device *dev, a_adc_fifo_e idx, uint8_t level)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->fifoctl;

    if ((level > ADC_FIFO_MAX_DRQ_LEVEL) || (level == 0))
        return -EINVAL;

    if (ADC_FIFO_0 == idx) {
        reg &= ~ADC_FIFOCTL_DRQ_LEVEL_MASK;
        reg |= ADC_FIFOCTL_DRQ_LEVEL(level);
    } else {
        return -EINVAL;
    }

    adc_reg->fifoctl = reg;

    return 0;
}

/* @brief get the ADC FIFO DRQ level */
static int __adc_fifo_drq_level_get(struct device *dev, a_adc_fifo_e idx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->fifoctl;
    int level;

    if (ADC_FIFO_0 == idx) {
        level = (reg & ADC_FIFOCTL_DRQ_LEVEL_MASK) >> ADC_FIFOCTL_DRQ_LEVEL_SHIFT;
    } else {
        level = -EINVAL;
    }

    return level;
}

/* @brief ADC digital CIC over sample rate and FIR mode setting */
static void __adc_digital_ovfs_fir_cfg(struct device *dev, uint8_t sr)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg;

    a_adc_fir_e fir;

    /* Configure the Programmable frequency response curve according with the sample rate */
    if (sr <= SAMPLE_RATE_16KHZ) {
        fir = ADC_FIR_MODE_B;
    } else if (sr < SAMPLE_RATE_96KHZ) {
        fir = ADC_FIR_MODE_A;
    } else {
        fir = ADC_FIR_MODE_C;
    }

    reg = adc_reg->adc_digctl;
    reg &= ~ADC_DIGCTL_FILTER_MD_SEL_MASK;
    reg |= ADC_DIGCTL_FILTER_MD_SEL(fir);

    adc_reg->adc_digctl = reg;
}

/* @brief ADC channel digital configuration */
static void __adc_digital_channel_cfg(struct device *dev, a_adc_ch_e ch, a_adc_ch_type_e type, bool out_en)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg0, reg1;
    uint32_t ch_digital = ADC_CHx_DIGCTL_REG(adc_reg, ch);

    reg0 = adc_reg->adc_digctl;
    reg1 = sys_read32(ch_digital);
    reg1 &= ~CH0_DIGCTL_ADOS_MASK;
    switch (ch)
    {
    case ADC_CHANNEL_0:
      reg1 |= CH1_DIGCTL_ADOS(ADC_DATA_SRC(0));
        break;
    case ADC_CHANNEL_1:
      reg1 |= CH1_DIGCTL_ADOS(ADC_DATA_SRC(1));
        break;
    case ADC_CHANNEL_2:
      reg1 |= CH1_DIGCTL_ADOS(ADC_DATA_SRC(2));
        break;
    case ADC_CHANNEL_3:
      reg1 |= CH1_DIGCTL_ADOS(ADC_DATA_SRC(3));
        break;
    default:
        LOG_ERR("invalid channel %d", ch);
    }
    //LOG_DBG("channel:%d type:%d enable:%d", ch, type, out_en);

    if (out_en) {
        /* enable FIR clock */
        sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_FIRCLKEN, CMU_ADCCLK);

        if (ADC_AMIC == type) {
            /* enable amic clock */
            sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_AMICCLKEN, CMU_ADCCLK);
            reg1 &= ~CH0_DIGCTL_MIC_SEL; /* enable ADC analog part */
        } else if (ADC_DMIC == type) {
            /* enable DMIC clock */
            sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMICCLKEN, CMU_DMICCLK);
            sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMIC01CLKEN |
                CMU_DMICCLK_DMIC23CLKEN, CMU_DMICCLK);
            reg1 |= CH0_DIGCTL_MIC_SEL; /* enable ADC  digital MIC part */
        }
        reg1 |= CH0_DIGCTL_DAT_OUT_EN; /* channel FIFO timing slot enable */
    } else {
        reg1 &= ~CH0_DIGCTL_DAT_OUT_EN;
        switch (ch)
        {
        case ADC_CHANNEL_0:
            reg0 &= ~ADC_DIGCTL_ADC0_DIG_EN; /* channel0 disable */
            break;
        case ADC_CHANNEL_1:
            reg0 &= ~ADC_DIGCTL_ADC1_DIG_EN; /* channel1 disable */
            break;
        case ADC_CHANNEL_2:
            reg0 &= ~ADC_DIGCTL_ADC2_DIG_EN; /* channel2 disable */
            break;
        case ADC_CHANNEL_3:
            reg0 &= ~ADC_DIGCTL_ADC3_DIG_EN; /* channel3 disable */
            break;
        default:
            break;
        }
        adc_reg->adc_digctl = reg0;
        /* check all channels disable */
        if ((!(reg0 & ADC_DIGCTL_ADC_DIG_MASK))) {
            sys_write32(sys_read32(CMU_ADCCLK) & ~(CMU_ADCCLK_FIRCLKEN
                | CMU_ADCCLK_AMICCLKEN ), CMU_ADCCLK);
            sys_write32(sys_read32(CMU_DMICCLK) & ~CMU_DMICCLK_DMICCLKEN, CMU_DMICCLK);
            sys_write32(sys_read32(CMU_DMICCLK) & ~(CMU_DMICCLK_DMIC01CLKEN |
                CMU_DMICCLK_DMIC23CLKEN), CMU_DMICCLK);
        }
    }

    sys_write32(reg1, ch_digital);
}

/* @brief ADC channels enable at the same time */
static void __adc_digital_channels_en(struct device *dev,
        bool ch0_en,bool ch1_en, bool ch2_en, bool ch3_en)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    struct phy_adc_drv_data *data = dev->data;
    uint32_t reg = adc_reg->adc_digctl;
    uint32_t reg1 = adc_reg->hw_trigger_ctl;

    //reg &= ~ADC_DIGCTL_ADC_DIG_MASK;
    reg1 &= ~HW_TRIGGER_ADC_CTL_INT_TO_ADC_MASK;

    if (ch0_en) {
        reg |= ADC_DIGCTL_ADC0_DIG_EN;
        reg1 |= HW_TRIGGER_ADC_CTL_INT_TO_ADC0_EN;
    }

    if (ch1_en) {
        reg |= ADC_DIGCTL_ADC1_DIG_EN;
        reg1 |= HW_TRIGGER_ADC_CTL_INT_TO_ADC1_EN;
    }

    if (ch2_en) {
        reg |= ADC_DIGCTL_ADC2_DIG_EN;
        reg1 |= HW_TRIGGER_ADC_CTL_INT_TO_ADC2_EN;
    }

    if (ch3_en) {
        reg |= ADC_DIGCTL_ADC3_DIG_EN;
        reg1 |= HW_TRIGGER_ADC_CTL_INT_TO_ADC3_EN;
    }

    if (data->hw_trigger_en)
        adc_reg->hw_trigger_ctl = reg1;
    else
        adc_reg->adc_digctl = reg;
      printk("reg:%0x,adc_digctl:%0x",reg, adc_reg->adc_digctl);
    return;
}
#if 0
/* @brief ADC HPF(High Pass Filter) audo-set configuration */
static void __adc_hpf_auto_set(struct device *dev, a_adc_ch_e ch, bool enable)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    const struct phy_adc_config_data *cfg = dev->config;
    uint32_t reg, ch_digctl = ADC_CHx_DIGCTL_REG(adc_reg, ch);
    a_hpf_time_e time = HPF_TIME_2;

    if (!enable) {
        /* disable HPF auto-set function */
        sys_write32(sys_read32(ch_digctl) & ~CH0_DIGCTL_HPF_AS_EN, ch_digctl);
        return ;
    }

    if (ADC_CHANNEL_0 == ch)
        time = PHY_DEV_FEATURE(adc0_hpf_time);
    else if (ADC_CHANNEL_1 == ch)
        time = PHY_DEV_FEATURE(adc1_hpf_time);
    else if (ADC_CHANNEL_2 == ch)
        time = PHY_DEV_FEATURE(adc2_hpf_time);
    else if (ADC_CHANNEL_3 == ch)
        time = PHY_DEV_FEATURE(adc3_hpf_time);

    reg = sys_read32(ch_digctl) & ~CH0_DIGCTL_HPF_AS_TS_MASK;
    reg |= CH0_DIGCTL_HPF_AS_TS(time);
    reg |= CH0_DIGCTL_HPF_AS_EN; /* HPF auto-set enable */

    sys_write32(reg, ch_digctl);

    //LOG_DBG("%d ch@%d HPF reg:0x%x", __LINE__, ch, sys_read32(ch_digctl));
}
#endif
/* @brief ADC HPF configuration for fast stable */
static void __adc_hpf_fast_stable(struct device *dev, uint16_t input_dev, uint8_t sample_rate)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint8_t i;
    uint32_t reg, ch_digctl = 0, en_flag = 0;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};

    if (board_audio_device_mapping(&adc_input_map)) {
        printk("invalid input device:0x%x", input_dev);
        return ;
    }

    if (adc_input_map.ch0_input != ADC_CH_DISABLE)
        en_flag |= BIT(0);

    if (adc_input_map.ch1_input != ADC_CH_DISABLE)
        en_flag |= BIT(1);

    if (adc_input_map.ch2_input != ADC_CH_DISABLE)
        en_flag |= BIT(2);

    if (adc_input_map.ch3_input != ADC_CH_DISABLE)
        en_flag |= BIT(3);

    for (i = 0; i < ADC_MAX_CHANNELS_NUMBER; i++) {
        if (en_flag & BIT(i)) {
            ch_digctl = ADC_CHx_DIGCTL_REG(adc_reg, i);
            reg = sys_read32(ch_digctl) & ~(0x7f << CH0_DIGCTL_HPF_N_SHIFT);
            reg |= CH0_DIGCTL_HPF_N(0x20);

            /* enable high frequency range and HPF function */
            // reg |= (CH0_DIGCTL_HPF_S | CH0_DIGCTL_HPFEN );

            sys_write32(reg, ch_digctl);

        }
    }
}

#if 0
/* @brief ADC HPF(High Pass Filter) enable */
static void __adc_hpf_control(struct device *dev, a_adc_ch_e ch, bool enable)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    const struct phy_adc_config_data *cfg = dev->config;
    uint32_t reg, ch_digctl = ADC_CHx_DIGCTL_REG(adc_reg, ch);
    bool is_high;
    uint8_t frequency;

    if (!enable) {
        sys_write32(sys_read32(ch_digctl) & ~CH0_DIGCTL_HPFEN, ch_digctl);
        return ;
    }

    if (ADC_CHANNEL_0 == ch) {
        is_high = PHY_DEV_FEATURE(adc0_hpf_fc_high);
        frequency = PHY_DEV_FEATURE(adc0_frequency);
    } else if (ADC_CHANNEL_1 == ch) {
        is_high = PHY_DEV_FEATURE(adc1_hpf_fc_high);
        frequency = PHY_DEV_FEATURE(adc1_frequency);
    } else if (ADC_CHANNEL_2 == ch){
        is_high = PHY_DEV_FEATURE(adc2_hpf_fc_high);
        frequency = PHY_DEV_FEATURE(adc2_frequency);
    } else {
        is_high = PHY_DEV_FEATURE(adc3_hpf_fc_high);
        frequency = PHY_DEV_FEATURE(adc3_frequency);
    }

    /* clear HPF_S and HPF_N */
    reg = sys_read32(ch_digctl) & ~(0x7f << CH0_DIGCTL_HPF_N_SHIFT);
    reg |= CH0_DIGCTL_HPF_N(frequency);

    if (is_high)
        reg |= CH0_DIGCTL_HPF_S;

    /* enable HPF */
    reg |= CH0_DIGCTL_HPFEN;

    sys_write32(reg, ch_digctl);

    //LOG_DBG("%d ch@%d HPF reg:0x%x", __LINE__, ch, sys_read32(ch_digctl));
}
#endif

/* @brief ADC channel digital gain setting */
static void __adc_digital_gain_set(struct device *dev, a_adc_ch_e ch, uint16_t gain)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg, chx_gain = ADC_CHx_GAIN_REG(adc_reg, ch);

    if (gain > ADC_DIGITAL_CH_GAIN_MAX)
        gain = ADC_DIGITAL_CH_GAIN_MAX;

    reg = sys_read32(chx_gain) & ~CH0_GAIN_GAIN_MASK;
    reg |= CH0_GAIN_GAIN(gain);

    sys_write32(reg, chx_gain);
}

#ifdef CONFIG_ADC_DMIC
/* @brief ADC digital dmic gain setting */
static void __adc_dmic_gain_set(struct device *dev, uint8_t gain)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg;

    if (gain > ADC_DIGITAL_DMIC_GAIN_MAX)
        gain = ADC_DIGITAL_DMIC_GAIN_MAX;

    reg = adc_reg->adc_digctl & ~ADC_DIGCTL_DMIC_PRE_GAIN_MASK;
    reg |= ADC_DIGCTL_DMIC_PRE_GAIN(gain);

    /* by default DMIC01 latch sequence is L firstly and then R */
#if DMIC_CH01_FLIP
    reg |= ADC_DIGCTL_DMIC01_CHS;
#endif

    /* by default DMIC23 latch sequence is L firstly and then R */
#if DMIC_CH23_FLIP
    reg |= ADC_DIGCTL_DMIC23_CHS;
#endif

    adc_reg->adc_digctl = reg;
}
#endif

/* @brief ADC VMIC control */
static void __adc_vmic_ctl_enable(struct device *dev, uint16_t input_dev)
{
    /* power-on MIC voltage */

    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    const struct phy_adc_config_data *cfg = dev->config;
    /* vmic_ctl_array
    *   - 0: disable VMICx OP
    *   - 2: bypass VMICx OP
    *   - 3: enable VMICx OP
    */
    if (cfg->vmic0_use)
    {
        adc_reg->vmic_ctl &= ~ADC_VMIC_CTL_VMIC0_EN_MASK;
        adc_reg->vmic_ctl |= ADC_VMIC_CTL_VMIC0_EN(0x3);
        adc_reg->vmic_ctl &= ~ADC_VMIC_CTL_VMIC0_VOL_MASK;
        adc_reg->vmic_ctl |= ADC_VMIC_CTL_VMIC0_VOL(CONFIG_AUDIO_ADC_0_VMIC0_VOLTAGE);
    }

    k_sleep(K_MSEC(1));

}

/* @brief ADC VMIC control */
static void __adc_vmic_ctl_disable(struct device *dev, uint16_t input_dev)
{
    /* power-off MIC voltage */
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    const struct phy_adc_config_data *cfg = dev->config;
    /* vmic_ctl_array
    *   - 0: disable VMICx OP
    *   - 2: bypass VMICx OP
    *   - 3: enable VMICx OP
    */
    if (cfg->vmic0_use)
    {
        adc_reg->vmic_ctl &= ~ADC_VMIC_CTL_VMIC0_EN_MASK;
    }
    k_sleep(K_MSEC(1));
}

/* @brief ADC channel0 analog control */
static int __adc_ch0_analog_control(struct device *dev, uint8_t inputx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->adc0_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT0P) && (inputx != ADC_CH_INPUT0NP_DIFF)
        && (inputx != ADC_CH_INPUT0N) && (inputx != ADC_CH_INPUT01P_DIFF)) {
        printk("invalid input:0x%x for ADC0", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    #ifdef INPUT_BYPASS
        reg &= ~ADCx_CTL_ADC_PREAMPEN;
        // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
        /* input differential mode */
        if ((ADC_CH_INPUT0NP_DIFF == inputx) || (ADC_CH_INPUT01P_DIFF == inputx)) {
          //if(PHY_DEV_FEATURE(adc0_prsu_en))
            //reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg &= ~ADCx_CTL_ADC_PREINR_MASK;
          if (ADC_CH_INPUT01P_DIFF == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
        else{
         adc_reg->adc0_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
                        | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(0x6);
         reg |= ADCx_CTL_ADC_PREAMPEN;
         if (ADC_CH_INPUT0N == inputx)
          reg |= ADCx_CTL_ADC_ID_SEL;
        }
    #else
        reg &= ~ADCx_CTL_ADC_PREINR_MASK;
        /* input differential mode */
        if (ADC_CH_INPUT0NP_DIFF == inputx) {
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR_DIFF);
        }
        else{
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR);//amp非差分模式
        }
        reg |= ADCx_CTL_ADC_PREAMPEN;
        reg &= ~ADCx_CTL_ADC_PESU_FUNC;
    #endif

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc0_ctl = reg;
    k_sleep(K_MSEC(50));
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc0_ctl = reg;
    return 0;
}

/* @brief ADC channel1 analog control */
static int __adc_ch1_analog_control(struct device *dev, uint8_t inputx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->adc1_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT1P) && (inputx != ADC_CH_INPUT1NP_DIFF)
      && (inputx != ADC_CH_INPUT1N) && (inputx != ADC_CH_INPUT23P_DIFF)) {
        printk("invalid input:0x%x for ADC1", inputx);
        return -EINVAL;
    }

    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    #ifdef INPUT_BYPASS
        reg &= ~ADCx_CTL_ADC_PREAMPEN;
        // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
        /* input differential mode */
        if ((ADC_CH_INPUT1NP_DIFF == inputx) || (ADC_CH_INPUT23P_DIFF == inputx)) {
          //if(PHY_DEV_FEATURE(adc1_prsu_en))
            //reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg &= ~ADCx_CTL_ADC_PREINR_MASK;
          if (ADC_CH_INPUT23P_DIFF == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
        else{
         adc_reg->adc1_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
               | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(0x6);
        reg |= ADCx_CTL_ADC_PREAMPEN;
        if (ADC_CH_INPUT1N == inputx)
          reg |= ADCx_CTL_ADC_ID_SEL;
        }
    #else
        reg &= ~ADCx_CTL_ADC_PREINR_MASK;
        /* input differential mode */
        if (ADC_CH_INPUT1NP_DIFF == inputx) {
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR_DIFF);
        }
        else{
         reg |= ADCx_CTL_ADC_INMODE;
       reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR);
        }
        reg |= ADCx_CTL_ADC_PREAMPEN;
        reg &= ~ADCx_CTL_ADC_PESU_FUNC;
    #endif

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc1_ctl = reg;
    k_sleep(K_MSEC(50));
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc1_ctl = reg;
    return 0;
}

/* @brief ADC channel2 analog control */
static int __adc_ch2_analog_control(struct device *dev, uint8_t inputx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->adc2_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT2P) && (inputx != ADC_CH_INPUT2NP_DIFF)
        && (inputx != ADC_CH_INPUT2N) && (inputx != ADC_CH_INPUT01P_DIFF)) {
        printk("invalid input:0x%x for ADC2", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    #ifdef INPUT_BYPASS
        reg &= ~ADCx_CTL_ADC_PREAMPEN;
        // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
        /* input differential mode */
        if ((ADC_CH_INPUT2NP_DIFF == inputx) || (ADC_CH_INPUT01P_DIFF == inputx)) {
          //if(PHY_DEV_FEATURE(adc2_prsu_en))
            //reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg &= ~ADCx_CTL_ADC_PREINR_MASK;
          if (ADC_CH_INPUT01P_DIFF == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
        else{
         adc_reg->adc2_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
               | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(0x6);
         reg |= ADCx_CTL_ADC_PREAMPEN;
          if (ADC_CH_INPUT2N == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
    #else
        reg &= ~ADCx_CTL_ADC_PREINR_MASK;
        /* input differential mode */
        if (ADC_CH_INPUT2NP_DIFF == inputx) {
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR_DIFF);
        }
        else{
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR);
        }
        reg |= ADCx_CTL_ADC_PREAMPEN;
        reg &= ~ADCx_CTL_ADC_PESU_FUNC;
    #endif

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc2_ctl = reg;
    k_sleep(K_MSEC(50));
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc2_ctl = reg;
    return 0;
}

/* @brief ADC channel3 analog control */
static int __adc_ch3_analog_control(struct device *dev, uint8_t inputx)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint32_t reg = adc_reg->adc3_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT3P) && (inputx != ADC_CH_INPUT3NP_DIFF)
        && (inputx != ADC_CH_INPUT3N) && (inputx != ADC_CH_INPUT23P_DIFF)) {
        printk("invalid input:0x%x for ADC3", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    #ifdef INPUT_BYPASS
        reg &= ~ADCx_CTL_ADC_PREAMPEN;
        // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
        /* input differential mode */
        if ((ADC_CH_INPUT3NP_DIFF == inputx) || (ADC_CH_INPUT23P_DIFF == inputx)) {
          //if(PHY_DEV_FEATURE(adc3_prsu_en))
            //reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg &= ~ADCx_CTL_ADC_PREINR_MASK;
          if (ADC_CH_INPUT23P_DIFF == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
        else{
         adc_reg->adc3_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
               | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
         reg |= ADCx_CTL_ADC_INMODE;
         reg |= ADCx_CTL_ADC_PREINR(0x6);
         reg |= ADCx_CTL_ADC_PREAMPEN;
          if (ADC_CH_INPUT3N == inputx)
            reg |= ADCx_CTL_ADC_ID_SEL;
        }
    #else
        reg &= ~ADCx_CTL_ADC_PREINR_MASK;
        /* input differential mode */
        if (ADC_CH_INPUT3NP_DIFF == inputx) {
          reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
          reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR_DIFF);
        }
        else{
         reg |= ADCx_CTL_ADC_INMODE;
        reg |= ADCx_CTL_ADC_PREINR(CONFIG_AUDIO_ADC_0_PRE_INR);
        }
        reg |= ADCx_CTL_ADC_PREAMPEN;
        reg &= ~ADCx_CTL_ADC_PESU_FUNC;
    #endif

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc3_ctl = reg;
    k_sleep(K_MSEC(50));
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc3_ctl = reg;
    return 0;
}

#ifdef ADC_DIGITAL_DEBUG_IN_ENABLE
static void __adc_digital_debug_in(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    /* set ADC clock divisor to '1' */
    sys_write32(sys_read32(CMU_ADCCLK) & (~0x7), CMU_ADCCLK);

    /* switch ADC debug clock to external PAD */
    // sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_ADCDEBUGEN, CMU_ADCCLK);

    /* ADC Digital debug enable */
    adc_reg->adc_digctl |= ADC_DIGCTL_ADDEN;
}
#endif

#ifdef ADC_ANALOG_DEBUG_OUT_ENABLE
static void __adc_analog_debug_out(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);

    uint32_t reg = sys_read32(DEBUGSEL) & ~DEBUGSEL_DBGSE_MASK;
    reg |= DBGSE_ADC << DEBUGSEL_DBGSE_SHIFT;
    sys_write32(reg, DEBUGSEL);

    sys_write32(sys_read32(DEBUGIE0) & (~0x107fe000), DEBUGIE0);
    sys_write32(sys_read32(DEBUGOE0) | 0x107fe000, DEBUGOE0);

    adc_reg->adc_digctl |= ADC_DIGCTL_AADEN;
}
#endif

/* @brief set the external trigger source for DAC digital start */
static int __adc_external_trigger_enable(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    struct phy_adc_drv_data *data = dev->data;

    if (trigger_src > 9) {
        printk("Invalid ADC trigger source %d", trigger_src);
        return -EINVAL;
    }

    adc_reg->hw_trigger_ctl &= ~ HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_MASK;
    adc_reg->hw_trigger_ctl |= HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL(trigger_src);

    data->hw_trigger_en = 1;

    return 0;
}

/* @brief disable the external irq signal to start ADC digital function */
static void __adc_external_trigger_disable(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    struct phy_adc_drv_data *data = dev->data;

    if (adc_reg->hw_trigger_ctl & HW_TRIGGER_ADC_CTL_INT_TO_ADC_MASK)
        adc_reg->hw_trigger_ctl &= ~HW_TRIGGER_ADC_CTL_INT_TO_ADC_MASK;

    data->hw_trigger_en = 0;
}

#if 0
/* @brief ADC fast capacitor charge function */
static void adc_fast_cap_charge(struct device *dev, uint16_t input_dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    const struct phy_adc_config_data *cfg = dev->config;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};

    if (!PHY_DEV_FEATURE(fast_cap_charge))
        return ;

#ifdef CONFIG_CFG_DRV
    struct phy_adc_drv_data *data = dev->data;
    adc_input_map.ch0_input = data->input_ch0;
    adc_input_map.ch1_input = data->input_ch1;
    adc_input_map.ch2_input = data->input_ch2;
    adc_input_map.ch3_input = data->input_ch3;
#else
    if (board_audio_device_mapping(&adc_input_map)) {
        printk("invalid input device:0x%x", input_dev);
        return ;
    }
#endif

    /* set input resistor to use 3k */
    if (ADC_CH_DISABLE != adc_input_map.ch0_input) {
        /* in single-end mode */
        if ((adc_input_map.ch0_input & ADC_CH_INPUT0NP_DIFF) != ADC_CH_INPUT0NP_DIFF) {
            adc_reg->adc0_ctl &= ~ADC0_CTL_FDBUF0_IRS_MASK;
            adc_reg->adc0_ctl |= ADC0_CTL_FDBUF0_IRS(0x7);
        }
        adc_reg->adc0_ctl &= ~ADC0_CTL_INPUT0_IRS_MASK;
        adc_reg->adc0_ctl |= ADC0_CTL_INPUT0_IRS(0x3);
        /*Enable fast charge function of input cap to ADC L/R channel 0 */
        adc_reg->adc0_ctl |= ADC0_CTL_ADC0_CAPFC_EN;
    }

    if (ADC_CH_DISABLE != adc_input_map.ch1_input) {
        /* in single-end mode */
        if ((adc_input_map.ch1_input & ADC_CH_INPUT1NP_DIFF) != ADC_CH_INPUT1NP_DIFF) {
            adc_reg->adc_ctl1 &= ~ADC1_CTL_FDBUF1_IRS_MASK;
            adc_reg->adc_ctl1 |= ADC1_CTL_FDBUF1_IRS(0x7);
        }
        adc_reg->adc_ctl1 &= ~ADC1_CTL_INPUT1_IRS_MASK;
        adc_reg->adc_ctl1 |= ADC1_CTL_INPUT1_IRS(0x3);
        /*Enable fast charge function of input cap to ADC L/R channel 1 */
        adc_reg->adc_ctl1 |= ADC1_CTL_ADC1_CAPFC_EN;
    }

    if (ADC_CH_DISABLE != adc_input_map.ch2_input) {
        /* in single-end mode */
        if ((adc_input_map.ch2_input & ADC_CH_INPUT2NP_DIFF) != ADC_CH_INPUT2NP_DIFF) {
            adc_reg->adc_ctl2 &= ~ADC2_CTL_FDBUF2_IRS_MASK;
            adc_reg->adc_ctl2 |= ADC2_CTL_FDBUF2_IRS(0x7);
        }
        adc_reg->adc_ctl2 &= ~ADC2_CTL_INPUT2_IRS_MASK;
        adc_reg->adc_ctl2 |= ADC2_CTL_INPUT2_IRS(0x3);
        /*Enable fast charge function of input cap to ADC L/R channel 2 */
        adc_reg->adc_ctl2 |= ADC2_CTL_ADC2_CAPFC_EN;
    }

    if (ADC_CH_DISABLE != adc_input_map.ch3_input) {
        /* in single-end mode */
        if ((adc_input_map.ch3_input & ADC_CH_INPUT3NP_DIFF) != ADC_CH_INPUT3NP_DIFF) {
            adc_reg->adc_ctl3 &= ~ADC3_CTL_FDBUF3_IRS_MASK;
            adc_reg->adc_ctl3 |= ADC3_CTL_FDBUF3_IRS(0x7);
        }
        adc_reg->adc_ctl3 &= ~ADC3_CTL_INPUT3_IRS_MASK;
        adc_reg->adc_ctl3 |= ADC3_CTL_INPUT3_IRS(0x3);
        /*Enable fast charge function of input cap to ADC L/R channel 3 */
        adc_reg->adc_ctl3 |= ADC3_CTL_ADC3_CAPFC_EN;
    }

    /* 3. wait for charging */
    k_sleep(K_MSEC(ADC_FAST_CAP_CHARGE_TIME_MS));

    /* disable fast charge of input CAP to ADC channels */
    if (ADC_CH_DISABLE != adc_input_map.ch0_input)
        adc_reg->adc0_ctl &= ~ADC0_CTL_ADC0_CAPFC_EN;

    if (ADC_CH_DISABLE != adc_input_map.ch1_input)
        adc_reg->adc_ctl1 &= ~ADC1_CTL_ADC1_CAPFC_EN;

    if (ADC_CH_DISABLE != adc_input_map.ch2_input)
        adc_reg->adc_ctl2 &= ~ADC2_CTL_ADC2_CAPFC_EN;

    if (ADC_CH_DISABLE != adc_input_map.ch3_input)
        adc_reg->adc_ctl3 &= ~ADC3_CTL_ADC3_CAPFC_EN;
}
#endif

/* @brief ADC input channel analog configuration */
static int adc_input_config(struct device *dev, uint16_t input_dev)
{
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};
    int ret;

    if (board_audio_device_mapping(&adc_input_map))
        return -ENOENT;

    LOG_INF("ADC channel {dev:0x%x, [0x%x, 0x%x, 0x%x, 0x%x]}",
            input_dev, adc_input_map.ch0_input, adc_input_map.ch1_input,
            adc_input_map.ch2_input, adc_input_map.ch3_input);

    // adc_fast_cap_charge(dev, input_dev);

    ret = __adc_ch0_analog_control(dev, adc_input_map.ch0_input);
    if (ret)
        return ret;

    ret = __adc_ch1_analog_control(dev, adc_input_map.ch1_input);
    if (ret)
        return ret;

    ret = __adc_ch2_analog_control(dev, adc_input_map.ch2_input);
    if (ret)
        return ret;

    ret = __adc_ch3_analog_control(dev, adc_input_map.ch3_input);
    if (ret)
        return ret;

    return 0;
}

/* @brief ADC HPF (High Pass Filter) configuration */
static void adc_hpf_config(struct device *dev, a_adc_ch_e ch, bool enable)
{
    //__adc_hpf_auto_set(dev, ch, enable);
    // __adc_hpf_control(dev, ch, enable);
    return;
}

/* @brief ADC channels enable according to the input audio device */
static int adc_channels_enable(struct device *dev, uint16_t input_dev)
{
    uint8_t ch0_input = 0, ch1_input = 0, ch2_input = 0, ch3_input = 0;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};
    if (board_audio_device_mapping(&adc_input_map)) {
        printk("invalid input device:0x%x", input_dev);
        return -ENOENT;
    }
    ch0_input = adc_input_map.ch0_input;
    ch1_input = adc_input_map.ch1_input;
    ch2_input = adc_input_map.ch2_input;
    ch3_input = adc_input_map.ch3_input;

    ADC_CHANNELS_CTL(true);

    return 0;
}

/* @brief ADC channels disable according to the input audio device */
static int adc_channels_disable(struct device *dev, uint16_t input_dev)
{
    uint8_t ch0_input = 0, ch1_input = 0, ch2_input = 0, ch3_input = 0;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};

    if (board_audio_device_mapping(&adc_input_map)) {
        printk("invalid input device:0x%x", input_dev);
        return -ENOENT;
    }

    ch0_input = adc_input_map.ch0_input;
    ch1_input = adc_input_map.ch1_input;
    ch2_input = adc_input_map.ch2_input;
    ch3_input = adc_input_map.ch3_input;

    ADC_CHANNELS_CTL(false);

    return 0;
}

/* @brief  Enable the ADC digital function */
static int adc_digital_enable(struct device *dev, uint16_t input_dev, uint8_t sample_rate)
{
  int ret;

    /* configure OVFS and FIR */
    __adc_digital_ovfs_fir_cfg(dev, sample_rate);
    // adc_fast_cap_charge(dev, input_dev);
    /* set HPF high frequency range for fast stable */
    __adc_hpf_fast_stable(dev, input_dev, sample_rate);

    ret = adc_channels_enable(dev, input_dev);
  return ret;
}

/* @brief  Disable the ADC digital function */
static void adc_digital_disable(struct device *dev, uint16_t input_dev)
{
    adc_channels_disable(dev, input_dev);
}

#ifdef CONFIG_ADC_DMIC
/* @brief Translate the DMIC gain from dB fromat to hardware register value */
static int adc_dmic_gain_translate(int16_t gain, uint8_t *dmic_gain, int16_t *dig_gain)
{
    int i;
    for (i = 0; i < ARRAY_SIZE(dmic_gain_mapping); i++) {
        if (gain <= dmic_gain_mapping[i].gain) {
            *dmic_gain = dmic_gain_mapping[i].dmic_pre_gain;
            *dig_gain = dmic_gain_mapping[i].digital_gain;
            //LOG_DBG("gain:%d map [%d %d]",
                // gain, *dmic_gain, *dig_gain);
            break;
        }
    }

    if (i == ARRAY_SIZE(dmic_gain_mapping)) {
        printk("can not find out gain map %d", gain);
        return -ENOENT;
    }

    return 0;
}
#endif

#ifdef INPUT_BYPASS
static int bypass_adc_aux_amic_gain_translate(int16_t ch_gain,
              uint8_t *a_gain, int16_t *dig_gain)
{
  int16_t d_val;
  uint8_t a_val = 0;
  d_val = *dig_gain;
  switch (CONFIG_AUDIO_ADC_0_DRSET) {
    case 1:
      if (ch_gain >= 240){
        d_val = ch_gain-240;
        a_val = 3;
      }else if (ch_gain >= 180){
        d_val = ch_gain-180;
        a_val = 4;
      }else if (ch_gain >= 120){
        d_val = ch_gain-120;
        a_val = 5;
      }else if (ch_gain >= 60){
        d_val = ch_gain-60;
        a_val = 6;
      }else{
        d_val = ch_gain;
        a_val =7;
      }
        break;
    case 0:
      if (ch_gain >= 180){
        d_val = ch_gain-180;
        a_val = 3;
      }else if (ch_gain >= 120){
        d_val = ch_gain-120;
        a_val = 4;
      }else if (ch_gain >= 60){
        d_val = ch_gain-60;
        a_val = 5;
      }else if (ch_gain >= 0){
        d_val = ch_gain;
        a_val = 6;
      }else{
        d_val = ch_gain + 60;
        a_val =7;
      }
      break;
    default:
        LOG_WRN("DARSEL config err");
        break;
  }
  d_val = VOL_DB_TO_INDEX(d_val * 100);
  if (d_val > 0)
    d_val = d_val + 0x200;
  else{
    d_val = -d_val;
    d_val = 0x200 - d_val;
  }
  *a_gain = a_val;
  *dig_gain = d_val;
  LOG_INF("a_gain:%d,dig_gain:0x%0x", *a_gain, *dig_gain);
  return 0;
}

static int bypass_adc_input_gain_set(struct device *dev, a_adc_ch_e ch,
            uint8_t a_gain)
{
  struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
  uint32_t reg, adc_ctl = ADCx_CTL_REG(adc_reg, ch);
  reg = sys_read32(adc_ctl);
  adc_reg->adc_com0_ctl |= ADC_COM0_CTL_DARSEL(CONFIG_AUDIO_ADC_0_DRSET);
  adc_reg->adc_com1_ctl |= ADC_COM1_CTL_DARSEL(CONFIG_AUDIO_ADC_0_DRSET);
  reg &= ~ADCx_CTL_ADC_INRSEL_MASK;
  reg |= ADCx_CTL_ADC_INRSEL(a_gain);
  sys_write32(reg, adc_ctl);
  return 0;
}
#endif

#ifdef INPUT_AMP
static int amp_adc_aux_amic_gain_translate(int16_t ch_gain,
              uint8_t *a_gain, int16_t *dig_gain, uint8_t mode)
{
  int16_t d_val = 0;
  uint8_t a_val = 0;
  if (mode == 0)
    ch_gain = ch_gain + 120;//单端 less 6db，and preinr=0x2,再减6db
  while(ch_gain >= 5){
    a_val++;
    ch_gain = ch_gain -5;
  }
  d_val = ch_gain;
  d_val = VOL_DB_TO_INDEX(d_val * 100);
  if (d_val > 0)
    d_val = d_val + 0x200;
  else{
    d_val = -d_val;
    d_val = 0x200 - d_val;
  }
  *a_gain = a_val;
  *dig_gain = d_val;
  printk("amp mode a_gain:0x%0x,dig_gain:0x%0x", *a_gain, *dig_gain);
  return 0;
}

/* @brief ADC input analog gain test chip diff setting */
static int amp_adc_input_gain_set(struct device *dev, a_adc_ch_e ch,
            uint8_t a_gain)
{
  struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
  uint32_t ana_gain_ctl = ADCx_ANA_GAIN_CTL_REG(adc_reg, ch);
  uint32_t reg;
  reg = sys_read32(ana_gain_ctl);
  reg &= ~ADC0_ANA_GAIN_CTL_ADC_PREVOL_MASK;
  reg |= ADC0_ANA_GAIN_CTL_ADC_PREVOL(a_gain);
  sys_write32(reg, ana_gain_ctl);
  return 0;
}
#endif

/* @brief ADC config channel0 gain */
static int adc_ch0_gain_config(struct device *dev, uint8_t ch_input, int16_t ch_gain)
{
    uint8_t a_gain;
    uint16_t dig_gain;
    #ifdef INPUT_BYPASS
    if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input)){
        bypass_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain);
        bypass_adc_input_gain_set(dev, ADC_CHANNEL_0, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_0, dig_gain);
    }
    #endif
    #ifdef INPUT_AMP
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT0NP_DIFF != ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 0);
        }
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT0NP_DIFF == ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 1);
        }
        amp_adc_input_gain_set(dev, ADC_CHANNEL_0, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_0, dig_gain);
    #endif
    return 0;
}

/* @brief ADC config channel1 gain */
static int adc_ch1_gain_config(struct device *dev, uint8_t ch_input, int16_t ch_gain)
{
    uint8_t a_gain;
    uint16_t dig_gain;
    #ifdef INPUT_BYPASS
    if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input)){
        bypass_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain);
        bypass_adc_input_gain_set(dev, ADC_CHANNEL_1, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_1, dig_gain);
    }
    #endif
    #ifdef INPUT_AMP
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT1NP_DIFF != ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 0);
        }
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT1NP_DIFF == ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 1);
        }
        amp_adc_input_gain_set(dev, ADC_CHANNEL_1, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_1, dig_gain);
    #endif
    return 0;
}

/* @brief ADC config channel2 gain */
static int adc_ch2_gain_config(struct device *dev, uint8_t ch_input, int16_t ch_gain)
{
    uint8_t a_gain;
    uint16_t dig_gain;
    #ifdef INPUT_BYPASS
    if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input)){
        bypass_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain);
        bypass_adc_input_gain_set(dev, ADC_CHANNEL_2, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_2, dig_gain);
    }
    #endif
    #ifdef INPUT_AMP
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT2NP_DIFF != ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 0);
        }
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT2NP_DIFF == ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 1);
        }
        amp_adc_input_gain_set(dev, ADC_CHANNEL_2, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_2, dig_gain);
    #endif
    return 0;
}

/* @brief ADC config channel3 gain */
static int adc_ch3_gain_config(struct device *dev, uint8_t ch_input, int16_t ch_gain)
{
    uint8_t a_gain;
    uint16_t dig_gain;
    #ifdef INPUT_BYPASS
    if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input)){
        bypass_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain);
        bypass_adc_input_gain_set(dev, ADC_CHANNEL_3, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_3, dig_gain);
    }
    #endif
    #ifdef INPUT_AMP
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT3NP_DIFF != ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 0);
        }
      if ((ADC_CH_DISABLE != ch_input) && (ADC_CH_DMIC != ch_input) &&
          (ADC_CH_INPUT3NP_DIFF == ch_input)) {
          amp_adc_aux_amic_gain_translate(ch_gain, &a_gain, &dig_gain, 1);
        }
        amp_adc_input_gain_set(dev, ADC_CHANNEL_3, a_gain);
        __adc_digital_gain_set(dev, ADC_CHANNEL_3, dig_gain);
    #endif
    return 0;
}

static int  adc_gain_user_config(struct device *dev,  uint8_t channel,
                              int16_t again, int32_t dgain)
{
  uint8_t a_gain = 0;

  if(!CONFIG_AUDIO_ADC_0_DRSET)
  {
    switch (again)
    {
    case 180:
      a_gain = 3;
      break;
    case 120:
      a_gain = 4;
      break;
    case 60:
      a_gain = 5;
      break;
    case 0:
      a_gain = 6;
      break;
    case -60:
      a_gain = 7;
      break;
    default:
      break;
    }
  }else{
    switch (again)
    {
    case 240:
      a_gain = 3;
      break;
    case 180:
      a_gain = 4;
      break;
    case 120:
      a_gain = 5;
      break;
    case 60:
      a_gain = 6;
      break;
    case 0:
      a_gain = 7;
      break;
    default:
      break;
    }
  }
  dgain = VOL_DB_TO_INDEX(dgain * 100);
  if (dgain > 0)
    dgain = dgain + 0x200;
  else{
    dgain = -dgain;
    dgain = 0x200 - dgain;
  }
  LOG_INF("ADC channel gain {%d, 0x%x, 0x%x}",
            channel, a_gain, dgain);
  bypass_adc_input_gain_set(dev, channel, a_gain);
  __adc_digital_gain_set(dev, channel, dgain);
  return 0;
}

/* @brief ADC gain configuration */
static int adc_gain_config(struct device *dev, uint16_t input_dev, adc_gain *gain)
{
    uint8_t ch0_input, ch1_input, ch2_input, ch3_input;
    const struct phy_adc_config_data *cfg = dev->config;
    #ifdef CONFIG_ADC_DMIC
    int16_t dig_gain;
    #endif
    int16_t ch0_gain = 0, ch1_gain = 0, ch2_gain = 0, ch3_gain = 0;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};

    if (board_audio_device_mapping(&adc_input_map))
        return -ENOENT;

    ch0_input = adc_input_map.ch0_input;
    ch1_input = adc_input_map.ch1_input;
    ch2_input = adc_input_map.ch2_input;
    ch3_input = adc_input_map.ch3_input;
    /* gain set when input channel enabled */
    if (ADC_CH_DISABLE != ch0_input)
        ch0_gain = gain->ch_gain[0];

    if (ADC_CH_DISABLE != ch1_input)
        ch1_gain = gain->ch_gain[1];

    if (ADC_CH_DISABLE != ch2_input)
        ch2_gain = gain->ch_gain[2];

    if (ADC_CH_DISABLE != ch3_input)
        ch3_gain = gain->ch_gain[3];

    LOG_INF("ADC channel gain {%d, %d, %d, %d}",
            ch0_gain, ch1_gain, ch2_gain, ch3_gain);

#ifdef CONFIG_ADC_DMIC
    ADC_DMIC_GAIN_CFG(0);
    ADC_DMIC_GAIN_CFG(1);
    ADC_DMIC_GAIN_CFG(2);
    ADC_DMIC_GAIN_CFG(3);
#endif

    /* prsu is 6db minus than diff mode */
    if(PHY_DEV_FEATURE(adc0_prsu_en))
        ch0_gain += 60;
    if(PHY_DEV_FEATURE(adc1_prsu_en))
        ch1_gain += 60;
    if(PHY_DEV_FEATURE(adc2_prsu_en))
        ch2_gain += 60;
    if(PHY_DEV_FEATURE(adc3_prsu_en))
        ch3_gain += 60;

    /* config channel0 gain */
    adc_ch0_gain_config(dev, ch0_input, ch0_gain);

    /* config channel1 gain */
    adc_ch1_gain_config(dev, ch1_input, ch1_gain);

    /* config channel2 gain */
    adc_ch2_gain_config(dev, ch2_input, ch2_gain);

    /* config channel3 gain */
    adc_ch3_gain_config(dev, ch3_input, ch3_gain);
    k_sleep(K_MSEC(20));
    return 0;
}

/* @brief ADC sample rate config */
static int adc_sample_rate_set(struct device *dev, audio_sr_sel_e sr_khz)
{
  struct phy_adc_drv_data *data = dev->data;
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    int ret;
    uint8_t div, fir_div, dmic_div, amic_ovfs, dmic_ovfs;
    uint8_t series, pll_index;
    uint32_t reg;
    uint16_t mclk = MCLK_256FS;

    /* Get audio PLL setting  */\
    /* ADC clock source is fixed 256FS */
    ret = audio_get_pll_setting(sr_khz, mclk, &div, &fir_div,
                &dmic_div, &amic_ovfs, &dmic_ovfs, &series);
    if (ret) {
        //LOG_DBG("get pll setting error:%d", ret);
        return ret;
    }

    /* Check the pll usage and then config */
    ret = audio_pll_check_config(series, &pll_index);
    if (ret) {
        //LOG_DBG("check pll config error:%d", ret);
        return ret;
    }

    reg = sys_read32(CMU_ADCCLK) & ~(CMU_ADCCLK_FIRCLKDIV_MASK |
    CMU_ADCCLK_ADCCLKDIV_MASK);

    /* Select pll0 or pll1 */
    reg &= ~(0x1 << CMU_ADCCLK_ADCCLKSRC);
    reg |= (pll_index & 0x1) << CMU_ADCCLK_ADCCLKSRC;

    /*设置adc和adc fir分屏*/
    reg |= (CMU_ADCCLK_ADCCLKDIV(div)) | (CMU_ADCCLK_FIRCLKDIV(fir_div));

    /*dmic div,amic div由内部实现*/
    sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMICOVFS(dmic_div), CMU_DMICCLK);
    /* AMIC CIC OVER SAMPLE  RATE SELECT */
    adc_reg->adc_digctl &= ~ADC_DIGCTL_AMIC_OVFS_MASK;
    adc_reg->adc_digctl |= ADC_DIGCTL_AMIC_OVFS(amic_ovfs);

    /* DMIC CIC OVER SAMPLE  RATE SELECT */
    adc_reg->adc_digctl &= ~ADC_DIGCTL_DMIC_OVFS_MASK;
    adc_reg->adc_digctl |= ADC_DIGCTL_DMIC_OVFS(dmic_ovfs);


    //LOG_DBG("sr:%d pll_index:%d \n", sr_khz, pll_index);

  data->audio_pll_index = pll_index;

    sys_write32(reg, CMU_ADCCLK);

    return 0;
}

/* @brief Get the sample rate from the ADC config */
static int adc_sample_rate_get(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint8_t div, fir_div, dmic_div, amic_ovfs, dmic_ovfs;
    uint8_t pll_index;
    uint32_t reg;
    pll_index = ( sys_read32(CMU_DMICCLK)) & (0x1 << CMU_ADCCLK_ADCCLKSRC);
    ARG_UNUSED(dev);

    reg = sys_read32(CMU_ADCCLK);
    div = (reg & CMU_ADCCLK_ADCCLKDIV_MASK) << CMU_ADCCLK_ADCCLKDIV_SHIFT;
    fir_div = (reg & CMU_ADCCLK_FIRCLKDIV_MASK) << CMU_ADCCLK_FIRCLKDIV_SHIFT;
    dmic_div = sys_read32(CMU_DMICCLK) & CMU_DMICCLK_DMICOVFS_MASK <<
                CMU_DMICCLK_DMICOVFS_SHIFT;
    amic_ovfs = (adc_reg->adc_digctl & ADC_DIGCTL_AMIC_OVFS_MASK) <<
                    ADC_DIGCTL_AMIC_OVFS_SHIFT;
    dmic_ovfs = (adc_reg->adc_digctl & ADC_DIGCTL_DMIC_OVFS_MASK) <<
                    ADC_DIGCTL_DMIC_OVFS_SHIFT;
    return audio_get_pll_sample_rate(MCLK_256FS, div, fir_div,
    dmic_div, amic_ovfs, dmic_ovfs, pll_index);
}

/* @brief Get the AUDIO_PLL APS used by ADC */
static int adc_get_pll_aps(struct device *dev, audio_aps_mode_e mode)
{
    uint32_t reg;
    uint8_t pll_index;

    ARG_UNUSED(dev);

    reg = sys_read32(CMU_ADCCLK);
    pll_index = (reg & (1 << CMU_ADCCLK_ADCCLKSRC)) >> CMU_ADCCLK_ADCCLKSRC;

    return audio_pll_get_aps((a_pll_type_e)pll_index, mode);
}

/* @brief Set the AUDIO_PLL APS used by ADC */
static int adc_set_pll_aps(struct device *dev, audio_aps_mode_e mode,
                            audio_aps_level_e level)
{
    uint32_t reg;
    uint8_t pll_index;

    ARG_UNUSED(dev);

    reg = sys_read32(CMU_ADCCLK);
    pll_index = (reg & (1 << CMU_ADCCLK_ADCCLKSRC)) >> CMU_ADCCLK_ADCCLKSRC;

    return audio_pll_set_aps((a_pll_type_e)pll_index, mode, level);
}

/* @brief Set the AUDIO_PLL index that used by ADC */
static int adc_get_pll_index(struct device *dev, uint8_t *idx)
{
    uint32_t reg;

    ARG_UNUSED(dev);

    reg = sys_read32(CMU_ADCCLK);
    *idx = (reg & (1 << CMU_ADCCLK_ADCCLKSRC)) >> CMU_ADCCLK_ADCCLKSRC;

    return 0;
}

/* @brief ADC FIFO DRQ level set by input device */
static int adc_fifo_drq_level_set(struct device *dev, uint8_t level)
{
    return __adc_fifo_drq_level_set(dev, ADC_FIFO_0, level);
}

/* @brief ADC FIFO DRQ level get by input device */
static int adc_fifo_drq_level_get(struct device *dev, uint8_t *level)
{
    int ret;

    ret = __adc_fifo_drq_level_get(dev, ADC_FIFO_0);
    if (ret < 0) {
        printk("Failed to get ADC FIFO DRQ level err=%d", ret);
        return ret;
    }

    *level = ret;

    //LOG_DBG("ADC DRQ level %d", *level);

    return 0;
}

/* @brief ADC FIFO enable on the basic of the input audio device usage */
static int adc_fifo_enable(struct device *dev, ain_param_t *in_param)
{
    audio_dma_width_e wd = (in_param->channel_width != CHANNEL_WIDTH_16BITS)
                            ? DMA_WIDTH_32BITS : DMA_WIDTH_16BITS;

    __adc_fifo_disable(dev, ADC_FIFO_0);
    return __adc_fifo_enable(dev, in_param->output_to, wd,
                            ADC_FIFO_DRQ_LEVEL_DEFAULT, ADC_FIFO_0);

    return 0;
}

/* @brief ADC FIFO enable on the basic of the input audio device usage */
static int adc_fifo_disable(struct device *dev)
{
    __adc_fifo_disable(dev, ADC_FIFO_0);

    return 0;
}

/* @brief ADC BIAS setting for power saving */
static void adc_bias_setting(struct device *dev, uint16_t input_dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    uint8_t i;
    uint32_t reg;
    uint32_t adc_bias = 0, en_flag = 0;
    audio_input_map_t adc_input_map = {.audio_dev = input_dev,};

    if (board_audio_device_mapping(&adc_input_map)) {
        LOG_ERR("invalid input device:0x%x", input_dev);
        return ;
    }

    if (adc_input_map.ch0_input != ADC_CH_DISABLE)
        en_flag |= BIT(0);

    if (adc_input_map.ch1_input != ADC_CH_DISABLE)
        en_flag |= BIT(1);

    if (adc_input_map.ch2_input != ADC_CH_DISABLE)
        en_flag |= BIT(2);

    if (adc_input_map.ch3_input != ADC_CH_DISABLE)
        en_flag |= BIT(3);

    for (i = 0; i < ADC_MAX_CHANNELS_NUMBER; i++) {
        if (en_flag & BIT(i)) {
            adc_bias = ADCx_BIAS_REG(adc_reg, i);
            sys_write32(ADC_BIAS_CONFIG, adc_bias);
            reg = sys_read32(adc_bias);
            #ifdef INPUT_BYPASS
            reg |= ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP;
            #else
            reg &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
                        | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
            #endif
            sys_write32(reg, adc_bias);
            LOG_INF("seting adc_%d bias\n", i);
        }
    }
    // k_sleep(K_MSEC(20));

    adc_reg->adc_com0_ctl &= ~ADC_COMx_MASK;
    adc_reg->adc_com1_ctl &= ~ADC_COMx_MASK;
    adc_reg->adc_com0_ctl |= ADC_COMx_CONFIG;
    adc_reg->adc_com1_ctl |= ADC_COMx_CONFIG;
}

/* @brief Power control(enable or disable) by ADC LDO */
static void adc_ldo_power_control(struct device *dev, bool enable)
{
    ARG_UNUSED(dev);

    uint32_t reg = sys_read32(AUDIO_REF_LDO_CTL);
    if (enable) {
        /* AULDO pull down current control */
        reg &= ~ADC_REF_LDO_CTL_AULDO_EN_MASK;
        reg |= ADC_REF_LDO_CTL_AULDO_EN(0x3);
        sys_write32(reg, AUDIO_REF_LDO_CTL);
    } else {
        reg &= ~ADC_REF_LDO_CTL_AULDO_EN_MASK;
        sys_write32(reg, AUDIO_REF_LDO_CTL);
    }
    LOG_INF("enable:%d,reg:%08x,AUDIO_REF_LDO_CTL:%08x", enable, reg, sys_read32(AUDIO_REF_LDO_CTL));

}

/* @brief ADC physical level enable procedure */
static int phy_adc_enable(struct device *dev, void *param)
{
    const struct phy_adc_config_data *cfg = dev->config;
    ain_param_t *in_param = (ain_param_t *)param;
    adc_setting_t *adc_setting = in_param->adc_setting;
    int ret;

    if ((!in_param) || (!adc_setting)
        || (!in_param->sample_rate)) {
        printk("Invalid parameters");
        return -EINVAL;
    }
    #ifdef CONFIG_ADC_DMIC
    int err;
    err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
    #endif
    if (in_param->channel_type != AUDIO_CHANNEL_ADC) {
        printk("Invalid channel type %d", in_param->channel_type);
        return -EINVAL;
    }
    /* enable adc clock */
    acts_clock_peripheral_enable(cfg->clk_id);
    /* enable adc ldo */
    adc_ldo_power_control(dev, true);

    // __adc_vmic_ctl_init(dev);

    __adc_vmic_ctl_enable(dev, adc_setting->device);

    /* audio_pll and adc clock setting */
    if (adc_sample_rate_set(dev, in_param->sample_rate)) {
        printk("Failed to config sample rate %d", in_param->sample_rate);
        return -ESRCH;
    }

    /* ADC gain setting */
    ret = adc_gain_config(dev, adc_setting->device, &adc_setting->gain);
    if (ret) {
        printk("ADC gain config error %d", ret);
        goto err;
    }
    /* ADC FIFO enable */
    ret = adc_fifo_enable(dev, in_param);
    if (ret)
        return ret;

    /* ADC digital enable */
    ret = adc_digital_enable(dev, adc_setting->device,
                        in_param->sample_rate);
    if (ret) {
        printk("ADC digital enable error %d", ret);
        goto err;
    }

#ifdef ADC_DIGITAL_DEBUG_IN_ENABLE
    __adc_digital_debug_in(dev);
#endif

#ifdef ADC_ANALOG_DEBUG_OUT_ENABLE
    __adc_analog_debug_out(dev);
#endif

    /* set ADC BIAS */
    adc_bias_setting(dev, adc_setting->device);

    /* ADC analog input enable */
    ret = adc_input_config(dev, adc_setting->device);
    if (ret) {
        printk("ADC input config error %d", ret);
        goto err;
    }

    return ret;

err:
    adc_fifo_disable(dev);
    return ret;
}

/* @brief ADC physical level disable procedure */
static int phy_adc_disable(struct device *dev, void *param)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    struct phy_adc_drv_data *data = dev->data;
    uint16_t input_dev = *(uint16_t *)param;

    printk("disable input device:0x%x", input_dev);

    __adc_external_trigger_disable(dev);

    /* DAC FIFO reset */
    adc_fifo_disable(dev);

    if (__adc_check_fifo_all_disable(dev)) {
        adc_digital_disable(dev, input_dev);
        if (!data->anc_en) {
            adc_reg->adc0_ctl = 0;
            adc_reg->adc1_ctl = 0;
        }
        adc_reg->adc2_ctl = 0;
        adc_reg->adc3_ctl = 0;

        /* TODO: check DAC depends on ADC issue */
        /*if (!data->anc_en)
            acts_clock_peripheral_disable(cfg->clk_id);*/

        data->hw_trigger_en = 0;

        /* disable VMIC power */
        if (!data->anc_en) {
            __adc_vmic_ctl_disable(dev, input_dev);

            /* disable ADC LDO */
            adc_ldo_power_control(dev, false);

      // acts_clock_peripheral_disable(cfg->clk_id);
      audio_pll_unset(data->audio_pll_index);
      #ifdef CONFIG_ADC_DMIC
      int err;
      const struct phy_adc_config_data *cfg = dev->config;
      err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_SLEEP);
      if (err < 0) {
          return err;
      }
      #endif
        }
    }

    return 0;
}

/* @brief Get the ADC DMA information */
static int adc_get_dma_info(struct device *dev, struct audio_in_dma_info *info)
{
    const struct phy_adc_config_data *cfg = dev->config;

    /* use ADC FIFO0 */
    info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
    info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
    info->dma_info.dma_id = cfg->dma_fifo0.dma_id;

    return 0;
}

static int adc_channels_start(struct device *dev, struct aduio_in_adc_en *ctl)
{
    uint8_t i;
    bool ch0_en = false, ch1_en = false, ch2_en = false, ch3_en = false;
    audio_input_map_t adc_input_map = {0};

    if (ctl->input_dev_num > ADC_FIFO_MAX_NUMBER) {
        printk("invalid input device number:%d", ctl->input_dev_num);
        return -EINVAL;
    }

    for (i = 0; i < ctl->input_dev_num; i++) {
        printk("start audio device 0x%x\n", ctl->input_dev_array[i]);
        adc_input_map.audio_dev = ctl->input_dev_array[i];

        if (board_audio_device_mapping(&adc_input_map))
            return -ENOENT;

        if (ADC_CH_DISABLE != adc_input_map.ch0_input)
            ch0_en = true;
        if (ADC_CH_DISABLE != adc_input_map.ch1_input)
            ch1_en = true;
        if (ADC_CH_DISABLE != adc_input_map.ch2_input)
            ch2_en = true;
        if (ADC_CH_DISABLE != adc_input_map.ch3_input)
            ch3_en = true;
    }
    printk("ch0_en:%d,ch1_en:%d, ch2_en:%d, ch3_en:%d)\n",\
                ch0_en, ch1_en, ch2_en, ch3_en);
    __adc_digital_channels_en(dev, ch0_en, ch1_en, ch2_en, ch3_en);

    return 0;
}

/* @brief check ADC is busy or not */
static bool adc_is_busy(struct device *dev)
{
    struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
    struct phy_adc_drv_data *data = dev->data;
    bool is_busy = false;

    if (data->anc_en)
        is_busy = true;

    if (adc_reg->adc_digctl & ADC_DIGCTL_ADC_DIG_MASK)
        is_busy = true;

    return is_busy;
}

/* @brief ADC ANC configuration */
static int adc_anc_control(struct device *dev, adc_anc_ctl_t *ctl)
{
    return 0;
}

/* @brief ADC AEC configuration */
static int adc_aec_config(struct device *dev, bool is_en)
{
  struct acts_audio_adc *adc_reg = get_adc_reg_base(dev);
  uint8_t aec_sel = 0, pull_down = 0;
#if defined(CONFIG_AUDIO_ADC_0_AEC_SEL)
  aec_sel = CONFIG_AUDIO_ADC_0_AEC_SEL;
#endif

#if defined(CONFIG_AUDIO_ADC_0_MIX_PULL_DOWN)
  pull_down = CONFIG_AUDIO_ADC_0_MIX_PULL_DOWN;
#endif
    printk("adc_aec_config_en:%d,aec_sel=%d\n", is_en, aec_sel);
  if (is_en) {
    /* HW AEC only support ADC0/1/2/3 */
    if (aec_sel == 0) {
      adc_hpf_config(dev, ADC_CHANNEL_0, 1);
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_0, ADC_AMIC, 1);
            adc_bias_setting(dev, ADC_CH_INPUT0P);
      __adc_ch0_analog_control(dev, ADC_CH_INPUT0P);
            __adc_digital_channels_en(dev, true, false, false, false);
      adc_ch2_gain_config(dev, ADC_CH_INPUT0P, 0);

      adc_reg->adc0_ctl |= ADCx_CTL_ADC_PA2ADEN;

      if (pull_down)
        adc_reg->adc0_ctl |= ADCx_CTL_ADC_PA2ADPD;

          adc_reg->adc_digctl |= ADC_DIGCTL_ADC0_DIG_EN;
      __adc_hpf_fast_stable(dev, ADC_CHANNEL_0, SAMPLE_RATE_16KHZ);
    } else if (aec_sel == 1) {
      adc_hpf_config(dev, ADC_CHANNEL_1, 1);
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_1, ADC_AMIC, 1);
             adc_bias_setting(dev, ADC_CH_INPUT1P);
      __adc_ch1_analog_control(dev, ADC_CH_INPUT1P);
            __adc_digital_channels_en(dev, false, true, false, false);
      adc_ch2_gain_config(dev, ADC_CH_INPUT1P, 0);

      adc_reg->adc1_ctl |= ADCx_CTL_ADC_PA2ADEN;

      if (pull_down)
        adc_reg->adc1_ctl |= ADCx_CTL_ADC_PA2ADPD;

      adc_reg->adc_digctl |= ADC_DIGCTL_ADC1_DIG_EN;
      __adc_hpf_fast_stable(dev, ADC_CHANNEL_1, SAMPLE_RATE_16KHZ);
    } else if (aec_sel == 2) {
      adc_hpf_config(dev, ADC_CHANNEL_2, 1);
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_2, ADC_AMIC, 1);
            adc_bias_setting(dev, ADC_CH_INPUT2NP_DIFF);
      __adc_ch2_analog_control(dev, ADC_CH_INPUT2NP_DIFF);
            __adc_digital_channels_en(dev, false, false, true, false);
      adc_ch2_gain_config(dev, ADC_CH_INPUT2NP_DIFF, 0);

      adc_reg->adc2_ctl |= ADCx_CTL_ADC_PA2ADEN;

      if (pull_down)
        adc_reg->adc2_ctl |= ADCx_CTL_ADC_PA2ADPD;

      adc_reg->adc_digctl |= ADC_DIGCTL_ADC3_DIG_EN;
      __adc_hpf_fast_stable(dev, ADC_CHANNEL_3, SAMPLE_RATE_16KHZ);
    } else if (aec_sel == 3) {
      adc_hpf_config(dev, ADC_CHANNEL_3, 1);
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_3, ADC_AMIC, 1);
            adc_bias_setting(dev, ADC_CH_INPUT3NP_DIFF);
      __adc_ch3_analog_control(dev, ADC_CH_INPUT3NP_DIFF);
            __adc_digital_channels_en(dev, false, false, false, true);
      adc_ch3_gain_config(dev, ADC_CH_INPUT3NP_DIFF, 0);

      adc_reg->adc3_ctl |= ADCx_CTL_ADC_PA2ADEN;

      if (pull_down)
        adc_reg->adc3_ctl |= ADCx_CTL_ADC_PA2ADPD;

      adc_reg->adc_digctl |= ADC_DIGCTL_ADC3_DIG_EN;
      __adc_hpf_fast_stable(dev, ADC_CHANNEL_3, SAMPLE_RATE_16KHZ);
    } else {
      printk("Invalid HW AEC channel select:%d", aec_sel);
      return -EINVAL;
    }
  } else {
    if (aec_sel == 0) {
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_0, ADC_AMIC, 0);
      adc_reg->adc0_ctl = 0;
    } else if (aec_sel == 1) {
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_1, ADC_AMIC, 0);
      adc_reg->adc1_ctl = 0;
    } else if (aec_sel == 2) {
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_2, ADC_AMIC, 0);
      adc_reg->adc2_ctl = 0;
        } else if (aec_sel == 3) {
      __adc_digital_channel_cfg(dev, ADC_CHANNEL_3, ADC_AMIC, 0);
      adc_reg->adc3_ctl = 0;
    }
  }

  return 0;
}

/* @brief ADC ioctl commands */
static int phy_adc_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    struct phy_adc_drv_data *data = dev->data;
    int ret = 0;

    switch (cmd) {
    case PHY_CMD_DUMP_REGS:
    {
        adc_dump_register(dev);
        break;
    }
    case PHY_CMD_GET_AIN_DMA_INFO:
    {
        ret = adc_get_dma_info(dev, (struct audio_in_dma_info *)param);
        break;
    }
    case PHY_CMD_ADC_DIGITAL_ENABLE:
    {
        ret = adc_channels_start(dev, (struct aduio_in_adc_en *)param);
        break;
    }
    case PHY_CMD_ADC_GAIN_CONFIG:
    {
        adc_setting_t *setting = (adc_setting_t *)param;
        ret = adc_gain_config(dev, setting->device, &setting->gain);
        break;
    }
    case PHY_CMD_ADC_GAIN_USER_CONFIG:
    {
        adc_gain_user *setting = (adc_gain_user *)param;
        ret = adc_gain_user_config(dev, setting->channel, setting->again, setting->dgain);
        break;
    }
    case AIN_CMD_GET_SAMPLERATE:
    {
        ret = adc_sample_rate_get(dev);
        if (ret < 0) {
            printk("Failed to get ADC sample rate err=%d", ret);
            return ret;
        }
        *(audio_sr_sel_e *)param = (audio_sr_sel_e)ret;
        ret = 0;
        break;
    }
    case AIN_CMD_SET_SAMPLERATE:
    {
        audio_sr_sel_e val = *(audio_sr_sel_e *)param;
        ret = adc_sample_rate_set(dev, val);
        if (ret) {
            printk("Failed to set ADC sample rate err=%d", ret);
            return ret;
        }
        break;
    }
    case AIN_CMD_GET_APS:
    {
        audio_aps_mode_e mode = *(audio_aps_mode_e *)param;
        ret = adc_get_pll_aps(dev, mode);
        if (ret < 0) {
            printk("Failed to get audio pll APS err=%d", ret);
            return ret;
        }
        *(audio_aps_level_e *)param = (audio_aps_level_e)ret;
        ret = 0;
        break;
    }
    case AIN_CMD_SET_APS:
    {
        aps_seting_param aps_param = *(aps_seting_param *)param;
        audio_aps_mode_e mode = aps_param.aps_mode;
        audio_aps_level_e level = aps_param.aps_level;
        ret = adc_set_pll_aps(dev, mode, level);
        if (ret) {
            printk("Failed to set audio pll APS err=%d", ret);
            return ret;
        }
        //LOG_DBG("set new aps level %d", level);
        break;
    }
    case PHY_CMD_GET_AUDIOPLL_IDX:
    {
        ret = adc_get_pll_index(dev, (uint8_t *)param);
        break;
    }
    case PHY_CMD_FIFO_DRQ_LEVEL_GET:
    {
        uint32_t fifo_cmd = *(uint32_t *)param;
        uint16_t input_dev = PHY_GET_FIFO_CMD_INDEX(fifo_cmd);
        uint8_t level;

        ret = adc_fifo_drq_level_get(dev, &level);
        if (ret < 0)
            return ret;

        *(uint32_t *)param = PHY_FIFO_CMD(input_dev, level);
        ret = 0;

        break;
    }
    case PHY_CMD_FIFO_DRQ_LEVEL_SET:
    {
        uint32_t fifo_cmd = *(uint32_t *)param;
        uint8_t level = PHY_GET_FIFO_CMD_VAL(fifo_cmd);

        ret = adc_fifo_drq_level_set(dev, level);

        break;
    }
    case AIN_CMD_SET_ADC_TRIGGER_SRC:
    {
        uint8_t src = *(uint8_t *)param;
        ret = __adc_external_trigger_enable(dev, src);
        break;
    }
    case AIN_CMD_ANC_CONTROL:
    {
        adc_anc_ctl_t *ctl = (adc_anc_ctl_t *)param;
        ret = adc_anc_control(dev, ctl);
        break;
    }
    case PHY_CMD_IS_ADC_BUSY:
    {
        *(uint8_t *)param = (uint8_t)adc_is_busy(dev);
        break;
    }
  case AIN_CMD_AEC_CONTROL:
  {
    bool en = *(bool *)param;
    ret = adc_aec_config(dev, en);
    break;
  }
    case AIN_CMD_FILTER_MD_SEL_CONTROL:
    {
        a_adc_fir_e adc_fir = (a_adc_fir_e)(*(uint8_t *)param);
        adc_set_fir(dev, adc_fir);
        break;
    }
  case AIN_CMD_GET_APLL_TYPE:
    {
        *(uint32_t *)param = data->audio_pll_index;
        break;
    }
    default:
        printk("Unsupport command %d", cmd);
        return -ENOTSUP;
    }

    return ret;
}

const struct phy_audio_driver_api phy_adc_drv_api = {
    .audio_enable = phy_adc_enable,
    .audio_disable = phy_adc_disable,
    .audio_ioctl = phy_adc_ioctl
};

/* dump dac device tree infomation */
static void __adc_dt_dump_info(const struct phy_adc_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    printk("**     ADC BASIC INFO     **");
    printk("     BASE: %08x", cfg->reg_base);
    printk("   CLK-ID: %08x", cfg->clk_id);
    printk("   RST-ID: %08x", cfg->rst_id);
    printk("DMA0-NAME: %s", cfg->dma_fifo0.dma_dev_name);
    printk("  DMA0-ID: %08x", cfg->dma_fifo0.dma_id);
    printk("  DMA0-CH: %08x", cfg->dma_fifo0.dma_chan);

    printk("**   ADC FEATURES   **");
    printk("   ADC0-HPF-TIME: %d", PHY_DEV_FEATURE(adc0_hpf_time));
    printk("ADC0-HPF-FC-HIGH: %d", PHY_DEV_FEATURE(adc0_hpf_fc_high));
    printk("   ADC1-HPF-TIME: %d", PHY_DEV_FEATURE(adc1_hpf_time));
    printk("ADC1-HPF-FC-HIGH: %d", PHY_DEV_FEATURE(adc1_hpf_fc_high));
    printk("   ADC2-HPF-TIME: %d", PHY_DEV_FEATURE(adc2_hpf_time));
    printk("ADC2-HPF-FC-HIGH: %d", PHY_DEV_FEATURE(adc2_hpf_fc_high));
    printk("   ADC3-HPF-TIME: %d", PHY_DEV_FEATURE(adc3_hpf_time));
    printk("ADC3-HPF-FC-HIGH: %d", PHY_DEV_FEATURE(adc3_hpf_fc_high));
    printk("  ADC0-FREQUENCY: %d", PHY_DEV_FEATURE(adc0_frequency));
    printk("  ADC1-FREQUENCY: %d", PHY_DEV_FEATURE(adc1_frequency));
    printk("  ADC2-FREQUENCY: %d", PHY_DEV_FEATURE(adc2_frequency));
    printk("  ADC3-FREQUENCY: %d", PHY_DEV_FEATURE(adc3_frequency));
    printk(" FAST-CAP-CHARGE: %d", PHY_DEV_FEATURE(fast_cap_charge));
    printk("     LDO-VOLTAGE: %d", PHY_DEV_FEATURE(ldo_voltage));
#endif
}

/* @brief AUDIO LDO initialization */
static void adc_ldo_init(struct device *dev)
{
  /* set the AUDIO LDO output voltage */
  sys_write32(0x00292973, ADC_REF_LDO_CTL);
  k_busy_wait(1000 * 10);//10ms
  sys_write32(0x00292971, ADC_REF_LDO_CTL);
  return;
}

#ifdef CONFIG_PM_DEVICE
static int audio_adc_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret = 0;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
    adc_dac_power_regulator(true);
		LOG_INF("audio adc power resume");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("audio adc power suspend");
		break;
	default:
		ret = 0;
	}
	return ret ;
}
#else
#define audio_adc_pm_control NULL
#endif

static int phy_adc_init(const struct device *dev)
{
    const struct phy_adc_config_data *cfg = dev->config;
    struct phy_adc_drv_data *data = dev->data;

    __adc_dt_dump_info(cfg);

    /* reset ADC controller */
    acts_reset_peripheral(cfg->rst_id);
    /* reset audio ref controller */
    acts_reset_peripheral(RESET_ID_AUDIOREF);
        /* enable adc clock */
    acts_clock_peripheral_enable(cfg->clk_id);
    memset(data, 0, sizeof(struct phy_adc_drv_data));

    adc_ldo_init((struct device *)dev);
    printk("ADC init successfully\n");

    return 0;
}

/* physical adc driver data */
static struct phy_adc_drv_data phy_adc_drv_data0;

/* physical adc config data */
static const struct phy_adc_config_data phy_adc_config_data0 = {
    .reg_base = AUDIO_ADC_REG_BASE,
    AUDIO_DMA_FIFO_DEF(ADC, 0),
    .clk_id = 70,
    .rst_id = 70,
    .vmic0_use = VMIC0_USE,
    .pcfg = PINCTRL_DT_DEV_CONFIG_GET(ADCNODE),
    PHY_DEV_FEATURE_DEF(adc0_hpf_time) = CONFIG_AUDIO_ADC_0_CH0_HPF_TIME,
    PHY_DEV_FEATURE_DEF(adc0_hpf_fc_high) = CONFIG_AUDIO_ADC_0_CH0_HPF_FC_HIGH,
    PHY_DEV_FEATURE_DEF(adc1_hpf_time) = CONFIG_AUDIO_ADC_0_CH1_HPF_TIME,
    PHY_DEV_FEATURE_DEF(adc1_hpf_fc_high) = CONFIG_AUDIO_ADC_0_CH1_HPF_FC_HIGH,
    PHY_DEV_FEATURE_DEF(adc2_hpf_time) = CONFIG_AUDIO_ADC_0_CH2_HPF_TIME,
    PHY_DEV_FEATURE_DEF(adc2_hpf_fc_high) = CONFIG_AUDIO_ADC_0_CH2_HPF_FC_HIGH,
    PHY_DEV_FEATURE_DEF(adc3_hpf_time) = CONFIG_AUDIO_ADC_0_CH3_HPF_TIME,
    PHY_DEV_FEATURE_DEF(adc3_hpf_fc_high) = CONFIG_AUDIO_ADC_0_CH3_HPF_FC_HIGH,
    PHY_DEV_FEATURE_DEF(adc0_frequency) = CONFIG_AUDIO_ADC_0_CH0_FREQUENCY,
    PHY_DEV_FEATURE_DEF(adc1_frequency) = CONFIG_AUDIO_ADC_0_CH1_FREQUENCY,
    PHY_DEV_FEATURE_DEF(adc2_frequency) = CONFIG_AUDIO_ADC_0_CH2_FREQUENCY,
    PHY_DEV_FEATURE_DEF(adc3_frequency) = CONFIG_AUDIO_ADC_0_CH3_FREQUENCY,
    PHY_DEV_FEATURE_DEF(ldo_voltage) = CONFIG_AUDIO_ADC_0_LDO_VOLTAGE,
    PHY_DEV_FEATURE_DEF(fast_cap_charge) = CONFIG_AUDIO_ADC_0_FAST_CAP_CHARGE,
    PHY_DEV_FEATURE_DEF(adc0_prsu_en) = ADC0_PRSU,
    PHY_DEV_FEATURE_DEF(adc1_prsu_en) = ADC1_PRSU,
    PHY_DEV_FEATURE_DEF(adc2_prsu_en) = ADC2_PRSU,
    PHY_DEV_FEATURE_DEF(adc3_prsu_en) = ADC3_PRSU,
};

#if DT_NODE_HAS_STATUS(ADCNODE, okay)
PM_DEVICE_DT_DEFINE(ADCNODE, audio_adc_pm_control);
DEVICE_DT_DEFINE(ADCNODE, &phy_adc_init, PM_DEVICE_DT_GET(ADCNODE),
        &phy_adc_drv_data0, &phy_adc_config_data0,
        POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &phy_adc_drv_api);
#endif
