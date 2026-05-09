# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

if (CONFIG_OTA)

set(ZEPHYR_CURRENT_LIBRARY acts_ota)

add_library(acts_ota INTERFACE)

zephyr_include_directories(
	.
	include
)

target_include_directories(acts_ota INTERFACE
	include
)

zephyr_library()

#zephyr_library_sources_ifdef(CONFIG_SPP_TEST_SUPPORT
#    spp_test_backend.c
#)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libota/CMakeLists.txt)
	add_subdirectory(libota)
else()
    zephyr_library_include_directories(${CMAKE_CURRENT_LIST_DIR})
    zephyr_library_import(ota ${CMAKE_CURRENT_LIST_DIR}/lib/${CONFIG_ARCH}/libota.a)
endif()

add_subdirectory_ifdef(CONFIG_OTA_LZMA minlzma)

zephyr_library_link_libraries(acts_ota)

zephyr_library_link_libraries_ifdef(CONFIG_FAT_FILESYSTEM_ELM ELMFAT INTERFACE)

target_link_libraries(acts_ota INTERFACE zephyr_interface)


endif()


