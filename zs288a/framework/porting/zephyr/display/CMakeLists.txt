#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_sources(ui_region.c ui_math.c ui_memsetcpy.c graphic_buffer.c)

add_subdirectory(draw)
add_subdirectory_ifdef(CONFIG_DMA2D_HAL dma2d)
add_subdirectory_ifdef(CONFIG_DISPLAY_COMPOSER composer)
