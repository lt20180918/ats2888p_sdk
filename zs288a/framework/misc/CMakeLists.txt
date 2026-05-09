# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

if (CONFIG_MISC)

set(ZEPHYR_CURRENT_LIBRARY acts_framework_misc)

add_library(acts_framework_misc INTERFACE)

zephyr_include_directories(
	.
	include
	include/streams
	include/app_manager
        uacv1/include
)

target_include_directories(acts_framework_misc INTERFACE
	include
  include/streams
  include/sys_manager
)

zephyr_library()

add_subdirectory_ifdef(CONFIG_SYS_MANAGER sys_manager)
add_subdirectory_ifdef(CONFIG_STREAMS streams)
add_subdirectory_ifdef(CONFIG_INPUT_DEV input)
add_subdirectory_ifdef(CONFIG_UAC uac)
add_subdirectory_ifdef(CONFIG_UACV1 uacv1)
add_subdirectory_ifdef(CONFIG_CHERRYUSB_HOST usbh_msc)

zephyr_library_link_libraries(acts_framework_misc)

zephyr_library_link_libraries_ifdef(CONFIG_FAT_FILESYSTEM_ELM ELMFAT INTERFACE)

target_link_libraries(acts_framework_misc INTERFACE zephyr_interface)

endif()