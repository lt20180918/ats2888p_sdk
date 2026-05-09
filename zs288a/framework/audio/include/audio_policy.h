/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio policy.
*/

#ifndef __AUDIO_POLICY_H__
#define __AUDIO_POLICY_H__

#include <audio_hal.h>
#include <media_effect_param.h>

typedef enum 
{
	AUDIO_DMA_MODE = 1,
	AUDIO_DSP_MODE = 2,
	AUDIO_ASRC_MODE = 4,
	AUDIO_DMA_RELOAD_MODE = 8,
} audio_channel_mode_e;

// record parameter
typedef struct
{
    uint8_t stream_type;
    uint8_t channels;
    uint16_t audio_device;
} record_config_t;

typedef struct {
	short channel_gain;
	short digital_gain;
} mic_param_t;

typedef struct {
	short mixer_position;
	short m_percent;
	short s_percent;
} rett_mixer_param_t;

typedef struct {
	mic_param_t mic_gain;
	mic_param_t guitar_gain;
	rett_mixer_param_t guitar_mixer;//mixer2
	rett_mixer_param_t mic_mixer;//mixer1
	rett_mixer_param_t record_mixer;//mixer3
	rett_mixer_param_t uac_download_mixer;//mixer4
	rett_mixer_param_t uac_upload_mixer;//mixer5
	rett_mixer_param_t record_uac_mixer;//mixer6
	rett_mixer_param_t mixer7;
    rett_mixer_param_t mixer8;
    rett_mixer_param_t mixer9;
    rett_mixer_param_t mixer10;
    rett_mixer_param_t mixer11;
    rett_mixer_param_t mixer12;
} karaoke_param_t;

typedef enum {
    MULTI_CH_MODE_2_0 = 0,
    MULTI_CH_MODE_2_1 = 1,
    MULTI_CH_MODE_1_0 = 2,
    MULTI_CH_MODE_1_1 = 3,
}multi_ch_mode_e;

/**
 * @defgroup audio_policy_apis Auido policy APIs
 * @{
 */

struct audio_policy_t {
	uint16_t audio_out_channel;
    uint16_t audio_monitor_channel;
    uint16_t audio_lineout_channel;
    uint16_t i2stx1_use_dac_fifo:1;
	uint16_t tts_fixed_volume:1;
    uint16_t tip_fixed_volume:1;
	uint16_t volume_saveto_nvram:1;
    uint16_t record_configs_num:4;

    uint16_t adc_aux_left_chn:2;
    uint16_t adc_aux_right_chn:2;
    uint16_t adc_mic_chn:2;
    uint16_t adc_guitar_chn:2;

    uint8_t tts_max_volume;
    uint8_t tts_min_volume;
    uint8_t music_max_volume;
    uint8_t voice_max_volume;

	int16_t audio_in_linein_gain;
	int16_t audio_in_fm_gain;
	int16_t audio_in_mic_gain;
    record_config_t *record_configs;
    mic_param_t *mic_param;
    mic_param_t *guitar_param;

	const short *music_da_table; /* 0.1 dB */
	const int   *music_pa_table; /* 0.001 dB */
	const short *voice_da_table; /* 0.1 dB */
	const int   *voice_pa_table; /* 0.001 dB */
	const short *usound_da_table; /* 0.1 dB */
	const int   *usound_pa_table; /* 0.001 dB */
	const short *tts_da_table; /* 0.1 dB */
	const int   *tts_pa_table; /* 0.001 dB */
	const short *karaoke_da_table; /* 0.1 dB */
	const short *postprocess_da_table; /* 0.1dB */
	const short *music_da_dot2ch_table[2]; /* 0.1dB */
    const short *freq_cut_da_table; /* 0.1 dB */
};

/**
 * @cond INTERNAL_HIDDEN
 */
int audio_policy_get_out_channel_type(uint8_t stream_type);

int audio_policy_get_out_channel_id(uint8_t stream_type);

int audio_policy_get_out_fifo_in_sel(uint8_t stream_type);

int audio_policy_get_out_channel_mode(uint8_t stream_type);

/* return 0 for decoder decided */
int audio_policy_get_out_pcm_channel_num(uint8_t stream_type);

int audio_policy_get_out_input_start_threshold(uint8_t stream_type,
			uint8_t sample_rate, uint8_t channels, uint8_t tws_mode, uint8_t format);

int audio_policy_get_out_audio_mode(uint8_t stream_type);

int audio_policy_is_out_channel_aec_reference(uint8_t stream_type);

int audio_policy_is_out_channel_aec_reference(uint8_t stream_type);

int audio_policy_get_record_audio_mode(uint8_t stream_type);

int audio_policy_get_record_channel_id(uint8_t stream_type);

void audio_policy_get_record_channel_configs(uint16_t *aux_left_chn, uint16_t *aux_right_chn, uint16_t *mic_chn, uint16_t *guitar_chn);

int audio_policy_get_record_adc_gain(uint8_t stream_type);

int audio_policy_get_record_input_gain(uint8_t stream_type);

int audio_policy_get_adc_gain_param(int channel, mic_param_t *mic_param);

int audio_policy_get_record_channel_mode(uint8_t stream_type);

int audio_policy_get_record_channel_type(uint8_t stream_type);

int audio_policy_get_max_volume(uint8_t stream_type);
int audio_policy_get_min_volume(uint8_t stream_type);

/* return volume in 0.001 dB */
int audio_policy_get_pa_volume(uint8_t stream_type, int volume_level);

/* return volume in 0.1 dB */
int audio_policy_get_da_volume(uint8_t stream_type, int volume_level);

int audio_policy_get_after_dae_da_volume(uint8_t stream_type, int volume_level);

int16_t audio_policy_get_da_volume_dot2ch(uint8_t stream_type, uint8_t volume_level, uint8_t ch);

int audio_policy_get_record_channel_support_aec(uint8_t stream_type);

/* return mic gain in 0.1 dB */
int audio_policy_get_local_record_mic_gain(void);

int audio_policy_get_channel_resample(uint8_t stream_type);
int audio_policy_get_out_channel_support_resample_aps(u8_t stream_type);
int audio_policy_get_out_channel_support_resample_phase(u8_t stream_type);

int audio_policy_get_output_support_multi_track(uint8_t stream_type);
int audio_policy_get_output_support_lr_mix(uint8_t stream_type);

int audio_policy_check_tts_fixed_volume();
int audio_policy_check_tip_fixed_volume(void);

int audio_policy_check_save_volume_to_nvram(void);

int audio_policy_get_increase_threshold(uint8_t stream_type, int format, uint8_t tws_mode);

int audio_policy_get_reduce_threshold(uint8_t stream_type, int format, uint8_t tws_mode);

/* @volume_db in 0.1 dB */
int audio_policy_get_volume_level_by_db_pa(uint8_t stream_type, int volume_db);
/* @volume_db in 0.1 dB */
int audio_policy_get_volume_level_by_db(uint8_t stream_type, int volume_db);

int audio_policy_get_aec_reference_type(void);

int audio_policy_get_out_channel_aec_reference_stream_type(uint8_t stream_type);

int audio_policy_check_snoop_tws_support(void);

int audio_policy_get_urgent_fadeout_time(uint8_t stream_type);

/**
 * INTERNAL_HIDDEN @endcond
 */

/**
 * @brief Register user audio policy to audio system
 *
 * This routine Register user audio policy to audio system, must be called when system
 * init. if not set user audio policy ,system may used default policy for audio system.
 *
 * @param user_policy user sudio policy
 *
 * @return 0 excute successed , others failed
 */

int audio_policy_register(const struct audio_policy_t *user_policy);

void audio_policy_set_multi_channel(short multi_ch);
short audio_policy_get_multi_channle();


/**
 * @} end defgroup audio_policy_apis
 */

#endif
