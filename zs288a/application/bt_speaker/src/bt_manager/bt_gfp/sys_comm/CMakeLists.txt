#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

target_include_directories(acts_bluetooth INTERFACE . )
zephyr_library_sources(sys_comm.c)
