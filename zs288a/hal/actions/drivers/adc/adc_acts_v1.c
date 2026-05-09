/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions PMU ADC implementation
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_atp.h>
//#include <board_cfg.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/adc.h>
#include <drivers/dev_acts.h>

#include <zephyr/logging/log.h>



LOG_MODULE_REGISTER(pmuadc0, CONFIG_ADC_LOG_LEVEL);

#define GAIN_CORR (4096)

/**********************************dts configs*****************************************/
#define PMUADCNODE	DT_NODELABEL(pmuadc)
#define PROP(prop)	DT_PROP(PMUADCNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(PMUADCNODE, prop)

#define REG_BASE DT_REG_ADDR(PMUADCNODE)
#define CLK_ID PROP(clock_id)
#define RST_ID PROP(reset_id)

/**
 * PMU ADC LRADC clock source selection.
 *   - 0: RC32K
 *   - 1: CK32K768
 *   - 2: RC4M/16
 *   - 3: HOSC/128
 *   - 4: RC4M/4
 *   - 5: HOSC/32
 */
#define CLOCK_SOURCE PROP(clock_source)

/**
 * PMU ADC LRADC clock source divisor selection.
 *   - 0: /1
 *   - 1: /2
 *   - 2: /4
 *   - 3: /8
 */
#define CLOCK_DIV    PROP(clock_div)

#define CONFIG_PMUADC_TIMER_POLL_MS             2

#define CONFIG_PMUADC_IRQ_PRI                   0

/*
PMUADC cfg
*/
#define CONFIG_PMUADC_DEBOUNCE                   (1)

/** PMUADC battery channel over sampling counter
 *   - 0: disable over sampling
 *   - 1: 4 times
 *   - 2: 8 times
 *   - 3: 16 times
 */
#define CONFIG_PMUADC_BAT_AVG_CNT                (2)

/* If 1 to wait PMUADC AVG sample completely  */
#define CONFIG_PMUADC_BAT_WAIT_AVG_COMPLETE      (0)

/** PMUADC LRADC1 channel over sampling counter
 *   - 0: disable over sampling
 *   - 1: 4 times
 *   - 2: 8 times
 *   - 3: 16 times
 */
#define CONFIG_PMUADC_LRADC1_AVG                 (0)

/**
 * PMU ADC LRADC clock source selection.
 *   - 0: RC32K
 *   - 1: CK32K768
 *   - 2: RC4M/16
 *   - 3: HOSC/128
 *   - 4: RC4M/4
 *   - 5: HOSC/32
 */
#define CONFIG_PMUADC_CLOCK_SOURCE               (3)

/**
 * PMU ADC LRADC clock source divisor selection.
 *   - 0: /1
 *   - 1: /2
 *   - 2: /4
 *   - 3: /8
 */
#define CONFIG_PMUADC_CLOCK_DIV                  (0)

/**
 * PMU ADC previous buffer current BIAS selection.
 *   - 0: 0.25uA
 *   - 1: 0.5uA
 *   - 2: 0.75uA
 *   - 3: 1uA
 */
#define CONFIG_PMUADC_IBIAS_BUF_SEL              (1)

/**
 * PMU ADC core current BIAS selection.
 *   - 0: 0.25uA
 *   - 1: 0.5uA
 *   - 2: 0.75uA
 *   - 3: 1uA
 */
#define CONFIG_PMUADC_IBIAS_ADC_SEL              (1)

/***************************************************************************************************
 * PMUADC_CTL1
 */
#define PMUADC_CTL_REG_SENSOR_EFUSE_SHIFT                     (26)
#define PMUADC_CTL_REG_SENSOR_EFUSE_MASK                      (0x3F << PMUADC_CTL_REG_SENSOR_EFUSE_SHIFT)
#define PMUADC_CTL_EN_TEST_SEN_CURR                           BIT(25)
#define PMUADC_CTL_SCAN_MODE                                  BIT(24)
#define PMUADC_CTL_PMUADC_EN                                  BIT(23)

#define PMUADC_CTL_REG_IBIAS_BUF_SHIFT                        (21)
#define PMUADC_CTL_REG_IBIAS_BUF_MASK                         (0x3 << PMUADC_CTL_REG_IBIAS_BUF_SHIFT)
#define PMUADC_CTL_REG_IBIAS_BUF(x)                           ((x) << PMUADC_CTL_REG_IBIAS_BUF_SHIFT)
#define PMUADC_CTL_REG_IBIAS_ADC_SHIFT                        (19)
#define PMUADC_CTL_REG_IBIAS_ADC_MASK                         (0x3 << PMUADC_CTL_REG_IBIAS_ADC_SHIFT)
#define PMUADC_CTL_REG_IBIAS_ADC(x)                           ((x) << PMUADC_CTL_REG_IBIAS_ADC_SHIFT)
#define PMUADC_CTL_TEST_SARAD                                 BIT(18)
#define PMUADC_CTL_LRADC7_SCAL                                BIT(17)
#define PMUADC_CTL_LRADC6_SCAL                                BIT(16)
#define PMUADC_CTL_LRADC5_SCAL                                BIT(15)
#define PMUADC_CTL_LRADC4_SCAL                                BIT(14)
#define PMUADC_CTL_LRADC3_SCAL                                BIT(13)
#define PMUADC_CTL_DC5V_SCAL                                  BIT(12)
#define PMUADC_CTL_LRADC7_CHEN                                BIT(11)
#define PMUADC_CTL_LRADC6_CHEN                                BIT(10)
#define PMUADC_CTL_LRADC5_CHEN                                BIT(9)
#define PMUADC_CTL_LRADC4_CHEN                                BIT(8)
#define PMUADC_CTL_LRADC3_CHEN                                BIT(7)
#define PMUADC_CTL_LRADC2_CHEN                                BIT(6)
#define PMUADC_CTL_LRADC1_CHEN                                BIT(5)
#define PMUADC_CTL_SVCC_CHEN                                  BIT(4)
#define PMUADC_CTL_SENSOR_CHEN                                BIT(3)
#define PMUADC_CTL_VCC5V_CHEN                                 BIT(2)
#define PMUADC_CTL_DC5V_CHEN                                  BIT(1)
#define PMUADC_CTL_BATV_CHEN                                  BIT(0)

/***************************************************************************************************
 * PMUADC_CTL2
 */
#define PMUADC_CTL2_REG_BIAS_RF_SHIFT                         BIT(26)
#define PMUADC_CTL2_REG_BIAS_RF_MASK                          (0x3F << PMUADC_CTL2_REG_BIAS_RF_SHIFT)
#define PMUADC_CTL2_EN_TEST_RF_CURR                           BIT(25)
#define PMUADC_CTL2_SCAN_MODE                                 BIT(24)
#define PMUADC_CTL2_PMUADC_EN                                 BIT(23)
#define PMUADC_CTL2_REG_IBIAS_BUF_SHIFT                       (21)
#define PMUADC_CTL2_REG_IBIAS_BUF_MASK                        (0x3 << PMUADC_CTL_REG_IBIAS_BUF_SHIFT)
#define PMUADC_CTL2_REG_IBIAS_BUF(x)                          ((x) << PMUADC_CTL_REG_IBIAS_BUF_SHIFT)
#define PMUADC_CTL2_REG_IBIAS_ADC_SHIFT                       (19)
#define PMUADC_CTL2_REG_IBIAS_ADC_MASK                        (0x3 << PMUADC_CTL_REG_IBIAS_ADC_SHIFT)
#define PMUADC_CTL2_REG_IBIAS_ADC(x)                          ((x) << PMUADC_CTL_REG_IBIAS_ADC_SHIFT)
#define PMUADC_CTL2_TEST_SARAD                                BIT(18)
#define PMUADC_CTL2_LRADC15_SCAL                              BIT(15)
#define PMUADC_CTL2_LRADC14_SCAL                              BIT(14)
#define PMUADC_CTL2_LRADC13_SCAL                              BIT(13)
#define PMUADC_CTL2_LRADC12_SCAL                              BIT(12)
#define PMUADC_CTL2_LRADC11_SCAL                              BIT(11)
#define PMUADC_CTL2_LRADC10_SCAL                              BIT(10)
#define PMUADC_CTL2_LRADC9_SCAL                               BIT(9)
#define PMUADC_CTL2_LRADC8_SCAL                               BIT(8)
#define PMUADC_CTL2_LRADC15_CHEN                              BIT(7)
#define PMUADC_CTL2_LRADC14_CHEN                              BIT(6)
#define PMUADC_CTL2_LRADC13_CHEN                              BIT(5)
#define PMUADC_CTL2_LRADC12_CHEN                              BIT(4)
#define PMUADC_CTL2_LRADC11_CHEN                              BIT(3)
#define PMUADC_CTL2_LRADC10_CHEN                              BIT(2)
#define PMUADC_CTL2_LRADC9_CHEN                               BIT(1)
#define PMUADC_CTL2_LRADC8_CHEN                               BIT(0)

/***************************************************************************************************
 * PMUADC_INTMASK
 */
#define PMUADC_INTMASK_LRADC15_INTEN                          BIT(19)
#define PMUADC_INTMASK_LRADC14_INTEN                          BIT(18)
#define PMUADC_INTMASK_LRADC13_INTEN                          BIT(17)
#define PMUADC_INTMASK_LRADC12_INTEN                          BIT(16)
#define PMUADC_INTMASK_LRADC11_INTEN                          BIT(15)
#define PMUADC_INTMASK_LRADC10_INTEN                          BIT(14)
#define PMUADC_INTMASK_LRADC9_INTEN                           BIT(13)
#define PMUADC_INTMASK_LRADC8_INTEN                           BIT(12)
#define PMUADC_INTMASK_LRADC7_INTEN                           BIT(11)
#define PMUADC_INTMASK_LRADC6_INTEN                           BIT(10)
#define PMUADC_INTMASK_LRADC5_INTEN                           BIT(9)
#define PMUADC_INTMASK_LRADC4_INTEN                           BIT(8)
#define PMUADC_INTMASK_LRADC3_INTEN                           BIT(7)
#define PMUADC_INTMASK_LRADC2_INTEN                           BIT(6)
#define PMUADC_INTMASK_LRADC1_INTEN                           BIT(5)
#define PMUADC_INTMASK_SVCC_INTEN                             BIT(4)
#define PMUADC_INTMASK_SENSOR_INTEN                           BIT(3)
#define PMUADC_INTMASK_VCC_INTEN                              BIT(2)
#define PMUADC_INTMASK_DC5V_INTEN                             BIT(1)
#define PMUADC_INTMASK_BATV_INTEN                             BIT(0)

/***************************************************************************************************
 * PMUADC_PD
 */
#define PMUADC_PD_LRADC15_PD                                  BIT(19)
#define PMUADC_PD_LRADC14_PD                                  BIT(18)
#define PMUADC_PD_LRADC13_PD                                  BIT(17)
#define PMUADC_PD_LRADC12_PD                                  BIT(16)
#define PMUADC_PD_LRADC11_PD                                  BIT(15)
#define PMUADC_PD_LRADC10_PD                                  BIT(14)
#define PMUADC_PD_LRADC9_PD                                   BIT(13)
#define PMUADC_PD_LRADC8_PD                                   BIT(12)
#define PMUADC_PD_LRADC7_PD                                   BIT(11)
#define PMUADC_PD_LRADC6_PD                                   BIT(10)
#define PMUADC_PD_LRADC5_PD                                   BIT(9)
#define PMUADC_PD_LRADC4_PD                                   BIT(8)
#define PMUADC_PD_LRADC3_PD                                   BIT(7)
#define PMUADC_PD_LRADC2_PD                                   BIT(6)
#define PMUADC_PD_LRADC1_PD                                   BIT(5)
#define PMUADC_PD_SVCC_PD                                     BIT(4)
#define PMUADC_PD_SENSOR_PD                                   BIT(3)
#define PMUADC_PD_VCC_PD                                      BIT(2)
#define PMUADC_PD_DC5V_PD                                     BIT(1)
#define PMUADC_PD_BATV_PD                                     BIT(0)

/***************************************************************************************************
 * BATADC_DATA
 */
#define BATADC_DATA_BATV_SHIFT                                (0)
#define BATADC_DATA_BATV_MASK                                 (0x3FFF << BATADC_DATA_BATV_SHIFT)

/***************************************************************************************************
 * DC5VADC_DATA
 */
#define DC5VADC_DATA_DC5V_SHIFT                               (0)
#define DC5VADC_DATA_DC5V_MASK                                (0x3FFF << DC5VADC_DATA_DC5V_SHIFT)

/***************************************************************************************************
 * VCC_DATA
 */
#define VCCADC_DATA_VCC_SHIFT                                 (0)
#define VCCADC_DATA_VCC_MASK                                  (0x3FFF << VCCADC_DATA_VCC_SHIFT)

/***************************************************************************************************
 * SENSADC_DATA
 */
#define SENSADC_DATA_SENSOR_SHIFT                             (0)
#define SENSADC_DATA_SENSOR_MASK                              (0x3FFF << SENSADC_DATA_SENSOR_SHIFT)

/***************************************************************************************************
 * SVCCADC_DATA
 */
#define SVCCADC_DATA_SVCC_SHIFT                               (0)
#define SVCCADC_DATA_SVCC_MASK                                (0xFFF << SVCCADC_DATA_SVCC_SHIFT)

/***************************************************************************************************
 * LRADC_DATA
 */
#define LRADC_DATA_LRADC_SHIFT                                (0)
#define LRADC_DATA_LRADC_MASK                                 (0x3FFF << LRADC_DATA_LRADC_SHIFT)

/***************************************************************************************************
 * PMUADCDIG_CTL
 */
#define PMUADCDIG_CTL_LRADC7_AVG_SHIFT                        (30)
#define PMUADCDIG_CTL_LRADC7_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC7_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC7_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC7_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC6_AVG_SHIFT                        (28)
#define PMUADCDIG_CTL_LRADC6_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC6_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC6_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC6_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC5_AVG_SHIFT                        (26)
#define PMUADCDIG_CTL_LRADC5_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC5_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC5_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC5_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC4_AVG_SHIFT                        (24)
#define PMUADCDIG_CTL_LRADC4_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC4_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC4_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC4_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC3_AVG_SHIFT                        (22)
#define PMUADCDIG_CTL_LRADC3_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC3_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC3_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC3_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC2_AVG_SHIFT                        (20)
#define PMUADCDIG_CTL_LRADC2_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC2_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC2_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC2_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC1_AVG_SHIFT                        (18)
#define PMUADCDIG_CTL_LRADC1_AVG_MASK                         (0x3 << PMUADCDIG_CTL_LRADC1_AVG_SHIFT)
#define PMUADCDIG_CTL_LRADC1_AVG(x)                           ((x) << PMUADCDIG_CTL_LRADC1_AVG_SHIFT)
#define PMUADCDIG_CTL_SVCCADC_AVG_SHIFT                       (16)
#define PMUADCDIG_CTL_SVCCADC_AVG_MASK                        (0x3 << PMUADCDIG_CTL_SVCCADC_AVG_SHIFT)
#define PMUADCDIG_CTL_SVCCADC_AVG(x)                          ((x) << PMUADCDIG_CTL_SVCCADC_AVG_SHIFT)
#define PMUADCDIG_CTL_SESADC_AVG_SHIFT                        (14)
#define PMUADCDIG_CTL_SESADC_AVG_MASK                         (0x3 << PMUADCDIG_CTL_SESADC_AVG_SHIFT)
#define PMUADCDIG_CTL_SESADC_AVG(x)                           ((x) << PMUADCDIG_CTL_SESADC_AVG_SHIFT)
#define PMUADCDIG_CTL_VCCADC_AVG_SHIFT                        (12)
#define PMUADCDIG_CTL_VCCADC_AVG_MASK                         (0x3 << PMUADCDIG_CTL_VCCADC_AVG_SHIFT)
#define PMUADCDIG_CTL_VCCADC_AVG(x)                           ((x) << PMUADCDIG_CTL_VCCADC_AVG_SHIFT)
#define PMUADCDIG_CTL_DC5VADC_AVG_SHIFT                       (10)
#define PMUADCDIG_CTL_DC5VADC_AVG_MASK                        (0x3 << PMUADCDIG_CTL_DC5VADC_AVG_SHIFT)
#define PMUADCDIG_CTL_DC5VADC_AVG(x)                          ((x) << PMUADCDIG_CTL_DC5VADC_AVG_SHIFT)
#define PMUADCDIG_CTL_BAT_AVG_SHIFT                           (8)
#define PMUADCDIG_CTL_BAT_AVG_MASK                            (0x3 << PMUADCDIG_CTL_BAT_AVG_SHIFT)
#define PMUADCDIG_CTL_BAT_AVG(x)                              ((x) << PMUADCDIG_CTL_BAT_AVG_SHIFT)

/***************************************************************************************************
* PMUADCDIG_CTL2
*/
#define PMUADCDIG_CTL2_LRADC15_AVG_SHIFT                        (14)
#define PMUADCDIG_CTL2_LRADC15_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC15_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC15_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC15_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC14_AVG_SHIFT                        (12)
#define PMUADCDIG_CTL2_LRADC14_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC14_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC14_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC14_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC13_AVG_SHIFT                        (10)
#define PMUADCDIG_CTL2_LRADC13_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC13_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC13_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC13_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC12_AVG_SHIFT                        (8)
#define PMUADCDIG_CTL2_LRADC12_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC12_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC12_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC12_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC11_AVG_SHIFT                        (6)
#define PMUADCDIG_CTL2_LRADC11_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC11_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC11_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC11_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC10_AVG_SHIFT                        (4)
#define PMUADCDIG_CTL2_LRADC10_AVG_MASK                         (0x3 << PMUADCDIG_CTL2_LRADC10_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC10_AVG(x)                           ((x) << PMUADCDIG_CTL2_LRADC10_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC9_AVG_SHIFT                         (2)
#define PMUADCDIG_CTL2_LRADC9_AVG_MASK                          (0x3 << PMUADCDIG_CTL2_LRADC9_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC9_AVG(x)                            ((x) << PMUADCDIG_CTL2_LRADC9_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC8_AVG_SHIFT                         (0)
#define PMUADCDIG_CTL2_LRADC8_AVG_MASK                          (0x3 << PMUADCDIG_CTL2_LRADC8_AVG_SHIFT)
#define PMUADCDIG_CTL2_LRADC8_AVG(x)                            ((x) << PMUADCDIG_CTL2_LRADC8_AVG_SHIFT)

/*********************************Register Define End************************************************/

#define PMUADC1_MAX_CHANNEL_ID                                (11)
#define PMUADC1_MAX_CHANNEL                                   (PMUADC1_MAX_CHANNEL_ID+1)
#define PMUADC2_MAX_CHANNEL                                   (8)
#define PMUADC_MAX_CHANNEL                                    (PMUADC1_MAX_CHANNEL+PMUADC2_MAX_CHANNEL)
#define PMUADC_MAX_CHANNEL_ID                                 (PMUADC_MAX_CHANNEL-1)/* MAX valid channel ID */
#define PMUADC_WAIT_TIMEOUT_MS                                (50) /* Timeout to wait for PMU ADC sampling */

#define PMUADC_WAIT_OVER_SAMPLE_US                            (3000)		//(1000)

#define LRADC_MASK                                            (0xfffe0)

#define LRADC_MIN_CHAN_ID                                     (1)
#define LRADC_MAX_CHAN_ID                                     (15)
#define LRADC_MAX_CHANS                                       (15)
#define PMUADC_CTL_ALL_CHAN_MASK                              (0xfff)
#define PMUADC_CTL2_ALL_CHAN_MASK                             (0xff)
#define PMUADC_MIN_VAL                                        (1)
#define PMUADC_MAX_VAL                                        (0x3fff)

struct pmuadc_cal_data {
	int gain;
	int offset;
};

static u16_t pmu_adc_cal(int32_t adcval, struct pmuadc_cal_data *p_data)
{
	int adc_val;

	adc_val = (1024 + p_data->gain)*adcval / 1024 + p_data->offset;

	if (adc_val < PMUADC_MIN_VAL)
		adc_val = PMUADC_MIN_VAL;
	if (adc_val > PMUADC_MAX_VAL)
		adc_val = PMUADC_MAX_VAL;

	return (u16_t)adc_val;
}

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
#if (CONFIG_PMUADC_LRADC1_AVG == 0)
#define LRADCx_PENDING(ch, n) \
			if ((ch) & PMUADC_PD_LRADC##n##_PD) { \
				data->mdata.v.lradc##n##_voltage = pmuadc_reg->lradc##n##_data & LRADC_DATA_LRADC_MASK; \
				p_cal_data = &data->lradc1_7_cal; \
				if (n > 7)  {p_cal_data = &data->lradc8_15_cal;} \
				data->mdata.v.lradc##n##_voltage = pmu_adc_cal(data->mdata.v.lradc##n##_voltage, p_cal_data); \
				data->channels &= ~(BIT(n + 4)); \
				LOG_DBG("New LRADC%d voltage: 0x%x", n, data->mdata.v.lradc##n##_voltage); \
			}
#else
#define LRADCx_PENDING(ch, n) \
			if ((ch) & PMUADC_PD_LRADC##n##_PD) { \
				ret = pmuadc_wait_sample_complete(dev, ch); \
				if (ret) \
					return ret; \
				p_cal_data = &data->lradc1_7_cal; \
				if (n > 7)  {p_cal_data = &data->lradc8_15_cal;} \
				data->mdata.v.lradc##n##_voltage = pmuadc_reg->lradc##n##_data & LRADC_DATA_LRADC_MASK; \
				data->mdata.v.lradc##n##_voltage = pmu_adc_cal(data->mdata.v.lradc##n##_voltage, p_cal_data); \
				data->channels &= ~(BIT(n + 4)); \
				LOG_DBG("New LRADC%d voltage: 0x%x", n, data->mdata.v.lradc##n##_voltage); \
			}
#endif

#define LRADCx_PENDING_ALL(x) \
		{ \
			LRADCx_PENDING(x, 1); \
			LRADCx_PENDING(x, 2); \
			LRADCx_PENDING(x, 3); \
			LRADCx_PENDING(x, 4); \
			LRADCx_PENDING(x, 5); \
			LRADCx_PENDING(x, 6); \
			LRADCx_PENDING(x, 7); \
			LRADCx_PENDING(x, 8); \
			LRADCx_PENDING(x, 9); \
			LRADCx_PENDING(x, 10); \
			LRADCx_PENDING(x, 11); \
			LRADCx_PENDING(x, 12); \
			LRADCx_PENDING(x, 13); \
			LRADCx_PENDING(x, 14); \
			LRADCx_PENDING(x, 15); \
		}
#else
#define LRADCx_SAMPLE(seq_no, n) \
				data->multi_data.v.lradc##n##_voltage[seq_no] = pmuadc_reg->lradc##n##_data & LRADC_DATA_LRADC_MASK; \
				p_cal_data = &data->lradc1_7_cal; \
				if (n > 7)  {p_cal_data = &data->lradc8_15_cal;} \
				data->multi_data.v.lradc##n##_voltage[seq_no] = pmu_adc_cal(data->multi_data.v.lradc##n##_voltage[seq_no], p_cal_data);

#define LRADCx_SAMPLE_ALL(seq_no) \
		{ \
			LRADCx_SAMPLE(seq_no, 1); \
			LRADCx_SAMPLE(seq_no, 2); \
			LRADCx_SAMPLE(seq_no, 3); \
			LRADCx_SAMPLE(seq_no, 4); \
			LRADCx_SAMPLE(seq_no, 5); \
			LRADCx_SAMPLE(seq_no, 6); \
			LRADCx_SAMPLE(seq_no, 7); \
			LRADCx_SAMPLE(seq_no, 8); \
			LRADCx_SAMPLE(seq_no, 9); \
			LRADCx_SAMPLE(seq_no, 10); \
			LRADCx_SAMPLE(seq_no, 11); \
			LRADCx_SAMPLE(seq_no, 12); \
			LRADCx_SAMPLE(seq_no, 13); \
			LRADCx_SAMPLE(seq_no, 14); \
			LRADCx_SAMPLE(seq_no, 15); \
		}
#endif

/*
 * @struct acts_pmu_adc
 * @brief Actions PMU ADC controller hardware register
 */
struct acts_pmu_adc {
	volatile uint32_t ctl; /* PMUADC control 1 */
	volatile uint32_t dig_ctl; /* PMUADC digital control 1 */
	volatile uint32_t ctl2; /* PMUADC control 2 */
	volatile uint32_t dig_ctl2; /* PMUADC digital control 2 */
	volatile uint32_t intmask; /* PMUADC sample interrupt set */
	volatile uint32_t pending; /* PMUADC sample pending */
	volatile uint32_t reserves[2];
	volatile uint32_t bat_data; /* Measure battery voltage */
	volatile uint32_t dc5v_data; /* Measure DC5V voltage */
	volatile uint32_t vcc_data; /* Measure VCC voltage */
	volatile uint32_t sensor_data; /* IC temperature sensor */
	volatile uint32_t svcc_data; /* Measure SVCC voltage */
	volatile uint32_t lradc1_data; /* Measure LRADC1 IO voltage */
	volatile uint32_t lradc2_data; /* Measure LRADC2 IO voltage */
	volatile uint32_t lradc3_data; /* Measure LRADC3 IO voltage */
	volatile uint32_t lradc4_data; /* Measure LRADC4 IO voltage */
	volatile uint32_t lradc5_data; /* Measure LRADC5 IO voltage */
	volatile uint32_t lradc6_data; /* Measure LRADC6 IO voltage */
	volatile uint32_t lradc7_data; /* Measure LRADC7 IO voltage */
	volatile uint32_t lradc8_data; /* Measure LRADC8 IO voltage */
	volatile uint32_t lradc9_data; /* Measure LRADC9 IO voltage */
	volatile uint32_t lradc10_data; /* Measure LRADC10 IO voltage */
	volatile uint32_t lradc11_data; /* Measure LRADC11 IO voltage */
	volatile uint32_t lradc12_data; /* Measure LRADC12 IO voltage */
	volatile uint32_t lradc13_data; /* Measure LRADC13 IO voltage */
	volatile uint32_t lradc14_data; /* Measure LRADC14 IO voltage */
	volatile uint32_t lradc15_data; /* Measure LRADC15 IO voltage */
};

/**
 * struct pmuadc_measure_data
 * @brief The measure result data from PMU ADC sampling.
 */
union pmuadc_measure_data {
	uint16_t data[PMUADC_MAX_CHANNEL];
	struct {
		uint16_t battery_voltage;
		uint16_t dc5v_voltage;
		uint16_t vcc_voltage;
		uint16_t sensor_temperature;
		uint16_t svcc_voltage;
		uint16_t lradc1_voltage;
		uint16_t lradc2_voltage;
		uint16_t lradc3_voltage;
		uint16_t lradc4_voltage;
		uint16_t lradc5_voltage;
		uint16_t lradc6_voltage;
		uint16_t lradc7_voltage;
		uint16_t lradc8_voltage;
		uint16_t lradc9_voltage;
		uint16_t lradc10_voltage;
		uint16_t lradc11_voltage;
		uint16_t lradc12_voltage;
		uint16_t lradc13_voltage;
		uint16_t lradc14_voltage;
		uint16_t lradc15_voltage;
	} v;
};

#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
#define LRADC_CACHE_SIZE  7
union pmuadc_multi_measure_data {
	uint16_t data[PMUADC_MAX_CHANNEL][LRADC_CACHE_SIZE];
	struct {
		uint16_t battery_voltage[LRADC_CACHE_SIZE];
		uint16_t dc5v_voltage[LRADC_CACHE_SIZE];
		uint16_t vcc_voltage[LRADC_CACHE_SIZE];
		uint16_t sensor_temperature[LRADC_CACHE_SIZE];
		uint16_t svcc_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc1_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc2_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc3_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc4_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc5_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc6_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc7_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc8_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc9_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc10_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc11_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc12_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc13_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc14_voltage[LRADC_CACHE_SIZE];
		uint16_t lradc15_voltage[LRADC_CACHE_SIZE];
	} v;
};
#endif

/**
 * struct pmuadc_drv_data
 * @brief The meta data which related to Actions PMU ADC.
 */
struct pmuadc_drv_data {
	uint32_t channel_bitmap;
	uint32_t chans_bitmap_vcc_pu;
	uint32_t chans_bitmap_svcc_pu;
#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	struct k_sem completion; /* ADC sample synchronization completion semaphare */
#else
	struct k_timer sample_timer;
	union pmuadc_multi_measure_data multi_data; /* multiplied measured data */
#endif
	struct k_sem lock; /* ADC read lock */
	union pmuadc_measure_data mdata; /* measuared data */
	uint32_t channels; /* active channels */
	uint16_t sample_cnt; /* sample counter */
	struct pmuadc_cal_data bat_adc_cal;
	struct pmuadc_cal_data dc5v_adc_cal;
	struct pmuadc_cal_data vcc_adc_cal;
	struct pmuadc_cal_data sens_adc_cal;
	struct pmuadc_cal_data svcc_adc_cal;
	struct pmuadc_cal_data lradc1_7_cal;
	struct pmuadc_cal_data lradc8_15_cal;
};

/**
 * struct pmuadc_config_data
 * @brief The hardware data that related to Actions PMU ADC
 */
struct pmuadc_config_data {
	uint32_t reg_base; /* PMU ADC controller register base address */
	uint8_t clk_id; /* LRADC devclk id */
	uint8_t clk_src; /* LRADC clock source */
	uint8_t clk_div; /* LRADC clock divisor */
	uint8_t debounce; /* PMU ADC debounce as the first sample data is not correct */
	void (*irq_config)(void); /* IRQ configuration function */
	uint8_t chans_vcc[13];
	uint8_t num_chans_vcc;
	uint8_t chans_svcc[2];
	uint8_t num_chans_svcc;
};

/* @brief get the base address of PMU ADC register */
static inline struct acts_pmu_adc *get_pmuadc_reg_base(const struct device *dev)
{
	const struct pmuadc_config_data *cfg = dev->config;
	return (struct acts_pmu_adc *)cfg->reg_base;
}

/* @brief dump pmu dac controller register */
void pmudac_dump_register(const struct device *dev)
{
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);

	LOG_INF("** pmuadc contoller register **");
	LOG_INF("         BASE: %08x", (uint32_t)pmuadc_reg);
	LOG_INF("          CTL: %08x", pmuadc_reg->ctl);
	LOG_INF("      DIG_CTL: %08x", pmuadc_reg->dig_ctl);
	LOG_INF("         CTL2: %08x", pmuadc_reg->ctl2);
	LOG_INF("     DIG_CTL2: %08x", pmuadc_reg->dig_ctl2);
	LOG_INF("      INTMASK: %08x", pmuadc_reg->intmask);
	LOG_INF("      PENDING: %08x", pmuadc_reg->pending);
	LOG_INF("     BAT_DATA: %08x", pmuadc_reg->bat_data);
	LOG_INF("    DC5V_DATA: %08x", pmuadc_reg->dc5v_data);
	LOG_INF("    VCC_DATA: %08x",  pmuadc_reg->vcc_data);
	LOG_INF("  SENSOR_DATA: %08x", pmuadc_reg->sensor_data);
	LOG_INF("    SVCC_DATA: %08x", pmuadc_reg->svcc_data);
	LOG_INF("  LRADC1_DATA: %08x", pmuadc_reg->lradc1_data);
	LOG_INF("  LRADC2_DATA: %08x", pmuadc_reg->lradc2_data);
	LOG_INF("  LRADC3_DATA: %08x", pmuadc_reg->lradc3_data);
	LOG_INF("  LRADC4_DATA: %08x", pmuadc_reg->lradc4_data);
	LOG_INF("  LRADC5_DATA: %08x", pmuadc_reg->lradc5_data);
	LOG_INF("  LRADC6_DATA: %08x", pmuadc_reg->lradc6_data);
	LOG_INF("  LRADC7_DATA: %08x", pmuadc_reg->lradc7_data);
	LOG_INF("  LRADC8_DATA: %08x", pmuadc_reg->lradc8_data);
	LOG_INF("  LRADC9_DATA: %08x", pmuadc_reg->lradc9_data);
	LOG_INF(" LRADC10_DATA: %08x", pmuadc_reg->lradc10_data);
	LOG_INF(" LRADC11_DATA: %08x", pmuadc_reg->lradc11_data);
	LOG_INF(" LRADC12_DATA: %08x", pmuadc_reg->lradc12_data);
	LOG_INF(" LRADC13_DATA: %08x", pmuadc_reg->lradc13_data);
	LOG_INF(" LRADC14_DATA: %08x", pmuadc_reg->lradc14_data);
	LOG_INF(" LRADC15_DATA: %08x", pmuadc_reg->lradc15_data);
	LOG_INF(" CMU_LRADC1CLK: %08x", sys_read32(CMU_LRADC1CLK));
	LOG_INF(" CMU_LRADC2CLK: %08x", sys_read32(CMU_LRADC2CLK));
}

/* @brief PMU ADC channel lock */
static inline void pmuadc_lock(const struct device *dev)
{
	struct pmuadc_drv_data *data = dev->data;
	k_sem_take(&data->lock, K_FOREVER);
}

/* @brief PMU ADC channel unlock */
static inline void pmuadc_unlock(const struct device *dev)
{
	struct pmuadc_drv_data *data = dev->data;
	k_sem_give(&data->lock);
}

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
/* @brief wait for PMU ADC sample IRQ completion */
static inline int pmuadc_wait_for_completion(const struct device *dev)
{
	struct pmuadc_drv_data *data = dev->data;
	return k_sem_take(&data->completion, K_MSEC(PMUADC_WAIT_TIMEOUT_MS));
}

/* @brief signal that PMU ADC sample data completly */
static inline void pmuadc_complete(const struct device *dev)
{
	struct pmuadc_drv_data *data = dev->data;
	k_sem_give(&data->completion);
}
#endif

/* @brief check the buffer size */
static int check_buffer_size(const struct adc_sequence *sequence,
			     uint8_t active_channels)
{
	uint32_t needed_buffer_size;

	needed_buffer_size = active_channels * sizeof(uint16_t);

	if (sequence->buffer_size < needed_buffer_size) {
		LOG_ERR("Provided buffer is too small (%u/%u)",
				sequence->buffer_size, needed_buffer_size);
		return -ENOMEM;
	}

	return 0;
}

/* @brief validate the selected PMU ADC channels */
static int pmuadc_check_channels(const struct device *dev,
			const struct adc_sequence *sequence)
{
	struct pmuadc_drv_data *data = dev->data;
	uint32_t channels = sequence->channels;
	uint8_t i, active_channels = 0;

	if (!channels) {
		LOG_ERR("null channels");
		return -EINVAL;
	}

	for (i = 0; i <= PMUADC_MAX_CHANNEL_ID; i++) {
		if (channels & BIT(i)) {
			if (!(data->channel_bitmap & BIT(i))) {
				LOG_ERR("ADC channel@%d has not setuped yet", i);
				return -ENXIO;
			} else {
				++active_channels;
			}
		}
	}

	return check_buffer_size(sequence, active_channels);
}

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
/* @brief enable specified PMU ADC channels to sample data */
static int pmuadc_enable_channels(const struct device *dev, uint32_t channels)
{
	const struct pmuadc_config_data *cfg = dev->config;
	struct pmuadc_drv_data *data = dev->data;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);
	uint8_t i;

	data->channels = channels;
	data->sample_cnt = 0;

	/* enable PMU ADC1 clock */
	for (i = 0; i < PMUADC1_MAX_CHANNEL; i++) {
		if (channels & BIT(i)) {
			acts_clock_peripheral_enable(cfg->clk_id);
			break;
		}
	}

	/* enable PMU ADC2 clock */
	for (i = PMUADC1_MAX_CHANNEL; i < PMUADC_MAX_CHANNEL; i++) {
		if (channels & BIT(i)) {
			acts_clock_peripheral_enable(cfg->clk_id + 1);
			break;
		}
	}

	if ((channels == 0) || (channels >= BIT(PMUADC_MAX_CHANNEL))) {
		LOG_ERR("unsupported channel:0x%x", channels);
	}

	LOG_DBG("Active channels:0x%x", data->channels);

#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
	/* If enable new channels, need to disable PMUADC and then enable */
	if (pmuadc_reg->ctl & PMUADC_CTL_PMUADC_EN) {
		pmuadc_reg->ctl &= ~PMUADC_CTL_PMUADC_EN;
		//k_busy_wait(300);
	}
	if (pmuadc_reg->ctl2 & PMUADC_CTL2_PMUADC_EN) {
		pmuadc_reg->ctl2 &= ~PMUADC_CTL2_PMUADC_EN;
		//k_busy_wait(300);
	}
#endif

	if (channels & data->chans_bitmap_vcc_pu) {
		acts_clock_peripheral_enable(cfg->clk_id);
		pmuadc_reg->ctl |= BIT(PMUADC_ID_VCC);
		pmuadc_reg->ctl |= PMUADC_CTL_PMUADC_EN;
	}
	if (channels & data->chans_bitmap_svcc_pu) {
		acts_clock_peripheral_enable(cfg->clk_id);
		pmuadc_reg->ctl |= BIT(PMUADC_ID_SVCC);
		pmuadc_reg->ctl |= PMUADC_CTL_PMUADC_EN;
	}

	/* enable PMU ADC1 channles */
	for (i = 0; i < PMUADC1_MAX_CHANNEL; i++) {
		if (channels & BIT(i)) {
			pmuadc_reg->ctl |= BIT(i);
			/* enable PMU ADC function */
			pmuadc_reg->ctl |= PMUADC_CTL_PMUADC_EN;
		}
	}

	/* enable PMU ADC2 channles */
	for (i = PMUADC1_MAX_CHANNEL; i < PMUADC_MAX_CHANNEL; i++) {
		if (channels & BIT(i)) {
			pmuadc_reg->ctl2 |= BIT(i-PMUADC1_MAX_CHANNEL);
			/* enable PMU ADC2 function */
			pmuadc_reg->ctl2 |= PMUADC_CTL2_PMUADC_EN;
		}
	}

	pmuadc_reg->pending = pmuadc_reg->pending;

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	uint32_t intmask = 0;
	/* enable channels interrupts */
	for (i = 0; i < PMUADC_MAX_CHANNEL; i++) {
		if (channels & BIT(i)) {
			intmask |= BIT(i);
		}
	}

	pmuadc_reg->intmask = intmask;
#endif

	return 0;
}
#endif

/* @brief disable all PMU ADC channels */
static int pmuadc_disable_channels(const struct device *dev)
{
	const struct pmuadc_config_data *cfg = dev->config;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);

	/* disable all ADC channels */
	pmuadc_reg->intmask = 0;
	pmuadc_reg->pending = pmuadc_reg->pending;
	pmuadc_reg->ctl  &= ~(0xFFF);
	pmuadc_reg->ctl2 &= ~(0xFF);
	pmuadc_reg->ctl  &= ~(PMUADC_CTL_PMUADC_EN);
	pmuadc_reg->ctl2 &= ~(PMUADC_CTL2_PMUADC_EN);
	//k_busy_wait(300);

	/* disable lradc clk */
	acts_clock_peripheral_disable(cfg->clk_id);
	acts_clock_peripheral_disable(cfg->clk_id + 1);

	return 0;
}

/* @brief Implementation of the ADC driver API function: adc_channel_setup. */
static int pmuadc_channel_setup(const struct device *dev,
				  const struct adc_channel_cfg *channel_cfg)
{
	struct pmuadc_drv_data *data = dev->data;
	uint8_t channel_id = channel_cfg->channel_id;

	if (channel_id > PMUADC_MAX_CHANNEL_ID) {
		LOG_ERR("Invalid channel id %d", channel_id);
		return -EINVAL;
	}

	pmuadc_lock(dev);
	if (!(data->channel_bitmap & BIT(channel_id))) {
		data->channel_bitmap |= BIT(channel_id);
		LOG_INF("Enable PMU ADC channel@%d", channel_id);
	}
	pmuadc_unlock(dev);

	return 0;
}

static uint16_t pmu_adc_cal_sensor(uint16_t adcval, int offset)
{
	int temperature;

	temperature = (4090 - adcval*6567/(4096*4)) + offset;
	LOG_DBG("temperature=%d, adcval=0x%x, offset=%d\n", temperature, adcval, offset);

	return (uint16_t)temperature;
}

static void pmuadc_put_le16(uint16_t pwr_adc_val, uint16_t lradc_val, void *buffer)
{
	if (pwr_adc_val != 0) {
		sys_put_le16(lradc_val * 4096 * 4 / (36 * pwr_adc_val) * 31, buffer);
		LOG_DBG("adc_val=0x%04x, svcc/vcc_adc_val=0x%04x, adjust_adc_val=0x%04x\n",
				 lradc_val,
				 pwr_adc_val,
				 lradc_val * 4096 * 4 / (36 * pwr_adc_val) * 31);
	} else {
		sys_put_le16(lradc_val, buffer);
		LOG_ERR("Exceptional SVCC/VCC!");
	}
}

#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
static void insert_sort(int16_t *array, int size)
{
	for (int i = 1; i < size; i++) {
		if (array[i] < array[i - 1]) {
			int16_t temp = array[i];
			int16_t j = i;

			while(j >= 1 && temp < array[j - 1]){
				array[j] = array[j-1];
				j--;
			}

			array[j] = temp;
        }
    }
}

static void pmuadc_output_optimal_val(uint16_t *input, uint8_t input_num, uint16_t *output)
{
	insert_sort(input, input_num);
	*output = (input[LRADC_CACHE_SIZE/2 - 1]
		   + input[LRADC_CACHE_SIZE/2]
		   + input[LRADC_CACHE_SIZE/2 + 1])/3;
}
#endif

/* @brief start to read the PMU ADC measure data */
static int pmuadc_start_read(const struct device *dev,
			const struct adc_sequence *sequence)
{
	struct pmuadc_drv_data *data = dev->data;
	int ret = 0;
	uint32_t channels = sequence->channels;
	uint8_t i;

#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
	bool lradc_flag = false;
	uint32_t key = irq_lock();

	/* check channels have lradc or not */
	for (i = 0; i <= PMUADC_MAX_CHANNEL_ID; i++) {
		if ((channels & BIT(i)) && (i >= PMUADC_ID_LRADC1)) {
			lradc_flag = true;
			break;
		}
	}

	if (channels & PMUADC_PD_BATV_PD) {
		pmuadc_output_optimal_val(&data->multi_data.v.battery_voltage[0],
		                          LRADC_CACHE_SIZE,
		                          &data->mdata.v.battery_voltage);
	}

	/* if channels have lradc, we also need vcc_voltage
	 * for precisely measuring lradc no mater vcc fluctuates
	 */
	if ((channels & PMUADC_PD_VCC_PD) || lradc_flag) {
		pmuadc_output_optimal_val(&data->multi_data.v.vcc_voltage[0],
		                          LRADC_CACHE_SIZE,
		                          &data->mdata.v.vcc_voltage);
	}

	if (channels & PMUADC_PD_DC5V_PD){
		pmuadc_output_optimal_val(&data->multi_data.v.dc5v_voltage[0],
		                          LRADC_CACHE_SIZE,
		                          &data->mdata.v.dc5v_voltage);
	}

	if (channels & PMUADC_PD_SENSOR_PD){
		pmuadc_output_optimal_val(&data->multi_data.v.sensor_temperature[0],
		                          LRADC_CACHE_SIZE,
		                          &data->mdata.v.sensor_temperature);
		data->mdata.v.sensor_temperature = pmu_adc_cal_sensor(data->mdata.v.sensor_temperature, data->sens_adc_cal.offset);
	}

	if (channels & PMUADC_PD_SVCC_PD) {
		pmuadc_output_optimal_val(&data->multi_data.v.svcc_voltage[0],
		                          LRADC_CACHE_SIZE,
		                          &data->mdata.v.svcc_voltage);
	}

	for (i = 0; i < LRADC_MAX_CHANS; i++) {
		if (channels & BIT(i + PMUADC_ID_LRADC1)) {
			pmuadc_output_optimal_val(&data->multi_data.data[i + PMUADC_ID_LRADC1][0],
		                              LRADC_CACHE_SIZE,
		                              &data->mdata.data[i + PMUADC_ID_LRADC1]);
		}
	}

	irq_unlock(key);
#else
	//uint32_t timestamp = k_cycle_get_32();

	ret = pmuadc_enable_channels(dev, channels);
	if (ret) {
		return ret;
	}

	ret = pmuadc_wait_for_completion(dev);

	/*LOG_DBG("pmuadc wait channel:%d use %dus", channels,
		k_cyc_to_us_floor32(k_cycle_get_32() - timestamp));*/

#endif /* CONFIG_ADC_ACTS_ALWAYS_ON */

	if (!ret) {
		for (i = 0; i <= PMUADC_MAX_CHANNEL_ID; i++) {
			if (channels & BIT(i)) {
				if (data->chans_bitmap_vcc_pu & BIT(i)) {
					LOG_DBG("channel=%d uses vcc pullup", i);
					pmuadc_put_le16(data->mdata.data[2], data->mdata.data[i], sequence->buffer);/* VCC PU */
				} else if (data->chans_bitmap_svcc_pu & BIT(i)) {
					LOG_DBG("channel=%d uses svcc pullup", i);
					pmuadc_put_le16(data->mdata.data[4], data->mdata.data[i], sequence->buffer);/* SVCC PU */
				} else {
					LOG_DBG("channel=%d uses others pullup", i);
					sys_put_le16(data->mdata.data[i], sequence->buffer);/* OTHERS */
				}
			}
		}
	}

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	pmuadc_disable_channels(dev);
#endif

	return ret;
}

/* @brief Implementation of the ADC driver API function: adc_read. */
static int pmuadc_read(const struct device *dev,
			 const struct adc_sequence *sequence)
{
	int ret;

	ret = pmuadc_check_channels(dev, sequence);
	if (ret) {
		return ret;
	}
	
#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	pmuadc_lock(dev);
#endif

	ret = pmuadc_start_read(dev, sequence);

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	pmuadc_unlock(dev);
#endif

	return ret;
}

#ifdef CONFIG_ADC_ASYNC
/* @brief Implementation of the ADC driver API function: adc_read_sync. */
static int pmuadc_read_async(const struct device *dev,
			       const struct adc_sequence *sequence,
			       struct k_poll_signal *async)
{
	return -ENOTSUP;
}
#endif /* CONFIG_ADC_ASYNC */

static const struct adc_driver_api pmuadc_driver_api = {
	.channel_setup = pmuadc_channel_setup,
	.read          = pmuadc_read,
#ifdef CONFIG_ADC_ASYNC
	.read_async    = pmuadc_read_async,
#endif
};

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
static void pmuadc_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	struct pmuadc_drv_data *data = dev->data;
	const struct pmuadc_config_data *cfg = dev->config;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);
	struct pmuadc_cal_data *p_cal_data;
	uint32_t pending = pmuadc_reg->pending;
	uint32_t val;

	LOG_DBG("ctl:0x%x ctl2:0x%x mask:0x%x pending:0x%x channels:0x%x",
			pmuadc_reg->ctl, pmuadc_reg->ctl2, pmuadc_reg->intmask, pending, data->channels);

	if (pending & PMUADC_PD_BATV_PD) {
		val = pmuadc_reg->bat_data & BATADC_DATA_BATV_MASK;
		data->mdata.v.battery_voltage = pmu_adc_cal(val, &data->bat_adc_cal);
		data->channels &= ~BIT(0);
		LOG_DBG("New battery voltage: 0x%x", val);
	}

	if (pending & PMUADC_PD_DC5V_PD) {
		val = pmuadc_reg->dc5v_data & DC5VADC_DATA_DC5V_MASK;
		data->mdata.v.dc5v_voltage = pmu_adc_cal(val, &data->dc5v_adc_cal);
		data->channels &= ~BIT(1);
		LOG_DBG("New DC5V voltage: 0x%x", val);
	}

	if (pending & PMUADC_PD_VCC_PD) {
		val = pmuadc_reg->vcc_data & VCCADC_DATA_VCC_MASK;
		data->mdata.v.vcc_voltage = pmu_adc_cal(val, &data->vcc_adc_cal);
		data->channels &= ~BIT(2);
		LOG_DBG("New VCC voltage: 0x%x", val);
	}

	if (pending & PMUADC_PD_SENSOR_PD) {
		val = pmuadc_reg->sensor_data & SENSADC_DATA_SENSOR_MASK;
		data->mdata.v.sensor_temperature = pmu_adc_cal_sensor(val, data->sens_adc_cal.offset);
		data->channels &= ~BIT(3);
		LOG_DBG("New sensor temperature: 0x%04x", val);
	}

	if (pending & PMUADC_PD_SVCC_PD) {
		val = pmuadc_reg->svcc_data & SVCCADC_DATA_SVCC_MASK;
		data->mdata.v.svcc_voltage = pmu_adc_cal(val, &data->svcc_adc_cal);;
		data->channels &= ~BIT(4);
		LOG_DBG("New SVCC voltage: 0x%x", val);
	}

	LRADCx_PENDING_ALL(pending);

	pmuadc_reg->pending = pending;

	if ((!data->channels) && (++data->sample_cnt > cfg->debounce)) {
		LOG_DBG("complete");
		pmuadc_reg->intmask = 0;
		pmuadc_complete(dev);
	}
}
#else
static void sample_timer_handler(struct k_timer *timer)
{
	const struct device *dev = (const struct device *)k_timer_user_data_get(timer);
	struct pmuadc_drv_data *data = dev->data;
	struct pmuadc_cal_data *p_cal_data;
	static uint8_t seq_no = 0;
	static bool first_flag = true;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);

	/* sample bat/vcc/dc5v/sensor/svcc */
	data->multi_data.v.battery_voltage[seq_no] = pmuadc_reg->bat_data & BATADC_DATA_BATV_MASK;
	data->multi_data.v.battery_voltage[seq_no] = pmu_adc_cal(data->multi_data.v.battery_voltage[seq_no], &data->bat_adc_cal);

	data->multi_data.v.vcc_voltage[seq_no] = pmuadc_reg->vcc_data & VCCADC_DATA_VCC_MASK;
	data->multi_data.v.vcc_voltage[seq_no] = pmu_adc_cal(data->multi_data.v.vcc_voltage[seq_no], &data->vcc_adc_cal);

	data->multi_data.v.dc5v_voltage[seq_no] = pmuadc_reg->dc5v_data & DC5VADC_DATA_DC5V_MASK;
	data->multi_data.v.dc5v_voltage[seq_no] = pmu_adc_cal(data->multi_data.v.dc5v_voltage[seq_no], &data->dc5v_adc_cal);

	data->multi_data.v.sensor_temperature[seq_no] = pmuadc_reg->sensor_data & SENSADC_DATA_SENSOR_MASK;
	/* move it to pmuadc_start_read */
	//data->multi_data.v.sensor_temperature[seq_no] = pmu_adc_cal_sensor(data->multi_data.v.sensor_temperature[seq_no], data->sens_adc_cal.offset);

	data->multi_data.v.svcc_voltage[seq_no] = pmuadc_reg->svcc_data & SVCCADC_DATA_SVCC_MASK;
	data->multi_data.v.svcc_voltage[seq_no] = pmu_adc_cal(data->multi_data.v.svcc_voltage[seq_no], &data->svcc_adc_cal);

	/* sample lradc1~15 */
	LRADCx_SAMPLE_ALL(seq_no);

	if (first_flag) {
		/* fill cache with the first sample data */
		for (int i = 0; i < PMUADC_MAX_CHANNEL; i++) {
			for (int j = 1; j < LRADC_CACHE_SIZE; j++) {
				data->multi_data.data[i][j] = data->multi_data.data[i][0];
			}
		}
		first_flag = false;
	}

	seq_no = (seq_no + 1) % LRADC_CACHE_SIZE;

	k_timer_start(&data->sample_timer, K_MSEC(CONFIG_PMUADC_TIMER_POLL_MS), K_NO_WAIT);
}
#endif

/* @brief set the LRADC clock source and divisor */
static int pmuadc_clk_source_set(const struct device *dev)
{
	const struct pmuadc_config_data *cfg = dev->config;

	sys_write32(((cfg->clk_src & 0x7) << 4) | ((cfg->clk_div & 0x3)), CMU_LRADC1CLK);
	sys_write32(((cfg->clk_src & 0x7) << 4) | ((cfg->clk_div & 0x3)), CMU_LRADC2CLK);
	LOG_DBG("LRADC1CLK:0x%08x", sys_read32(CMU_LRADC1CLK));
	LOG_DBG("LRADC2CLK:0x%08x", sys_read32(CMU_LRADC2CLK));

	return 0;
}

/* @brief ADC core current bias setting */
static int pmuadc_bias_setting(const struct device *dev)
{
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);

	uint32_t reg  = pmuadc_reg->ctl;

	reg &= ~PMUADC_CTL_REG_IBIAS_BUF_MASK;
	reg |= PMUADC_CTL_REG_IBIAS_BUF(CONFIG_PMUADC_IBIAS_BUF_SEL);

	reg &= ~PMUADC_CTL_REG_IBIAS_ADC_MASK;
	reg |= PMUADC_CTL_REG_IBIAS_ADC(CONFIG_PMUADC_IBIAS_ADC_SEL);

	pmuadc_reg->ctl = reg;

	reg  = pmuadc_reg->ctl2;

	reg &= ~PMUADC_CTL2_REG_IBIAS_BUF_MASK;
	reg |= PMUADC_CTL_REG_IBIAS_BUF(CONFIG_PMUADC_IBIAS_BUF_SEL);

	reg &= ~PMUADC_CTL2_REG_IBIAS_ADC_MASK;
	reg |= PMUADC_CTL_REG_IBIAS_ADC(CONFIG_PMUADC_IBIAS_ADC_SEL);

	pmuadc_reg->ctl2 = reg;

	return 0;
}

/* @brief ADC channels over sampling times setting */
static int pmuadc_digital_setting(const struct device *dev)
{
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);
	uint32_t reg = pmuadc_reg->dig_ctl;

	reg &= ~PMUADCDIG_CTL_BAT_AVG_MASK;
	reg |= PMUADCDIG_CTL_BAT_AVG(CONFIG_PMUADC_BAT_AVG_CNT);

	reg &= ~PMUADCDIG_CTL_LRADC1_AVG_MASK;
	reg |= PMUADCDIG_CTL_LRADC1_AVG(CONFIG_PMUADC_LRADC1_AVG);

	pmuadc_reg->dig_ctl = reg;

	return 0;
}

static void adc_cal_fill_data(struct pmuadc_cal_data *p_data, uint32_t chan, int gain, int offset)
{
	if(!p_data) {
		return;
	}

	if (gain & 0x10)
		p_data->gain = gain - 0x20;
	else
		p_data->gain = gain;

	if (offset & 0x10)
		p_data->offset = offset - 0x20;
	else
		p_data->offset = offset;

	if (chan < PMUADC_ID_SENSOR)
		p_data->offset *= 16;
	else if (chan == PMUADC_ID_SENSOR)
		p_data->offset *= 10;
	else
		p_data->offset *= 4;
}

static void adc_cal_init(const struct device *dev)
{
	struct pmuadc_drv_data *data = dev->data;
	int offset = 0;
	int gain = 0;

	if (!soc_atp_get_pmu_calib(5, &offset)) {
		LOG_INF("get batv cal offset=0x%x", offset);
		adc_cal_fill_data(&data->bat_adc_cal, PMUADC_ID_BATV, 0, offset);
	}

	if (!soc_atp_get_pmu_calib(4, &offset)) {
		LOG_INF("get dc5v cal offset=0x%x", offset);
		adc_cal_fill_data(&data->dc5v_adc_cal, PMUADC_ID_DC5V, 0, offset);
	}

	if (!soc_atp_get_pmu_calib(8, &offset)) {
		LOG_INF("get vcc cal offset=0x%x", offset);
		adc_cal_fill_data(&data->vcc_adc_cal, PMUADC_ID_VCC, 0, offset);
	}

	if (!soc_atp_get_pmu_calib(7, &offset)) {
		LOG_INF("get sens cal offset=0x%x", offset);
		adc_cal_fill_data(&data->sens_adc_cal, PMUADC_ID_SENSOR, 0, offset);
	}

	if (!soc_atp_get_pmu_calib(0, &offset) && !soc_atp_get_pmu_calib(2, &gain)) {
		LOG_INF("get svcc/adc1 cal offset=0x%x, gain=0x%0x", offset, gain);
		adc_cal_fill_data(&data->lradc1_7_cal, PMUADC_ID_LRADC1, gain, offset);
		adc_cal_fill_data(&data->svcc_adc_cal, PMUADC_ID_SVCC, gain, offset);
	}

	if (!soc_atp_get_pmu_calib(1, &offset) && !soc_atp_get_pmu_calib(3, &gain)) {
		LOG_INF("get adc2 cal offset=0x%x, gain=0x%0x", offset, gain);
		adc_cal_fill_data(&data->lradc8_15_cal, PMUADC_ID_LRADC8, gain, offset);
	}
}


/* @brief PMU ADC initialization */
static int pmuadc_init(const struct device *dev)
{
	const struct pmuadc_config_data *cfg = dev->config;
	struct pmuadc_drv_data *data = dev->data;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(dev);
	uint8_t i;

	adc_cal_init(dev);
	/* configure the LRADC clock source */
	pmuadc_clk_source_set(dev);

	data->chans_bitmap_vcc_pu  = 0;
	data->chans_bitmap_svcc_pu = 0;
	for (i = 0; i < cfg->num_chans_vcc; i++) {
		data->chans_bitmap_vcc_pu |= (1 << cfg->chans_vcc[i]);
	}
	for (i = 0; i < cfg->num_chans_svcc; i++) {
		data->chans_bitmap_svcc_pu |= (1 << cfg->chans_svcc[i]);
	}

	/* LRADC1 CLK */
	acts_clock_peripheral_enable(cfg->clk_id);
	/* LRADC2 CLK */
	acts_clock_peripheral_enable(cfg->clk_id + 1);

	/* disable all ADC channels */
	pmuadc_reg->intmask = 0;
	pmuadc_reg->pending = pmuadc_reg->pending;
	pmuadc_reg->ctl  &= ~0xFFF;
	pmuadc_reg->ctl2 &= ~0xFF;
	/* set scan mode, scan one channel each time */
	pmuadc_reg->ctl  |= PMUADC_CTL_SCAN_MODE;
	pmuadc_reg->ctl2 |= PMUADC_CTL2_SCAN_MODE;

	pmuadc_bias_setting(dev);

	pmuadc_digital_setting(dev);

	k_busy_wait(300);

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	k_sem_init(&data->completion, 0, 1);
#else
	acts_clock_peripheral_enable(cfg->clk_id);
	acts_clock_peripheral_enable(cfg->clk_id + 1);
	pmuadc_reg->ctl  |= (PMUADC_CTL_ALL_CHAN_MASK  | PMUADC_CTL_PMUADC_EN);
	pmuadc_reg->ctl2 |= (PMUADC_CTL2_ALL_CHAN_MASK | PMUADC_CTL2_PMUADC_EN);
	k_timer_init(&data->sample_timer, sample_timer_handler, NULL);
	k_timer_user_data_set(&data->sample_timer, (void *)dev);
	k_timer_start(&data->sample_timer, K_MSEC(CONFIG_PMUADC_TIMER_POLL_MS), K_NO_WAIT);
#endif

	k_sem_init(&data->lock, 1, 1);

	if (cfg->irq_config) {
		cfg->irq_config();
	}
	
	return 0;
}


#ifdef CONFIG_PM_DEVICE
int adc_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;
	const struct pmuadc_config_data *cfg = device->config;
	struct pmuadc_drv_data *data = device->data;

#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
	static uint32_t pmuadc_ctl_bak;
	static uint32_t pmuadc_ctl2_bak;
	struct acts_pmu_adc *pmuadc_reg = get_pmuadc_reg_base(device);
#endif

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("adc wakeup\n");
		acts_clock_peripheral_enable(cfg->clk_id);
		acts_clock_peripheral_enable(cfg->clk_id + 1);
#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
		pmuadc_reg->ctl  = (pmuadc_ctl_bak  & ~PMUADC_CTL_PMUADC_EN);
		pmuadc_reg->ctl2 = (pmuadc_ctl2_bak & ~PMUADC_CTL2_PMUADC_EN);
		LOG_DBG("%d PMUADC_CTL :0x%x", __LINE__, pmuadc_reg->ctl);
		LOG_DBG("%d PMUADC_CTL2:0x%x", __LINE__, pmuadc_reg->ctl2);
		k_busy_wait(300);
		pmuadc_reg->ctl  |= PMUADC_CTL_PMUADC_EN;
		pmuadc_reg->ctl2 |= PMUADC_CTL2_PMUADC_EN;
		LOG_DBG("%d PMUADC_CTL :0x%x", __LINE__, pmuadc_reg->ctl);
		LOG_DBG("%d PMUADC_CTL2:0x%x", __LINE__, pmuadc_reg->ctl2);
		k_busy_wait(300);
#else
		irq_enable(IRQ_ID_LRADC);
#endif
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		if (!k_sem_count_get(&data->lock)) {
			printk("adc busy, not suspend\n");
			return -EINVAL;
		}
		LOG_INF("adc sleep\n");
#ifdef CONFIG_ADC_ACTS_ALWAYS_ON
		pmuadc_ctl_bak = pmuadc_reg->ctl;
		pmuadc_ctl2_bak = pmuadc_reg->ctl2;
		pmuadc_disable_channels(device);
		acts_clock_peripheral_disable(cfg->clk_id);
		acts_clock_peripheral_disable(cfg->clk_id + 1);
#else
		irq_disable(IRQ_ID_LRADC);
#endif
		break;
	//case PM_DEVICE_ACTION_EARLY_SUSPEND:

	//	break;
	//case PM_DEVICE_ACTION_LATE_RESUME:

	//	break;
	default:
		ret = -EINVAL;

	}
	return 0;
}
#else
#define adc_pm_control 	NULL
#endif

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
static void pmuadc_irq_config(void);
#endif

/* pmu adc driver data */
static struct pmuadc_drv_data pmuadc_drv_data0;

/* pmu adc config data */
static const struct pmuadc_config_data pmuadc_config_data0 = {
	.reg_base = REG_BASE,    //PMUADC_CTL,
	.clk_id = CLK_ID,        //CLOCK_ID_LRADC,
	.clk_src = CLOCK_SOURCE, //CONFIG_PMUADC_CLOCK_SOURCE,
	.clk_div = CLOCK_DIV,   //CONFIG_PMUADC_CLOCK_DIV,
#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
	.debounce = CONFIG_PMUADC_DEBOUNCE,
	.irq_config = pmuadc_irq_config,
#endif
	.chans_vcc      = DT_PROP_OR(PMUADCNODE, chans_vcc_pu, {0}),
	.num_chans_vcc  = DT_PROP_LEN_OR(PMUADCNODE, chans_vcc_pu, 0),
	.chans_svcc     = DT_PROP_OR(PMUADCNODE, chans_svcc_pu, {0}),
	.num_chans_svcc = DT_PROP_LEN_OR(PMUADCNODE, chans_svcc_pu, 0),
};

#if DT_NODE_HAS_STATUS(PMUADCNODE, okay)
PM_DEVICE_DT_DEFINE(PMUADCNODE, adc_pm_control);
DEVICE_DT_DEFINE(PMUADCNODE, &pmuadc_init, PM_DEVICE_DT_GET(PMUADCNODE),
	    &pmuadc_drv_data0, &pmuadc_config_data0,
	    PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &pmuadc_driver_api);
#endif

#ifndef CONFIG_ADC_ACTS_ALWAYS_ON
static void pmuadc_irq_config(void)
{
	IRQ_CONNECT(IRQ_ID_LRADC, CONFIG_PMUADC_IRQ_PRI,
			pmuadc_isr,
			DEVICE_DT_GET(PMUADCNODE), 0);
	irq_enable(IRQ_ID_LRADC);
}
#endif

