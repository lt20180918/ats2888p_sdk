# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_STUB_DEV_USB stub_usb.c)
#zephyr_library_sources_ifdef(CONFIG_STUB_DEV_USB stub_hal.c)
zephyr_library_sources_ifdef(CONFIG_STUB_DEV_USB usb_cdc_acm.c)

zephyr_library_sources_ifdef(CONFIG_STUB_DEV_UART stub_uart.c)

