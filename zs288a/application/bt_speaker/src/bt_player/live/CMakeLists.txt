# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE live.c)
target_sources(app PRIVATE live_media.c)
target_sources(app PRIVATE live_event.c)
