# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

zephyr_library_sources_ifdef(CONFIG_UACV1
    uacv1_hal.c
    uacv1_hid_hal.c
)

