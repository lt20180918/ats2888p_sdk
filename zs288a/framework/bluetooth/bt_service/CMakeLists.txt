#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

if (CONFIG_ACTS_BT)
  target_include_directories(acts_bluetooth INTERFACE
    .
	./inc
  )

  zephyr_include_directories(./bt_common/include)
  #zephyr_include_directories(./bt_stack/include/acts_bluetooth)
 
  add_subdirectory(base)
  add_subdirectory(dm)
  add_subdirectory(br_profiles)
  add_subdirectory(br_conn)
  add_subdirectory(le_conn)
  add_subdirectory(le_services)
  add_subdirectory(le_audio)
  add_subdirectory_ifdef(CONFIG_BT_SERVICE_PTS pts)

  if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libbt_service/CMakeLists.txt)
    add_subdirectory(libbt_service)
  else()
    zephyr_library_include_directories(${CMAKE_CURRENT_LIST_DIR})
    zephyr_library_import(bt_service ${CMAKE_CURRENT_LIST_DIR}/lib/${CONFIG_SOC}/libbt_service.a)
  endif()
endif()
