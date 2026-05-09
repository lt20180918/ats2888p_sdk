# Copyright (c) 2020 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

zephyr_library_sources(
	capture_service.c
    capture_encode.c
    capture_encode_dsp.c
    capture_encode_mcu.c
)

#zephyr_library_sources_ifdef(CONFIG_MEDIA_ENCODER_MCU capture_encode_mcu.c)
