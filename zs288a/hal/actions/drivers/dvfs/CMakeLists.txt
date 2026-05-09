# SPDX-License-Identifier: Apache-2.0

zephyr_library()
if (CONFIG_SOC_EAGLE)
zephyr_library_sources_ifdef(CONFIG_DVFS	dvfs_acts_v1.c)
else()
zephyr_library_sources_ifdef(CONFIG_DVFS	dvfs.c)
endif()
