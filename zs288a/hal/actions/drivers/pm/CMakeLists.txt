# SPDX-License-Identifier: Apache-2.0

zephyr_library()

if (CONFIG_SOC_FALCON)
zephyr_library_sources(pmsvcc_acts.c)
zephyr_library_sources_ifdef(CONFIG_PMU_ACTS_FALCON	pmvdd_acts.c)
endif()

if (CONFIG_SOC_EAGLE)
zephyr_library_sources(pmsvcc_acts_v1.c)
zephyr_library_sources_ifdef(CONFIG_PMU_ACTS_EAGLE	pmvdd_acts_v1.c)
endif()