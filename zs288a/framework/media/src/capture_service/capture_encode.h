/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture encode.
*/

#ifndef _CAPTURE_ENCODE_INNER_H_
#define _CAPTURE_ENCODE_INNER_H_

#include <section_overlay.h>
#include <media_type.h>
#include <arithmetic.h>

typedef struct media_encoder_create_info {
	uint8_t stream_type;
	uint8_t need_alloc_encbuf : 1;

	uint8_t format;
	uint8_t channels;
	uint8_t sample_rate;
	uint8_t sample_bits;
	uint16_t bit_rate;
} media_encoder_create_info_t;


int encode_get_overlay_id(enum media_type type);

as_encoder_ops_t encode_get_ops(enum media_type type);

bool encode_support_hw_acceleration(enum media_type type);

const char *encode_get_hw_acceleration_effect_lib(enum media_type type);

const char *encode_get_hw_acceleration_dec_lib(enum media_type type);

bool encode_support_hw_acceleration(enum media_type type);

int capture_encoder_decide_audio_format(uint8_t format, uint8_t channels,
		uint8_t sample_bits, int sample_rate, int bit_rate);

#endif /* _CAPTURE_ENCODE_INNER_H_ */
