# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

if (CONFIG_VOICE_EFFECT_HW_ACCELERATION)
	zephyr_library_sources(
	    btcall_processor_dsp.c
	)
endif()

