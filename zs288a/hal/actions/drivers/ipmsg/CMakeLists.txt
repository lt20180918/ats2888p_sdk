# Copyright(C) 2020 Actions Corporation.
# SPDX-License-Identifier: Apache-2.0

if (CONFIG_IPMSG_ACTS_BTC)

zephyr_library()
zephyr_library_sources_ifdef(CONFIG_SOC_SERIES_FALCON ipmsg_btc_acts.c)
zephyr_library_sources_ifdef(CONFIG_SOC_SERIES_EAGLE ipmsg_btc_acts_v1.c)

endif()

