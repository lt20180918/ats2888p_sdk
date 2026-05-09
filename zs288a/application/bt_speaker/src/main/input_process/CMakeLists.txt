# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE input_event_process.c)

target_sources(app PRIVATE key_process.c)
target_sources(app PRIVATE key_function_process.c)

target_sources_ifdef(CONFIG_INPUT_ANA_ROTARY app PRIVATE rotary_ana_process.c)

if(CONFIG_INPUT_DIPSW AND CONFIG_INPUT_DIG_ROTARY)
	target_sources(app PRIVATE rotary_dig_process.c)
	target_sources(app PRIVATE dipsw_process.c)
endif()


