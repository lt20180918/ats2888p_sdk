# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0


zephyr_include_directories(.)
zephyr_include_directories(playback_service)
zephyr_include_directories(parser_service)
zephyr_include_directories(capture_service)
zephyr_include_directories(karaoke_service)
zephyr_include_directories(audio_processor)
zephyr_include_directories(audio_processor/btcall)
zephyr_include_directories(audio_processor/music)

zephyr_sources(
	libmedia_version.c
	media_fade.c
	media_asrc.c
	media_mix.c
	media_resample.c
	media_service.c
	media_utils.c
	media_softvolume.c
)

add_subdirectory(playback_service)
add_subdirectory(parser_service)
add_subdirectory(capture_service)
add_subdirectory(karaoke_service)
add_subdirectory(audio_processor)

