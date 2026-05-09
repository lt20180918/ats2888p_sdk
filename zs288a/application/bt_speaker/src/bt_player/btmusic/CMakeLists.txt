# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE btmusic_main.c)
target_sources(app PRIVATE btmusic_event.c)
target_sources(app PRIVATE btmusic_media.c)

