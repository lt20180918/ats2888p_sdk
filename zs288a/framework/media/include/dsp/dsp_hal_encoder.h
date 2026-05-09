/*
 * dsp_hal_encoder.h
 *
 *  Created on: 2023-10-18
 *      Author: cailizhen
 */

#ifndef _DSP_HAL_ENCODER_H_
#define _DSP_HAL_ENCODER_H_

#include <acts_ringbuf.h>
#include <dsp/dsp_hal_defs.h>

#ifdef __cplusplus
extern "C" {
#endif

/* session function configuration ids for complex functions */
enum {
    /* configure the default parameter set, for basic functions */
	DSP_ENCODER_CONFIG_DEFAULT = 0,

	/* configure the encoder parameter set, struct encoder_dspfunc_params */
	DSP_ENCODER_CONFIG_PARAM,

	/* configure the recorder suspend */
	DSP_ENCODER_CONFIG_SUSPEND,

	/* configure the recorder resume */
	DSP_ENCODER_CONFIG_RESUME,

	/* configure the recorder mute parameter set, int mute_flag */
	DSP_ENCODER_CONFIG_MUTE,

	/* configure the dsp audioin directly, struct dsp_audioin_params */
	DSP_ENCODER_CONFIG_DSP_AUDIOIN,

	/* configure the encoder extra parameter set about format, struct encoder_dspfunc_nav_params */
	DSP_ENCODER_CONFIG_NAV_FORMAT,

    /* configure dsp sleep parameter set, global, struct dspfunc_sleep_params */
	DSP_ENCODER_CONFIG_DSP_SLEEP,
};


/* encoder function parameters */
struct encoder_dspfunc_params {
	uint16_t format:8;
	uint16_t sub_format:8;
	uint16_t sample_bits;
	uint32_t sample_rate;
	uint32_t sample_rate_out;
	uint32_t bit_rate;	/* bps, bits per second */
	uint16_t complexity;
	uint16_t channels:4;
    uint16_t channels_out:4;
    uint16_t stream_type:4;
    uint16_t reserved:4;
	uint32_t frame_size;
	RINGBUF_TYPE inbuf;
	RINGBUF_TYPE outbuf;
    RINGBUF_TYPE outbuf2; /* for dual bt controller */

    uint32_t *encode_time;
    RINGBUF_TYPE header_buf;
} __packed;


/* encoder function runtime */
struct encoder_dspfunc_runtime {
	uint32_t frame_size;
	uint32_t channels : 2;
	uint32_t width16 : 2;
	uint32_t reserved_1 : 28;
	uint32_t compression_ratio;
	uint32_t sample_count;
} __packed;

/* encoder function debug options */
struct encoder_dspfunc_debug {
	RINGBUF_TYPE pcmbuf;
	RINGBUF_TYPE stream;
    RINGBUF_TYPE res_out_stream;
} __packed;

/* encoder function extended parameters about format */
struct encoder_dspfunc_nav_params {
	RINGBUF_TYPE send_report_buf;
	uint32_t iso_trigger_info_buf;
    uint32_t presentation_delay;
    uint16_t audio_handle[2];
    uint16_t sdu;
    uint16_t sdu_interval;
    uint16_t bitrate; //kbps;
    uint16_t sync_delay;
    uint16_t send_pkt_size;
    uint16_t stream_type : 1; //0-standard stream, 1-private stream
    uint16_t instance_num : 2;
    uint16_t channels_per_instance : 4;
    uint16_t frames_per_pkt : 2;
    uint16_t protocol_type : 1; //0-cis, 1-bis
    uint16_t reserved_bits : 6;
} __packed;

struct encoder_dspfunc_ext_format_nav_params {
	uint16_t cig_sync_delay;
	uint16_t cis_sync_delay_play;
	uint16_t cis_sync_delay_xfer;
	uint16_t cis_m_bn : 4;
	uint16_t cis_m_ft : 3;
	uint16_t bit_width : 1; /* 0-16bits, 1-24bits */
	uint16_t working_mode : 3;
	uint16_t sync_delay_mode : 1; /* it requires send report packet */
	uint16_t real_time_mode : 1; /* if real_time_mode enable, it requires sync_delay_mode enable */
	uint16_t dump_crc_error_pkt : 1;
	uint16_t reserved_bits : 2;
	RINGBUF_TYPE send_report_buf;
} __packed;

/* encoder function information */
struct encoder_dspfunc_info {
	struct encoder_dspfunc_params params;
	struct encoder_dspfunc_nav_params nav_params;
	struct encoder_dspfunc_runtime runtime;
	struct encoder_dspfunc_debug debug;
	//struct dsp_audioin_params audioin_params;
} __packed;


struct encoder_data;

/* encoder function operations */
struct encoder_dspfunc_fops {
	/* open encoder, will fill the handle member if succeed */
	int (*open)(struct encoder_data *data);
	/* encode frames, return number of encoded samples */
	int (*encode)(struct encoder_data *data);
	/* close encoder, could be empty */
	int (*close)(struct encoder_data *data);
} __packed;

struct encoder_data {
	void *handle;	/* encoder handle */
	struct encoder_dspfunc_info *info;
	struct encoder_dspfunc_fops *fops;
    struct acts_ringbuf enc_in_buf;
};


struct encoder_module_open_ret {
	void *handle;
	struct encoder_dspfunc_runtime runtime;
};


#ifdef __cplusplus
}
#endif

#endif /* _DSP_HAL_ENCODER_H_ */

