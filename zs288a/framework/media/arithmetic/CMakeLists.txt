#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(include)

zephyr_sources(
	arithmetic.c
	arithmetic_storage_io.c
)

zephyr_sources_ifdef(CONFIG_DECODER_PCM codec/pcm_decoder.c)
# zephyr_sources_ifdef(CONFIG_ENCODER_PCM codec/pcm_encoder.c)

if (CONFIG_PARSER_MP3)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libmp3_parser/CMakeLists.txt)
	add_subdirectory(libmp3_parser)
else()
    zephyr_library_import(k1_mp3_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_mp3_p.a)
endif()
endif()


if (CONFIG_PARSER_WAV)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libwav_parser/CMakeLists.txt)
	add_subdirectory(libwav_parser)
else()
    zephyr_library_import(k1_wav_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_wav_p.a)
endif()
endif()

if (CONFIG_PARSER_WMA)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libwma_parser/CMakeLists.txt)
	add_subdirectory(libwma_parser)
else()
	zephyr_library_import(k1_w13_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_w13_p.a)
endif()
endif()


if (CONFIG_PARSER_APE)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libape_parser/CMakeLists.txt)
	add_subdirectory(libape_parser)
else()
	zephyr_library_import(k1_ape_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_ape_p.a)
endif()
endif()

if (CONFIG_PARSER_FLAC)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libflac_parser/CMakeLists.txt)
	add_subdirectory(libflac_parser)
else()
	zephyr_library_import(k1_fla_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_fla_p.a)
endif()
endif()

if (CONFIG_PARSER_M4A)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libaac_parser/CMakeLists.txt)
	add_subdirectory(libaac_parser)
else()
	zephyr_library_import(k1_aac_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_a13_p.a)
endif()
endif()

if (CONFIG_DECODER_ACT AND NOT CONFIG_DECODER_ACT_HW_ACCELERATION)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libact_decoder/CMakeLists.txt)
	add_subdirectory(libact_decoder)
else()
	zephyr_library_import(k1_act_d ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_act4_d.a)
endif()
endif()

if (CONFIG_MUSIC_DAE_FADE)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libfade/CMakeLists.txt)
	add_subdirectory(libfade)
else()
	zephyr_library_import(k1_fad_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_fad_p.a)
endif()
endif()

if (CONFIG_ENCODER_SBC AND NOT CONFIG_ENCODER_SBC_HW_ACCELERATION)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/liba1_sbc_e/CMakeLists.txt)
	add_subdirectory(liba1_sbc_e)
else()
	zephyr_library_import(k1_sbc_e ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_sbc_e.a)
endif()
endif()

if (CONFIG_ENCODER_WAV AND NOT CONFIG_ENCODER_WAV_HW_ACCELERATION)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libk1_wav_e/CMakeLists.txt)
	add_subdirectory(libk1_wav_e)
else()
	zephyr_library_import(k1_sbc_e ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_wav_e.a)
endif()
endif()

if (CONFIG_RESAMPLE)
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/libresample/CMakeLists.txt)
	add_subdirectory(libresample)
else()
	zephyr_library_import(k1_res_s_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_res_s_p.a)
endif()
endif()

# if (CONFIG_AL_FORMAT_CHECK)
# if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/liba1_fmt_p/CMakeLists.txt)
# 	add_subdirectory(liba1_fmt_p)
# else()
# 	zephyr_library_import(k1_fmt_p ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_fmt_p.a)
# endif()
# endif()

if (CONFIG_DECODER_MP3_MCU)
    zephyr_library_import(k1_mp3_mcu_d ${CMAKE_CURRENT_LIST_DIR}/libs/lib_k1_mp3_mcu_d.a)
endif()

