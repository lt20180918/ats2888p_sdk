#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

if(CONFIG_BT_MANAGER)

SET(LIB_NAME bt_manager)
SET(ZEPHYR_CURRENT_LIBRARY ${LIB_NAME})

add_library(${LIB_NAME} INTERFACE)

zephyr_include_directories(
    inc 
    tws
    include
)

zephyr_include_directories(${LIB_NAME} INTERFACE
    include
)

zephyr_library()

add_subdirectory(tws)

zephyr_library_sources(bt_manager.c)
zephyr_library_sources(bt_aal.c)
zephyr_library_sources(bt_manager_evt2str.c)
zephyr_library_sources(bt_manager_base.c)
zephyr_library_sources(bt_manager_config.c)
zephyr_library_sources(bt_manager_volume.c)
zephyr_library_sources(bt_manager_check_mac_name.c)
zephyr_library_sources(bt_manager_pair.c)
zephyr_library_sources(bt_manager_connect.c)
zephyr_library_sources(bt_manager_auto_reconnect.c)
zephyr_library_sources(bt_manager_check_scan.c)
zephyr_library_sources(bt_manager_event.c)
zephyr_library_sources(bt_manager_dev_info.c)
zephyr_library_sources(bt_manager_utils.c)
zephyr_library_sources(bt_manager_paired_info.c)
zephyr_library_sources(bt_manager_link_adjust.c)

zephyr_library_sources_ifdef(CONFIG_BT_A2DP bt_manager_a2dp.c)
zephyr_library_sources_ifdef(CONFIG_BT_AVRCP bt_manager_avrcp.c)
zephyr_library_sources_ifdef(CONFIG_BT_HFP_HF bt_manager_hfp.c)
zephyr_library_sources_ifdef(CONFIG_BT_HFP_HF bt_manager_hfp_ctrl.c)
zephyr_library_sources(bt_manager_sco.c)
zephyr_library_sources(bt_manager_sco_upload_stream.c)
zephyr_library_sources(bt_stream_manager.c)
zephyr_library_sources(bt_manager_audio.c)


zephyr_library_sources(bt_manager_gatt_over_br.c)

zephyr_library_sources(bt_manager_le_audio.c)

zephyr_library_sources_ifdef(CONFIG_BT_LE_AUDIO_DONGLE bt_manager_le_audio_dongle.c)

zephyr_library_sources(bt_manager_auracast.c)


zephyr_library_sources(bt_manager_property.c)

zephyr_library_sources(bt_manager_mem.c)

zephyr_library_sources(bt_manager_timer.c)

zephyr_library_sources_ifdef(CONFIG_BT_HFP_AG bt_manager_hfp_ag.c)
zephyr_library_sources_ifdef(CONFIG_BT_SPP bt_manager_spp.c)
zephyr_library_sources_ifdef(CONFIG_BT_PBAP_CLIENT bt_manager_pbap.c)
zephyr_library_sources_ifdef(CONFIG_BT_MAP_CLIENT bt_manager_map.c)
zephyr_library_sources_ifdef(CONFIG_BT_HID bt_manager_hid.c)
zephyr_library_sources_ifdef(CONFIG_BT_BLE bt_manager_ble.c)
zephyr_library_sources_ifdef(CONFIG_BT_SPP bt_manager_sppble_stream.c)
zephyr_library_sources_ifdef(CONFIG_BT_BLE bt_manager_sppble_stream.c)
zephyr_library_sources_ifdef(CONFIG_MGR_TEST_SAMPLE bt_manager_test_sample.c)

add_subdirectory(audio_service)

zephyr_library_sources_ifdef(CONFIG_GFP_PROFILE bt_manager_gfp.c)
add_subdirectory_ifdef(CONFIG_GFP_PROFILE bt_gfp)

zephyr_library_sources_ifdef(CONFIG_BT_PAWR bt_manager_pawr.c)


zephyr_library_link_libraries_ifdef(CONFIG_FAT_FILESYSTEM_ELM ELMFAT INTERFACE)
target_link_libraries(${LIB_NAME} INTERFACE zephyr_interface)

else()
SET(LIB_NAME bt_manager)
SET(ZEPHYR_CURRENT_LIBRARY ${LIB_NAME})

add_library(${LIB_NAME} INTERFACE)

zephyr_include_directories(${LIB_NAME} INTERFACE
    include
)

endif()
