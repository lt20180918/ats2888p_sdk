# SPDX-License-Identifier: Apache-2.0

zephyr_library()

if(CONFIG_SOC_SERIES_FALCON)
if(CONFIG_DSP_FALCON_V2)
add_subdirectory(phy_acts_v2)
else()
add_subdirectory(phy_acts)
endif()
endif()

add_subdirectory_ifdef(CONFIG_SOC_SERIES_EAGLE phy_acts_v1)