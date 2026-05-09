# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cherryusb_uac)

zephyr_include_directories(src/include)
target_sources(app PRIVATE src/main.c src/usb_composite_dev_hal.c src/usb_uacv1_hal.c src/usb_hid_hal.c src/usb_msc_hal.c src/usb_cdc_hal.c)
target_sources_ifndef(CONFIG_USB_HAL app PRIVATE src/_hotplug_manager.c src/_hotplug_usb.c)
