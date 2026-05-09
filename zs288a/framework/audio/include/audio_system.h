/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file audio system api
 * @brief
*/

#ifndef __AUDIO_SYSTEM_H__
#define __AUDIO_SYSTEM_H__
#include <stream.h>

/**
 * @defgroup audio_system_apis Auido System APIs
 * @ingroup media_system_apis
 * @{
 */
typedef enum {
	AUDIO_STREAM_DEFAULT = 1,
	AUDIO_STREAM_MUSIC,
	AUDIO_STREAM_VOICE,
	AUDIO_STREAM_LOCAL_MUSIC,
	AUDIO_STREAM_LINEIN,
	AUDIO_STREAM_FM,
	AUDIO_STREAM_USOUND,
	AUDIO_STREAM_USOUND_LIVE_DOWN,
	AUDIO_STREAM_USOUND_LIVE_UP,
	AUDIO_STREAM_TWS,
	AUDIO_STREAM_TWS_MIC,
	AUDIO_STREAM_AURACAST,
	AUDIO_STREAM_AURACAST_MIC,
	AUDIO_STREAM_TTS,
	AUDIO_STREAM_TIP,
	AUDIO_STREAM_LOCAL_RECORD,
	AUDIO_STREAM_MIC_IN,
	AUDIO_STREAM_GUITAR,
	AUDIO_STREAM_KARAOKE,
	AUDIO_STREAM_MONITOR,
	AUDIO_STREAM_LINEOUT,
	AUDIO_STREAM_SUBWOOFER,
	AUDIO_STREAM_SYSTEM,
	AUDIO_STREAM_I2S_RX0,
	AUDIO_STREAM_I2S_RX1,
	AUDIO_STREAM_SPDIF_RX,
	AUDIO_STREAM_MIC_LOW_FREQ,
	AUDIO_STREAM_MIC_HIGH_FREQ,
	AUDIO_STREAM_GUITAR_LOW_FREQ,
	AUDIO_STREAM_GUITAR_HIGH_FREQ,
	AUDIO_STREAM_MUSIC_LOW_FREQ,
	AUDIO_STREAM_MUSIC_HIGH_FREQ,

	AUDIO_STREAM_LE_AUDIO,
	AUDIO_STREAM_LE_AUDIO_MUSIC,
	AUDIO_STREAM_LE_AUDIO_GAME,
}audio_stream_type_e;

typedef enum {
	AUDIO_MODE_DEFAULT = 0,
	AUDIO_MODE_MONO,                    //mono->left mono->right
	AUDIO_MODE_STEREO,                  //left->left right->right
}audio_mode_e;

typedef enum {
	AUDIO_STREAM_TRACK = 1,
	AUDIO_STREAM_RECORD,
}audio_stream_mode_e;

typedef enum {
	AUDIO_FORMAT_PCM_8_BIT = 0,
	AUDIO_FORMAT_PCM_16_BIT,
	AUDIO_FORMAT_PCM_24_BIT,
	AUDIO_FORMAT_PCM_32_BIT,
}audio_format_e;

/**
**	aps changer mode
**/
typedef enum {
	/* audjust by audio pll*/
	APS_LEVEL_AUDIOPLL = 0,
	/* audjust by audio pll fractional-N*/
	APS_LEVEL_AUDIOPLL_F,
	/* audjust by asrc*/
	APS_LEVEL_ASRC,
	APS_MODE_MAX,
} aps_level_mode_e;

/**
 * @cond INTERNAL_HIDDEN
 */

#define MIN_WRITE_SAMPLES    1 * 1024

#define MAX_AUDIO_TRACK_NUM  2
#define MAX_AUDIO_RECORD_NUM 2

#define MAX_VOLUME_VALUE 2
#define MIN_VOLUME_VALUE 1
#define DEFAULT_VOLUME   5

struct audio_track_t {
	uint8_t stream_type;
	uint8_t audio_format;
	uint8_t channels;
	uint16_t channel_type;
	uint8_t channel_id;
	uint8_t channel_mode;
	uint8_t sample_rate;
	uint8_t frame_size;
	uint8_t flushed;
	uint8_t muted:1;
	uint8_t stared:1;
	uint8_t waitto_start:1;
	/**debug flag*/
	uint8_t lrm_align_en:1;
	uint8_t fill_zero:1;
	uint8_t fade_mode:2;
	uint8_t dsp_fifo_src:1;
	uint16_t volume;
	uint32_t output_sample_rate_hz;

	uint16_t pcm_frame_size;
	uint8_t *pcm_frame_buff;

	io_stream_t audio_stream;
	io_stream_t mix_stream;
	uint8_t mix_sample_rate;
	uint8_t mix_channels;

	/** audio hal handle*/
	void *audio_handle;

	void (*event_cb)(uint8_t, void *);
	void *user_data;

	/* For tws sync fill samples */
	int compensate_samples;
	int fill_cnt;

	/* resample */
	void *res_handle;
	int res_in_samples;
	int res_out_samples;
	int res_remain_samples;
	int16_t *res_in_buf[2];
	int16_t *res_out_buf[2];

#ifdef CONFIG_MUSIC_DAE_FADE
	/* fade in/out */
	void *fade_handle;
#endif

	/* mix */
	void *mix_handle;

    uint64_t total_samples_filled;
    int32_t sample_fix;
    uint8_t audiopll_mode; /* 0-integer-N,1-fractional-N */
	uint8_t fifo_in_sel; /* see audio_fifouse_sel_e */

	io_stream_t tts_48k_data_stream;
	io_stream_t tip_48k_data_stream;
	uint8_t tts_in_flag;
	uint8_t tip_in_flag;
	uint8_t tts_finish_flag;
	uint8_t tip_finish_flag;

	int32_t he_thres;
	int8_t kick_fifo_flag; 
};

#define AUDIO_ADC_NUM   (4)

typedef struct {
	int16_t ch_gain[AUDIO_ADC_NUM];
} audio_input_gain;

struct audio_record_t {
	uint8_t stream_type;
	uint8_t audio_format;
	uint8_t audio_mode;
	uint16_t channel_type;
	uint16_t channel_id; /*as sub attribute of channel_type*/
	uint8_t channel_mode;
	uint8_t sample_rate;
	uint8_t output_sample_rate;
	uint8_t frame_size;
	uint8_t muted:1;
	uint8_t paused:1;
	uint8_t first_frame:1;
	uint8_t pcm_buff_alloced:1;
	uint8_t fill_zero:1;
    uint8_t reload_buff_alloced:1;
    uint8_t drop_cnt:2;
    uint8_t printk_cnt;
	uint8_t output_to; /* 0-cpu, 1-dsp */

	int16_t adc_gain;
	int16_t input_gain[4];
	uint16_t volume;
	uint16_t pcm_buff_size;
	uint8_t *pcm_buff;

    /* block to save adc pcm data if playback no start yet, 0: no block, 1: block */
    uint16_t *play_flag;

	/** audio hal handle*/
	void *audio_handle;
	io_stream_t audio_stream;
	io_stream_t audio_stream_karaoke; /*FIXME? for karaoke*/
};

typedef struct  {
	uint8_t tts_volume;
    uint8_t tip_volume;
	uint8_t music_volume;
	uint8_t voice_volume;
	uint8_t mic_in_volume;
    uint8_t guitar_volume;
    uint8_t usound_live_down_volume;
    uint8_t usound_live_up_volume;
	uint8_t system_volume;
    uint8_t monitor_volume;
    uint8_t lineout_volume;
	uint8_t mic_lf_volume;
	uint8_t mic_hf_volume;
	uint8_t guitar_lf_volume;
	uint8_t guitar_hf_volume;
	uint8_t music_lf_volume;
	uint8_t music_hf_volume;
} audio_volume_t;

struct audio_system_t {
	os_mutex audio_system_mutex;
	struct audio_track_t *audio_track_pool[MAX_AUDIO_TRACK_NUM];
	struct audio_record_t *audio_record_pool[MAX_AUDIO_RECORD_NUM];
	bool microphone_muted;
	uint8_t audio_track_num;
	uint8_t audio_record_num;
	uint8_t output_sample_rate;
	uint8_t capture_output_sample_rate;

	uint8_t mixvol_perc;
	uint8_t bgm_ratio;
	uint8_t max_volume;
	uint8_t min_volume;

	int8_t share_track_num;

    audio_volume_t audio_volume;
};

/** cace info ,used for cache stream */
typedef struct
{
	uint8_t audio_type;
	uint8_t audio_mode;
	uint8_t channel_mode;
	uint8_t stream_start:1;
	uint8_t dma_start:1;
	uint8_t dma_reload:1;
	uint8_t pcm_buff_owner:1;
	uint8_t data_finished:4;
	uint16_t dma_send_len;
	uint16_t pcm_frame_size;
	struct acts_ringbuf *pcm_buff;
	/**pcm cache*/
	io_stream_t pcm_stream;
} audio_info_t;

typedef enum
{
    APS_OPR_SET          = (1 << 0),
    APS_OPR_ADJUST       = (1 << 1),
    APS_OPR_FAST_SET     = (1 << 2),
}aps_ops_type_e;

typedef enum
{
    APS_STATUS_DEC,
    APS_STATUS_INC,
    APS_STATUS_DEFAULT,
}aps_status_e;

typedef void (* audio_aps_set_level)(void *handle, int16_t level_ppm);


typedef struct {
	uint8_t current_level;
	uint8_t dest_level;
	uint8_t aps_status;
	uint8_t aps_mode;

	uint8_t aps_min_level;
	uint8_t aps_max_level;
	uint8_t aps_default_level;
	uint8_t role;
	uint16_t duration;
	uint8_t need_aps:1;
	uint8_t audiopll_mode:1; /* 0-integer-N,1-fractional-N */
    int pcm_time_max;

	/**in usec*/
	uint32_t aps_reduce_water_mark;
	uint32_t aps_increase_water_mark;

#ifdef CONFIG_SNOOP_LINK_TWS
    uint16_t first_pkt_num;
#endif
    
	struct audio_track_t *audio_track;
	void *tws_observer;
    audio_aps_set_level aps_set;
    void *aps_handle;
}aps_monitor_info_t;
/**
 * INTERNAL_HIDDEN @endcond
 */

/**
 * @brief set audio system output sample rate
 *
 * @details This routine provides to set audio system output sample rate,
 *  if set audio system output sample rate, all out put stream may resample to
 *  the target sample rate
 *
 * @param value sample rate
 *
 * @return 0 excute successed , others failed
 */
int audio_system_set_output_sample_rate(int value);
/**
 * @brief get audio system output sample rate
 *
 * @details This routine provides to get audio system output sample rate,
 *
 * @return value of sample rate
 */
int audio_system_get_output_sample_rate(void);

int audio_system_set_stream_volume(int stream_type, int value);
int audio_system_set_stream_volume_db(int stream_type, int volume_db);

int audio_system_get_stream_volume(int stream_type);

int audio_system_get_current_volume(int stream_type);

int audio_system_set_stream_mute(int stream_type, int value);

int audio_system_get_stream_mute(int stream_type);

int audio_system_mute_microphone(int value);

int audio_system_get_microphone_muted(void);

int audio_system_get_current_pa_volume(int stream_type);
int audio_system_get_current_da_volume(int stream_type);

int audio_system_save_mixvol_config(u8_t mixvol);
int audio_system_set_mixvol(int incre, int is_set);
u8_t audio_system_get_mixvol(void);
int audio_system_set_bgmratio(u8_t ratio);
u8_t audio_system_get_bgmratio(void);
int audio_system_set_input_channel_gain(int stream_type, int channel, int a_gain, int d_gain);

int aduio_system_init(void);
/**
 * @cond INTERNAL_HIDDEN
 */
int audio_system_register_track(struct audio_track_t *audio_track);

int audio_system_unregister_track(struct audio_track_t *audio_track);

int audio_system_register_record(struct audio_record_t *audio_record);

int audio_system_unregister_record(struct audio_record_t *audio_record);

void audio_aps_monitor(int pcm_time);

int audio_aps_get_apll_type(void);

void audio_aps_set_latency(int latency_us);

u32_t audio_aps_get_latency(void);

void audio_aps_monitor_init(int format, int stream_type, void *tws_observer, struct audio_track_t *audio_track, audio_aps_set_level aps_set, void *aps_handle);

void audio_aps_monitor_init_add_samples(int format, uint8_t *need_notify, uint8_t *need_sync);

void audio_aps_monitor_exchange_samples(uint32_t *ext_add_samples, uint32_t *sync_ext_samples);

void audio_aps_notify_decode_err(uint16_t err_cnt);

void audio_aps_monitor_deinit(int format, void *tws_observer, struct audio_track_t *audio_track);

void audio_aps_monitor_tws_init(void *tws_observer);

void audio_aps_tws_notify_decode_err(uint16_t err_cnt);

int32_t audio_tws_set_stream_info(uint8_t format, uint16_t first_pktnum, uint8_t sample_rate);

int audio_system_update_share_track_num(struct audio_track_t *audio_track, int8_t value);

/**
 * @brief get snoop tws first stream packet num to play
 *
 * @return  0: first pktnum no ready, retry next time
 * @return  >0: normal first pktnum
 */
uint16_t audio_tws_get_playback_first_pktnum(void);

int32_t audio_tws_set_pkt_info(uint16_t pkt_num, uint16_t pkt_len, uint16_t pcm_len);

void audio_aps_monitor_tws_deinit(void *tws_observer);

aps_monitor_info_t *audio_aps_monitor_get_instance(void);

struct audio_track_t * audio_system_get_track(void);
struct audio_track_t * audio_system_get_track_by_streamtype(int stream_type);
struct audio_track_t * audio_system_get_music_track(void);

int audio_system_mutex_lock(void);
int audio_system_mutex_unlock(void);

/**
 * INTERNAL_HIDDEN @endcond
 */

/**
 * @} end defgroup audio_system_apis
 */

#endif
