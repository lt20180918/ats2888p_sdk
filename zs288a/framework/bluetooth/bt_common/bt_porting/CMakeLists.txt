#
# Copyright (c) 2024 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(./)
zephyr_include_directories(./bt_osal/)
zephyr_include_directories(./bt_platform/)

add_subdirectory(bt_osal)
add_subdirectory(bt_platform)