/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_DT_BINDINGS_PINCTRL_FALCON_PINCTRL_H_
#define ZEPHYR_INCLUDE_DT_BINDINGS_PINCTRL_FALCON_PINCTRL_H_

/**
** Refs to PinAssignment_V2.1
**/

/*
 * The whole pin configuration information is encoded in a 32-bit bitfield
 * organized as follows:
 *
 * - 31..24: Pin MFP config.
 * - 23:     Pin output enable.
 * - 22:     Pin input enable.
 * - 21:     Pin intc enable.
 * - 20:     Pin intc mask.
 * - 19..17: Pin intc trigger.
 * - 16..14: Reserved.
 * - 13:     Pin schmitt enable configuration.
 * - 12:     Pin slew rate.
 * - 11..10: Pin output drive configuration.
 * - 9..8:   Pin pull up/down configuration.
 * - 7..0:   Pin number (combination of port and pin).
 */

/**
 * @name pin configuration bit field positions and masks.
 * @{
 */

/** Position of the mfp field. */
#define GPIO_MFP_POS 24U
/** Mask for the mfp field. */
#define GPIO_MFP_MSK 0xFFU
/** Position of the output enable field. */
#define GPIO_OUTPUT_POS 23U
/** Mask for the output enable field. */
#define GPIO_OUTPUT_MSK 0x1U
/** Position of the input enable field. */
#define GPIO_INPUT_POS 22U
/** Mask for the input enable field. */
#define GPIO_INPUT_MSK 0x1U
/** Position of the intc enable field. */
#define GPIO_INTC_EN_POS 21U
/** Mask for the intc enable field. */
#define GPIO_INTC_EN_MSK 0x1U
/** Position of the intc mask field. */
#define GPIO_INTC_MSK_POS 20U
/** Mask for the intc mask field. */
#define GPIO_INTC_MSK_MSK 0x1U
/** Position of the intc trigger field. */
#define GPIO_INTC_TRIG_POS 17U
/** Mask for the intc trigger field. */
#define GPIO_INTC_TRIG_MSK 0x7U

/** Position of the SMIT field. */
#define GPIO_SMIT_POS 13U
/** Mask for the SMIT field. */
#define GPIO_SMIT_MSK 0x1U
/** Position of the slew rate field. */
#define GPIO_SR_POS 12U
/** Mask for the slew rate field. */
#define GPIO_SR_MSK 0x1U
/** Position of the drive configuration field. */
#define GPIO_DRIVE_POS 10U
/** Mask for the drive configuration field. */
#define GPIO_DRIVE_MSK 0x3U
/** Position of the pull configuration field. */
#define GPIO_PULL_POS 8U
/** Mask for the pull configuration field. */
#define GPIO_PULL_MSK 0x3U
/** Position of the pin field. */
#define GPIO_PIN_POS 0U
/** Mask for the pin field. */
#define GPIO_PIN_MSK 0xFFU

/** @} */

/**
 * @name pinctrl pin mfp.
 * @{
 */

/* gpio */
#define SOC_MFP_GPIO 0U

/* spi0_ss */
#define SOC_MFP_SPI0_SS_0x1 1U
#define SOC_MFP_SPI0_SS_0x20 32U
/* spi0_miso */
#define SOC_MFP_SPI0_MISO_0x1 1U
#define SOC_MFP_SPI0_MISO_0x20 32U
/* spi0_mosi */
#define SOC_MFP_SPI0_MOSI_0x1 1U
#define SOC_MFP_SPI0_MOSI_0x20 32U
/* spi0_clk */
#define SOC_MFP_SPI0_CLK_0x1 1U
#define SOC_MFP_SPI0_CLK_0x20 32U
/* spi0_D2 */
#define SOC_MFP_SPI0_D2_0x1 1U
/* spi0_D3 */
#define SOC_MFP_SPI0_D3_0x1 1U

/* spi1_ss */
#define SOC_MFP_SPI1_SS_0x2 2U
/* spi1_miso */
#define SOC_MFP_SPI1_MISO_0x2 2U
/* spi1_mosi */
#define SOC_MFP_SPI1_MOSI_0x2 2U
/* spi1_clk+ */
#define SOC_MFP_SPI1_CLKA_0x2 2U
/* spi1_clk- */
#define SOC_MFP_SPI1_CLKS_0x2 2U
/* spi1_d2 */
#define SOC_MFP_SPI1_D2_0x2 2U
/* spi1_d3 */
#define SOC_MFP_SPI1_D3_0x2 2U
/* spi1_d4 */
#define SOC_MFP_SPI1_D4_0x2 2U
/* spi1_d5 */
#define SOC_MFP_SPI1_D5_0x2 2U
/* spi1_d6 */
#define SOC_MFP_SPI1_D6_0x2 2U
/* spi1_d7 */
#define SOC_MFP_SPI1_D7_0x2 2U
/* spi1_d8 */
#define SOC_MFP_SPI1_D8_0x2 2U
/* spi1_d9 */
#define SOC_MFP_SPI1_D9_0x2 2U
/* spi1_d10 */
#define SOC_MFP_SPI1_D10_0x2 2U
/* spi1_d11 */
#define SOC_MFP_SPI1_D11_0x2 2U
/* spi1_d12 */
#define SOC_MFP_SPI1_D12_0x2 2U
/* spi1_d13 */
#define SOC_MFP_SPI1_D13_0x2 2U
/* spi1_d14 */
#define SOC_MFP_SPI1_D14_0x2 2U
/* spi1_d15 */
#define SOC_MFP_SPI1_D15_0x2 2U
/* spi1_dm0 */
#define SOC_MFP_SPI1_DM0_0x2 2U
/** SPI1 DQS0_DM0 */
#define SOC_MFP_SPI1_DQS0DM0_0x2 2U
/** SPI1 DQS1_DM1 */
#define SOC_MFP_SPI1_DQS1DM1_0x2 2U

/** SPI2 SS */
#define SOC_MFP_SPI2_SS_0x3 3U
/** SPI2 MISO */
#define SOC_MFP_SPI2_MISO_0x3 3U
/** SPI2 CLK */
#define SOC_MFP_SPI2_CLK_0x3 3U
/** SPI2 MOSI */
#define SOC_MFP_SPI2_MOSI_0x3 3U
/** SPI2 D2 */
#define SOC_MFP_SPI2_D2_0x3 3U
/** SPI2 D3 */
#define SOC_MFP_SPI2_D3_0x3 3U

/** SPI3 SS */
#define SOC_MFP_SPI3_SS_0x4 4U
/** SPI3 MISO */
#define SOC_MFP_SPI3_MISO_0x4 4U
/** SPI3 CLK */
#define SOC_MFP_SPI3_CLK_0x4 4U
/** SPI3 MOSI */
#define SOC_MFP_SPI3_MOSI_0x4 4U

/** SPI4 SS */
#define SOC_MFP_SPI4_SS_0x5 5U
/** SPI4 MISO */
#define SOC_MFP_SPI4_MISO_0x5 5U
/** SPI4 CLK */
#define SOC_MFP_SPI4_CLK_0x5 5U
/** SPI4 MOSI */
#define SOC_MFP_SPI4_MOSI_0x5 5U

/** UART0 TX */
#define SOC_MFP_UART0_TX_0x6 6U
/** UART0 RX */
#define SOC_MFP_UART0_RX_0x6 6U
/** UART0 CTS */
#define SOC_MFP_UART0_CTS_0x6 6U
/** UART0 RTS */
#define SOC_MFP_UART0_RTS_0x6 6U

/** UART1 TX */
#define SOC_MFP_UART1_TX_0x7 7U
/** UART1 RX */
#define SOC_MFP_UART1_RX_0x7 7U
/** UART1 CTS */
#define SOC_MFP_UART1_CTS_0x7 7U
/** UART1 RTS */
#define SOC_MFP_UART1_RTS_0x7 7U

/** UART2 TX */
#define SOC_MFP_UART2_TX_0x8 8U
/** UART2 RX */
#define SOC_MFP_UART2_RX_0x8 8U
/** UART2 CTS */
#define SOC_MFP_UART2_CTS_0x8 8U
/** UART2 RTS */
#define SOC_MFP_UART2_RTS_0x8 8U

/** UART3 TX */
#define SOC_MFP_UART3_TX_0x9 9U
/** UART3 RX */
#define SOC_MFP_UART3_RX_0x9 9U
/** UART3 CTS */
#define SOC_MFP_UART3_CTS_0x9 9U
/** UART3 RTS */
#define SOC_MFP_UART3_RTS_0x9 9U

/** IIC0 SCL */
#define SOC_MFP_TWI0_SCL_0x2 2U
#define SOC_MFP_TWI0_SCL_0xA 10U
/** IIC0 SDA */
#define SOC_MFP_TWI0_SDA_0x2 2U
#define SOC_MFP_TWI0_SDA_0xA 10U

/** IIC1 SCL */
#define SOC_MFP_TWI1_SCL_0x2 2U
#define SOC_MFP_TWI1_SCL_0xB 11U
/** IIC1 SDA */
#define SOC_MFP_TWI1_SDA_0x2 2U
#define SOC_MFP_TWI1_SDA_0xB 11U

/** IIC2 SCL */
#define SOC_MFP_TWI2_SCL_0xC 12U
/** IIC2 SDA */
#define SOC_MFP_TWI2_SDA_0xC 12U

/** IIC3 SCL */
#define SOC_MFP_TWI3_SCL_0xD 13U
/** IIC3 SDA */
#define SOC_MFP_TWI3_SDA_0xD 13U

/** IIC4 SCL */
#define SOC_MFP_TWI4_SCL_0x2B 43U
/** IIC4 SDA */
#define SOC_MFP_TWI4_SDA_0x2B 43U

/** IIC5 SCL */
#define SOC_MFP_TWI5_SCL_0x2C 44U
/** IIC5 SDA */
#define SOC_MFP_TWI5_SDA_0x2C 44U

/** SD0 CMD */
#define SOC_MFP_SD0_CMD_0xE 14U
/** SD0 CLK */
#define SOC_MFP_SD0_CLK_0xE 14U
/** SD0 D0 */
#define SOC_MFP_SD0_D0_0xE 14U
/** SD0 D1 */
#define SOC_MFP_SD0_D1_0xE 14U
/** SD0 D2 */
#define SOC_MFP_SD0_D2_0xE 14U
/** SD0 D3 */
#define SOC_MFP_SD0_D3_0xE 14U
/** SD0 D4 */
#define SOC_MFP_SD0_D4_0xE 14U
/** SD0 D5 */
#define SOC_MFP_SD0_D5_0xE 14U
/** SD0 D6 */
#define SOC_MFP_SD0_D6_0xE 14U
/** SD0 D7 */
#define SOC_MFP_SD0_D7_0xE 14U

/** SD1 CMD */
#define SOC_MFP_SD1_CMD_0xF 15U
/** SD1 CLK */
#define SOC_MFP_SD1_CLK_0xF 15U
/** SD1 D0 */
#define SOC_MFP_SD1_D0_0xF 15U
/** SD1 D1 */
#define SOC_MFP_SD1_D1_0xF 15U
/** SD1 D2 */
#define SOC_MFP_SD1_D2_0xF 15U
/** SD1 D3 */
#define SOC_MFP_SD1_D3_0xF 15U
/** SD1 D4 */
#define SOC_MFP_SD1_D4_0xF 15U
/** SD1 D5 */
#define SOC_MFP_SD1_D5_0xF 15U
/** SD1 D6 */
#define SOC_MFP_SD1_D6_0xF 15U
/** SD1 D7 */
#define SOC_MFP_SD1_D7_0xF 15U

/** IISG4 LRCLK */
#define SOC_MFP_IISG4_LRCLK_0x10 16U
#define SOC_MFP_IISG4_LRCLK_0x11 17U
#define SOC_MFP_IISG4_LRCLK_0x14 20U
#define SOC_MFP_IISG4_LRCLK_0x17 23U
#define SOC_MFP_IISG4_LRCLK_0x18 24U
/** IISG4 MCLK */
#define SOC_MFP_IISG4_MCLK_0x10 16U
#define SOC_MFP_IISG4_MCLK_0x11 17U
#define SOC_MFP_IISG4_MCLK_0x17 23U
#define SOC_MFP_IISG4_MCLK_0x18 24U
/** IISG4 BCLK */
#define SOC_MFP_IISG4_BCLK_0x10 16U
#define SOC_MFP_IISG4_BCLK_0x11 17U
#define SOC_MFP_IISG4_BCLK_0x17 23U
#define SOC_MFP_IISG4_BCLK_0x18 24U
#define SOC_MFP_IISG4_BCLK_0x19 25U

/** IIS4 DO0 */
#define SOC_MFP_IIS4_DO0_0x10 16U
/** IIS4 DO1 */
#define SOC_MFP_IIS4_DO1_0x10 16U
/** IIS4 DO2 */
#define SOC_MFP_IIS4_DO2_0x10 16U
/** IIS4 DO3 */
#define SOC_MFP_IIS4_DO3_0x10 16U
/** IIS4 DO4 */
#define SOC_MFP_IIS4_DO4_0x10 16U
/** IIS4 DO5 */
#define SOC_MFP_IIS4_DO5_0x10 16U
/** IIS4 DO6 */
#define SOC_MFP_IIS4_DO6_0x10 16U
/** IIS4 DO7 */
#define SOC_MFP_IIS4_DO7_0x10 16U

/** IISG3 LRCLK */
#define SOC_MFP_IISG3_LRCLK_0x11 17U
#define SOC_MFP_IISG3_LRCLK_0x13 19U
#define SOC_MFP_IISG3_LRCLK_0x16 22U
#define SOC_MFP_IISG3_LRCLK_0x17 23U
#define SOC_MFP_IISG3_LRCLK_0x19 25U
#define SOC_MFP_IISG3_LRCLK_0x25 37U
/** IISG3 MCLK */
#define SOC_MFP_IISG3_MCLK_0x11 17U
#define SOC_MFP_IISG3_MCLK_0x16 22U
#define SOC_MFP_IISG3_MCLK_0x17 23U
#define SOC_MFP_IISG3_MCLK_0x19 25U
#define SOC_MFP_IISG3_MCLK_0x25 37U
/** IISG3 BCLK */
#define SOC_MFP_IISG3_BCLK_0x11 17U
#define SOC_MFP_IISG3_BCLK_0x16 22U
#define SOC_MFP_IISG3_BCLK_0x17 23U
#define SOC_MFP_IISG3_BCLK_0x18 24U
#define SOC_MFP_IISG3_BCLK_0x19 25U
#define SOC_MFP_IISG3_BCLK_0x25 37U
/** IIS3 DO0 */
#define SOC_MFP_IIS3_DO0_0x11 17U
/** IIS3 DO1 */
#define SOC_MFP_IIS3_DO1_0x11 17U
/** IIS3 DO2 */
#define SOC_MFP_IIS3_DO2_0x11 17U
/** IIS3 DO3 */
#define SOC_MFP_IIS3_DO3_0x11 17U
/** IIS3 DO4 */
#define SOC_MFP_IIS3_DO4_0x11 17U
/** IIS3 DO5 */
#define SOC_MFP_IIS3_DO5_0x11 17U
/** IIS3 DO6 */
#define SOC_MFP_IIS3_DO6_0x11 17U
/** IIS3 DO7 */
#define SOC_MFP_IIS3_DO7_0x11 17U

/** IISG2 LRCLK */
#define SOC_MFP_IISG2_LRCLK_0x12 18U
#define SOC_MFP_IISG2_LRCLK_0x13 19U
#define SOC_MFP_IISG2_LRCLK_0x17 23U
#define SOC_MFP_IISG2_LRCLK_0x18 24U
#define SOC_MFP_IISG2_LRCLK_0x19 25U
#define SOC_MFP_IISG2_LRCLK_0x25 37U
/** IISG2 MCLK */
#define SOC_MFP_IISG2_MCLK_0x13 19U
#define SOC_MFP_IISG2_MCLK_0x17 23U
#define SOC_MFP_IISG2_MCLK_0x18 24U
#define SOC_MFP_IISG2_MCLK_0x19 25U
#define SOC_MFP_IISG2_MCLK_0x25 37U
/** IISG2 BCLK */
#define SOC_MFP_IISG2_BCLK_0x13 19U
#define SOC_MFP_IISG2_BCLK_0x17 23U
#define SOC_MFP_IISG2_BCLK_0x18 24U
#define SOC_MFP_IISG2_BCLK_0x19 25U
#define SOC_MFP_IISG2_BCLK_0x25 37U
/** IIS2 DO0 */
#define SOC_MFP_IIS2_DO0_0x12 18U
/** IIS2 DO1 */
#define SOC_MFP_IIS2_DO1_0x12 18U
/** IIS2 DO2 */
#define SOC_MFP_IIS2_DO2_0x12 18U
/** IIS2 DO3 */
#define SOC_MFP_IIS2_DO3_0x12 18U
/** IIS2 DO4 */
#define SOC_MFP_IIS2_DO4_0x12 18U
/** IIS2 DO5 */
#define SOC_MFP_IIS2_DO5_0x12 18U
/** IIS2 DO6 */
#define SOC_MFP_IIS2_DO6_0x12 18U
/** IIS2 DO7 */
#define SOC_MFP_IIS2_DO7_0x12 18U

/** IISG1 LRCLK */
#define SOC_MFP_IISG1_LRCLK_0x11 17U
#define SOC_MFP_IISG1_LRCLK_0x14 20U
#define SOC_MFP_IISG1_LRCLK_0x15 21U
#define SOC_MFP_IISG1_LRCLK_0x16 22U
#define SOC_MFP_IISG1_LRCLK_0x18 24U
#define SOC_MFP_IISG1_LRCLK_0x25 37U
/** IISG1 MCLK */
#define SOC_MFP_IISG1_MCLK_0x11 17U
#define SOC_MFP_IISG1_MCLK_0x14 20U
#define SOC_MFP_IISG1_MCLK_0x15 21U
#define SOC_MFP_IISG1_MCLK_0x16 22U
#define SOC_MFP_IISG1_MCLK_0x18 24U
#define SOC_MFP_IISG1_MCLK_0x25 37U
/** IISG1 BCLK */
#define SOC_MFP_IISG1_BCLK_0x11 17U
#define SOC_MFP_IISG1_BCLK_0x14 20U
#define SOC_MFP_IISG1_BCLK_0x15 21U
#define SOC_MFP_IISG1_BCLK_0x16 22U
#define SOC_MFP_IISG1_BCLK_0x18 24U
#define SOC_MFP_IISG1_BCLK_0x25 37U
/** IIS1 DO0 */
#define SOC_MFP_IIS1_DO0_0x13 19U
/** IIS1 DO1 */
#define SOC_MFP_IIS1_DO1_0x13 19U
/** IIS1 DO2 */
#define SOC_MFP_IIS1_DO2_0x13 19U
/** IIS1 DO3 */
#define SOC_MFP_IIS1_DO3_0x13 19U
/** IIS1 DO4 */
#define SOC_MFP_IIS1_DO4_0x13 19U
/** IIS1 DO5 */
#define SOC_MFP_IIS1_DO5_0x13 19U
/** IIS1 DO6 */
#define SOC_MFP_IIS1_DO6_0x13 19U
/** IIS1 DO7 */
#define SOC_MFP_IIS1_DO7_0x13 19U

/** IISG0 LRCLK */
#define SOC_MFP_IISG0_LRCLK_0x10 16U
#define SOC_MFP_IISG0_LRCLK_0x12 18U
#define SOC_MFP_IISG0_LRCLK_0x14 20U
#define SOC_MFP_IISG0_LRCLK_0x15 21U
#define SOC_MFP_IISG0_LRCLK_0x25 37U
/** IISG0 MCLK */
#define SOC_MFP_IISG0_MCLK_0x12 18U
#define SOC_MFP_IISG0_MCLK_0x14 20U
#define SOC_MFP_IISG0_MCLK_0x15 21U
#define SOC_MFP_IISG0_MCLK_0x25 37U
/** IISG0 BCLK */
#define SOC_MFP_IISG0_BCLK_0x12 18U
#define SOC_MFP_IISG0_BCLK_0x14 20U
#define SOC_MFP_IISG0_BCLK_0x15 21U
#define SOC_MFP_IISG0_BCLK_0x25 37U
/** IIS0 DO0 */
#define SOC_MFP_IIS0_DO0_0x14 20U
/** IIS0 DO1 */
#define SOC_MFP_IIS0_DO1_0x14 20U
/** IIS0 DO2 */
#define SOC_MFP_IIS0_DO2_0x14 20U
/** IIS0 DO3 */
#define SOC_MFP_IIS0_DO3_0x14 20U
/** IIS0 DO4 */
#define SOC_MFP_IIS0_DO4_0x14 20U
/** IIS0 DO5 */
#define SOC_MFP_IIS0_DO5_0x14 20U
/** IIS0 DO6 */
#define SOC_MFP_IIS0_DO6_0x14 20U
/** IIS0 DO7 */
#define SOC_MFP_IIS0_DO7_0x14 20U
/** IIS0 DI0 */
#define SOC_MFP_IIS0_DI0_0x15 21U
/** IIS0 DI1 */
#define SOC_MFP_IIS0_DI1_0x15 21U
/** IIS0 DI2 */
#define SOC_MFP_IIS0_DI2_0x15 21U
/** IIS0 DI3 */
#define SOC_MFP_IIS0_DI3_0x15 21U
/** IIS0 DI4 */
#define SOC_MFP_IIS0_DI4_0x15 21U
/** IIS0 DI5 */
#define SOC_MFP_IIS0_DI5_0x15 21U
/** IIS0 DI6 */
#define SOC_MFP_IIS0_DI6_0x15 21U
/** IIS0 DI7 */
#define SOC_MFP_IIS0_DI7_0x15 21U

/** IIS1 DI0 */
#define SOC_MFP_IIS1_DI0_0x16 22U
/** IIS1 DI1 */
#define SOC_MFP_IIS1_DI1_0x16 22U
/** IIS1 DI2 */
#define SOC_MFP_IIS1_DI2_0x16 22U
/** IIS1 DI3 */
#define SOC_MFP_IIS1_DI3_0x16 22U
/** IIS1 DI4 */
#define SOC_MFP_IIS1_DI4_0x16 22U
/** IIS1 DI5 */
#define SOC_MFP_IIS1_DI5_0x16 22U
/** IIS1 DI6 */
#define SOC_MFP_IIS1_DI6_0x16 22U
/** IIS1 DI7 */
#define SOC_MFP_IIS1_DI7_0x16 22U

/** IIS2 DI0 */
#define SOC_MFP_IIS2_DI0_0x17 23U
/** IIS2 DI1 */
#define SOC_MFP_IIS2_DI1_0x17 23U
/** IIS2 DI2 */
#define SOC_MFP_IIS2_DI2_0x17 23U
/** IIS2 DI3 */
#define SOC_MFP_IIS2_DI3_0x17 23U
/** IIS2 DI4 */
#define SOC_MFP_IIS2_DI4_0x17 23U
/** IIS2 DI5 */
#define SOC_MFP_IIS2_DI5_0x17 23U
/** IIS2 DI6 */
#define SOC_MFP_IIS2_DI6_0x17 23U
/** IIS2 DI7 */
#define SOC_MFP_IIS2_DI7_0x17 23U

/** IIS3 DI0 */
#define SOC_MFP_IIS3_DI0_0x18 24U
/** IIS3 DI1 */
#define SOC_MFP_IIS3_DI1_0x18 24U
/** IIS3 DI2 */
#define SOC_MFP_IIS3_DI2_0x18 24U
/** IIS3 DI3 */
#define SOC_MFP_IIS3_DI3_0x18 24U
/** IIS3 DI4 */
#define SOC_MFP_IIS3_DI4_0x18 24U
/** IIS3 DI5 */
#define SOC_MFP_IIS3_DI5_0x18 24U
/** IIS3 DI6 */
#define SOC_MFP_IIS3_DI6_0x18 24U
/** IIS3 DI7 */
#define SOC_MFP_IIS3_DI7_0x18 24U

/** IIS4 DI0 */
#define SOC_MFP_IIS4_DI0_0x19 25U
/** IIS4 DI1 */
#define SOC_MFP_IIS4_DI1_0x19 25U
/** IIS4 DI2 */
#define SOC_MFP_IIS4_DI2_0x19 25U
/** IIS4 DI3 */
#define SOC_MFP_IIS4_DI3_0x19 25U
/** IIS4 DI4 */
#define SOC_MFP_IIS4_DI4_0x19 25U
/** IIS4 DI5 */
#define SOC_MFP_IIS4_DI5_0x19 25U
/** IIS4 DI6 */
#define SOC_MFP_IIS4_DI6_0x19 25U
/** IIS4 DI7 */
#define SOC_MFP_IIS4_DI7_0x19 25U

/** DMIC01 CLK */
#define SOC_MFP_DMIC01_CLK_0x1A 26U
/** DMIC01 DAT */
#define SOC_MFP_DMIC01_DAT_0x1A 26U
/** DMIC23 CLK */
#define SOC_MFP_DMIC23_CLK_0x1B 27U
/** DMIC23 DAT */
#define SOC_MFP_DMIC23_DAT_0x1B 27U
/** DMIC45 CLK */
#define SOC_MFP_DMIC45_CLK_0x1C 28U
/** DMIC45 DAT */
#define SOC_MFP_DMIC45_DAT_0x1C 28U
/** DMIC67 CLK */
#define SOC_MFP_DMIC67_CLK_0x1D 29U
/** DMIC67 DAT */
#define SOC_MFP_DMIC67_DAT_0x1D 29U

/** PWM0_0 */
#define SOC_MFP_PWM0_0_0x1E 30U
/** PWM0_1 */
#define SOC_MFP_PWM0_1_0x1E 30U
/** PWM0_2 */
#define SOC_MFP_PWM0_2_0x1E 30U
/** PWM0_3 */
#define SOC_MFP_PWM0_3_0x1E 30U
/** PWM0_4 */
#define SOC_MFP_PWM0_4_0x1E 30U
/** PWM0_5 */
#define SOC_MFP_PWM0_5_0x1E 30U

/** PWM1_0 */
#define SOC_MFP_PWM1_0_0x1E 30U
/** PWM1_1 */
#define SOC_MFP_PWM1_1_0x1E 30U
/** PWM1_2 */
#define SOC_MFP_PWM1_2_0x1E 30U
/** PWM1_3 */
#define SOC_MFP_PWM1_3_0x1E 30U
/** PWM1_4 */
#define SOC_MFP_PWM1_4_0x1E 30U
/** PWM1_5 */
#define SOC_MFP_PWM1_5_0x1E 30U
/** PWM1_6 */
#define SOC_MFP_PWM1_6_0x1E 30U
/** PWM1_7 */
#define SOC_MFP_PWM1_7_0x1E 30U
/** PWM1_8 */
#define SOC_MFP_PWM1_8_0x1E 30U
/** PWM1_9 */
#define SOC_MFP_PWM1_9_0x1E 30U

/** PWM2 */
#define SOC_MFP_PWM2_0x1E 30U
/** PWM3 */
#define SOC_MFP_PWM3_0x1E 30U
/** PWM4 */
#define SOC_MFP_PWM4_0x1E 30U
/** PWM5 */
#define SOC_MFP_PWM5_0x1E 30U

/** LCD_D0 */
#define SOC_MFP_LCD_D0_0x1F 31U
/** LCD_D1 */
#define SOC_MFP_LCD_D1_0x1F 31U
/** LCD_D2 */
#define SOC_MFP_LCD_D2_0x1F 31U
/** LCD_D3 */
#define SOC_MFP_LCD_D3_0x1F 31U
/** LCD_D4 */
#define SOC_MFP_LCD_D4_0x1F 31U
/** LCD_D5 */
#define SOC_MFP_LCD_D5_0x1F 31U
/** LCD_D6 */
#define SOC_MFP_LCD_D6_0x1F 31U
/** LCD_D7 */
#define SOC_MFP_LCD_D7_0x1F 31U
/** LCD_CS0 */
#define SOC_MFP_LCD_CS0_0x1F 31U
/** LCD_CS1 */
#define SOC_MFP_LCD_CS1_0x1F 31U
/** LCD_RS_CD */
#define SOC_MFP_LCD_RS_CD_0x1F 31U
/** LCD_RD */
#define SOC_MFP_LCD_RD_0x1F 31U
/** LCD WR */
#define SOC_MFP_LCD_WR_0x1F 31U
/** LCD TE */
#define SOC_MFP_LCD_TE_0x1F 31U

/** TIMER2 CAP */
#define SOC_MFP_TIMER2_CAP_0x21 33U
/** TIMER3 CAP */
#define SOC_MFP_TIMER3_CAP_0x21 33U

/** LRADC_1 */
#define SOC_MFP_LRADC_1_0x3 3U
/** LRADC_2 */
#define SOC_MFP_LRADC_2_0x22 34U
/** LRADC_3 */
#define SOC_MFP_LRADC_3_0x22 34U
/** LRADC_4 */
#define SOC_MFP_LRADC_4_0x22 34U
/** LRADC_5 */
#define SOC_MFP_LRADC_5_0x22 34U
/** LRADC_6 */
#define SOC_MFP_LRADC_6_0x22 34U
/** LRADC_7 */
#define SOC_MFP_LRADC_7_0x22 34U
/** LRADC_8 */
#define SOC_MFP_LRADC_8_0x22 34U
/** LRADC_9 */
#define SOC_MFP_LRADC_9_0x22 34U
/** LRADC_10 */
#define SOC_MFP_LRADC_10_0x22 34U
/** LRADC_11 */
#define SOC_MFP_LRADC_11_0x22 34U
/** LRADC_12 */
#define SOC_MFP_LRADC_12_0x22 34U

/** HOSCOUT */
#define SOC_MFP_HOSCOUT_0x23 35U
/** LOSCOUT */
#define SOC_MFP_LOSCOUT_0x6 6U
#define SOC_MFP_LOSCOUT_0x24 36U

/** IIS5 DO0 */
#define SOC_MFP_IIS5_DO0_0x25 37U

/** SPDIF TX */
#define SOC_MFP_SPDIF_TX_0x26 38U
/** SPDIF RX */
#define SOC_MFP_SPDIF_RX_0x26 38U
/** SPDIF RXA */
#define SOC_MFP_SPDIF_RXA_0x26 38U

/** CEC */
#define SOC_MFP_CEC_0x27 39U
/** IRC */
#define SOC_MFP_IRC_0x28 40U
/** BT_PA_TXEN1 */
#define SOC_MFP_BT_PA_TXEN1_0x29 41U
/** BT_PA_RXEN1 */
#define SOC_MFP_BT_PA_RXEN1_0x29 41U
/** BT_PA_TXEN2 */
#define SOC_MFP_BT_PA_TXEN2_0x29 41U
/** BT_PA_RXEN2 */
#define SOC_MFP_BT_PA_RXEN2_0x29 41U
/** BT_PA_TXEN3 */
#define SOC_MFP_BT_PA_TXEN3_0x29 41U
/** BT_PA_RXEN3 */
#define SOC_MFP_BT_PA_RXEN3_0x29 41U

/** BT_UART_TX */
#define SOC_MFP_BT_UART_TX_0x29 41U
/** BT_UART_RX */
#define SOC_MFP_BT_UART_RX_0x29 41U

/** RC32K_SVCC */
#define SOC_MFP_RC32K_SVCC_0x4 4U
/** VRBGR */
#define SOC_MFP_VRBGR_0x5 5U

/** LCD */
#define SOC_MFP_LCD_CSX_1F 0x1f
#define SOC_MFP_LCD_DCX_1F 0x1f /* only for SPI_4LINE panel (command/data select) */
#define SOC_MFP_LCD_SCL_1F 0x1f
#define SOC_MFP_LCD_SDA_1F 0x1f /* always the same as SOC_MFP_LCD_D0_1F */
#define SOC_MFP_LCD_SDO_1F 0x1f /* standalone SDO only for SPI_3LINE_2 & SPI_4LINE_2 panel */
#define SOC_MFP_LCD_D0_1F  0x1f
#define SOC_MFP_LCD_D1_1F  0x1f
#define SOC_MFP_LCD_D2_1F  0x1f
#define SOC_MFP_LCD_D3_1F  0x1f
#define SOC_MFP_LCD_D4_1F  0x1f /* only for MCU panel */
#define SOC_MFP_LCD_D5_1F  0x1f /* only for MCU panel */
#define SOC_MFP_LCD_D6_1F  0x1f /* only for MCU panel */
#define SOC_MFP_LCD_D7_1F  0x1f /* only for MCU panel */
#define SOC_MFP_LCD_RS_1F  0x1f /* only for MCU panel (command/data select) */
#define SOC_MFP_LCD_RD_1F  0x1f /* only for MCU panel (read enable) */
#define SOC_MFP_LCD_WR_1F  0x1f /* only for MCU panel (write enable) */

/** @} */

/**
 * @name pinctrl output drive.
 * @{
 */

/** LEVEL1 */
#define SOC_GPIO_DRIVE_LEVEL1 0U
/** LEVEL2 */
#define SOC_GPIO_DRIVE_LEVEL2 1U
/** LEVEL4 for gpio, LEVEL3 for wio */
#define SOC_GPIO_DRIVE_LEVEL3 2U
/** LEVEL6 for gpio, LEVEL4 for wio */
#define SOC_GPIO_DRIVE_LEVEL4 3U

/** @} */

/**
 * @name pinctrl pull-up/down.
 * @{
 */

/** Pull-up/Pull-down disabled. */
#define SOC_GPIO_PULL_NONE 0U
/** Pull-up strong enabled. */
#define SOC_GPIO_PULL_UP_STRONG 1U
/** Pull-up normal enabled. */
#define SOC_GPIO_PULL_UP 2U
/** Pull-down enabled. */
#define SOC_GPIO_PULL_DOWN 3U

/** @} */

/**
 * @name pinctrl slew rate configuration.
 * @{
 */

/** Fast. */
#define SOC_GPIO_SR_FAST 0U
/** Slow. */
#define SOC_GPIO_SR_SLOW 1U

/** @} */

/**
 * @name pinctrl schmitt enable configuration.
 * @{
 */
 
/** disable. */
#define SOC_GPIO_SMIT_DISABLE 0U
/** enable. */
#define SOC_GPIO_SMIT_ENABLE 1U

/** @} */

/**
 * @name pinctrl helpers to indicate disconnected pins.
 * @{
 */

/** Indicates that a pin is disconnected */
#define SOC_PIN_DISCONNECTED GPIO_PIN_MSK

/** @} */

/**
 * @brief Utility macro to build psels property entry for mfp.
 *
 * @param mfp Pin mfp configuration (see SOC_MFP_{name} macros).
 * @param port Port (0..4). 0~3 means gpio, 4 means wio
 * @param pin Pin (0..31).
 */
#define SOC_MFP_PSEL(mfp, port, pin)						       \
	((((((port) * 32U) + (pin)) & GPIO_PIN_MSK) << GPIO_PIN_POS) |		       \
	 ((SOC_MFP_ ## mfp & GPIO_MFP_MSK) << GPIO_MFP_POS))


/**
 * @brief Utility macro to build psels property entry for io.
 *
 * @param input Pin input enable configuration.
 * @param output Pin output enable configuration.
 * @param intcen Pin intc enable configuration.
 * @param intcmsk Pin intc mask configuration.
 * @param trig Pin intc trigger configuration.
 * @param drv Pin driver level configuration.
 * @param pull Pin pullup/pulldown configuration.
 * @param port Port (0..4). 0~3 means gpio, 4 means wio
 * @param pin Pin (0..31).
 */
#define SOC_IO_PSEL(input, output, intcen, intcmsk, trig, drv, pull, port, pin)						       \
	((((((port) * 32U) + (pin)) & GPIO_PIN_MSK) << GPIO_PIN_POS) |		       \
	 ((drv & GPIO_DRIVE_MSK) << GPIO_DRIVE_POS) |								\
	 ((pull & GPIO_PULL_MSK) << GPIO_PULL_POS) |				\
	 ((input & GPIO_INPUT_MSK) << GPIO_INPUT_POS) |		\
	 ((output & GPIO_OUTPUT_MSK) << GPIO_OUTPUT_POS) |		\
	 ((intcen & GPIO_INTC_EN_MSK) << GPIO_INTC_EN_POS) |		\
	 ((intcmsk & GPIO_INTC_MSK_MSK) << GPIO_INTC_MSK_POS) |		\
	 ((trig & GPIO_INTC_TRIG_MSK) << GPIO_INTC_TRIG_POS))


#endif /* ZEPHYR_INCLUDE_DT_BINDINGS_PINCTRL_FALCON_PINCTRL_H_ */
