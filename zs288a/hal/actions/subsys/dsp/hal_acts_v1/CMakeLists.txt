#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_library()

zephyr_include_directories(.)
zephyr_include_directories(include)

zephyr_sources(
	dsp_buffer.c
	dsp_hal.c
	dsp_image.c
)

