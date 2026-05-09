# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

#SET(LIBRARY_OUTPUT_PATH "${CMAKE_CURRENT_LIST_DIR}/../")

zephyr_include_directories(
	.
	include
)

zephyr_library_sources_ifdef(CONFIG_OTA_BACKEND_BLUETOOTH
    ota_backend_bt.c
    ota_sppble_stream.c
)

zephyr_library_sources_ifdef(CONFIG_OTA_BACKEND_DISK
    ota_backend_disk.c
)

zephyr_library_sources_ifdef(CONFIG_OTA_BACKEND_UART
    ota_backend_uart.c
)