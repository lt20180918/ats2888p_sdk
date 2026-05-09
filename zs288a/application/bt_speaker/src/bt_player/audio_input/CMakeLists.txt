# SPDX-License-Identifier: Apache-2.0
#需要加么？
zephyr_include_directories(.)

target_sources(app PRIVATE audio_input_main.c)
target_sources(app PRIVATE audio_input_media.c)
target_sources(app PRIVATE audio_input_event.c)

