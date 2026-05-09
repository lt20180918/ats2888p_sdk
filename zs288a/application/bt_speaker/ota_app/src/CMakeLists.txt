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

target_sources(app PRIVATE main.c)
target_sources(app PRIVATE recovery_ota.c)
target_sources(app PRIVATE system_boot.c)
target_sources(app PRIVATE soc_cache.c)

zephyr_library_sources_ifdef(CONFIG_OTA_BACKEND_TEMP_PART
    ota_backend_temp_part.c
)