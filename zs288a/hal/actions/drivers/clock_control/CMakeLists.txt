# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_sources_ifdef(CONFIG_CMU_ACTS_FALCON	clock_control_acts.c)
zephyr_library_sources_ifdef(CONFIG_CMU_ACTS_EAGLE	clock_control_acts_v1.c)

if(CONFIG_SHELL)
  zephyr_library_sources_ifdef(CONFIG_CMU_ACTS_FALCON	clock_control_shell.c)
  zephyr_library_sources_ifdef(CONFIG_CMU_ACTS_EAGLE	clock_control_shell.c)
endif()
