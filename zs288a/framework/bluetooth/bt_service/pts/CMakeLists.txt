#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_library_include_directories(${CMAKE_CURRENT_LIST_DIR})

zephyr_library_sources(btsrv_pts_test.c)

zephyr_library_sources(btsrv_pts_command.c)
zephyr_library_sources(btsrv_pts_common.c)
zephyr_library_sources(btsrv_pts_utils.c)
zephyr_library_sources(btsrv_pts_conn_br.c)
zephyr_library_sources(btsrv_pts_a2dp.c)
zephyr_library_sources(btsrv_pts_avrcp.c)
zephyr_library_sources(btsrv_pts_spp.c)
zephyr_library_sources(btsrv_pts_did.c)
zephyr_library_sources(btsrv_pts_conn_le.c)
zephyr_library_sources(btsrv_pts_aics.c)
zephyr_library_sources(btsrv_pts_ascs.c)
zephyr_library_sources(btsrv_pts_bap.c)

zephyr_library_sources_ifdef(CONFIG_BT_HID     btsrv_pts_hid.c)
zephyr_library_sources_ifdef(CONFIG_BT_PBAP_CLIENT     btsrv_pts_pbap.c)
zephyr_library_sources_ifdef(CONFIG_BT_HFP_HF  btsrv_pts_hfp.c)
