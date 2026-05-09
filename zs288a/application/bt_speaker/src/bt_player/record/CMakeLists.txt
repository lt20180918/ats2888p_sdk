# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE record_main.c)
target_sources(app PRIVATE record_event.c)
target_sources(app PRIVATE record_file_selector.c)
target_sources(app PRIVATE record_player_breakpoint.c)

