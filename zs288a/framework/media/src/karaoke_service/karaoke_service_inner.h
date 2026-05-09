/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief karaoke service inner.
*/
#ifndef KARAOKE_SERVICE_INNER_H_
#define KARAOKE_SERVICE_INNER_H_

#include <string.h>
#include "media_service_inner.h"
#include "karaoke_service.h"

typedef enum
{
    KARAOKE_PRE_STOP, /*0*/
    KARAOKE_STOPPED, /*1*/
    KARAOKE_FILESET, /*2*/
    KARAOKE_FADEIN, /*3*/
    KARAOKE_PRE_PLAY, /*4*/
    KARAOKE_PLAYING, /*5*/
    KARAOKE_PRE_PAUSE, /*6*/
    KARAOKE_PAUSED, /*7*/
    KARAOKE_PLAYEND, /*8*/
    KARAOKE_FADEOUT, /*9*/
    KARAOKE_ERROR, /*10*/
} karaoke_status_e;

typedef struct
{
	/** karaoke_status_e */
	uint8_t status;
    /** error count */
    uint16_t err_cnt;
} karaoke_status_t;

typedef struct
{
	/* must place first */
	const media_srv_control_func_t *ops;
    heavy_process_func heavy_process;

	/** pointer of parent service handle */
	media_srv_handle_t *media_srv_handle;

    /* audio post processor handle */
	void *post_processor;

	/** pointer of dsp session handle */
	void *dsp_session_handle;

	/** karaoke player status */
	karaoke_status_t status;
    app_karaoke_t *karaoke;
    uint32_t last_work_cycle;
    uint16_t dsp_work_cnt;

    uint8_t flag;
	uint8_t sample_rate; /* kHz */
    uint8_t stream_type;
    uint8_t dsp_error_flag:1;
    uint8_t tws_mode:2;
    uint8_t hw_trigger_pending:2;
    uint8_t karaoke_fadeout:1;
    uint8_t bgmusic_fadeout:1;
    uint8_t mic_in:1;
    uint8_t guitar_in:1;
    uint8_t dvfs_set:1;
    uint8_t dvfs_set_pending:1;
    uint8_t freq_cut_vol_enable:1;
    uint32_t dvfs_set_cycle;

    /**pointer of dsp session dump*/
	struct dsp_session_buf *debug_mic_data;
	struct dsp_session_buf *debug_mic_effect_data;
	struct dsp_session_buf *debug_guitar_data;
    struct dsp_session_buf *debug_guitar_effect_data;
    struct dsp_session_buf *debug_dacbuf;

	struct audio_track_t *audio_track;
    struct audio_track_t *audio_track_monitor;
    struct audio_record_t *audio_record;
} karaoke_srv_handle_t;


/**function for karaoke*/
int karaoke_processor_get_parameter(karaoke_srv_handle_t *handle, media_param_t *param);
int karaoke_processor_set_parameter(karaoke_srv_handle_t *handle, media_param_t *param);
int karaoke_processor_stop(karaoke_srv_handle_t *handle);
int karaoke_processor_close(karaoke_srv_handle_t *handle);
int karaoke_processor_init(karaoke_srv_handle_t *handle, media_init_param_t *srv_param);
int karaoke_processor_loop(karaoke_srv_handle_t *handle);
int karaoke_processor_play(karaoke_srv_handle_t *handle);
int karaoke_processor_pause(karaoke_srv_handle_t *handle);
int karaoke_processor_resume(karaoke_srv_handle_t *handle);
void karaoke_do_event(karaoke_srv_handle_t *handle, uint32_t event, void *param, uint32_t param_len);
int karaoke_processor_dump_data_dsp(karaoke_srv_handle_t *handle, media_data_dump_info_t *info);

#endif /* KARAOKE_SERVICE_INNER_H_ */
