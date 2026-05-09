# SPDX-License-Identifier: Apache-2.0

zephyr_library_sources_ifdef(CONFIG_INPUT_DEV_ACTS_ZTW622_TP_KEY ztw622_tpkey_acts.c)
zephyr_library_sources(tpkey_acts_opt.c)
