# SPDX-License-Identifier: Apache-2.0


target_sources_ifdef(CONFIG_DC5V_UART app PRIVATE system_dc5v_uart.c)
target_sources_ifdef(CONFIG_DC5V_UART app PRIVATE dc5v_uart_bt_tester.c)
target_sources_ifdef(CONFIG_DC5V_UART app PRIVATE dc5v_uart_bt_tester_cmd_deal.c)


