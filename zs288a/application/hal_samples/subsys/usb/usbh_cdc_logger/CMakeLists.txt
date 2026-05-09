# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cdc_logger)

zephyr_include_directories(src/include)
zephyr_include_directories(src/log_storage)
target_sources(app PRIVATE src/main.c
                        src/minIni.c
                        src/log_storage/log_storage.c)
