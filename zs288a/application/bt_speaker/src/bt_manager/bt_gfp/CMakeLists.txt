#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

target_include_directories(acts_bluetooth INTERFACE . )
add_subdirectory(impl)
add_subdirectory(le_connect)
add_subdirectory(spp_connect)
add_subdirectory(sys_comm)
