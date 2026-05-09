# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

zephyr_library_sources_ifdef(CONFIG_BT_BLE ble_advertise_init.c)
target_sources(app PRIVATE bt_init.c)
target_sources(app PRIVATE le_audio_init.c)
target_sources(app PRIVATE bt_configuration.c)
target_sources(app PRIVATE bt_event_process.c)





