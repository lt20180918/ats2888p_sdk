# SPDX-License-Identifier: Apache-2.0

target_include_directories(app PRIVATE
	.
	include
)

target_compile_options(app PRIVATE
#	-Werror
	-Wno-char-subscripts
#	-Wno-unused-function
#	-Wno-unused-variable
)

add_subdirectory(main)
add_subdirectory(bt_player)

#add_subdirectory_ifdef(CONFIG_USB_MASS_STORAGE udisk)
add_subdirectory_ifdef(CONFIG_OTA_APP ota)

add_subdirectory(libsrc)
#add_subdirectory_ifdef(CONFIG_TOOL tool)
add_subdirectory(tool)

