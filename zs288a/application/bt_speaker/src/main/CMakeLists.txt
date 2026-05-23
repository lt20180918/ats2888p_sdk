# SPDX-License-Identifier: Apache-2.0

#zephyr_include_directories(.)

target_sources(app PRIVATE main.c)


add_subdirectory(input_process)
add_subdirectory(ui_process)
add_subdirectory(tws_process)
add_subdirectory(auracast_process)
add_subdirectory(dc5v_uart)
add_subdirectory(hbwz_ui)

target_sources(app PRIVATE system_event_process.c)
target_sources(app PRIVATE tts_event_process.c)
target_sources(app PRIVATE hotplug_event_process.c)

target_sources(app PRIVATE btplayer_event_process.c)
target_sources(app PRIVATE system_init.c)
target_sources(app PRIVATE audio_policy_init.c)
target_sources(app PRIVATE system_power_off.c)
target_sources(app PRIVATE sys_standby.c)
target_sources_ifdef(CONFIG_SHELL app PRIVATE sys_shell.c)
target_sources_ifdef(CONFIG_FS_MANAGER app PRIVATE  fs_manager.c)
target_sources_ifdef(CONFIG_MINI_CHARGER app PRIVATE mini_charger.c)



