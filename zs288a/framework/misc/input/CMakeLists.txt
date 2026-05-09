# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources_ifdef(
	CONFIG_INPUT_POINTER
	app PRIVATE  input_tp.c
)

target_sources_ifdef(
	CONFIG_INPUT_KEYPAD
	app PRIVATE  input_keypad.c
)

target_sources_ifdef(
	CONFIG_INPUT_DIPSW
	app PRIVATE  input_dipsw.c
)

target_sources_ifdef(
	CONFIG_INPUT_DIG_ROTARY
	app PRIVATE  input_dig_rotary.c
)

target_sources_ifdef(
	CONFIG_INPUT_ANA_ROTARY
	app PRIVATE  input_ana_rotary.c
)

