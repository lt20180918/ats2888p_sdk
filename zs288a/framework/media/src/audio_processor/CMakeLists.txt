# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

zephyr_library_sources(
    audio_processor.c
)

add_subdirectory_ifdef(CONFIG_VOICE_EFFECT btcall)
add_subdirectory_ifdef(CONFIG_MUSIC_EFFECT music)
add_subdirectory_ifdef(CONFIG_KARAOKE_EFFECT karaoke)

