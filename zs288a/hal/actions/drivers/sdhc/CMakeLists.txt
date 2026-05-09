# Copyright 2024 ACTIONS
# SPDX-License-Identifier: Apache-2.0
if (CONFIG_SDHC)

zephyr_library()
zephyr_library_sources_ifdef(CONFIG_SDHC_ACTS sdhc_acts.c)
endif()
