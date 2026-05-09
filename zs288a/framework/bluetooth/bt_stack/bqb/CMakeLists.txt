#
# Copyright (c) 2021 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(./../../)
zephyr_include_directories(./../../include)
zephyr_include_directories(./../inc)
zephyr_include_directories(./../../../bt_porting)

zephyr_library_sources(
	bqb_commands.c
	bqb_core.c
	bqb_spp.c
	bqb_a2dp.c
	bqb_did.c
	bqb_gap.c
	bqb_gap_le.c
	bqb_gatt.c
	bqb_l2cap.c
	bqb_sdp.c
	bqb_rfcomm.c
	bqb_smp.c
	bqb_utils.c
	)
zephyr_library_sources_ifdef(CONFIG_BT_HFP_HF  bqb_hfp_hf.c)
zephyr_library_sources_ifdef(CONFIG_BT_HFP_AG  bqb_hfp_ag.c)
zephyr_library_sources_ifdef(CONFIG_BT_PBAP_CLIENT bqb_pbapc.c)