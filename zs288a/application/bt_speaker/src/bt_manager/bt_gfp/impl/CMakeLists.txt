#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

target_include_directories(acts_bluetooth INTERFACE . )
zephyr_library_sources(actions_impl.c)
zephyr_library_sources(bluetooth.c)
zephyr_library_sources(crypto.c)
zephyr_library_sources(storage.c)
