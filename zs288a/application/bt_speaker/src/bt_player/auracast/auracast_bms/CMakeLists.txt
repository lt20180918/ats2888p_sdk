# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE auracast_bms_main.c)
target_sources(app PRIVATE auracast_bms_media.c)
target_sources(app PRIVATE auracast_bms_event.c)
