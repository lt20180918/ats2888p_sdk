#
# Copyright (c) 2024 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(./)
zephyr_include_directories(./../../bt_stack/include/acts_bluetooth)

zephyr_library_sources(btif_base.c)
zephyr_library_sources(btsrv_main.c)
zephyr_library_sources(btsrv_base.c)
zephyr_library_sources(btsrv_message.c)
zephyr_library_sources(btsrv_timer.c)

