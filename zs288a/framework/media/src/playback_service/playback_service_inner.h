/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback service inner.
*/
#ifndef PLAYBACK_SERVICE_INNER_H_
#define PLAYBACK_SERVICE_INNER_H_

#include <string.h>
#include "media_service_inner.h"
#include "playback_service.h"
#include "playback_decode.h"
#include <dsp/app_cmd.h>
#include "media_fade.h"

//#define CONFIG_SUPPORT_ENERGY

typedef enum
{
    PLAYBACK_PRE_STOP, /*0*/
    PLAYBACK_STOPPED, /*1*/
    PLAYBACK_FILESET, /*2*/
    PLAYBACK_FADEIN, /*3*/
    PLAYBACK_PRE_PLAY, /*4*/
    PLAYBACK_PLAYING, /*5*/
    PLAYBACK_PRE_PAUSE, /*6*/
    PLAYBACK_PAUSED, /*7*/
    PLAYBACK_PLAYEND, /*8*/
    PLAYBACK_FADEOUT, /*9*/
    PLAYBACK_ERROR, /*10*/
} playback_status_e;

typedef struct
{
	/** playback_status_e */
	uint8_t status;
    /** error count */
    uint16_t err_cnt;
    /** decode len count */
    uint32_t decode_len;
} playback_status_t;

typedef struct {
    union {
        uint16_t status;     //for btcall
        uint16_t frame_cnt; //for btmusic
    };
    uint16_t seq_no;
    uint16_t frame_len;
    uint16_t padding_len;
} dsp_pkthdr_t;

typedef struct
{
	/* mcu decoder */
	media_decoder_t *mcu_decoder;
    short *pcm_buf;
    volume_t volume;
    media_fade_t fade;
} playback_mcu_handle_t;

typedef struct
{
	/** pointer of dsp session handle */
	void *dsp_session_handle;

	/** pointer of dsp session handle */
	struct dsp_session_buf *session_inbuf;
    struct dsp_session_buf *session_inbuf2; /* for dual bt controller */
	struct dsp_session_buf *session_outbuf;
    struct dsp_session_buf *session_outbuf_hdr;

    /** pointer of dsp ref session handle */
    struct dsp_session_buf *session_ref0;

    uint16_t frame_cnt;//stream frame count
    uint16_t frame_samples;//samples per frame
    uint32_t samples_decoded;
    uint32_t last_stream_time;
    uint32_t delta_stream_time;
    uint32_t last_sample_cnt;
    os_mutex stream_mutex;

	/**pointer of dsp session dump*/
	struct dsp_session_buf *debug_inbuf;
	struct dsp_session_buf *debug_outbuf;
	struct dsp_session_buf *debug_plcbuf;
    struct dsp_session_buf *debug_resbuf;
	struct dsp_session_buf *debug_daebuf;

    app_player_t *dsp_player;
    app_live_player_t *dsp_live_player;
    uint32_t sample_cnt_player;
    uint32_t cycles_player;
    uint16_t sample_cnt_ver:2;
    uint16_t sample_cnt_valid:1;

	uint16_t audio_out_mode : 2;
	uint16_t session_inbuf_owner:1;
	uint16_t session_outbuf_owner:1;
	uint16_t dsp_error_flag:1;
    uint16_t asrc_requested:1;

    uint16_t dsp_func;
} playback_dsp_handle_t;

typedef struct
{
	/* must place first */
	const media_srv_control_func_t *ops;
    heavy_process_func heavy_process;

	/** pointer of parent service handle */
	media_srv_handle_t *media_srv_handle;

    /* audio post processor handle */
	void *post_processor;

	/* audio post processor handle */
	struct acts_ringbuf *refbuf;

	/** music player status */
	playback_status_t status;

	/**static info*/
	uint32_t process_cnt;
	uint32_t heavy_process_cnt;
	uint32_t data_empty_cnt;

	/** pointer of runtime info handle */
	void *tws_observer;
	/* see media_tws_mode_e */
	uint8_t tws_mode;

    uint8_t frame_size;//bytes per samples

	uint8_t flag;
	uint8_t format;
    uint8_t stream_type;
	uint8_t sample_bits;
	uint8_t channels;
	
	uint8_t out_stream_owner : 1;
    uint8_t decode_by_dsp : 1;
	uint8_t play_started : 1;
	uint8_t decode_completed : 1;
    uint8_t decode_stop_event_pending : 1;
	uint8_t play_completed : 1;
	uint8_t play_paused : 1;
	uint8_t aec_enable : 1;
	uint8_t is_local_format : 1; /* stream data stored locally or not */
    uint8_t need_aps : 1;

    uint32_t sample_rate_hz; /* Hz */
    uint32_t sample_rate_output_hz; /* Hz */
	uint32_t input_start_threshold;
	//uint32_t latency_us; /* latency target when dsp dacfifo directly */

	io_stream_t input_stream;
	io_stream_t output_stream;
	struct audio_track_t *audio_track;

    union {
        playback_mcu_handle_t mcu;
        playback_dsp_handle_t dsp;
    };
} playback_srv_handle_t;

typedef struct
{
    playback_srv_handle_t handle[PLAYBACK_SRV_MAX_HANDLE];
} playback_srv_context_t;

extern playback_srv_context_t playback_srv_ctx;

static inline playback_srv_context_t *playback_srv_get_ctx(void)
{
    return &playback_srv_ctx;
}


/**function for playback dsp*/
int playback_decoder_get_parameter_dsp(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_set_parameter_dsp(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_stop_dsp(playback_srv_handle_t *handle);
int playback_decoder_close_dsp(playback_srv_handle_t *handle);
int playback_decoder_seek_dsp(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage);
int playback_decoder_init_dsp(playback_srv_handle_t *handle, media_init_param_t *param);
int playback_decoder_loop_dsp(playback_srv_handle_t *handle);
int playback_decoder_get_state_dsp(playback_srv_handle_t *handle, media_state_info_t *info);
int playback_decoder_start_dsp(playback_srv_handle_t *handle);
int playback_decoder_pause_dsp(playback_srv_handle_t *handle);
int playback_decoder_resume_dsp(playback_srv_handle_t *handle);
void playback_decoder_set_aps_level_dsp(playback_srv_handle_t *handle, int16_t level_ppm);
int playback_decoder_dump_data_dsp(playback_srv_handle_t *handle, media_data_dump_info_t *info);

/**function for playback mcu*/
int playback_decoder_get_parameter_mcu(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_set_parameter_mcu(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_stop_mcu(playback_srv_handle_t *handle);
int playback_decoder_close_mcu(playback_srv_handle_t *handle);
int playback_decoder_seek_mcu(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage);
int playback_decoder_init_mcu(playback_srv_handle_t *handle, media_init_param_t *param);
int playback_decoder_loop_mcu(playback_srv_handle_t *handle);
int playback_decoder_heavy_loop_mcu(playback_srv_handle_t *handle);
int playback_decoder_get_state_mcu(playback_srv_handle_t *handle, int state_type);
int playback_decoder_start_mcu(playback_srv_handle_t *handle);
int playback_decoder_pause_mcu(playback_srv_handle_t *handle);
int playback_decoder_resume_mcu(playback_srv_handle_t *handle);

/**function for playback*/
int playback_decoder_get_parameter(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_set_parameter(playback_srv_handle_t *handle, media_param_t *param);
int playback_decoder_stop(playback_srv_handle_t *handle);
int playback_decoder_close(playback_srv_handle_t *handle);
int playback_decoder_seek(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage);
int playback_decoder_init(playback_srv_handle_t *handle, media_srv_init_param_t *srv_param);
int playback_decoder_loop(playback_srv_handle_t *handle);
int playback_decoder_heavy_loop(playback_srv_handle_t *handle);
int playback_decoder_play(playback_srv_handle_t *handle);
int playback_decoder_get_state(playback_srv_handle_t *handle, int state_type);
int playback_decoder_pause(playback_srv_handle_t *handle);
int playback_decoder_resume(playback_srv_handle_t *handle);
void playback_decoder_set_aps_level(void *handle, int16_t level_ppm);
int playback_decoder_dump_data(playback_srv_handle_t *handle, media_data_dump_info_t *info);

int playback_get_status(playback_srv_handle_t *handle, int state_type);
void playback_do_event(playback_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len);
int playback_set_output_mode(playback_srv_handle_t *handle, int mode);


#endif /* PLAYBACK_SERVICE_INNER_H_ */
