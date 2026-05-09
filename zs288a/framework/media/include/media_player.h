/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Media player interface
 */

#ifndef __MEDIA_PLAYER_H__
#define __MEDIA_PLAYER_H__
#include <media_type.h>
#include <stream.h>
#include <media_service.h>
#include <audio_effect.h>
#include "media_mem.h"

/**
 * @defgroup media_player_apis Media Player APIs
 * @ingroup media_system_apis
 * @{
 */

/**media event type*/
typedef enum {
	PLAYBACK_EVENT_OPEN,
	PLAYBACK_EVENT_DATA_INDICATE,
	PLAYBACK_EVENT_PAUSE,
	PLAYBACK_EVENT_RESUME,
	PLAYBACK_EVENT_SEEK,
	PLAYBACK_EVENT_STOP_INTERUPT,
	PLAYBACK_EVENT_STOP_COMPLETE,
	PLAYBACK_EVENT_STOP_ERROR,
	PLAYBACK_EVENT_CLOSE,

	CAPTURE_EVENT_OPEN,
	CAPTURE_EVENT_DATA_INDICATE,
	CAPTURE_EVENT_PAUSE,
	CAPTURE_EVENT_RESUME,
	CAPTURE_EVENT_STOP_INTERUPT,
	CAPTURE_EVENT_STOP_COMPLETE,
	CAPTURE_EVENT_STOP_ERROR,
	CAPTURE_EVENT_CLOSE,
	CAPTURE_EVENT_ASR,
	CAPTURE_EVENT_VAD,
	CAPTURE_EVENT_PP, /* audio processor event */

	PARSER_EVENT_OPEN,
	PARSER_EVENT_SEEK,
	PARSER_EVENT_STOP_COMPLETE,
	PARSER_EVENT_STOP_ERROR,
	PARSER_EVENT_CLOSE,

	/* player lifecycle event */
	PLAYER_EVENT_OPEN,
	PLAYER_EVENT_PLAY,
	PLAYER_EVENT_PAUSE,
	PLAYER_EVENT_RESUNE,
	PLAYER_EVENT_STOP,
	PLAYER_EVENT_CLOSE,
} media_event_type_e;

/** media capture mode */
typedef enum {
	PLAYBACK_MODE_MASK = 0xf,

	CAPTURE_MODE_ENCODE =  0x1 << 4,
	CAPTURE_MODE_ASR    =  0x2 << 4,
	CAPTURE_MODE_MASK   =  0xf << 4,
} media_mode_e;

typedef enum {
	PLAYER_STATE,
	PLAYER_DECODE_ERROR,
	PLAYER_DECODE_SAMPLES,
	PLAYER_DECODE_DATALOST,
	PLAYER_DECODE_RAW,
} media_player_state_e;

/** media player structure */
typedef struct {
	/** type of media player @see media_srv_sub_type_e */
	uint8_t type:5;

	/** tws flag of media player */
	uint8_t is_tws:1;
    uint8_t reserved:2;

	/** dvfs level */
	uint8_t dvfs_level;
    uint8_t dsp_dvfs_level;

	/** audio stream type */
	uint8_t stream_type;

	/** handle of media service*/
	void *media_srv_handle;
} media_player_t;

/** media voice effect mode */
typedef enum {
	VOICE_DOWNLOAD_EFFECT,
	VOICE_UPLOAD_EFFECT,
} voice_effect_mode;


/**
 * @brief open new media player
 *
 * This routine provides to open new media player,
 *  support three type of media player &media_player_type_e
 *
 * @param init_param init param for open media player
 * @details	init_param.format play back format &media_type_e;
 *	init_param.sample_rate play back sample rate
 *	init_param.input_indicator input stream indicator, if set input stream ,indicator may set 0;
 *	init_param.input_stream input stream for playback, if set input indicator, input stream may create by service;
 *	init_param.input_stream_size input stream max size
 *	init_param.input_start_threshold input stream start threshold;
 *	init_param.input_stop_threshold input stream stop threshold;
 *	init_param.event_notify_handle playback event notify handle;
 *	init_param.output_indicator output stream indicator, if set output stream ,indicator may set 0;
 *	init_param.output_stream output stream for playback, if set output indicator, output stream may create by service;
 *	init_param.capture_format capture encode format;
 *	init_param.capture_sample_rate_input capture input sample rate;
 *	init_param.capture_sample_rate_output capture out sample rate;
 *	init_param.capture_input_indicator = AUDIO_STREAM_VOICE;
 *	init_param.capture_input_stream = NULL;
 *	init_param.capture_output_indicator = 0;
 *	init_param.capture_output_stream = upload_stream;
 *	init_param.capture_event_notify_handle capture event notify handle;
 *	init_param.dumpable indicate support dump data;
 *	init_param.support_tws indicate support tws;
 *	init_param.support_csb indicate support csb;
 *	init_param.aec_enable indicate support aec;
 *
 * @return handle of new media player
 */
media_player_t *media_player_open(media_init_param_t *init_param);

/**
 * @brief start play for media player
 *
 * This routine provides to start media player play
 *
 * @param handle handle of media player
 *
 * @return 0 excute successed , others failed
 */
int media_player_play(media_player_t *handle);

/**
 * @brief pause for media player
 *
 * This routine provides to pause media player
 *
 * @param handle handle of media player
 *
 * @return 0 excute successed , others failed
 */
int media_player_pause(media_player_t *handle);

/**
 * @brief resume for media player
 *
 * This routine provides to resume media player
 *
 * @param handle handle of media player
 *
 * @return 0 excute successed , others failed
 */
int media_player_resume(media_player_t *handle);

/**
 * @brief seek for media player
 *
 * This routine provides to seek media player.
 * only supported when local music play or net music play.
 *
 * @param handle handle of media player
 * @param info media seek info @see media_seek_info_t
 *
 * @return 0 excute successed , others failed
 */
int media_player_seek(media_player_t *handle, media_seek_info_t *info);

/**
 * @brief stop for media player
 *
 * This routine provides to stop media player
 *
 * @param handle handle of media player
 *
 * @return 0 excute successed , others failed
 */
int media_player_stop(media_player_t *handle);

/**
 * @brief close for media player
 *
 * This routine provides to close media player
 *
 * @param handle handle of media player
 *
 * @return 0 excute successed , others failed
 */
int media_player_close(media_player_t *handle);

/**
 * @brief Query media player parameter
 *
 * This routine provides to query media player parameter
 *
 * @param handle handle of media player
 * @param pname query parameter name
 * @param param address of parameter to store query result
 * @param psize size of parameter buffer
 *
 * @return 0 excute successed , others failed
 */
int media_player_get_parameter(media_player_t *handle, int pname, void *param, unsigned int psize);

/**
 * @brief Configure media player parameter
 *
 * This routine provides to configure media player parameter
 *
 * @param handle handle of media player
 * @param pname parameter name
 * @param param address of parameter buffer
 * @param psize size of parameter buffer
 *
 * @return 0 excute successed , others failed
 */
int media_player_set_parameter(media_player_t *handle, int pname, void *param, unsigned int psize);

/**
 * @brief Query media service global parameter
 *
 * This routine provides to query media service global parameter
 *
 * @param handle handle of media player, can be NULL
 * @param pname query parameter name
 * @param param address of parameter to store query result
 * @param psize size of parameter buffer
 *
 * @return 0 excute successed , others failed
 */
int media_player_get_global_parameter(media_player_t *handle, int pname, void *param, unsigned int psize);

/**
 * @brief Configure media service global parameter
 *
 * This routine provides to configure media service global parameter
 *
 * @param handle handle of media player, can be NULL
 * @param pname parameter name
 * @param param address of parameter buffer
 * @param psize size of parameter buffer
 *
 * @return 0 excute successed , others failed
 */
int media_player_set_global_parameter(media_player_t *handle, int pname, void *param, unsigned int psize);

/**
 * @brief Get media player media info
 *
 * This routine provides to get media player media info
 *
 * Special case of media_player_get_parameter
 *
 * @param handle handle of media player
 * @param info address to store media info
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_get_mediainfo(media_player_t *handle, media_info_t *info)
{
	return media_player_get_parameter(handle, MEDIA_PARAM_MEDIAINFO, info, sizeof(*info));
}

/**
 * @brief Get media player playing breakpoint
 *
 * This routine provides to get media player breakpoint
 *
 * Special case of media_player_get_parameter
 *
 * @param handle handle of media player
 * @param info  address to store breakpoint info
 *
 * @return 0 excute successed, others failed
 */
static inline int media_player_get_breakpoint(media_player_t *handle, media_breakpoint_info_t *info)
{
	return media_player_get_parameter(handle, MEDIA_PARAM_BREAKPOINT, info, sizeof(*info));
}

/**
 * @brief Set media player energy filter param.
 * 
 * This routine provides to set media player energy filter param.
 *
 * @param handle handle of media player
 * @param info	address of energy filter structure
 *
 * @return 0 excute successed, others failed
 */
#if 0
static inline int media_player_set_energy_filter(media_player_t *handle, energy_filter_t *info)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_ENERGY_FILTER, (void *)info, sizeof(*info));
}
#endif

/**
 * @brief get effect output mode for media player
 *
 * This routine provides to get effect output mode for media player
 *
 * @param handle handle of media player
 * @param mode   output mode, see media_effect_output_mode_e
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_get_effect_output_mode(media_player_t *handle, int *mode)
{
	return media_player_get_parameter(handle, MEDIA_EFFECT_EXT_GET_DAE_OUTPUT_MODE, mode, sizeof(*mode));
}

static inline int media_player_set_output_energy_sample(media_player_t *handle, effect_f_energy_set_t *energy_set)
{
    return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_ENERGY_PARAM, energy_set, sizeof(*energy_set));
}

static inline int media_player_get_output_freqband_energy_sample(media_player_t *handle, void *param, int param_len)
{
#if 1
    dsp_energy_params_t *energy_param = media_mem_get_cache_pool(ENERGY_PARAMS, handle->stream_type);
    if(!energy_param) {
        return 0;
    }
    struct acts_ringbuf *energy_buf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(energy_param->energy_buf);
    if(!energy_buf) {
        return 0;
    }
    return acts_ringbuf_get(energy_buf, param, param_len);
#else
	return media_player_get_parameter(handle, MEDIA_EFFECT_EXT_GET_FREQBAND_ENERGY, param, param_len);
#endif
}

static inline int media_player_get_output_timedomain_energy_sample(media_player_t *handle, void *param, int param_len)
{
	return media_player_get_parameter(handle, MEDIA_EFFECT_EXT_GET_TIMEDOMAIN_ENERGY, param, param_len);
}

static inline int media_player_get_mic_energy(media_player_t *handle, int *energy)
{
	return media_player_get_parameter(handle, MEDIA_MIC_EFFECT_GET_MIC_ENERGY, energy, sizeof(int));
}

static inline int media_player_get_endout_energy(media_player_t *handle, int *energy)
{
	return media_player_get_parameter(handle, MEDIA_MIC_EFFECT_EXT_GET_ENDOUT_ENERGY, energy, sizeof(int));
}

/**
 * @brief Set media player max audio lantency
 *
 * This routine provides to set media player max audio lantency.
 *
 * Special case of media_player_set_parameter
 *
 * @param handle handle of media player
 * @param latency  max audio lantency in usec
 *
 * @return 0 excute successed, others failed
 */
static inline int media_player_set_audio_latency(media_player_t *handle, int latency_us)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_AUDIO_LATENCY, (void *)latency_us, 0);
}

/**
 * @brief Set media player sync play time
 *
 * This routine provides to set media player sync play time.
 *
 * Special case of media_player_set_parameter
 *
 * @param handle handle of media player
 * @param bt_clk  bluetooth clock time in us
 *
 * @return 0 excute successed, others failed
 */
static inline int media_player_set_sync_play_time(media_player_t *handle, uint64_t bt_clk)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_PLAY_TIME, (void *)&bt_clk, sizeof(bt_clk));
}

/**
 * @brief Get media record time
 *
 * This routine provides to get media record time in ms.
 *
 * @param handle handle of media player
 * @param record_time_ms  record time in ms
 *
 * @return 0 excute successed, others failed
 */
static inline int media_player_get_record_time(media_player_t *handle, uint32_t *record_time_ms)
{
	return media_player_get_parameter(handle, MEDIA_PARAM_GET_RECORD_TIME, (void *)record_time_ms, sizeof(*record_time_ms));
}

/**
 * @brief update volume for media player
 *
 * This routine provides to update volume of media player
 *
 * @param stream_type stream type of media player
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_update_volume(int stream_type)
{
	return media_player_set_global_parameter(NULL, MEDIA_PARAM_UPDATE_VOLUME, (void *)stream_type, 0);
}

/**
 * @brief set mic gain for local recorder
 *
 * This routine provides to set mic gain for local recorder
 *
 * @param handle handle of media player
 * @param db01   mic gain in 0.1 db step, 6db max
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_record_set_mic_gain(media_player_t *handle, int32_t db01)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_VOLUME, (void *)db01, 0);
}

/**
 * @brief set tws mode for media player
 *
 * This routine provides to set tws mode for media player
 *
 * @param handle handle of media player
 * @param tws_mode 0: single, 1: master, 2: slave
 * @param anchor_offest_us tws0 time offset from anchor point
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_tws_mode(media_player_t *handle, tws_mode_e tws_mode, int anchor_offest_us)
{
    int mode = tws_mode | (anchor_offest_us << 16);
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_TWS_MODE, (void *)mode, 0);
}

/**
 * @brief set mic retransmit to secondary device in tws mode
 *
 * This routine provides to set mic retransmit to secondary device in tws mode for media karaoke player
 *
 * @param handle handle of media player
 * @param enable bool for mic retransmit or no
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_tws_set_mic_retransmit(media_player_t *handle, bool enable)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_TWS_SET_MIC_RETRANSMIT, (void *)enable, 0);
}

/**
 * @brief set mic mute for media player
 *
 * This routine provides to set mic mute for media player
 *
 * @param handle handle of media player
 * @param mute bool for mute or unmute
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_mic_mute(media_player_t *handle, bool mute)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_MIC_MUTE, (void *)mute, 0);
}

/**
 * @brief set hfp connected flag for media player
 *
 * This routine provides to  set hfp connected flag for media player
 *
 * @param handle handle of media player
 * @param connected bool for connected or unconnected
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_hfp_connected(media_player_t *handle, bool connected)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_HFP_CONNECTED, (void *)connected, 0);
}

/**
 * @brief set effect enable for media player
 *
 * This routine provides to enable or disable audio effects for media player
 *
 * @param handle handle of media player
 * @param enable enable or disable audio effect
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_effect_enable(media_player_t *handle, bool enable)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_DAE_ENABLE, (void *)enable, 0);
}

/**
 * @brief set effect bypass for media player
 *
 * This routine provides to bybpass audio effects for media player, only
 * retain fade in/out and output mode config.
 *
 * @param handle handle of media player
 * @param bypass bypass audio effect or not
 *
 * @return 0 excute successed , others failed
 */
int media_player_set_effect_bypass(bool bypass);

static inline int _media_player_set_effect_bypass(media_player_t *handle, bool bypass)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_DAE_BYPASS, (void *)bypass, 0);
}

/**
 * @brief set voice effect bypass for media player
 *
 * This routine provides to bybpass audio voice effects for media player.
 *
 * @param type handle of media player
 * @param bypass bypass audio effect or not
 *
 * @return 0 excute successed , others failed
 */
int media_player_set_voice_effect_bypass(int type, bool bypass);

static inline int _media_player_set_voice_effect_bypass(media_player_t *handle, uint8_t type, bool bypass)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_EFFECT_BYPASS, (void *)(type << 8 | bypass), 0);
}

/**
 * @brief set effect output mode for media player
 *
 * This routine provides to set effect output mode for media player
 *
 * @param handle handle of media player
 * @param mode   output mode, see media_effect_output_mode_e
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_effect_output_mode(media_player_t *handle, int mode)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_DAE_OUTPUT_MODE, (void *)mode, 0);
}

/**
 * @brief update effect param for media player
 *
 * This routine provides to update effect param for media player
 *
 * @param handle handle of media player
 * @param param Address of effect param
 * @param size Size of effect param
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_update_effect_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_UPDATE_PARAM, param, size);
}

/**
 * @brief update user effect param for media player
 *
 * This routine provides to update user effect param for media player, max 10 eq point
 *
 * @param handle handle of media player
 * @param param Address of effect param
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_update_user_effect_param(media_player_t *handle, user_geq_para_t *param)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_UPDATE_USER_PARAM, param, sizeof(user_geq_para_t *));
}

/**
 * @brief set user dynamic eq band param for media player
 *
 * This routine provides to set user dynamic eq band param for media player
 *
 * @param handle handle of media player
 * @param param.version set 0 now
 * @param param.band1_gain default: 0, suggest 0 ~ 120, user gain for band1, step 0.1db, 6 for 6.0db
 * @param param.band2_gain default: 0, suggest 0 ~ 120, user gain for band1, step 0.1db, 6 for 6.0db
 * @param param.band3_gain default: 0, suggest 0 ~ 120, user gain for band1, step 0.1db, 6 for 6.0db
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_dynamic_eq_param(media_player_t *handle, user_deq_para_t *param)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_DYNAMIC_EQ_PARAM, param, sizeof(user_deq_para_t));
}

/**
 * @brief set phase degree param for media player
 *
 * This routine provides to set phase degree param for media player
 *
 * @param handle handle of media player
 * @param degree 0 ~ 360
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_phase_degree_param(media_player_t *handle, int degree)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_PHASE_DEGREE_PARAM, (void*)degree, 0);
}

/**
 * @brief Set effect subtype for media player
 *
 * This routine provides to set sub effect type for media player
 *
 * @param handle handle of media player
 * @param sub_type media_effect_sub_type_e
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_sub_effect(media_player_t *handle, int sub_type)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_SUBEFFECT, (void *)sub_type, 0);
}

/**
 * @brief update aec param for media player
 *
 * This routine provides to update aec param for media player
 *
 * @param handle handle of media player
 * @param param Address of aec param
 * @param size Size of aec param
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_update_aec_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_UPDATE_AEC_PARAM, param, size);
}

/**
 * @brief fade in for media player
 *
 * This routine provides to fade in for media player
 *
 * @param handle handle of media player
 * @param fade_time_ms fadein time in ms
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_fade_in(media_player_t *handle, int fade_time_ms)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_FADEIN, (void *)fade_time_ms, 0);
}

/**
 * @brief fade out for media player
 *
 * This routine provides to fade out for media player
 *
 * @param handle handle of media player
 * @param fade_time_ms fadeout time in ms
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_fade_out(media_player_t *handle, int fade_time_ms)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_FADEOUT, (void *)fade_time_ms, 0);
}


/**
 * @brief fade in bgmusic for karaoke media player
 *
 * This routine provides to fade in bgmusic for karaoke media player
 *
 * @param handle handle of media player
 * @param fade_time_ms fadein time in ms
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_bgmusic_fade_in(media_player_t *handle, int fade_time_ms)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_BGMUSIC_FADEIN, (void *)fade_time_ms, 0);
}

/**
 * @brief fade out bgmusic for karaoke media player
 *
 * This routine provides to fade out bgmusic for karaoke media player
 *
 * @param handle handle of media player
 * @param fade_time_ms fadeout time in ms
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_bgmusic_fade_out(media_player_t *handle, int fade_time_ms)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_BGMUSIC_FADEOUT, (void *)fade_time_ms, 0);
}

/**
 * @brief set mic plugin state for media player
 *
 * This routine provides to set mic plugin state for media player
 *
 * @param handle handle of media player
 * @param plugin bool for mic plugin or no
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_mic_plugin(media_player_t *handle, bool plugin)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_MIC_PLUGIN, (void *)plugin, 0);
}

/**
 * @brief set guitar plugin state for media player
 *
 * This routine provides to set guitar plugin state for media player
 *
 * @param handle handle of media player
 * @param plugin bool for guitar plugin or no
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_guitar_plugin(media_player_t *handle, bool plugin)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_GUITAR_PLUGIN, (void *)plugin, 0);
}


static inline int media_player_set_mse_user_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_SET_MSE_PARAM, param, size);
}

static inline int media_player_set_mic_sub_effect(media_player_t *handle, int sub_type)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_SET_SUBEFFECT, (void *)sub_type, 0);
}

/**
 * @brief set vocal remove param for media player
 *
 * This routine provides to set vocal remove param for media player
 *
 * @param handle handle of karaoke player
 * @param remove bool for enable vocal remove or no
 * @param left_ratio    0~10, default: 10
 * @param right_ratio   0~10, default: 10
 * @param low_ratio     0~10, default: 0
 * @param high_ratio    0~10, default: 0
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_vocal_remove(media_player_t *handle, bool remove, short left_ratio, short right_ratio, short low_ratio, short high_ratio)
{
    vr_param_t vr_param;

    vr_param.enable = remove;
    vr_param.change_flag = 0;
    vr_param.left_ratio = left_ratio;
    vr_param.right_ratio = right_ratio;
    vr_param.low_ratio = low_ratio;
    vr_param.high_ratio = high_ratio;
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_SET_VOCAL_REMOVE, (void *)&vr_param, sizeof(vr_param));
}

static inline int media_player_set_mixer_params(media_player_t *handle, uint32_t index, mixer_param_t *mixer)
{
    void *params[2] = {(void*)index, mixer};
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_SET_MIXER_PARAMS, params, sizeof(params));
}

static inline int media_player_update_mic_effect_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_PARAM_UPDATE, param, size);
}

static inline int media_player_set_mic_effect_addr(media_player_t *handle, void *addr)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_SET_DEBUG_ADDR, addr, 0);
}

static inline int media_player_update_guitar_effect_param(media_player_t *handle)
{
	return media_player_set_parameter(handle, MEDIA_GUITAR_EFFECT_EXT_PARAM_UPDATE, NULL, 0);
}

static inline int media_player_set_guitar_effect_addr(media_player_t *handle, void *addr)
{
	return media_player_set_parameter(handle, MEDIA_GUITAR_EFFECT_EXT_SET_DEBUG_ADDR, addr, 0);
}

static inline int media_player_set_guitar_freq_cut_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_GUITAR_EFFECT_EXT_FREQ_CUT_PARAM_UPDATE, param, size);
}

static inline int media_player_set_gse_user_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_GUITAR_EFFECT_SET_GSE_PARAM, param, size);
}

static inline int media_player_set_effect_addr(media_player_t *handle, void *addr)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_DEBUG_ADDR, addr, 0);
}

/**
 * @brief Set adc gain to dsp
 *
 * This routine provides to set adc gain to dsp.
 *
 * @param handle     handle of media player
 * @param adc_index  adc index, 0 ~ 3
 * @param gain       adc gain, unit: 0.001db
 *
 * @return 0 excute successed, others failed
 */
static inline int media_player_set_adc_gain(media_player_t *handle, int adc_index, int gain)
{
    int param[2];

    param[0] = adc_index;
    param[1] = gain;
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_ADC_GAIN, (void *)param, sizeof(param));
}

/**
 * @brief Get media player dsp info
 *
 * This routine provides to get media player dsp info
 *
 * @param handle handle of media player
 *
 * @return NULL failed, else dsp_info_t*
 */
static inline dsp_info_t* media_player_get_dsp_info(media_player_t *handle)
{
	return (dsp_info_t*)media_mem_get_cache_pool(DSP_INFO_PARAM, handle->stream_type);
}

static inline int media_player_get_dsp_mic_support_modules(media_player_t *handle)
{
    int dumy_param; //for send sync msg
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_GET_SUPPORT_MODULES, &dumy_param, sizeof(dumy_param));
}

static inline int media_player_set_dsp_mic_update_flow(media_player_t *handle)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_SET_UPDATE_FLOW, 0, 0);
}

static inline int media_player_set_dsp_mic_save_dae_tmp_flow(media_player_t *handle)
{
	return media_player_set_parameter(handle, MEDIA_MIC_EFFECT_EXT_SET_SAVE_DAE_TMP_FLOW, 0, 0);
}

static inline int media_player_get_dsp_dae_support_modules(media_player_t *handle)
{
    int dumy_param; //for send sync msg
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_GET_SUPPORT_MODULES, &dumy_param, sizeof(dumy_param));
}

static inline int media_player_set_dsp_dae_update_flow(media_player_t *handle)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_UPDATE_FLOW, 0, 0);
}

static inline int media_player_set_dsp_dae_adt_usr_param(media_player_t *handle, void *param, unsigned int size)
{
	return media_player_set_parameter(handle, MEDIA_EFFECT_EXT_SET_ADT_USR_PARAM, param, size);
} 

/**
 * @brief dump data for media player
 *
 * This routine provides to dump data for media player
 *
 * @param handle handle of media player
 * @param num number of tags to dump
 * @param tags data tag array for dumpable data
 * @param bufs ring buf array to store dump data, set NULL to stop dumping
 *
 * @return 0 excute successed , others failed
 */
int media_player_dump_data(media_player_t *handle, int num, const uint8_t tags[], struct acts_ringbuf *bufs[]);
int media_player_playback_dump_data(media_player_t *handle, int num, const uint8_t tags[], struct acts_ringbuf *bufs[]);
int media_player_capture_dump_data(media_player_t *handle, int num, const uint8_t tags[], struct acts_ringbuf *bufs[]);

/**
 * @brief enable or disable tone change for media player
 *
 * This routine provides to enable or disable tone change for media player,
 * it should be called after music player open, and before player start.
 *
 * @param handle handle of media player
 * @param enable 1 for enable, 0 for disable
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_tone_change_enable(media_player_t *handle, int enable)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_TONE_CHANGE_ENABLE, (void *)enable, 0);
}

/**
 * @brief set tone change level for media player
 *
 * This routine provides to set tone change level for media player
 *
 * @param handle handle of media player
 * @param level  -5 ~ 5, default 0
 *
 * @return 0 excute successed , others failed
 */
static inline int media_player_set_tone_change_level(media_player_t *handle, int level)
{
	return media_player_set_parameter(handle, MEDIA_PARAM_SET_TONE_CHANGE_LEVEL, (void *)level, 0);
}

/**
 * @brief get current dumpable media player
 *
 * This routine provides to get current dumpable media player
 *
 * @return handle of media player @see media_player_t
 */
media_player_t *media_player_get_current_dumpable_player(void);
media_player_t *media_player_get_current_dumpable_playback_player(void);
media_player_t *media_player_get_current_dumpable_capture_player(void);

media_player_t *media_player_get_current_karaoke_player(void);

typedef int (*aadt_dae_callback)(uint8_t stream_type);
void media_player_set_aadt_callback(aadt_dae_callback pfn);

/**
 * @brief get current main media player
 *
 * This routine provides to get current main media player
 *
 * @return handle of media player @see media_player_t
 */
media_player_t *media_player_get_current_main_player(void);

/**
 * @brief Set media player lifecycle notifier
 *
 * This routine provides set lifecycle notifier, like player open/close.
 *
 *@param notify lifecycle event notify.
 *
 * @return 0 excute successed, others failed
 */
int media_player_set_lifecycle_notifier(media_srv_event_notify_t notify);



//tobe remove
static inline int media_player_set_mic_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 1, mixer);
}

static inline int media_player_set_guitar_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 2, mixer);
}

static inline int media_player_set_record_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 3, mixer);
}

static inline int media_player_set_uac_download_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 4, mixer);
}

static inline int media_player_set_uac_upload_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 5, mixer);
}

static inline int media_player_set_record_uac_mix(media_player_t *handle, mixer_param_t *mixer)
{
	return media_player_set_mixer_params(handle, 6, mixer);
}

/**
 * INTERNAL_HIDDEN @endcond
 */
/**
 * @} end defgroup media_player_apis
 */
#endif  /* __MEDIA_PLAYER_H__ */
