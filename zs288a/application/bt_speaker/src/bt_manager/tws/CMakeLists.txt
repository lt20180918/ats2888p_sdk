#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_library_sources(btmgr_tws.c) 


add_subdirectory_ifdef(CONFIG_BT_PAWR pawr)

