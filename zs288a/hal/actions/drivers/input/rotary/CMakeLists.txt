# SPDX-License-Identifier: Apache-2.0


zephyr_library_sources_ifdef(CONFIG_INPUT_DEV_ACTS_DIG_ROTARY  rotary_dig_acts.c)
zephyr_library_sources_ifdef(CONFIG_INPUT_DEV_ACTS_ANA_ROTARY  rotary_ana_acts.c)