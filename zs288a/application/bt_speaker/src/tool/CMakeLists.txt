# SPDX-License-Identifier: Apache-2.0

target_sources_ifdef(CONFIG_TOOLL app PRIVATE tool_app_main.c)

target_sources_ifdef(CONFIG_TOOL_ASET app PRIVATE tool_aset.c)
target_sources_ifdef(CONFIG_TOOL_RETT app PRIVATE tool_rett.c)
target_sources_ifdef(CONFIG_TOOL_AADT app PRIVATE tool_aadt.c)
target_sources_ifdef(CONFIG_TOOL_ASQT app PRIVATE tool_asqt.c)
target_sources_ifdef(CONFIG_TOOL_ASQT app PRIVATE zero_stream.c)
target_sources_ifdef(CONFIG_TOOL_ECTT app PRIVATE tool_ectt.c)
target_sources_ifdef(CONFIG_TOOL_COMMON_DAE app PRIVATE tool_common_dae.c)
target_sources_ifdef(CONFIG_ACTIONS_HOST_BQB app PRIVATE tool_tool_bqb.c)

add_subdirectory_ifdef(CONFIG_TOOL_BACKEND_BT tool_bt_backend)
add_subdirectory(file_store)
target_sources_ifdef(CONFIG_TOOL_BACKEND_BT app PRIVATE tool_malleus_main.c)



