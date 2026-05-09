/* clock_control.h - public clock controller driver API */

/*
 * Copyright (c) 2015 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public Clock Control APIs
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_CLOCK_CONTROL_H_
#define ZEPHYR_INCLUDE_DRIVERS_CLOCK_CONTROL_H_

/**
 * @brief Clock Control Interface
 * @defgroup clock_control_interface Clock Control Interface
 * @ingroup io_interfaces
 * @{
 */

#include <errno.h>
#include <stddef.h>

#include <zephyr/types.h>
#include <zephyr/device.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/slist.h>

#include "soc_clock.h"

#ifdef __cplusplus
extern "C" {
#endif


/* DTS config for CMU */
#define CMUNODE	DT_NODELABEL(cmu)
#define CMUPROP(prop)	DT_PROP(CMUNODE, prop)
#define CMU_HAS_PROP(prop)	DT_NODE_HAS_PROP(CMUNODE, prop)

#define CMUANA_REG_BASE DT_REG_ADDR_BY_IDX(CMUNODE, 0)
#define CMUDIG_REG_BASE DT_REG_ADDR_BY_IDX(CMUNODE, 1)

#define COREPLL_FREQ CMUPROP(corepll_freq)
#define DEVPLL_FREQ CMUPROP(devpll_freq)
#define CORE_CLK_DEFAULT CMUPROP(core_clock)
#define SPINOR_CLK_DEFAULT CMUPROP(nor_clock)
#define SHARERAM_CLK_DEFAULT CMUPROP(shareram_clock)

/*
 * @struct acts_cmu_analog
 * @brief Actions CMU Analog controller hardware register
 */
struct acts_cmu_analog {
#if defined CONFIG_SOC_FALCON
	volatile uint32_t hosc_ctl; /* +0, hosc control */
	volatile uint32_t hoscldo_ctl; /* +0x04, HOSCLDO control */
	volatile uint32_t rc64m_ctl; /* +0x08, RC64M control */
	volatile uint32_t reserved_1; /* +0x0c, reserved1 */
	volatile uint32_t losc_ctl; /* +0x10, LOSC control */
	volatile uint32_t rc4m_ctl; /* +0x14, RC4M control */
	volatile uint32_t reserved_2; /* +0x18, reserved2 */
	volatile uint32_t avddldo_ctl; /* +0x1c, AVDDLDO control */
	volatile uint32_t corepll_ctl; /* +0x20, corepll control */
	volatile uint32_t devpll_ctl; /* +0x24, devpll control */
	volatile uint32_t dsppll_ctl; /* +0x28, dsppll control */
	volatile uint32_t reserved_3; /* +0x2c, reserved3 */
	volatile uint32_t audiopll0_ctl; /* +0x30, audiopll0 control */
	volatile uint32_t audiopll1_ctl; /* +0x34, audiopll1 control */
	volatile uint32_t reserved_4[11]; /* +0x38, reserved4 */	
	volatile uint32_t rc32k_ctl; /* +0x64, RC32K control */
	volatile uint32_t rc32k_cal; /* +0x68, RC32K calibration register */
	volatile uint32_t rc32k_count; /* +0x6c, RC32K calibration counter register */
	volatile uint32_t hoscok_ctl; /* +0x70, RC32K calibration register */
	volatile uint32_t hcl200k_ctl; /* +0x74, HCL200K clock control register */
	volatile uint32_t hglfclk_ctl; /* +0x78, HOSC Generate Low Freq clock control register */
#elif defined CONFIG_SOC_EAGLE
	volatile uint32_t hosc_ctl; /* +0, hosc control */
	volatile uint32_t hoscldo_ctl; /* +0x04, HOSCLDO control */
	volatile uint32_t reserved_1[2]; /* reserved1 */
	volatile uint32_t rc4m_ctl; /* +0x10, LOSC control */
	volatile uint32_t reserved_2[3]; /* reserved2 */
	volatile uint32_t avddldo_ctl; /* +0x20, AVDDLDO control */
	volatile uint32_t corepll_ctl; /* +0x24, corepll control */
	volatile uint32_t reserved_3[3]; /* +0x28, reserved3 */
	volatile uint32_t spll_ctl; /* +0x34, dsppll control */
	volatile uint32_t audiopll0_ctl; /* +0x38, audiopll0 control */
	volatile uint32_t reserved_4[10]; /* reserved4 */	
	volatile uint32_t rc32k_ctl; /* +0x64, RC32K control */
	volatile uint32_t rc32k_cal; /* +0x68, RC32K calibration register */
	volatile uint32_t rc32k_count; /* +0x6c, RC32K calibration counter register */
	volatile uint32_t hoscok_ctl; /* +0x70, RC32K calibration register */
	volatile uint32_t hcl200k_ctl; /* +0x74, HCL200K clock control register */
	volatile uint32_t hglfclk_ctl; /* +0x78, HOSC Generate Low Freq clock control register */	
#endif
};

/*
 * @struct acts_cmu_digital
 * @brief Actions CMU Digital controller hardware register
 */
#if defined CONFIG_SOC_FALCON
struct acts_cmu_digital {
	volatile uint32_t cmu_sysclk; /* +0, sys clock control */
	volatile uint32_t cmu_devclken0; /* +0x04, device clock control0 */
	volatile uint32_t cmu_devclken1; /* +0x08, device clock control1 */
	volatile uint32_t cmu_devclken2; /* +0x0c, device clock control2 */
	volatile uint32_t cmu_sd0clk; /* +0x10, SD0 CLK control */
	volatile uint32_t cmu_sd1clk; /* +0x14, SD1 CLK control */
	volatile uint32_t cmu_spi5clk; /* +0x18, SPI5 CLK control */
	volatile uint32_t cmu_spi4clk; /* +0x1c, SPI4 CLK control */
	volatile uint32_t cmu_spi0clk; /* +0x20, SPI0 CLK control */
	volatile uint32_t cmu_spi1clk; /* +0x24, SPI1 CLK control */
	volatile uint32_t cmu_spi2clk; /* +0x28, SPI2 CLK control */
	volatile uint32_t cmu_spi3clk; /* +0x2c, SPI3 CLK control */
	volatile uint32_t cmu_otfdclk; /* +0x30, OTFD CLK control */
	volatile uint32_t cmu_declk; /* +0x34, DE CLK control */
	volatile uint32_t cmu_lcdclk; /* +0x38, LCD CLK control */	
	volatile uint32_t cmu_secclk; /* +0x3c, SEC CLK control */
	volatile uint32_t cmu_pwm0clk; /* +0x40, PWM0 CLK control */
	volatile uint32_t cmu_pwm1clk; /* +0x44, PWM1 CLK control */
	volatile uint32_t cmu_pwm2clk; /* +0x48, PWM2 CLK control */
	volatile uint32_t cmu_pwm3clk; /* +0x4c, PWM3 CLK control */
	volatile uint32_t cmu_pwm4clk; /* +0x50, PWM4 CLK control */
	volatile uint32_t cmu_pwm5clk; /* +0x54, PWM5 CLK control */
	volatile uint32_t reserved_1[2]; /* +0x58, reserved1 */
	volatile uint32_t cmu_timer0clk; /* +0x60, TIMER0 CLK control */
	volatile uint32_t cmu_timer1clk; /* +0x64, TIMER1 CLK control */
	volatile uint32_t cmu_timer2clk; /* +0x68, TIMER2 CLK control */
	volatile uint32_t cmu_timer3clk; /* +0x6c, TIMER3 CLK control */
	volatile uint32_t cmu_timer4clk; /* +0x70, TIMER4 CLK control */
	volatile uint32_t cmu_timer5clk; /* +0x74, TIMER5 CLK control */
	volatile uint32_t cmu_dsptimer6clk; /* +0x78, DSPTIMER6 CLK control */
	volatile uint32_t cmu_dsptimer7clk; /* +0x7c, DSPTIMER7 CLK control */
	volatile uint32_t cmu_i2c0clk; /* +0x80, I2C0 CLK control */
	volatile uint32_t cmu_i2c1clk; /* +0x84, I2C1 CLK control */
	volatile uint32_t cmu_i2c2clk; /* +0x88, I2C2 CLK control */
	volatile uint32_t cmu_i2c3clk; /* +0x8c, I2C3 CLK control */
	volatile uint32_t cmu_i2c4clk; /* +0x90, I2C4 CLK control */
	volatile uint32_t cmu_i2c5clk; /* +0x94, I2C5 CLK control */
	volatile uint32_t cmu_otpclk; /* +0x98, OTP CLK control */
	volatile uint32_t cmu_irclk; /* +0x9c, IR CLK control */
	volatile uint32_t cmu_lradcclk; /* +0xa0, LRADC CLK control */
	volatile uint32_t cmu_wdclk; /* +0xa4, WatchDog CLK control */
	volatile uint32_t cmu_gpioclk; /* +0xa8, GPIO CLK control */
	volatile uint32_t cmu_pmuwkupclk; /* +0xac, PMU Wakeup CLK control */
	volatile uint32_t cmu_auddspclk; /* +0xb0, AudioDSP CLK control */
	volatile uint32_t cmu_asrcclk; /* +0xb4, ASRC CLK control */
	volatile uint32_t cmu_dacclk; /* +0xb8, DAC CLK control */
	volatile uint32_t cmu_adcclk; /* +0xbc, ADC CLK control */
	volatile uint32_t cmu_i2sg0clk; /* +0xc0, I2SG0 CLK control */
	volatile uint32_t cmu_i2sg1clk; /* +0xc4, I2SG1 CLK control */
	volatile uint32_t cmu_i2sg2clk; /* +0xc8, I2SG2 CLK control */
	volatile uint32_t cmu_i2sg3clk; /* +0xcc, I2SG3 CLK control */
	volatile uint32_t cmu_i2sg4clk; /* +0xd0, I2SG4 CLK control */
	volatile uint32_t reserved_2; /* +0xd4, reserved2 */
	volatile uint32_t cmu_i2stxclk; /* +0xd8, I2STX CLK control */
	volatile uint32_t cmu_i2srxclk; /* +0xdc, I2SRX CLK control */
	volatile uint32_t cmu_spdiftxclk; /* +0xe0, SPDIFTX CLK control */
	volatile uint32_t cmu_spdifrxclk; /* +0xe4, SPDIFRX CLK control */
	volatile uint32_t reserved_3; /* +0xe8, reserved3 */
	volatile uint32_t cmu_dmicclk; /* +0xec, DMIC CLK control */
	volatile uint32_t cmu_cecclk; /* +0xf0, CEC CLK control */	
	volatile uint32_t cmu_cimclk; /* +0xf4, CIM CLK control */
	volatile uint32_t reserved_4; /* +0xf8, reserved4 */
	volatile uint32_t cmu_regdspaccen; /* +0xfc, Reg DSP Access Enable register */	
	volatile uint32_t cmu_memclken0; /* +0x100, Memory Clock Enable control 0 */
	volatile uint32_t cmu_memclken1; /* +0x104, Memory Clock Enable control 1 */
	volatile uint32_t cmu_memclken2; /* +0x108, Memory Clock Enable control 2 */
	volatile uint32_t cmu_memclken3; /* +0x10c, Memory Clock Enable control 3 */
	volatile uint32_t cmu_memclksrc0; /* +0x110, Memory Clock Source control 0 */
	volatile uint32_t cmu_memclksrc1; /* +0x114, Memory Clock Source control 1 */
	volatile uint32_t cmu_memclksrc2; /* +0x118, Memory Clock Source control 2 */
	volatile uint32_t cmu_memclksrc3; /* +0x11c, Memory Clock Source control 3 */
	volatile uint32_t cmu_s1clkctl; /* +0x120, S1 Clock Control */
	volatile uint32_t cmu_s1btclkctl; /* +0x124, S1BT Clock Control */
	volatile uint32_t reserved_5; /* +0x128, reserved5 */
	volatile uint32_t cmu_s3clkctl; /* +0x12c, S3 Clock Control */
	volatile uint32_t cmu_digitaldebug; /* +0x130, CMU Digital Debug control register */
	volatile uint32_t cmu_tst_ctl; /* +0x134, CMU Test control register */
};
#elif defined CONFIG_SOC_EAGLE
struct acts_cmu_digital {
	volatile uint32_t cmu_sysclk; /* +0, sys clock control */
	volatile uint32_t cmu_devclken0; /* +0x04, device clock control0 */
	volatile uint32_t cmu_devclken1; /* +0x08, device clock control1 */
	volatile uint32_t cmu_devclken2; /* +0x0c, device clock control2 */
	volatile uint32_t cmu_sd0clk; /* +0x10, SD0 CLK control */
	volatile uint32_t cmu_sd1clk; /* +0x14, SD1 CLK control */
	volatile uint32_t reserved_0[2];
	volatile uint32_t cmu_spi0clk; /* +0x20, SPI0 CLK control */
	volatile uint32_t reserved_1;
	volatile uint32_t cmu_spi2clk; /* +0x28, SPI2 CLK control */
	volatile uint32_t cmu_spi3clk; /* +0x2c, SPI3 CLK control */
	volatile uint32_t cmu_lcdclk; /* +0x30, LCD CLK control */
	volatile uint32_t cmu_segledclk; /* +0x34, SEGLED CLK control */
	volatile uint32_t reserved_2[4];
	volatile uint32_t cmu_secclk; /* +0x48, SEC CLK control */
	volatile uint32_t reserved_3;
	volatile uint32_t cmu_pwm0clk; /* +0x50, PWM0 CLK control */
	volatile uint32_t cmu_pwm1clk; /* +0x54, PWM1 CLK control */
	volatile uint32_t cmu_pwm2clk; /* +0x58, PWM2 CLK control */
	volatile uint32_t cmu_pwm3clk; /* +0x5c, PWM3 CLK control */
	volatile uint32_t cmu_pwm4clk; /* +0x60, PWM4 CLK control */
	volatile uint32_t cmu_pwm5clk; /* +0x64, PWM5 CLK control */
	volatile uint32_t reserved_4[2];
	volatile uint32_t cmu_timer0clk; /* +0x70, TIMER0 CLK control */
	volatile uint32_t cmu_timer1clk; /* +0x74, TIMER1 CLK control */
	volatile uint32_t cmu_timer2clk; /* +0x78, TIMER2 CLK control */
	volatile uint32_t cmu_timer3clk; /* +0x7c, TIMER3 CLK control */
	volatile uint32_t cmu_timer4clk; /* +0x80, TIMER4 CLK control */
	volatile uint32_t cmu_timer5clk; /* +0x84, TIMER5 CLK control */
	volatile uint32_t cmu_dsptimer6clk; /* +0x88, DSPTIMER6 CLK control */
	volatile uint32_t cmu_dsptimer7clk; /* +0x8c, DSPTIMER7 CLK control */
	volatile uint32_t cmu_i2c0clk; /* +0x90, I2C0 CLK control */
	volatile uint32_t cmu_i2c1clk; /* +0x94, I2C1 CLK control */
	volatile uint32_t reserved_5[2];
	volatile uint32_t cmu_pmuwkupclk; /* +0xa0, PMU Wakeup CLK control */
	volatile uint32_t cmu_lradc1clk; /* +0xa4 */
	volatile uint32_t cmu_lradc2clk; /* +0xa8 */
	volatile uint32_t cmu_fmclk; /* +0xac */
	volatile uint32_t cmu_wdclk; /* +0xb0 */
	volatile uint32_t cmu_gpioclk; /* +0xb4 */
	volatile uint32_t cmu_irclk; /* +0xb8 */
	volatile uint32_t cmu_auddspclk; /* +0xbc, AudioDSP CLK control */
	volatile uint32_t cmu_asrcclk; /* +0xc0, ASRC CLK control */
	volatile uint32_t cmu_dacclk; /* +0xc4, DAC CLK control */
	volatile uint32_t cmu_adcclk; /* +0xc8, ADC CLK control */
	volatile uint32_t cmu_dmicclk; /* +0xcc */
	volatile uint32_t cmu_i2sg0clk; /* +0xd0, I2SG0 CLK control */
	volatile uint32_t cmu_i2sg1clk; /* +0xd4, I2SG1 CLK control */
	volatile uint32_t cmu_i2sg2clk; /* +0xd8, I2SG2 CLK control */
	volatile uint32_t cmu_i2sg3clk; /* +0xdc, I2SG3 CLK control */
	volatile uint32_t reserved_6[2];
	volatile uint32_t cmu_i2stxclk; /* +0xe8, I2STX CLK control */
	volatile uint32_t cmu_i2srxclk; /* +0xec, I2SRX CLK control */
	volatile uint32_t cmu_spdiftxclk; /* +0xf0, SPDIFTX CLK control */
	volatile uint32_t cmu_spdifrxclk; /* +0xf4, SPDIFRX CLK control */
	volatile uint32_t cmu_cecclk; /* +0xf8, CEC CLK control */	
	volatile uint32_t cmu_regdspaccen; /* +0xfc, Reg DSP Access Enable register */	
	volatile uint32_t cmu_memclken0; /* +0x100, Memory Clock Enable control 0 */
	volatile uint32_t cmu_memclken1; /* +0x104, Memory Clock Enable control 1 */
	volatile uint32_t reserved_7[2];
	volatile uint32_t cmu_memclksrc0; /* +0x110, Memory Clock Source control 0 */
	volatile uint32_t cmu_memclksrc1; /* +0x114, Memory Clock Source control 1 */
	volatile uint32_t reserved_8[2];
	volatile uint32_t cmu_s1clkctl; /* +0x120, S1 Clock Control */
	volatile uint32_t cmu_s1btclkctl; /* +0x124, S1BT Clock Control */
	volatile uint32_t reserved_9[2];
	volatile uint32_t cmu_s3clkctl; /* +0x130, S3 Clock Control */
	volatile uint32_t reserved_10[19];
	volatile uint32_t cmu_digitaldebug; /* +0x180, CMU Digital Debug control register */
	volatile uint32_t cmu_tst_ctl; /* +0x184, CMU Test control register */
};
#else
struct acts_cmu_digital {
	volatile uint32_t cmu_sysclk; /* +0, sys clock control */
	volatile uint32_t cmu_devclken0; /* +0x04, device clock control0 */
	volatile uint32_t cmu_devclken1; /* +0x08, device clock control1 */
	volatile uint32_t cmu_devclken2; /* +0x0c, device clock control2 */
	volatile uint32_t cmu_sd0clk; /* +0x10, SD0 CLK control */
	volatile uint32_t cmu_sd1clk; /* +0x14, SD1 CLK control */
	volatile uint32_t cmu_spi5clk; /* +0x18, SPI5 CLK control */
	volatile uint32_t cmu_spi4clk; /* +0x1c, SPI4 CLK control */
	volatile uint32_t cmu_spi0clk; /* +0x20, SPI0 CLK control */
	volatile uint32_t cmu_spi1clk; /* +0x24, SPI1 CLK control */
	volatile uint32_t cmu_spi2clk; /* +0x28, SPI2 CLK control */
	volatile uint32_t cmu_spi3clk; /* +0x2c, SPI3 CLK control */
	volatile uint32_t cmu_otfdclk; /* +0x30, OTFD CLK control */
	volatile uint32_t cmu_declk; /* +0x34, DE CLK control */
	volatile uint32_t cmu_lcdclk; /* +0x38, LCD CLK control */	
	volatile uint32_t cmu_secclk; /* +0x3c, SEC CLK control */
	volatile uint32_t cmu_pwm0clk; /* +0x40, PWM0 CLK control */
	volatile uint32_t cmu_pwm1clk; /* +0x44, PWM1 CLK control */
	volatile uint32_t cmu_pwm2clk; /* +0x48, PWM2 CLK control */
	volatile uint32_t cmu_pwm3clk; /* +0x4c, PWM3 CLK control */
	volatile uint32_t cmu_pwm4clk; /* +0x50, PWM4 CLK control */
	volatile uint32_t cmu_pwm5clk; /* +0x54, PWM5 CLK control */
	volatile uint32_t reserved_1[2]; /* +0x58, reserved1 */
	volatile uint32_t cmu_timer0clk; /* +0x60, TIMER0 CLK control */
	volatile uint32_t cmu_timer1clk; /* +0x64, TIMER1 CLK control */
	volatile uint32_t cmu_timer2clk; /* +0x68, TIMER2 CLK control */
	volatile uint32_t cmu_timer3clk; /* +0x6c, TIMER3 CLK control */
	volatile uint32_t cmu_timer4clk; /* +0x70, TIMER4 CLK control */
	volatile uint32_t cmu_timer5clk; /* +0x74, TIMER5 CLK control */
	volatile uint32_t cmu_dsptimer6clk; /* +0x78, DSPTIMER6 CLK control */
	volatile uint32_t cmu_dsptimer7clk; /* +0x7c, DSPTIMER7 CLK control */
	volatile uint32_t cmu_i2c0clk; /* +0x80, I2C0 CLK control */
	volatile uint32_t cmu_i2c1clk; /* +0x84, I2C1 CLK control */
	volatile uint32_t cmu_i2c2clk; /* +0x88, I2C2 CLK control */
	volatile uint32_t cmu_i2c3clk; /* +0x8c, I2C3 CLK control */
	volatile uint32_t cmu_i2c4clk; /* +0x90, I2C4 CLK control */
	volatile uint32_t cmu_i2c5clk; /* +0x94, I2C5 CLK control */
	volatile uint32_t cmu_otpclk; /* +0x98, OTP CLK control */
	volatile uint32_t cmu_irclk; /* +0x9c, IR CLK control */
	volatile uint32_t cmu_lradcclk; /* +0xa0, LRADC CLK control */
	volatile uint32_t cmu_wdclk; /* +0xa4, WatchDog CLK control */
	volatile uint32_t cmu_gpioclk; /* +0xa8, GPIO CLK control */
	volatile uint32_t cmu_pmuwkupclk; /* +0xac, PMU Wakeup CLK control */
	volatile uint32_t cmu_auddspclk; /* +0xb0, AudioDSP CLK control */
	volatile uint32_t cmu_asrcclk; /* +0xb4, ASRC CLK control */
	volatile uint32_t cmu_dacclk; /* +0xb8, DAC CLK control */
	volatile uint32_t cmu_adcclk; /* +0xbc, ADC CLK control */
	volatile uint32_t cmu_i2sg0clk; /* +0xc0, I2SG0 CLK control */
	volatile uint32_t cmu_i2sg1clk; /* +0xc4, I2SG1 CLK control */
	volatile uint32_t cmu_i2sg2clk; /* +0xc8, I2SG2 CLK control */
	volatile uint32_t cmu_i2sg3clk; /* +0xcc, I2SG3 CLK control */
	volatile uint32_t cmu_i2sg4clk; /* +0xd0, I2SG4 CLK control */
	volatile uint32_t reserved_2; /* +0xd4, reserved2 */
	volatile uint32_t cmu_i2stxclk; /* +0xd8, I2STX CLK control */
	volatile uint32_t cmu_i2srxclk; /* +0xdc, I2SRX CLK control */
	volatile uint32_t cmu_spdiftxclk; /* +0xe0, SPDIFTX CLK control */
	volatile uint32_t cmu_spdifrxclk; /* +0xe4, SPDIFRX CLK control */
	volatile uint32_t reserved_3; /* +0xe8, reserved3 */
	volatile uint32_t cmu_dmicclk; /* +0xec, DMIC CLK control */
	volatile uint32_t cmu_cecclk; /* +0xf0, CEC CLK control */	
	volatile uint32_t cmu_cimclk; /* +0xf4, CIM CLK control */
	volatile uint32_t reserved_4; /* +0xf8, reserved4 */
	volatile uint32_t cmu_regdspaccen; /* +0xfc, Reg DSP Access Enable register */	
	volatile uint32_t cmu_memclken0; /* +0x100, Memory Clock Enable control 0 */
	volatile uint32_t cmu_memclken1; /* +0x104, Memory Clock Enable control 1 */
	volatile uint32_t cmu_memclken2; /* +0x108, Memory Clock Enable control 2 */
	volatile uint32_t cmu_memclken3; /* +0x10c, Memory Clock Enable control 3 */
	volatile uint32_t cmu_memclksrc0; /* +0x110, Memory Clock Source control 0 */
	volatile uint32_t cmu_memclksrc1; /* +0x114, Memory Clock Source control 1 */
	volatile uint32_t cmu_memclksrc2; /* +0x118, Memory Clock Source control 2 */
	volatile uint32_t cmu_memclksrc3; /* +0x11c, Memory Clock Source control 3 */
	volatile uint32_t cmu_s1clkctl; /* +0x120, S1 Clock Control */
	volatile uint32_t cmu_s1btclkctl; /* +0x124, S1BT Clock Control */
	volatile uint32_t reserved_5; /* +0x128, reserved5 */
	volatile uint32_t cmu_s3clkctl; /* +0x12c, S3 Clock Control */
	volatile uint32_t cmu_digitaldebug; /* +0x130, CMU Digital Debug control register */
	volatile uint32_t cmu_tst_ctl; /* +0x134, CMU Test control register */
};
#endif

/* enum for CMU Module */
typedef enum {
	SYS_CLKSRC_RC4M = 0,
	SYS_CLKSRC_HOSC,
	SYS_CLKSRC_COREPLL,
	SYS_CLKSRC_RC64M,
	SYS_CLKSRC_REV,
	SYS_CLKSRC_DEVPLL,
	SYS_CLKSRC_RC32K
} sys_clk_src_e;

typedef enum {
	DEV_CLKSRC_HOSC = 0,
	DEV_CLKSRC_COREPLL,
	DEV_CLKSRC_DEVPLL,
	DEV_CLKSRC_RC64M,
} dev_clk_src_e;

struct calibrate_param {
	uint32_t cal_freq;
	uint32_t cal_multi;
};

/* Used to select all subsystem of a clock controller */
#define CLOCK_CONTROL_SUBSYS_ALL	NULL

/**
 * @brief Current clock status.
 */
enum clock_control_status {
	CLOCK_CONTROL_STATUS_STARTING,
	CLOCK_CONTROL_STATUS_OFF,
	CLOCK_CONTROL_STATUS_ON,
	CLOCK_CONTROL_STATUS_UNKNOWN
};

/**
 * struct cmu_config_data
 * @brief The hardware data that related to Actions CMU Module
 */
struct cmu_config_data {
	uint32_t cmua_reg_base; /* CMUA controller register base address */
	uint32_t cmud_reg_base; /* CMUD controller register base address */
};


/**
 * struct clock_src_ctx
 * @brief clock source context
 */
struct clock_src_ctx {
	uint8_t clock_src_id;
	enum clock_control_status clock_src_status;
	uint32_t clock_src_freq_hz;
	int      clock_src_cnt;
};


struct clock_dev
{
	bool use_flag;
	bool clk_enable_flag;
	uint8_t clock_src_id;
	uint8_t clock_dev_id;
	uint32_t device_max_freq_hz;
	uint32_t device_true_freq_hz;
};

/**
 * struct cmu_drv_data
 * @brief The meta data which related to Actions CMU Module.
 */
struct cmu_drv_data {
	struct calibrate_param cmu_rc32k_cal;
	struct clock_src_ctx cmu_rc4m_ctx;
	struct clock_src_ctx cmu_hosc_ctx;
	struct clock_src_ctx cmu_corepll_ctx;
#if defined CONFIG_SOC_FALCON
	struct clock_src_ctx cmu_rc64m_ctx;
	struct clock_src_ctx cmu_devpll_ctx;
#elif defined CONFIG_SOC_EAGLE
	struct clock_src_ctx cmu_spll_ctx;
	struct clock_src_ctx cmu_spll48m_ctx;
#endif

	struct clock_dev cmu_clock_dev[SUPPORT_CLOCK_DEV_NUM];
};


/* @brief get the base address of CMU analog register */
static inline struct acts_cmu_analog *get_cmualog_reg_base(const struct device *dev)
{
	const struct cmu_config_data *cfg = dev->config;
	return (struct acts_cmu_analog *)(cfg->cmua_reg_base);
}

/* @brief get the base address of CMU digital register */
static inline struct acts_cmu_digital *get_cmudig_reg_base(const struct device *dev)
{
	const struct cmu_config_data *cfg = dev->config;
	return (struct acts_cmu_digital *)(cfg->cmud_reg_base);
}


/* Clock control API */

/**
 * clock_control_subsys_t is a type to identify a clock controller sub-system.
 * Such data pointed is opaque and relevant only to the clock controller
 * driver instance being used.
 */
typedef void *clock_control_subsys_t;

/**
 * clock_control_subsys_rate_t is a type to identify a clock
 * controller sub-system rate.  Such data pointed is opaque and
 * relevant only to set the clock controller rate of the driver
 * instance being used.
 */
typedef void *clock_control_subsys_rate_t;

typedef int (*clock_control_udelay)(const struct device *dev, uint32_t us);

typedef int (*clock_control)(const struct device *dev,
			     clock_control_subsys_t sys);

typedef int (*clock_control_getpll)(const struct device *dev);

typedef int (*clock_control_get)(const struct device *dev,
				 clock_control_subsys_t sys,
				 uint32_t *rate);

typedef enum clock_control_status (*clock_control_get_status_fn)(
						    const struct device *dev,
						    clock_control_subsys_t sys);

typedef int (*clock_control_set)(const struct device *dev,
				 clock_control_subsys_t sys,
				 clock_control_subsys_rate_t rate);

typedef uint32_t (*clock_control_set_calcyc)(const struct device *dev, uint32_t cal_cyc);

typedef int (*clock_control_calibrate)(const struct device *dev, struct calibrate_param *cal_result);

typedef int (*clock_control_get_calibrate)(const struct device *dev, struct calibrate_param *cal_result);

typedef int (*clock_control_set_hosc_cap)(const struct device *dev, uint8_t hosc_cap);

struct clock_control_driver_api {
	clock_control_udelay udelay;
	clock_control			on;
	clock_control			off;
	clock_control_getpll get_corepll;
	clock_control_getpll get_devpll;
	clock_control_get		get_rate;
	clock_control_get_status_fn	get_status;
	clock_control_set		set_rate;
	clock_control_set_calcyc set_rc32k_calcyc;
	clock_control_calibrate calibrate_rc32k;
	clock_control_calibrate calibrate_rc64m;
	clock_control_get_calibrate get_calibrate_rc32k;
	clock_control_calibrate calibrate_osc24m;
	clock_control_calibrate calibrate_LOSC;
	clock_control_set_hosc_cap set_hosc_cap;
};


static inline int clock_control_delay(const struct device *dev, uint32_t us)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	return api->udelay(dev, us);
}



/**
 * @brief Enable a clock controlled by the device
 *
 * On success, the clock is enabled and ready when this function
 * returns. This function may sleep, and thus can only be called from
 * thread context.
 *
 * Use @ref clock_control_async_on() for non-blocking operation.
 *
 * @param dev Device structure whose driver controls the clock.
 * @param sys Opaque data representing the clock.
 * @return 0 on success, negative errno on failure.
 */
static inline int clock_control_on(const struct device *dev,
				   clock_control_subsys_t sys)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	return api->on(dev, sys);
}

/**
 * @brief Disable a clock controlled by the device
 *
 * This function is non-blocking and can be called from any context.
 * On success, the clock is disabled when this function returns.
 *
 * @param dev Device structure whose driver controls the clock
 * @param sys Opaque data representing the clock
 * @return 0 on success, negative errno on failure.
 */
static inline int clock_control_off(const struct device *dev,
				    clock_control_subsys_t sys)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	return api->off(dev, sys);
}


static inline int clock_control_get_corepll(const struct device *dev)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	if (api->get_corepll == NULL) {
		return -ENOSYS;
	}

	return api->get_corepll(dev);
}

static inline int clock_control_get_devpll(const struct device *dev)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	if (api->get_devpll == NULL) {
		return -ENOSYS;
	}

	return api->get_devpll(dev);
}

/**
 * @brief Get clock status.
 *
 * @param dev Device.
 * @param sys A pointer to an opaque data representing the sub-system.
 *
 * @return Status.
 */
static inline enum clock_control_status clock_control_get_status(const struct device *dev,
								 clock_control_subsys_t sys)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	if (!api->get_status) {
		return CLOCK_CONTROL_STATUS_UNKNOWN;
	}

	return api->get_status(dev, sys);
}

/**
 * @brief Obtain the clock rate of given sub-system
 * @param dev Pointer to the device structure for the clock controller driver
 *        instance
 * @param sys A pointer to an opaque data representing the sub-system
 * @param[out] rate Subsystem clock rate
 * @retval 0 on successful rate reading.
 * @retval -EAGAIN if rate cannot be read. Some drivers do not support returning the rate when the
 *         clock is off.
 * @retval -ENOTSUP if reading the clock rate is not supported for the given sub-system.
 * @retval -ENOSYS if the interface is not implemented.
 */
static inline int clock_control_get_rate(const struct device *dev,
					 clock_control_subsys_t sys,
					 uint32_t *rate)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	if (api->get_rate == NULL) {
		return -ENOSYS;
	}

	return api->get_rate(dev, sys, rate);
}

/**
 * @brief Set the rate of the clock controlled by the device.
 *
 * On success, the new clock rate is set and ready when this function
 * returns. This function may sleep, and thus can only be called from
 * thread context.
 *
 * @param dev Device structure whose driver controls the clock.
 * @param sys Opaque data representing the clock.
 * @param rate Opaque data representing the clock rate to be used.
 *
 * @retval -EALREADY if clock was already in the given rate.
 * @retval -ENOTSUP If the requested mode of operation is not supported.
 * @retval -ENOSYS if the interface is not implemented.
 * @retval other negative errno on vendor specific error.
 */
static inline int clock_control_set_rate(const struct device *dev,
		clock_control_subsys_t sys,
		clock_control_subsys_rate_t rate)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;

	if (api->set_rate == NULL) {
		return -ENOSYS;
	}

	return api->set_rate(dev, sys, rate);
}

static inline uint32_t clock_control_set_rc32k_calcyc(const struct device *dev, uint32_t cal_cyc)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
	
	if (api->set_rc32k_calcyc == NULL) {
		return -ENOSYS;
	}
	
	return api->set_rc32k_calcyc(dev, cal_cyc);
}

static inline int clock_control_calibrate_rc32k(const struct device *dev, struct calibrate_param *cal_result)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
	
	if (api->calibrate_rc32k == NULL) {
		return -ENOSYS;
	}
	
	return api->calibrate_rc32k(dev, cal_result);
}

static inline int clock_control_calibrate_rc64m(const struct device *dev, struct calibrate_param *cal_result)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
		
	if (api->calibrate_rc64m == NULL) {
		return -ENOSYS;
	}
		
	return api->calibrate_rc64m(dev, cal_result);
}

static inline int clock_control_get_calibrate_rc32k(const struct device *dev, struct calibrate_param *cal_result)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
			
	if (api->get_calibrate_rc32k == NULL) {
		return -ENOSYS;
	}
			
	return api->get_calibrate_rc32k(dev, cal_result);
}

static inline int clock_control_calibrate_osc24m(const struct device *dev, struct calibrate_param *cal_result)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
			
	if (api->calibrate_osc24m == NULL) {
		return -ENOSYS;
	}
			
	return api->calibrate_osc24m(dev, cal_result);
}

static inline int clock_control_calibrate_losc(const struct device *dev, struct calibrate_param *cal_result)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
				
	if (api->calibrate_LOSC == NULL) {
		return -ENOSYS;
	}
				
	return api->calibrate_LOSC(dev, cal_result);
}

static inline int clock_control_set_hosccap(const struct device *dev, uint8_t hosc_cap)
{
	const struct clock_control_driver_api *api =
		(const struct clock_control_driver_api *)dev->api;
					
	if (api->set_hosc_cap == NULL) {
		return -ENOSYS;
	}
					
	return api->set_hosc_cap(dev, hosc_cap);
}


#ifdef __cplusplus
}
#endif

/**
 * @}
 */

#endif /* ZEPHYR_INCLUDE_DRIVERS_CLOCK_CONTROL_H_ */
