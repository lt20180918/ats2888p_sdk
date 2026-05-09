# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cherryusb_usbd_cdc_acm)

zephyr_include_directories(src/include)
target_sources(app PRIVATE src/main.c src/usbd_cdc_acm_hal.c)
