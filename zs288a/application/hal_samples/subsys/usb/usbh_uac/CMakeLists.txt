# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(usbh_uac)

zephyr_include_directories(src/include)
zephyr_include_directories(src/wav)
zephyr_include_directories(src/audio_stream)
#zephyr_include_directories(src/hid_input)

set(EXTRA_DTC_OVERLAY_FILE app.overlay)
target_sources(app PRIVATE src/main.c
                    src/audio_stream/usbh_audio_mic.c src/audio_stream/usbh_audio_speaker.c
                    src/wav/c_wav.c)
