/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback decode inner.
*/

#ifndef PLAYBACK_DECODE_INNER_H_
#define PLAYBACK_DECODE_INNER_H_
#include <media_type.h>
#include <arithmetic.h>
#include <arithmetic_storage_io.h>

typedef struct media_decoder {
	/** decoder music info, resolved from music file */
	ascodec_param_t as_dec;
	/** decoder audio output info */
	asout_pcm_t asout_pcm;
	/** decoder output info */
	as_decode_info_t decode_info;
	/** decoder ops */
	as_decoder_ops_t decoder_ops;

	/** audio decoder library handle */
	void *libdec_hnd;
} media_decoder_t;

int decode_get_overlay_id(enum media_type type);

as_decoder_ops_t decode_get_ops(enum media_type type);

bool decode_support_hw_acceleration(enum media_type type);

const char *decode_get_hw_acceleration_effect_lib(enum media_type type);

const char *decode_get_hw_acceleration_dec_lib(enum media_type type);

#endif /* PLAYBACK_SERVICE_INNER_H_ */
