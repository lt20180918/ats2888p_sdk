/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_DT_BINDINGS_PANEL_ACTIONS_PANEL_H_
#define ZEPHYR_INCLUDE_DT_BINDINGS_PANEL_ACTIONS_PANEL_H_

/**
 * @brief LCD Interface
 * @defgroup lcd_interface LCD Interface
 * @ingroup display_interface
 * @{
 */

/**
 * @brief Display port Types
 *
 * Display port Types enumeration.
 *
 * These defines must match those present in the display_pixel_format enum.
 * They are required because the enum cannot be reused within devicetree,
 * since enum definitions are not supported by devicetree tooling.
 */

#define PANEL_PORT_TYPE(major, minor) (((major) << 8) | (minor))

/**
 * @brief Enumeration with possible display major port type
 *
 */
#define PANEL_PORT_Unknown  (0)
#define PANEL_PORT_MCU      (1)
#define PANEL_PORT_TR       (2)
#define PANEL_PORT_SPI      (4)

/**
 * @brief Enumeration with possible display mcu port type
 *
 */
#define PANEL_MCU_8080  (0) /* Intel 8080 */
#define PANEL_MCU_6800  (1) /* Moto 6800 */

/**
 * @brief Enumeration with possible display spi port type
 *
 */
#define PANEL_SPI_3LINE_1  (0)
#define PANEL_SPI_3LINE_2  (1)
#define PANEL_SPI_4LINE_1  (2)
#define PANEL_SPI_4LINE_2  (3)
#define PANEL_QSPI         (4)
#define PANEL_QSPI_SYNC    (5)
#define PANEL_QSPI_DDR_0   (6)
#define PANEL_QSPI_DDR_1   (7)
#define PANEL_QSPI_DDR_2   (8)


#define PANEL_PORT_MCU_8080  PANEL_PORT_TYPE(PANEL_PORT_MCU, PANEL_MCU_8080)
#define PANEL_PORT_MCU_6800  PANEL_PORT_TYPE(PANEL_PORT_MCU, PANEL_MCU_6800)

#define PANEL_PORT_SPI_3LINE_1  PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_SPI_3LINE_1)
#define PANEL_PORT_SPI_3LINE_2  PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_SPI_3LINE_2)
#define PANEL_PORT_SPI_4LINE_1  PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_SPI_4LINE_1)
#define PANEL_PORT_SPI_4LINE_2  PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_SPI_4LINE_2)
#define PANEL_PORT_QSPI         PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_QSPI)
#define PANEL_PORT_QSPI_SYNC    PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_QSPI_SYNC)
#define PANEL_PORT_QSPI_DDR_0   PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_QSPI_DDR_0)
#define PANEL_PORT_QSPI_DDR_1   PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_QSPI_DDR_1)
#define PANEL_PORT_QSPI_DDR_2   PANEL_PORT_TYPE(PANEL_PORT_SPI, PANEL_QSPI_DDR_2)

/**
 * @brief Enumeration with possible display TR port type
 *
 */
#define PANEL_PORT_TR_LCD  PANEL_PORT_TYPE(PANEL_PORT_TR, 0)

/**
 * @brief Display pixel formats
 *
 * Display pixel format enumeration.
 *
 * These defines must match those present in the display_pixel_format enum.
 * They are required because the enum cannot be reused within devicetree,
 * since enum definitions are not supported by devicetree tooling.
 */

#define PANEL_PIXEL_FORMAT_RGB_888   (0x1 << 0)
#define PANEL_PIXEL_FORMAT_MONO01    (0x1 << 1) /* 0=Black 1=White */
#define PANEL_PIXEL_FORMAT_MONO10    (0x1 << 2) /* 1=Black 0=White */
#define PANEL_PIXEL_FORMAT_ARGB_8888 (0x1 << 3)
#define PANEL_PIXEL_FORMAT_RGB_565   (0x1 << 4)
#define PANEL_PIXEL_FORMAT_BGR_565   (0x1 << 5)
#define PANEL_PIXEL_FORMAT_BGR_888   (0x1 << 6)
#define PANEL_PIXEL_FORMAT_XRGB_8888 (0x1 << 7)
#define PANEL_PIXEL_FORMAT_BGRA_6666 (0x1 << 8)
#define PANEL_PIXEL_FORMAT_RGBA_6666 (0x1 << 9)
#define PANEL_PIXEL_FORMAT_BGRA_5658 (0x1 << 10)
#define PANEL_PIXEL_FORMAT_BGRA_5551 (0x1 << 11)
#define PANEL_PIXEL_FORMAT_I8        (0x1 << 12)
#define PANEL_PIXEL_FORMAT_I4        (0x1 << 13)
#define PANEL_PIXEL_FORMAT_I2        (0x1 << 14)
#define PANEL_PIXEL_FORMAT_I1        (0x1 << 15)
#define PANEL_PIXEL_FORMAT_A8        (0x1 << 16)
#define PANEL_PIXEL_FORMAT_A4        (0x1 << 17)
#define PANEL_PIXEL_FORMAT_A2        (0x1 << 18)
#define PANEL_PIXEL_FORMAT_A1        (0x1 << 19)

/**
 * @}
 */

#endif /* ZEPHYR_INCLUDE_DT_BINDINGS_PANEL_ACTIONS_PANEL_H_ */
