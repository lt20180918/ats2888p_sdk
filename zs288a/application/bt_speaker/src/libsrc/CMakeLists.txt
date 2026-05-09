# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

#add_subdirectory_ifdef(CONFIG_TOOL_ASET aset)

add_subdirectory(consumer_eq)


if (CONFIG_SYSTEM)

target_sources(app PRIVATE sys_monitor.c)

add_subdirectory(tts)
add_subdirectory(monkey)
add_subdirectory_ifdef(CONFIG_HOTPLUG hotplug)
add_subdirectory_ifdef(CONFIG_FILE_ITERATOR plist)
add_subdirectory_ifdef(CONFIG_POWER power)
#add_subdirectory_ifdef(CONFIG_TOOL media_effect)
add_subdirectory_ifdef(CONFIG_TOOL_AADT media_effect)
add_subdirectory_ifdef(CONFIG_STUB_DEV stub)

endif()