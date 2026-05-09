# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cherry_usbh_msc_demo)

zephyr_include_directories(src/include)
target_sources(app PRIVATE src/main.c src/fstest.c src/disktest.c)
