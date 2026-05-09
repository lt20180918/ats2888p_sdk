/*
 * dsp_hal_decoder.h
 *
 *  Created on: 2019-05-23
 *      Author: wuyufan
 *  Modified on: 2022-12-08
 *      Author: cailizhen
 */

#ifndef _DSP_HAL_DECODER_H_
#define _DSP_HAL_DECODER_H_

#include <acts_ringbuf.h>
#include <dsp/dsp_hal_defs.h>


#ifdef __cplusplus
extern "C" {
#endif

/* session function configuration ids for complex functions */
enum {
    /* configure the default parameter set, for basic functions */
	DSP_DECODER_CONFIG_DEFAULT = 0,

	/* configure the decoder parameter set, struct decoder_dspfunc_params */
	DSP_DECODER_CONFIG_PARAM,

	/* configure the playback output parameter set, struct output_dspfunc_params */
	DSP_DECODER_CONFIG_OUTPUT,

	/* configure the player suspend */
	DSP_DECODER_CONFIG_PLAYER_SUSPEND,

	/* configure the player resume */
	DSP_DECODER_CONFIG_PLAYER_RESUME,

	/* configure decoder output channel, asdec_chn_t */
	DSP_DECODER_CONFIG_DECODE_CHANNEL,

	/* configure mixer stream */
    DSP_DECODER_CONFIG_STREAM_END,

	/* configure the decoder extra parameter set about format, struct decoder_dspfunc_ext_format_params */
	DSP_DECODER_CONFIG_DECODER_NAV_PARAM,

	/* configure the dsp audioin directly, struct dsp_audioin_params */
	DSP_DECODER_CONFIG_DSP_AUDIOIN,

    /* notify the decoder that seek is happened */
    DSP_DECODER_CONFIG_ON_SEEK,

    /* configure dsp sleep parameter set, global, struct dspfunc_sleep_params */
	DSP_DECODER_CONFIG_DSP_SLEEP,

    /* configure retransmit buffer, struct decoder_retransmit_info */
    DSP_DECODER_CONFIG_RETRANSMIT,

	/* configure attach stream, struct decoder_attach_stream_params */
	DSP_DECODER_CONFIG_ATTACH_STREAM,
	DSP_DECODER_CONFIG_DETACH_STREAM,
};

/* decoder function parameters */
/* inbuf-->outbuf-->(resbuf)*/
struct decoder_dspfunc_params {
	uint16_t format;
	uint16_t sample_bits : 6;
	uint16_t channels : 2;
	uint16_t res_aps_enable : 1;
	uint16_t res_phase_enable : 1;
    uint16_t stream_type : 4;
	uint16_t sub_format : 2;
	uint32_t sample_rate;
    uint32_t sample_rate_out;
	RINGBUF_TYPE inbuf;
    RINGBUF_TYPE inbuf2; /* for auracast dual bis */
	RINGBUF_TYPE outbuf;
    RINGBUF_TYPE hdrbuf;

    // for parser
    uint32_t format_pbuf;
	uint32_t format_pbufsz;
	/* store events passed by decoder */
	RINGBUF_TYPE evtbuf;
} __packed;

/* decoder function extended parameters about format */
struct decoder_dspfunc_nav_params {
	RINGBUF_TYPE recv_report_buf;
	uint32_t iso_trigger_info_buf;
    uint32_t presentation_delay;
    uint16_t audio_handle[2];
    uint16_t sdu;
    uint16_t sdu_interval;
    uint16_t bitrate; //kbps;
    uint16_t sync_delay;
    uint16_t reserved;
    uint16_t stream_type : 1; //0-standard stream, 1-private stream
    uint16_t codec_bit_width : 1; // 0-16bits, 1-24bits
    uint16_t instance_num : 2;
    uint16_t channels_per_instance : 4;
    uint16_t protocol_type : 1; //0-cis, 1-bis
    uint16_t frames_per_pkt : 2;
    uint16_t reserved_bits : 5;
} __packed;

/* nav working mode */
#define NAV_DEC_48K_2CH_ENC_32K_1CH    (0) /* headphone paired with a dongle */
#define NAV_DEC_32K_1CH_ENC_48K_2CH    (1) /* dongle */
#define NAV_ONLY_DEC_48K_2CH           (2) /* music play paired with a phone */
#define NAV_BOTH_32K_1CH               (3) /* call or speech paired with a phone */
#define NAV_DEC_48K_1CH_ENC_32K_1CH    (4) /* [TWS] headphone paired with a dongle */

/* decoder function music plc parameters */
struct decoder_dspfunc_mplc_params {
	uint16_t mode:2;            // 0:disable, 1:empty frame plc, 2:history frame plc
	uint16_t thres_pause:6;     // mplc pause, due to too many empty frames(continuous)
	uint16_t thres_pemframe:8;  // mplc pause, due to too many empty frames in a period
	uint16_t thres_period;      // mplc empty frame statistics period
	uint16_t thres_resume;      // mplc resume, enough normal frames(continuous)
	uint16_t reserved;
	uint16_t samples_th1;       // rawdata is empty, do interpolation when pcmdata is lower
	uint16_t samples_th2;       // bigger than th1, keep doing interlolation thres after mplc started
} __packed;

/* decoder function data adjust parameters */
struct decoder_dspfunc_data_adjust {
	uint16_t start_seq;      // adjust start pkt seq, 0:the next decoded pkt
	uint16_t adj_flag:2;     // 1: drop data, 2:insert data, else reserved
	uint16_t reserved:14;    // part of bits has been used in dsp
	int      adj_samples;    // samples to be dropped or inserted
} __packed;

struct bt_dsp_cis_xfer_report {
    uint32_t iso_interval_us;     /* bt clock of cis iso interval anchor point */
    uint32_t no_pkt_err;          /* every bit record one packet recv no pkt err flag, bit[0] for the first packet */
    uint32_t crc_err;             /* every bit record one packet recv crc err flag, bit[0] for the first packet */
    uint16_t recv_rtn : 5;           /* retransmission index when received the pkt */
    uint16_t iso_interval_delay : 3; /* FT > 1 valid, 0 for no delay, 1 for delay 1 iso interval */
    uint16_t null_pkt : 1;           /* it means the source send a null packet */
    uint16_t pkt_bn : 4;             /* pkt_bn is 0,1,2 when BN = 3 */
    uint16_t crc_num;                /* only controller used */
    uint32_t recv_offset_us;         /* timestamp relative to iso interval anchor point */
    uint16_t reserved2[6];
}; /* align to 32Bytes */

struct bt_dsp_cis_send_report {
    uint32_t anchor_point_us;     /* bt clock of cis iso interval anchor point */
    uint32_t send_offset_us;         /* timestamp relative to iso interval anchor point */
    uint16_t send_rtn : 5;           /* retransmission index when sent the pkt */
    uint16_t send_prefetch_flag : 1; /* 1, prefetch succ; 0, no pkt, it will send a null pkt */
    uint16_t send_result : 1;        /* send pkt result: 1, succ or HAS ACK; 0, fail or NO ack */
    uint16_t reserved2[3];
}; /* align to 16Bytes */

struct decoder_data;

typedef int (*decoder_pre_enable_func)(struct decoder_data *data);

/* AD_CMD_CHANNEL_SET parameter define */
typedef enum
{
	AS_DEC_CHANNEL_ALL = 0,
	AS_DEC_CHANNEL_LEFT,
	AS_DEC_CHANNEL_RIGHT,
} asdec_chn_t;

/* decoder function runtime */
struct decoder_dspfunc_runtime {
	uint32_t frame_size;
	uint32_t sample_count;
	uint32_t datalost_count;
	uint32_t raw_count;
    short dec_channel; //asdec_chn_t
    uint16_t dec_channel_change:1;
    uint16_t stream_ended:1;
    uint16_t stream_ending:1;
    uint16_t channels : 2;
	uint16_t width16 : 2;
    uint16_t decoding:1;
    uint16_t reserved : 8;
} __packed;

struct dec_nav_stat_info {
	uint16_t stat_info_flag; /* 0 - invalid, 1 - valid, 2 - disable */
	uint16_t xfer_pkt_total;
	uint16_t xfer_no_pkt_count;
	uint16_t xfer_crc_err_count;
	uint16_t xfer_null;
	uint16_t xfer_miss_total;
	uint16_t xfer_rt_count[16];
} __packed;

typedef union {
	struct dec_nav_stat_info nav_info;
} dec_stat_info_u;

/* decoder function debug options */
struct decoder_dspfunc_debug {
	RINGBUF_TYPE stream;
	RINGBUF_TYPE pcmbuf;
	RINGBUF_TYPE plcbuf;
    RINGBUF_TYPE res_data;
	RINGBUF_TYPE dae_data;
} __packed;

struct decoder_hdr_info {
	RINGBUF_TYPE  hdrbuf;
	RINGBUF_TYPE  outbuf;
	int output_sample_bits;        //0:16bit, 1:32bit
};

/* decoder function input timestamp info */
struct decoder_dspfunc_input_timestamp {
	uint16_t cpu_write_seq;
	uint16_t dsp_read_seq;
	uint32_t rb_tail;   /*record tail is after put data to ringbuf*/
	uint32_t ts_cycles; /*record ts is before put data to ringbuf*/
} __packed;

/* decoder function information */
struct decoder_dspfunc_info {
	struct decoder_dspfunc_params params;
	struct decoder_dspfunc_nav_params nav_params;
	struct decoder_dspfunc_runtime runtime;
	struct decoder_dspfunc_debug debug;
	//struct dsp_audioin_params audioin_params;
	//struct decoder_dspfunc_input_timestamp input_timestamp;
	//struct decoder_dspfunc_mplc_params mplc_params;
	//struct decoder_dspfunc_data_adjust data_adjust;
} __packed;

/* decoder function operations */
struct decoder_dspfunc_fops {
	/* open decoder, will fill the handle member if succeed */
	int (*open)(struct decoder_data *data);
	/* decode frames, return number of decoded samples */
	int (*decode)(struct decoder_data *data);
	/* close decoder, could be empty */
	int (*close)(struct decoder_data *data);
    /* on seek, could be empty */
	int (*seek)(struct decoder_data *data);
} __packed;


struct decoder_data {
	/* decoder handle */
	void *handle;

	/* initialization parameters */
	struct decoder_dspfunc_info *info;
	struct decoder_dspfunc_fops *fops;
    struct acts_ringbuf dec_in_buf;
    struct acts_ringbuf dec_out_buf;
    struct acts_ringbuf *inbuf;
};


struct decoder_module_open_ret {
	void *handle;
	struct decoder_dspfunc_runtime runtime;
};


/* decoder input latency calculate callback */
enum {
	CALC_FIRST = 0,
	CALC_PLAY = 1,
	CALC_CHECK = 2,
	CALC_FIRST_CHECK = 3,
};

typedef uint32_t (*decoder_input_latency_calc_cbk)(int mode);

#ifdef __cplusplus
}
#endif

#endif /* _DSP_HAL_DECODER_H_ */

