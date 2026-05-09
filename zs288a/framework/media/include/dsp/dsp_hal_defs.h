/*
 * dsp_hal_defs.h
 *
 *  Created on: 2019-05-23
 *      Author: wuyufan
 *  Modified on: 2022-12-08
 *      Author: cailizhen
 */

#ifndef _DSP_HAL_DEFS_H_
#define _DSP_HAL_DEFS_H_

#include <stdint.h>
#include <dsp.h>
#include <soc_dsp.h>
#include <dsp_hal.h>


#ifdef __cplusplus
extern "C" {
#endif

#define RINGBUF_TYPE uint32_t


/* session error state */
enum {
	/* 1 ~ 31 dev error state >32 session error*/
	DSP_BAD_STREAM = 32,
	DSP_DAC_FULL_EMPTY = 33,
	DSP_ADC_DATA_FULL = 34,
};

/* codec format definition */
enum {
	DSP_CODEC_FORMAT_MP3  =  1, /* MP3_TYPE */
	DSP_CODEC_FORMAT_WMA  =  2, /* WMA_TYPE */
	DSP_CODEC_FORMAT_WAV  =  3, /* WAV_TYPE */
	DSP_CODEC_FORMAT_FLAC =  4, /* FLA_TYPE */
	DSP_CODEC_FORMAT_APE  =  5, /* APE_TYPE */
	DSP_CODEC_FORMAT_AAC  =  6, /* AAC_TYPE */
	DSP_CODEC_FORMAT_OGG  =  7, /* OGGC_TYPE */
	DSP_CODEC_FORMAT_ACT  =  8, /* ACT_TYPE */
	DSP_CODEC_FORMAT_AMR  =  9, /* AMR_TYPE */
	DSP_CODEC_FORMAT_SBC  = 10, /* SBC_TYPE */
	DSP_CODEC_FORMAT_MSBC = 11, /* MSBC_TYPE */
	DSP_CODEC_FORMAT_OPUS = 12, /* OPUS_TYPE */
	DSP_CODEC_FORMAT_CVSD = 15, /* CVSD_TYPE */
	DSP_CODEC_FORMAT_SPEECH = 16, /* CVSD_TYPE */
	DSP_CODEC_FORMAT_PCM = 17, /* LDAC_TYPE */
	DSP_CODEC_FORMAT_LDAC = 18, /* LDAC_TYPE */
	DSP_CODEC_FORMAT_NAV = 19, /* NAV_TYPE */
	DSP_CODEC_FORMAT_NAV_SEP = 20, /* NAV_SEP_TYPE */
	DSP_CODEC_FORMAT_AAC_M4A = 21, /* m4A_SEP_TYPE */
};

typedef enum {
    DSP_STREAM_TYPE_DEFAULT,
    DSP_STREAM_TYPE_AUX,
    DSP_STREAM_TYPE_USOUND,
    DSP_STREAM_TYPE_BTMUSIC,
    DSP_STREAM_TYPE_BTCALL,
    DSP_STREAM_TYPE_TWS_MIC,
    DSP_STREAM_TYPE_AURACAST,
    DSP_STREAM_TYPE_TWS,
    DSP_STREAM_TYPE_I2S0,
    DSP_STREAM_TYPE_I2S1,
    DSP_STREAM_TYPE_SPDIF,
    DSP_STREAM_TYPE_AURACAST_MIC,
    DSP_STREAM_TYPE_LOCAL_MUSIC,
} dsp_stream_type_e;

typedef enum {
	AUDIO_OUT_INVALID,
	AUDIO_OUT_DAC,
    AUDIO_OUT_I2S_TX0,
    AUDIO_OUT_I2S_TX1,
    AUDIO_OUT_SPDIF_TX,
    AUDIO_OUT_MAX,
} audio_out_id_e;

/* dsp audioout directly parameters */
struct dsp_audioout_params {
	uint16_t audioout_enable : 1; /*1-audioout enable*/
	uint16_t audioout_channel_type : 3; /*0-1 reserved, 2-spdiftx, 3-7 i2stx0-i2stx4*/
	uint16_t reserved_bits : 12;
	uint16_t reserved;
} __packed;

/* dsp sleep parameters */
struct dspfunc_sleep_params {
	uint16_t sleep_enable; /* 0 is disable, 1 is enable*/
	uint16_t sleep_mode : 2; /* 0 is light sleep, 1 is deep sleep*/
	uint16_t sleep_stat_log : 1; /* log statistics dsp sleep time in 1,000,000 us */
	uint16_t sleep_debug_log : 1; /* log dsp sleep details */
	uint16_t reserved : 12;
} __packed;

/* dae function parameters */
struct dae_dspfunc_params {
	uint32_t pbuf;		/* parameter buffer address */
	uint32_t pbufsz;	/* parameter buffer size */
} __packed;

/* mse function parameters */
struct mse_dspfunc_params {
	uint32_t pbuf;		/* parameter buffer address */
	uint32_t pbufsz;	/* parameter buffer size */
} __packed;

/* gse function parameters */
struct gse_dspfunc_params {
	uint32_t pbuf;		/* parameter buffer address */
	uint32_t pbufsz;	/* parameter buffer size */
} __packed;

#ifdef __cplusplus
}
#endif

#include <dsp/dsp_hal_decoder.h>
#include <dsp/dsp_hal_encoder.h>
#include <dsp/dsp_hal_postprocess.h>

#endif /* _DSP_HAL_DEFS_H_ */
