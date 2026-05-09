# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE bt_player.c)
target_sources(app PRIVATE bt_player_api.c)

add_subdirectory_ifdef(CONFIG_BT_MANAGER bt_init)
target_sources_ifdef(CONFIG_BT_MANAGER app PRIVATE app_tws.c)


add_subdirectory_ifdef(CONFIG_AUDIO_INPUT_APP audio_input)
add_subdirectory_ifdef(CONFIG_APP_USB_DEVICE_AUDIO usound)
add_subdirectory_ifdef(CONFIG_LCMUSIC_APP lcmusic)

add_subdirectory_ifdef(CONFIG_BT_MANAGER btmusic)
add_subdirectory_ifdef(CONFIG_BT_HFP_HF  btcall)
add_subdirectory_ifdef(CONFIG_BT_MANAGER leaudio)

target_sources(app PRIVATE broadcast.c)


target_sources(app PRIVATE record_file_del.c)

add_subdirectory(karaoke)
add_subdirectory(live)
add_subdirectory(tws)
add_subdirectory(auracast)
#add_subdirectory(utilities)

add_subdirectory_ifdef(CONFIG_LOCAL_PLAYER local_player)
add_subdirectory_ifdef(CONFIG_RECORDER recorder)
add_subdirectory_ifdef(CONFIG_RECORD_PLAYBACK record)

