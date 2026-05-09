/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio HAL
 */


#ifndef __AUDIO_HAL_H__
#define __AUDIO_HAL_H__
#include <assert.h>
#include <string.h>
#include <drivers/audio/audio_out.h>
#include <drivers/audio/audio_in.h>
//#include <dma.h>

typedef int16_t  s16_t;
typedef uint8_t  u8_t;
typedef uint16_t u16_t;
typedef uint32_t u32_t;

typedef enum {
	AUDIO_MODE_DEFAULT = 0,
	AUDIO_MODE_MONO,                    //mono->left mono->right
	AUDIO_MODE_STEREO,                  //left->left right->right
}audio_mode_e;

/**
**  audio out hal context struct
**/
typedef struct {
	struct  device *aout_dev;
} hal_audio_out_context_t;

/**
**  audio in hal context struct
**/
typedef struct {
	struct  device *ain_dev;
} hal_audio_in_context_t;

/**
 *  audio out init param
 **/
typedef struct {
	uint8_t aa_mode:1;
	uint8_t need_dma:1;
	uint8_t dma_reload:1;
	uint8_t out_to_pa:1;
	uint8_t out_to_i2s:1;
	uint8_t out_to_spdif:1;
	uint8_t sample_cnt_enable:1;
    uint8_t lrm_align_en:1;
    uint8_t trigger_en:1;

	uint8_t sample_rate;
	uint16_t channel_type;
	uint8_t channel_id;
	uint8_t channel_mode;
	uint8_t data_width;
	uint16_t reload_len;
	uint8_t *reload_addr;
	int left_volume;
	int right_volume;
	uint8_t fifo_in_sel;
	uint8_t us_filter_mode;
	int (*callback)(void *cb_data, uint32_t reason);
	void *callback_data;
}audio_out_init_param_t;


/**
**  audio in init param
**/
typedef struct {
	uint8_t aa_mode:1;
	uint8_t need_dma:1;
	uint8_t need_asrc:1;
	uint8_t need_dsp:1;
	uint8_t reserved_1:1;
	uint8_t dma_reload:1;
	uint8_t data_mode;

	uint8_t sample_rate;
	uint16_t channel_type;
	uint16_t audio_device;
	uint8_t data_width;
	s16_t adc_gain;
	s16_t input_gain;
	s16_t adc_x_gain[ADC_CH_NUM_MAX];
	uint8_t boost_gain:1;
	uint8_t adc_x_gain_single_config_flag:1;

	uint8_t output_to; /* 0-cpu, 1-dsp */
	uint8_t us_filter_mode;
	uint8_t hpf_enable; /* adc highpass filter */

	uint16_t reload_len;
	uint8_t *reload_addr;

	int (*callback)(void *cb_data, uint32_t reason);
	void *callback_data;
}audio_in_init_param_t;

/**
**  audio pa init param
**/
typedef struct {
	uint16_t channel_type; /* AUDIO_CHANNEL_DAC and so on*/
	uint8_t channel_mode;  /* audio_ch_mode_e */
	uint8_t data_width;    /* 16 or 32 */
	uint8_t sample_rate;   /* KHz*/
} audio_pa_init_param_t;

int hal_audio_out_init(void);
void* hal_aout_channel_open(audio_out_init_param_t *init_param);
int hal_aout_channel_start(void* aout_channel_handle);
int hal_aout_channel_write_data(void* aout_channel_handle, uint8_t *data, uint32_t data_size);
int hal_aout_channel_stop(void* aout_channel_handle);
int hal_aout_channel_close(void* aout_channel_handle);
int hal_aout_channel_set_aps(void *aout_channel_handle, unsigned int aps_level, unsigned int aps_mode);
uint32_t hal_aout_channel_get_sample_cnt(void *aout_channel_handle);
int hal_aout_channel_reset_sample_cnt(void *aout_channel_handle);
int hal_aout_channel_enable_sample_cnt(void *aout_channel_handle, bool enable);
int hal_aout_channel_check_fifo_underflow(void *aout_channel_handle);
int hal_aout_channel_mute_ctl(void *aout_channel_handle, uint8_t mode);
int hal_aout_channel_set_pa_vol_level(void *aout_channel_handle, int vol_level);
int hal_aout_channel_set_pa_fifo1_vol_level(void* aout_channel_handle, int vol_level);
int hal_aout_set_pcm_threshold(void *aout_channel_handle, int he_thres, int hf_thres);
int hal_aout_set_pcm1_threshold(void *aout_channel_handle, int he_thres, int hf_thres);
int hal_aout_set_fifo_src(void *aout_channel_handle, uint8_t channel_id, bool from_dsp, void *dsp_audio_set_param);
int hal_aout_open_pa(void);
int hal_aout_close_pa(void);
int hal_aout_pa_class_select(uint8_t pa_mode);
int hal_aout_lr_channel_enable(void *aout_channel_handle, bool l_enable, bool r_enable);
int hal_aout_channel_get_buffer_size(void *aout_channel_handle);
int hal_aout_channel_get_buffer_space(void *aout_channel_handle);
int hal_aout_channel_get_buffer1_space(void *aout_channel_handle);
uint32_t hal_aout_channel_get_sdm_cnt(void *aout_channel_handle);
uint32_t hal_aout_channel_get_saved_sdm_cnt(void *aout_channel_handle);
uint32_t hal_aout_channel_get_saved_sdm1_cnt(void *aout_channel_handle);
int hal_aout_channel_enable_sdm_cnt(void *aout_channel_handle, bool enable);
int hal_aout_channel_reset_sdm_cnt(void *aout_channel_handle);
int hal_aout_trigger_src_control(void *aout_channel_handle, dac_ext_trigger_ctl_t *trigger_ctl);
int hal_aout_channel_set_dac_trigger_src(void *aout_channel_handle, audio_trigger_src src);
int hal_aout_i2s_trigger_src_control(void *aout_channel_handle, i2s_ext_trigger_ctl_t *trigger_ctl);
int hal_aout_channel_set_i2s_trigger_src(void *aout_channel_handle, audio_trigger_src src);
int hal_aout_spdif_trigger_src_control(void *aout_channel_handle, spdif_ext_trigger_ctl_t *trigger_ctl);
int hal_aout_channel_set_spdif_trigger_src(void *aout_channel_handle, audio_trigger_src src);
int hal_aout_channel_set_dac_enable(void *aout_channel_handle);
int hal_aout_channel_set_filter_mode(void *aout_channel_handle, uint8_t filter_mode);
uint32_t hal_aout_channel_get_apll_type(void *aout_channel_handle);

int hal_audio_in_init(void);
void* hal_ain_channel_open(audio_in_init_param_t *init_param);
int hal_ain_channel_start(void* ain_channel_handle);
int hal_ain_channel_read_data(void* ain_channel_handle, uint8_t *data, uint32_t data_size);
int hal_ain_channel_stop(void* ain_channel_handle);
int hal_ain_channel_close(void* ain_channel_handle);
int hal_ain_channel_set_volume(void* ain_channel_handle, adc_gain *adc_volume);
int hal_ain_channel_set_channel_gain(void* ain_channel_handle, adc_gain_user *channel_gain);
int hal_ain_channel_set_aps(void *ain_channel_handle, unsigned int aps_level, unsigned int aps_mode);
typedef int (*srd_callback)(void *cb_data, uint32_t cmd, void *param);
int hal_ain_set_contrl_callback(uint16_t channel_type, srd_callback callback);
int hal_ain_set_aec_record_back(void* ain_channel_handle, uint8_t enable);
int hal_ain_set_filter_mode(void* ain_channel_handle, uint8_t filter_mode);
uint32_t hal_ain_channel_get_apll_type(void *ain_channel_handle);

#ifdef CONFIG_AUDIO_PA
void * hal_audio_pa_open(audio_pa_init_param_t *init_param);
void hal_audio_pa_close(void *handle);
void hal_audio_pa_start(void *handle);
void hal_audio_pa_stop(void *handle);
#else
static inline void * hal_audio_pa_open(audio_pa_init_param_t *init_param) { return NULL; }
static inline void hal_audio_pa_close(void *handle) {}
static inline void hal_audio_pa_start(void *handle) {}
static inline void hal_audio_pa_stop(void *handle) {}
#endif /* CONFIG_AUDIO_PA */

#endif /* __AUDIO_HAL_H__ */
