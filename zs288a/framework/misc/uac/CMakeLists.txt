# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

zephyr_library_sources_ifdef(CONFIG_UAC
    uac_hal.c
    uac_hid_hal.c
)

