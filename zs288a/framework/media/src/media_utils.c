/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <stream.h>
#include <string.h>
#include <arithmetic.h>
#include <acts_ringbuf.h>
#include "media_service_inner.h"

#define EE          364841611           //Q27
#define INV_EE      49375942            //Q27

#define MUL32_32(a,b)      (long long)((long long)(a)*(long long)(b))
#define MUL32_32_RS15(a,b) (int)(((long long)(a)*(long long)(b))>>15)
#define MUL32_32_RS(a,b,c) (int)(((long long)(a)*(long long)(b))>>(c))

static const int exp_taylor_coeff[6] = {
	134217728, 67108864, 22369621, 5592405, 1118481, 186413,
};

/**
 * convert db to multiplication coefficient.
 *
 * @db input db in 0.1 dB
 * return multiplication coefficient (.15 precision)
 */
int media_db_to_coef15(int db)
{
	int i;
	int temp = 32768;
	long long sum = 4398046511104LL;
	int xin;
	int result;
	int count = 0;

	xin = (db * 75451) / 200;

	while (xin < -32768) {
		xin += 32768;
		count++;
	}

	while (xin > 32768) {
		xin -= 32768;
		count++;
	}

	for (i = 0; i < 6; i++) {
		temp = MUL32_32_RS15(temp, xin);
		sum += MUL32_32(temp, exp_taylor_coeff[i]);
	}

	result = (int)(sum >> 27);

	if (count > 0) {
		if (db < 0) {
			for (i = 0; i < count; i++)
				result = MUL32_32_RS(result, INV_EE, 27);
		} else {
			for (i = 0; i < count; i++)
				result = MUL32_32_RS(result, EE, 27);
		}
	}

	return result;
}

/**
 * convert db to multiplication coefficient.
 *
 * @db input db in 0.1 dB
 * return multiplication coefficient (.30 precision)
 */
int media_db_to_coef30(int db)
{
	int i;
	int temp = 32768;
	long long sum = 4398046511104LL;
	int xin;
	long long result;
	int count = 0;

	xin = (db * 75451) / 200;

	while (xin < -32768) {
		xin += 32768;
		count++;
	}

	while (xin > 32768) {
		xin -= 32768;
		count++;
	}

	for (i = 0; i < 6; i++) {
		temp = MUL32_32_RS15(temp, xin);
		sum += MUL32_32(temp, exp_taylor_coeff[i]);
	}

	result = (long long)(sum >> 12);

	if (count > 0) {
		if (db < 0) {
			for (i = 0; i < count; i++)
				result = MUL32_32_RS(result, INV_EE, 27);
		} else {
			for (i = 0; i < count; i++)
				result = MUL32_32_RS(result, EE, 27);
		}
	}

	return (int)result;
}

/**************************************************************
**	Description:	translate sample rate from khz to hz
**	Input:      fs, uint is khz
**	Output:
**	Return:    fs, uint is hz
**	Note:
***************************************************************
**/
uint32_t get_sample_rate_hz(uint8_t fs_khz)
{
	audio_sample_rate_e sample_khz;
	uint32_t ret_sample_hz;

	sample_khz = (audio_sample_rate_e)fs_khz;

	if(sample_khz == SAMPLE_NULL) {
		return -1;
	} else if((sample_khz % SAMPLE_11KHZ) == 0) {
		// 44.1k series
		ret_sample_hz = (sample_khz / SAMPLE_11KHZ) * 11025;
	} else {
		ret_sample_hz = sample_khz * 1000;
	}

	return ret_sample_hz;
}

uint32_t get_sample_rate_khz(uint32_t fs_hz)
{
	uint32_t ret_sample_hz = 0;

	if(fs_hz == 0) {
		return ret_sample_hz;
	}

	if((fs_hz % 11) == 0) {
		ret_sample_hz = fs_hz / 11;

		if(ret_sample_hz == 1){
            ret_sample_hz = SAMPLE_11KHZ;
		}else if(ret_sample_hz == 2){
            ret_sample_hz = SAMPLE_22KHZ;
		}else if(ret_sample_hz == 4){
            ret_sample_hz = SAMPLE_44KHZ;
		}else if(ret_sample_hz == 8){
            ret_sample_hz = SAMPLE_88KHZ;
		}else if(ret_sample_hz == 16){
            ret_sample_hz = SAMPLE_176KHZ;
		}
	} else {
		ret_sample_hz = fs_hz / 1000;
	}

	return ret_sample_hz;
}


uint32_t get_sample_pairs(uint8_t sample_hz)
{
    return sample_hz / 100;
}
