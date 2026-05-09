# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_POWER_SERVICE power_service.c)
zephyr_library_sources_ifdef(CONFIG_POWER_SERVICE_SHELL power_service_shell.c)
