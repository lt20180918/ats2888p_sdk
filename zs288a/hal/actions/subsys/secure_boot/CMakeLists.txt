#
# Copyright (c) 2024 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

if(CONFIG_ACTIONS_SECURE_BOOT)
zephyr_include_directories(.)
zephyr_sources(rsa.c secure_boot.c n_sha256.c)
endif()

# zephyr_sources_ifdef(CONFIG_PRINTK printk_acts.c)
