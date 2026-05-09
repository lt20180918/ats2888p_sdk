#
# Copyright (c) 2024 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(include)

add_subdirectory(bt_porting)
zephyr_library_sources(bt_memory.c)
zephyr_library_sources(bt_timer.c)
zephyr_library_sources(bt_property.c)
zephyr_library_sources(bt_debug.c)
zephyr_library_sources(bt_utils.c)
zephyr_library_sources(bt_list.c)
zephyr_library_sources(bt_os.c)