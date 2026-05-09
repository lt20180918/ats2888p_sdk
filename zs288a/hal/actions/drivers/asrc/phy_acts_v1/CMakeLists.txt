# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_include_directories(.)
zephyr_include_directories(include)

zephyr_library_sources(
	asrc_dev.c
)

zephyr_library_import(asrc ${CMAKE_CURRENT_LIST_DIR}/lib_k1_asrc_drv.a)
zephyr_library_link_libraries(asrc)
