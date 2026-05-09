/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture service inner
*/

#ifndef CAPTURE_SERVICE_INNER_H_
#define CAPTURE_SERVICE_INNER_H_

#include <string.h>
#include "media_service_inner.h"
#include "capture_service.h"
#include "capture_encode.h"
#include <dsp/app_cmd.h>
#include "media_fade.h"

typedef enum
{
    CAPTURE_PRE_STOP, /*0*/
    CAPTURE_STOPPED, /*1*/
    CAPTURE_FILESET, /*2*/
    CAPTURE_FADEIN, /*3*/
    CAPTURE_PRE_PLAY, /*4*/
    CAPTURE_PLAYING, /*5*/
    CAPTURE_PRE_PAUSE, /*6*/
    CAPTURE_PAUSED, /*7*/
    CAPTURE_PLAYEND, /*8*/
    CAPTURE_FADEOUT, /*9*/
    CAPTURE_ERROR, /*10*/
} capture_status_e;

typedef struct
{
    /** encoder ops */
	as_encoder_ops_t encoder_ops;

	/** audio encoder library handle */
	void *libenc_hnd;

	/** encode frame intput buffer */
	char *enc_inbuf;
	int enc_block_samples;

    asenc_frame_info_t frame_info;

    uint8_t sample_bits;
	uint8_t capture_paused : 1;
	uint8_t capture_started:2;

    /** pointer of dsp session handle */
	void *dsp_session_handle;

        media_fade_t fade;
        uint32_t fade_out_finish_cnt;
#ifdef CONFIG_RESAMPLE
	/*resample*/
	void *res_handle;
	s16_t *res_in_buf[2];
	s16_t *res_out_buf[2];
	int res_in_samples;
	int res_out_samples;
	uint16_t res_in_sum;
	uint16_t res_in_off;
	uint16_t res_out_sum;
	uint16_t res_out_off;
#endif // CONFIG_RESAMPLE
} capture_mcu_handle_t;

typedef struct
{
	/** pointer of dsp session handle */
	void *dsp_session_handle;

    app_live_capture_t *dsp_player;

    /** pointer of dsp session handle */
	struct dsp_session_buf *session_inbuf;
	struct dsp_session_buf *session_outbuf;
    struct dsp_session_buf *session_outbuf2; /* for dual bt controller */
    struct dsp_session_buf *session_headbuf;

	/**pointer of dsp session dump*/
	struct dsp_session_buf *debug_encode_in_data;
	struct dsp_session_buf *debug_encoded_data;
	struct dsp_session_buf *debug_res_out_data;

	/**static info*/
    uint32_t *encode_time;

    uint16_t dsp_func;
    uint16_t drop_pkt_countdown;
    uint8_t pkt_size;
    uint8_t pkt_cnt_limit;

	uint8_t capture_started:2;
    uint8_t capture_muted:1;
	uint8_t aec_aligned : 1;
	uint8_t session_outbuf_owner:1;
    uint8_t asrc_requested:1;
} capture_dsp_handle_t;

typedef struct
{
	/* must place first */
	const media_srv_control_func_t *ops;
    heavy_process_func heavy_process;

	/** pointer of parent service handle */
	media_srv_handle_t *media_srv_handle;

    /* audio pre-processor handle */
	void *pre_processor;

	/**static info*/
	unsigned int process_cnt;
	unsigned int heavy_process_cnt;

	uint16_t bit_rate; /* kbps */
	uint8_t status;
	uint8_t flag;
    uint8_t stream_type;
	uint8_t format;
	uint8_t sample_rate; /* kHz */
	uint8_t sample_rate_out; /* kHz */
	uint8_t channels;
    uint8_t channels_out;
	uint8_t in_stream_owner : 1;
    uint8_t encode_by_dsp : 1;
	uint8_t aec_enable : 1;

	io_stream_t input_stream;
	io_stream_t output_stream;
	struct audio_record_t *audio_record;
	struct acts_ringbuf *refbuf;

    union {
        capture_mcu_handle_t mcu;
        capture_dsp_handle_t dsp;
    };
} capture_srv_handle_t;

typedef struct
{
    capture_srv_handle_t handle[CAPTURE_SRV_MAX_HANDLE];
} capture_srv_context_t;

extern capture_srv_context_t capture_srv_ctx;

static inline capture_srv_context_t *capture_srv_get_ctx(void)
{
    return &capture_srv_ctx;
}

/**function for capture dsp*/
void capture_encoder_aec_realign_dsp(capture_srv_handle_t *handle);
int capture_encoder_get_parameter_dsp(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_set_parameter_dsp(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_stop_dsp(capture_srv_handle_t *handle);
int capture_encoder_close_dsp(capture_srv_handle_t *handle);
int capture_encoder_init_dsp(capture_srv_handle_t *handle, media_init_param_t *param);
int capture_encoder_loop_dsp(capture_srv_handle_t *handle);
int capture_encoder_start_dsp(capture_srv_handle_t *handle);
int capture_encoder_pause_dsp(capture_srv_handle_t *handle);
int capture_encoder_resume_dsp(capture_srv_handle_t *handle);
int capture_encoder_dump_data_dsp(capture_srv_handle_t *handle, media_data_dump_info_t *info);

/**function for capture mcu*/
int capture_encoder_get_parameter_mcu(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_set_parameter_mcu(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_stop_mcu(capture_srv_handle_t *handle);
int capture_encoder_close_mcu(capture_srv_handle_t *handle);
int capture_encoder_init_mcu(capture_srv_handle_t *handle, media_init_param_t *param);
int capture_encoder_loop_mcu(capture_srv_handle_t *handle);
int capture_encoder_heavy_loop_mcu(capture_srv_handle_t *handle);
int capture_encoder_start_mcu(capture_srv_handle_t *handle);
int capture_encoder_pause_mcu(capture_srv_handle_t *handle);
int capture_encoder_resume_mcu(capture_srv_handle_t *handle);

/**function for capture*/
void capture_encoder_aec_realign(capture_srv_handle_t *handle);
int capture_encoder_get_parameter(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_set_parameter(capture_srv_handle_t *handle, media_param_t *param);
int capture_encoder_stop(capture_srv_handle_t *handle);
int capture_encoder_close(capture_srv_handle_t *handle);
int capture_encoder_init(capture_srv_handle_t *handle, media_init_param_t *param);
int capture_encoder_loop(capture_srv_handle_t *handle);
int capture_encoder_heavy_loop(capture_srv_handle_t *handle);
int capture_encoder_play(capture_srv_handle_t *handle);
int capture_encoder_pause(capture_srv_handle_t *handle);
int capture_encoder_resume(capture_srv_handle_t *handle);
int capture_encoder_dump_data(capture_srv_handle_t *handle, media_data_dump_info_t *info);


int capture_encoder_loop(capture_srv_handle_t *handle);

int capture_get_status(capture_srv_handle_t *handle);

void capture_do_event(capture_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len);

#endif /* CAPTURE_SERVICE_INNER_H_ */
