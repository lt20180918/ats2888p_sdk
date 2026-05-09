/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file media service config interface
 */
#ifndef __MEDIA_SERVICE_CONFIG_H__
#define __MEDIA_SERVICE_CONFIG_H__

#ifdef CONFIG_DSP
#define CONFIG_SUPPORT_HW_ACCELERATION          1
#endif

#define CONFIG_PLAYBACK_SERVICE   	1
#define CONFIG_CAPTURE_SERVICE   	1
#define CONFIG_PARSER_SERVICE   	1
#define CONFIG_KARAOKE_SERVICE      1
#define CONFIG_MEDIA_ENCODER_MCU      1

#define CONFIG_PARSER_SINGLE_THREAD    1
#define CONFIG_PARSER_THREAD_PRIORITY  (1)
#define CONFIG_DECODE_THREAD_PRIORITY  (2)
#define CONFIG_TTS_THREAD_PRIORITY  (0)

#ifdef CONFIG_RESAMPLE
#define CONFIG_MEDIA_RESAMPLE   	1
#endif

#ifdef CONFIG_AUDIO_MIX
#define CONFIG_MEDIA_MIX   			1
#endif

#ifdef CONFIG_MUSIC_DAE
#define CONFIG_MEDIA_FADE           1
#endif

#ifdef CONFIG_MEDIA_EFFECT
#define CONFIG_AUDIO_PROCESSOR_MUSIC      1
#else
#define CONFIG_AUDIO_PROCESSOR_MUSIC     0
#endif

#define CONFIG_AUDIO_PROCESSOR_BTCALL     1

#define PARSER_MAX_SAMPLE_RATE     48000

#define CONFIG_PLAYBACK_MAX_SAMPLE_RATE   (48)
#define CONFIG_PLAYBACK_MAX_SAMPLE_BITS   (16)
#define CONFIG_PLAYBACK_PCM_MAX_SAMPLE_RATE   (96)

#define CONFIG_ENC_SAMPLE_BYTES           (2)

#endif /* __MEDIA_SERVICE_CONFIG_H__ */
