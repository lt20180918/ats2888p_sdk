/*
 * dsp_hal_postprocess.h
 *
 *  Created on: 2019-05-23
 *      Author: wuyufan
 *  Modified on: 2022-12-08
 *      Author: cailizhen
 */

#ifndef _DSP_HAL_POSTPROCESS_H_
#define _DSP_HAL_POSTPROCESS_H_

#include <dsp/dsp_hal_defs.h>

#ifdef __cplusplus
extern "C" {
#endif

/* session function configuration ids for complex functions */
enum {
    /* configure the default parameter set, for basic functions */
	DSP_POST_CONFIG_DEFAULT = 0,

	/* configure the encoder parameter set, struct dae_dspfunc_params */
	DSP_POST_CONFIG_DAE,

	/* configure the aec reference parameter set, struct aec_dspfunc_ref_params */
	DSP_POST_CONFIG_AEC_REF,

	/* configure mixer stream */
    DSP_POST_CONFIG_STREAM_END,

	/* configure the playback output parameter set, struct output_dspfunc_params */
	DSP_POST_CONFIG_OUTPUT,

	/* configure the playback mix parameter set, struct mix_dspfunc_params */
	DSP_POST_CONFIG_MIX,

	/* configure the postprocess energy set, struct energy_dspfunc_params */
	DSP_POST_CONFIG_ENERGY,

	/* configure the postprocess misc set, such as auto mute, struct misc_dspfunc_parsms */
	DSP_POST_CONFIG_MISC,

	/* configure the audio out channel parameter set, struct dspfunc_audio_out_params  */
	DSP_POST_CONFIG_AUDIO_OUT,

	/* configure dsp play on time parameter set, global, struct dspfunc_play_ontime_params */
	DSP_POST_CONFIG_PLAY_ONTIME,

	/* configure soft volume parameter set, int volume_coef30[2] */
	DSP_POST_CONFIG_SOFT_VOLUME,
	/* configure volume control parameter set, int volume_level[2] */
	DSP_POST_CONFIG_VOLUME_CONTROL,

	/* configure aps adjust parameter set, struct dspfunc_aps_adjust_params */
	DSP_POST_CONFIG_APS_ADJUST,
};

//#define PCM_FRAMESZ (BASE_BLOCK_SIZE*2*2)
#define PCM_FRAMESZ (BASE_BLOCK_SIZE*2*1)

/* config DSP AEC refs buf num */
#define CONFIG_DSP_AEC_REFBUF_NUM  (1)
#define DSP_AEC_REF_DELAY (1)

enum {
	RESAMPLE_SAMPLERATE_16 = 16000,
	RESAMPLE_SAMPLERATE_44_1 = 44100,
	RESAMPLE_SAMPLERATE_48 = 48000,
};

enum {
	RESAMPLE_FRAMESZ_44_1 = 441,
	RESAMPLE_FRAMESZ_48 = 480,
	RESAMPLE_FRAMESZ_16 = 160,
};

enum {
    REF_STREAM_NULL = 0,
    REF_STREAM_MONO,
    REF_STREAM_LEFT,
    REF_STREAM_RIGHT,
};

enum {
    MIX_MODE_NULL,
    MIX_MODE_LEFT_RIGHT,
    MIX_MODE_LEFT,
    MIX_MODE_RIGHT,
    MIX_MODE_L_R_SWITCH,
    MIX_MODE_L_R_MERGE,
};

enum {
	AEC_NOT_INIT = 0,
    AEC_CONFIGED,
	AEC_START,
};


/* mix channel parameters */
struct mix_channel_params{
    //uint16_t master_channel:1;
    uint16_t channels:2;
    uint16_t vol:6;    // 0 ~ 31
    uint16_t is_mute:1;
    uint16_t mix_mode:3;  //MIX_MODE_NULL ...
    uint16_t sample_bits:1;  //0:16bit, 1:32bit
    uint16_t running:1;
    uint16_t master_channel:1;
    uint16_t mix_volume_enable:1;
    uint16_t input_sr:8;
    uint16_t output_sr:8;
    int32_t  mix_volume;  //if mix_volume_enable, it is coef15
    RINGBUF_TYPE chan_buf;
    RINGBUF_TYPE res_buf;
} __packed;

/* mix function parameters */
struct mix_dspfunc_params{
	uint32_t channel_num;
	struct mix_channel_params channel_params[2];
} __packed;

/* output function parameters */
struct output_dspfunc_params{
	RINGBUF_TYPE outbuf;
	RINGBUF_TYPE outbuf_subwoofer;
    uint16_t format;
	uint16_t channels;
    uint32_t sample_bits:1;  //0:16bit, 1:32bit
    uint32_t dac_fifo:1;  //0:cpu dma dac fifo, 1:dsp directly dac fifo
	uint32_t latency_calc:1; //1:dsp latency calc
	uint32_t dsp_output_audioout:1; //0:dac out, 1:audioout
	uint32_t reserved:28;
} __packed;

struct aec_dspfunc_channel_params{
	/* aec reference stream type */
	uint16_t stream_type;
    uint16_t aec_type : 2;
    uint16_t sample_bits : 1; /* 0-16bits, 1-24bits */
	uint16_t ref_gain : 1; /* reference gain enable */
    uint16_t reserved_bits : 12;

	/* ref stream source buffers */
    RINGBUF_TYPE srcbuf;

	/* ref stream buffers */
    RINGBUF_TYPE refbuf;
} __packed;

typedef enum {
	AEC_REF_TYPE_SF = 1,
	AEC_REF_TYPE_HW = 2,
} aec_type;

/* aec refs channel parameters */
struct aec_dspfunc_ref_params{
    /* delayed frames */
	uint16_t delay;

    /* ref buffer num */
	uint16_t channel_num;

	/* ref buffer num */
	struct aec_dspfunc_channel_params channel[CONFIG_DSP_AEC_REFBUF_NUM];
} __packed;

/* misc function parameters */
struct misc_dspfunc_parsms {
	int16_t auto_mute;
	int16_t auto_mute_threshold;
	int16_t reserved[2];
} __packed;

/* audio channel parameters */
struct dspfunc_audio_out_params {
	uint16_t aout_volume_changed : 1;
	uint16_t aout_mute_changed : 1;
	uint16_t aout_mute : 1;
	uint16_t aout_fade_changed : 1;
	uint16_t aout_fade_mode : 2; //as FADE_STA_NONE, FADE_STA_IN, FADE_STA_OUT
	uint16_t reserved : 10;
	uint16_t aout_lchvol;
	uint16_t aout_rchvol;
	uint16_t aout_fade_time; //millisecond
} __packed;

/* play ontime mode */
enum {
	PLAY_ONTIME_LATENCY = 0,
	PLAY_ONTIME_TIMESTAMP = 1,
	PLAY_ONTIME_DELAY = 2,
};

/* dsp play on time parameters */
struct dspfunc_play_ontime_params {
	uint32_t play_ontime_enable : 1;
	uint32_t play_ontime_mode : 2;
	uint32_t reserved : 29;
	uint32_t time_val_lo;
	uint32_t time_val_hi;
    uint16_t *play_flag;
} __packed;

/* postprocessor function parameters */
struct streamout_dspfunc_params {
	struct dae_dspfunc_params dae;
	struct aec_dspfunc_ref_params aec_ref;
	struct output_dspfunc_params output;
	struct mix_dspfunc_params mix;
	struct misc_dspfunc_parsms misc;
	struct dspfunc_audio_out_params audio_out;
	struct dspfunc_play_ontime_params play_ontime;
} __packed;

/* postprocessor function runtime pcmbuf info */
struct streamout_dspfunc_runtime_pcmbuf {
	uint16_t cpu_read_seq;
	uint16_t dsp_write_seq;
	uint16_t packet_num;
	uint16_t frame_num;
	uint32_t latency_us;
	uint32_t time_stamp_us;
} __packed;

/* postprocessor function runtime */
struct streamout_dspfunc_runtime {
	uint16_t fromat;
	uint16_t fade_sta;
	uint32_t sample_rate;
	struct streamout_dspfunc_runtime_pcmbuf pcmbuf;
} __packed;

/* postprocessor function debug options */
struct streamout_dspfunc_debug {
	RINGBUF_TYPE ref_data;
    RINGBUF_TYPE dae_data;
} __packed;

/* postprocessor function information */
struct postprocess_dspfunc_info {
	struct streamout_dspfunc_params params;
	struct streamout_dspfunc_runtime runtime;
	struct streamout_dspfunc_debug debug;
} __packed;

// ----------------------------------------- no used below -----------------------

/* aec function parameters */
struct aec_dspfunc_params {
	/* aec enable or not and aec reterance type */
	uint16_t enable : 2; //0:disable 1:soft 2:hardware
	/* mic channels */
	uint16_t mic_channels : 2;
    /* ref buffer num */
	uint16_t ref_channels : 2;
	uint16_t reserved_bits : 10;

	/* sample bits, 16bits, 24bits, 32bits */
	uint16_t sample_bits;

	/* sample rate, Hz */
	uint32_t sample_rate;

	/* aec block size*/
	uint16_t block_size;

	/* dropped count of mic samples to sync with aec reference */
	uint16_t dropped_samples;

    /* mic data buffer */
	RINGBUF_TYPE inbuf;

    /* ref stream buffers */
    RINGBUF_TYPE refbuf[CONFIG_DSP_AEC_REFBUF_NUM];

    /* aec out buffer */
    RINGBUF_TYPE outbuf;
} __packed;


#if 0
/* preprocess function information */
struct preprocess_dspfunc_info {
	struct encoder_dspfunc_params params;
	struct encoder_dspfunc_runtime runtime;
	struct encoder_dspfunc_debug debug;
} __packed;

/* recorder function information */
struct recorder_dspfunc_info {
	//struct dae_dspfunc_params dae;
	struct aec_dspfunc_params aec;
	const struct preprocess_dspfunc_info * preprocess_info;
	const struct encoder_dspfunc_info * encoder_info;
	void *res_handle;
	short res_input_samples;
	short res_output_samples;
	RINGBUF_TYPE res_inbuf;
	RINGBUF_TYPE res_outbuf;
	struct recorder_dspfunc_debug debug;
} __packed;

/* postprocessor function parameters */
struct preprocess_dspfunc_params {
	//struct dae_dspfunc_params dae;
	struct aec_dspfunc_params aec;
} __packed;

/* postprocessor function runtime */
struct preprocess_dspfunc_runtime {
	uint16_t fromat;
	uint16_t sample_rate;
} __packed;

/* postprocessor function debug options */
struct preprocess_dspfunc_debug {
	RINGBUF_TYPE mic1_data;
	RINGBUF_TYPE mic2_data;
	RINGBUF_TYPE ref_data;
	RINGBUF_TYPE aec1_data;
	RINGBUF_TYPE aec2_data;
	RINGBUF_TYPE res_in_stream;
	RINGBUF_TYPE res_out_stream;
} __packed;
#endif

#ifdef __cplusplus
}
#endif

#endif /* _DSP_HAL_POSTPROCESS_H_ */
