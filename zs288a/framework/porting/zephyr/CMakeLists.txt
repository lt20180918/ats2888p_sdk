#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(
	include
	include/al
	include/sensor
)

if (CONFIG_ACTIONS_FRAMEWORK)

add_subdirectory(audio)
add_subdirectory(key)
add_subdirectory(sensor)
add_subdirectory_ifdef(CONFIG_JPEG_HAL jpeg)
add_subdirectory_ifdef(CONFIG_DISPLAY display)
add_subdirectory_ifdef(CONFIG_MEMORY memory)
add_subdirectory_ifdef(CONFIG_WATCHDOG watchdog)
add_subdirectory_ifdef(CONFIG_THREAD_TIMER ttimer)

endif()
