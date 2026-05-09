# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE usound_main.c)
target_sources(app PRIVATE usound_event.c)
target_sources(app PRIVATE usound_media.c)
#target_sources(app PRIVATE test_shell.c)
