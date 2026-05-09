# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

if (CONFIG_MEDIA)

set(ZEPHYR_CURRENT_LIBRARY acts_media)

add_library(acts_media INTERFACE)

zephyr_include_directories(
	include
)

target_include_directories(acts_media INTERFACE
	include
)

zephyr_library()

zephyr_library_sources(media_mem.c libc_wrapper_actal.c)
zephyr_library_sources_ifdef(CONFIG_MEDIA_PLAYER media_player.c)
zephyr_library_sources_ifdef(CONFIG_MEDIA_SERVICE codec_config.c media_effect_param.c parser_config.c)

add_subdirectory(arithmetic)
add_subdirectory(shell)

add_subdirectory_ifdef(CONFIG_MEDIA_SERVICE src)

zephyr_library_link_libraries_ifdef(CONFIG_FAT_FILESYSTEM_ELM ELMFAT INTERFACE)

target_link_libraries(acts_media INTERFACE zephyr_interface)

endif()


