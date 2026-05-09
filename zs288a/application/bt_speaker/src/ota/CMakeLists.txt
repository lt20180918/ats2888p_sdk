# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

add_subdirectory(backend)

target_sources(app PRIVATE ota_app_foreground.c)

