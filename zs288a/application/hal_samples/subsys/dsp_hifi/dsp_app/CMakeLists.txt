# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dsp_demo)

zephyr_include_directories(src/common)
zephyr_include_directories(src/library)
zephyr_include_directories(src/player)
zephyr_include_directories(src/include/common)
zephyr_include_directories(src/include/library)
zephyr_include_directories(src/include/player)

zephyr_library_import(a1_fmt_p ${CMAKE_CURRENT_LIST_DIR}/src/library/a1_fmt_p.a)
zephyr_library_import(a5_mp3_p ${CMAKE_CURRENT_LIST_DIR}/src/library/a5_mp3_p.a)
zephyr_library_import(a5_a13_p ${CMAKE_CURRENT_LIST_DIR}/src/library/a5_a13_p.a)
target_link_libraries(app PRIVATE a1_fmt_p a5_mp3_p a5_a13_p)

target_sources(app PRIVATE src/main.c)

target_sources(app PRIVATE src/audio_test_main.c)

target_sources(app PRIVATE src/media_test_main.c src/media_test_btmusic_layout.c src/media_test_btcall_layout.c)

target_sources(app PRIVATE src/pipeline_test_main.c)

target_sources(app PRIVATE src/algorithm_verify_main.c src/algorithm_verify_layout.c)

target_sources(app PRIVATE src/common/mmc_init.c src/common/os_wrapper.c src/common/fstream.c src/common/stream.c src/common/arithmetic_storage_io.c)

target_sources(app PRIVATE src/player/media_player.c src/player/media_player_mem.c src/player/media_player_parser.c)


