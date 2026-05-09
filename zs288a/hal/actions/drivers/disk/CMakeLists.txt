# Copyright (c) 2021 Nordic Semiconductor ASA
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_DISK_DRIVERS)

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_SDMMC_SUBSYS_ACTS sdmmc_subsys_acts.c)
zephyr_library_sources_ifdef(CONFIG_SPINOR_ACTS	spinor_subsys_acts.c)
zephyr_library_sources_ifdef(CONFIG_MMC_SUBSYS_ACTS mmc_subsys_acts.c)
zephyr_library_sources_ifdef(CONFIG_CHERRYUSB_HOST_MSC usbh_disk.c)

endif()
