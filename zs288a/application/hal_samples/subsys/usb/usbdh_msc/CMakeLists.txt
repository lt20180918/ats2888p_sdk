# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(cherryusb_uac)

zephyr_include_directories(src/include)
target_sources(app PRIVATE src/main.c  src/usbd_msc/usbd_msc_hal.c src/usbh_msc/fstest.c src/usbh_msc/usbh_msc_hal.c)
target_sources_ifndef(CONFIG_USB_HAL app PRIVATE src/hotplug/_hotplug_manager.c src/hotplug/_hotplug_usb.c)
