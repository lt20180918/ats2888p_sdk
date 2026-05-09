# SPDX-License-Identifier: Apache-2.0

zephyr_sources_ifdef(
  CONFIG_ACTIONS_EXCEPTION
  actions_exception.c
  )  
  
zephyr_sources_ifdef(
  CONFIG_MAGIC_SYSRQ
  sysrq.c
  )