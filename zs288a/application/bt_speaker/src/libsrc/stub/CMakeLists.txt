# SPDX-License-Identifier: Apache-2.0


target_sources_ifdef(CONFIG_STUB_DEV_USB app PRIVATE stub_hal.c)


#zephyr_library_sources_ifdef(CONFIG_STUB_DEV_UART stub_uart.c)

