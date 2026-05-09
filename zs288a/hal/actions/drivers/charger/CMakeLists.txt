# SPDX-License-Identifier: Apache-2.0

zephyr_library()

if (CONFIG_SOC_FALCON)
zephyr_library_sources_ifdef(
  CONFIG_POWER_CHARGER
  charger.c
  cw6305.c
)

zephyr_library_sources_ifdef(CONFIG_CHARGER_SHELL charger_shell.c)
endif()

if (CONFIG_SOC_EAGLE)
zephyr_library_sources_ifdef(CONFIG_POWER_CHARGER charger_acts_v1.c)
endif()
