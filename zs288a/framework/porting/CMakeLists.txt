#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#
if (CONFIG_ACTIONS_FRAMEWORK)

zephyr_include_directories(
	include
	include/sensor
)

add_subdirectory(osal)
add_subdirectory(zephyr)
endif()
