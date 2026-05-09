# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cherryusb_mtp)

zephyr_include_directories(src/include)
zephyr_include_directories(mtp)
target_sources(app PRIVATE src/main.c mtp/usbd_mtp.c)
