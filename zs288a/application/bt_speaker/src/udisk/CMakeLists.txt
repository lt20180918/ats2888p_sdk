# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE udisk.c)
target_sources(app PRIVATE udisk_event.c)


