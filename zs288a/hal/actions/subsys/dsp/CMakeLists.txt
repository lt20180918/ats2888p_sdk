#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

add_subdirectory_ifdef(CONFIG_SOC_SERIES_FALCON hal_acts)
add_subdirectory_ifdef(CONFIG_SOC_SERIES_EAGLE hal_acts_v1)

