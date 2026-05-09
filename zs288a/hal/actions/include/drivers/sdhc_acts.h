/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief SD Host Controller public API header file.
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_SDHC_ACTS_H_
#define ZEPHYR_INCLUDE_DRIVERS_SDHC_ACTS_H_

#include <zephyr/drivers/sdhc.h>

#define SD_DATAXFR_SHIFT     (10)
#define SD_DATAXFR_MASK      (7 << SD_DATAXFR_SHIFT)
#define SD_STREAM            (2 << SD_DATAXFR_SHIFT)
#define SD_CMDIDX_SHIFT      (0)
#define SD_CMDIDX_MASK       (0x3f << SD_CMDIDX_SHIFT)
#define SD_LBE_DIS_SHIFT     (17)
#define SD_LBE_DIS           (1 << SD_LBE_DIS_SHIFT)

int sdhc_set_delaychain(const struct device *dev, uint16_t rdelay, uint16_t wdelay);

#endif /* ZEPHYR_INCLUDE_DRIVERS_SDHC_ACTS_H_ */
