# SPDX-License-Identifier: Apache-2.0

if (CONFIG_SD_STACK_ACTS)
  zephyr_interface_library_named(SD)

  zephyr_library()
  zephyr_library_sources(sd_acts.c sd_ops_acts.c)
  zephyr_library_sources_ifdef(CONFIG_SDMMC_STACK_ACTS sdmmc_acts.c)
  zephyr_library_sources_ifdef(CONFIG_MMC_STACK_ACTS mmc_acts.c)

endif()
