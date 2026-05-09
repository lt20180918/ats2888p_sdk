
#ifndef SRC_APPLICATION_DSP_CMD_KARAOKE_H_
#define SRC_APPLICATION_DSP_CMD_KARAOKE_H_

#include <stdint.h>
#include <dsp/dsp_hal_defs.h>
#include <acts_ringbuf.h>
#include <dsp/app_cmd.h>
#include "audio_effect.h"

enum {
    DSP_CMD_KARAOKE_OPEN = DSP_CMD_KARAOKE,
    DSP_CMD_KARAOKE_PREPARE, //1
	DSP_CMD_KARAOKE_START, //2
    DSP_CMD_KARAOKE_STOP, //3
    DSP_CMD_KARAOKE_CLOSE, //4
    DSP_CMD_KARAOKE_SET_MIC_PARAM, //5
    DSP_CMD_KARAOKE_SET_GUITAR_PARAM, //6
    DSP_CMD_KARAOKE_SET_MIC_IN, //7, command->sub_cmd
    DSP_CMD_KARAOKE_SET_GUITAR_IN, //8, command->sub_cmd
    DSP_CMD_KARAOKE_SET_PARAMS, //9, dsp_karaoke_params_t
    DSP_CMD_KARAOKE_SET_MIC_VOL, //A, dsp_vol_t
    DSP_CMD_KARAOKE_SET_GUITAR_VOL, //B, dsp_vol_t
    DSP_CMD_KARAOKE_SET_RETRANSMIT_MIC, //C, command->sub_cmd
    DSP_CMD_KARAOKE_SET_TWS_MODE, //D, dsp_tws_mode_t
    DSP_CMD_KARAOKE_SET_OUTPUT_MODE, //E, command->sub_cmd, media_effect_output_mode_e
    DSP_CMD_KARAOKE_SET_DEBUG_DUMP, //F, struct karaoke_dspfunc_debug
    DSP_CMD_KARAOKE_SET_ADC_GAIN, //10, dsp_adc_gain_t
    DSP_CMD_KARAOKE_FADE_IN, //11,   command->sub_cmd
    DSP_CMD_KARAOKE_FADE_OUT, //12, command->sub_cmd
    DSP_CMD_KARAOKE_SET_ENERGY_PARAM, //13 dsp_energy_params_t
    DSP_CMD_KARAOKE_SET_SYSTEM_VOL, //14, dsp_vol_t
    DSP_CMD_KARAOKE_SET_MONITOR_VOL, //15, dsp_vol_t
    DSP_CMD_KARAOKE_SET_LINEOUT_VOL, //16, dsp_vol_t
    DSP_CMD_KARAOKE_SET_AOUT_INTERFACE_PARAM, //17, dsp_aout_interface_params_t
    DSP_CMD_KARAOKE_SET_FREQ_CUT_PARAM, //18, dsp_freq_cut_param_t
    DSP_CMD_KARAOKE_SET_FREQ_CUT_VOL, //19, dsp_freq_cut_vol_t
    DSP_CMD_KARAOKE_SET_LTE_COMPENSATE_VOL, //1A, dsp_vol_t
    DSP_CMD_KARAOKE_SET_TTS_FREQ_CUT_PARAM, //1B, dsp_tts_freq_cut_param_t
	DSP_CMD_KARAOKE_GET_MIC_SUPPORT_MODULES, //1C
	DSP_CMD_KARAOKE_SET_MIC_UPDATE_FLOW, //1D
	DSP_CMD_KARAOKE_SET_MIC_USR_PARAM, //1E
	DSP_CMD_KARAOKE_SET_MIC_SAVE_DAE_TMP_FLOW, //1F
	DSP_CMD_KARAOKE_GET_MIC_USR_PARAM, //20
};

/* tws modes */
typedef enum {
	TWS_MODE_SINGLE,
	TWS_MODE_PRIMARY,
	TWS_MODE_SECONDARY,
} tws_mode_e;

typedef struct {
    int16_t mode;
    int16_t anchor_offest_us;
} dsp_tws_mode_t;

typedef struct {
    int adc_index; //0~3
    int gain_db; //0.001db
} dsp_adc_gain_t;

typedef struct {
	uint16_t dae_mhz;
	uint16_t mse_mhz;
	uint16_t res_mhz;
	uint16_t dec_mhz;
	uint16_t work_percent;
}dsp_freq_info_t;


typedef struct {
	dsp_freq_info_t freq;
	uint32_t dsp_version_dsp_addr;
	uint16_t dsp_version_len;
	uint16_t dsp_support_modules[64];
	uint16_t dsp_support_modules_len;
	int32_t  dsp_adt_mse_errcode;
	int32_t	 dsp_adt_dae_errcode;
	int32_t  dsp_adt_mse_total_size;
	int32_t  dsp_adt_mse_remain_size;
	int32_t  dsp_adt_dae_total_size;
	int32_t  dsp_adt_dae_remain_size;
	uint16_t dsp_adt_change_flag;
	uint16_t dsp_adt_tmp_dae_effect_size;
}dsp_info_t;

typedef struct {
	dsp_info_t *dsp_info;
    uint16_t subwoofer_enable;
    uint16_t aux_left_chn:2;
    uint16_t aux_right_chn:2;
    uint16_t mic_chn:2;
    uint16_t guitar_chn:2;
    uint16_t multi_chn_mode_1dot1:1;
    uint16_t guitar_support:1;
    uint16_t reserved:6;
}dsp_karaoke_params_t;

typedef struct {
    uint32_t aout_id_master:4; //audio_out_id_e
    uint32_t aout_id_lineout:4; //audio_out_id_e
    uint32_t aout_id_monitor:4; //audio_out_id_e
    uint32_t reserved:20;
}dsp_aout_id_params_t;

typedef struct{
    short lteprocess_enable;	   ///< default:0, 0 for disable, 1 for enable
    short csb_syn_cnt;             ///< reserve,not used

    int   lteprocess_input_sample_rate;            ///< sample_rate, default:44100, step 1 Hz
    short TimeDomainEnergy_enable;      ///< default:0, 0 for disable, 1 for enable

    short MultiFreqBandEnergy_enable;    ///< default:0, 0 for disable, 1 for enable.
    short FreqSpetrumDisplay_enable;///< default:0, 0 for disable, 1 for enable.when MultiFreqBandEnergy_enable is 0,FreqSpetrumDisplay_enable will be forced to 0
    short f_c[20];				         ///< center frequency, for example 100 for 100Hz.we only support 10 points,another 10 points are reserved for future use
    int   Freqwidth_perband;             ///< freq width perband in Hz of center frequency when calculate BandEnergy,for example 100 for 100Hz
    short num_band;						 ///< default: 0, max 10;
    short duration_ms;					 ///< reserve,not used
    short fft_overlap;                   ///< reserve,not used
    short fft_size;                      ///< default:512,supprot 256/512/1024
    int*  bitrev;                        ///< bitrev buffer for fft

    short* params;///< reserve params for future use
}lte_param_t;

typedef struct {
	lte_param_t lte_param;
    short TimeDomainEnergyMean;	    	  ///< Lib output: mean value of pcm abs value in a frame
    short TimeDomainEnergyMax;		      ///< Lib output: max value of pcm abs value in a frame

    RINGBUF_TYPE energy_buf;
}dsp_energy_params_t;

struct karaoke_dspfunc_debug {
	RINGBUF_TYPE mic_data;
	RINGBUF_TYPE mic_effect_stream;
	RINGBUF_TYPE guitar_data;
    RINGBUF_TYPE guitar_effect_stream;
    RINGBUF_TYPE dac_data;
} __packed;

typedef struct {
	uint16_t mic_fc_l;
	uint16_t mic_fc_h;
	uint16_t guitar_fc_l;
	uint16_t guitar_fc_h;
	uint16_t music_fc_l;
	uint16_t music_fc_h;
}dsp_freq_cut_param_t;

typedef struct {
	uint16_t fc_l;
	uint16_t fc_h;
}dsp_tts_freq_cut_param_t;

typedef struct {
	int mic_lf_vol;
	int mic_hf_vol;
	int guitar_lf_vol;
	int guitar_hf_vol;
	int music_lf_vol;
	int music_hf_vol;
}dsp_freq_cut_vol_t;

typedef struct {
    uint16_t start:1;
    uint16_t aout_start:1;
    uint16_t guitar_in:1;
    uint16_t mic_in:1;
    uint16_t subwoofer_enable:1;
    uint16_t tws_mode:2; //dsp_tws_mode_e
    uint16_t restransmit_mic:1;
    uint16_t mic_volume_pending:1;
    uint16_t guitar_volume_pending:1;
    uint16_t output_mode:3; //media_effect_output_mode_e
    uint16_t tws_data_ready:1;
    uint16_t tws_hw_triggered:1;
    uint16_t tws_play:1;
    
    uint16_t anchor_time_valid:1;
    uint16_t adc_started:1;
    uint16_t mic_mix:1;
    uint16_t tws_irq_index:1;
    uint16_t prepare:1;
    uint16_t reserved_1:3;
    uint16_t aout_count:8;
    uint16_t lc3_min_padding;

    uint16_t work_cnt;
    uint16_t run_line;
    uint16_t run_time;
    int16_t sample_fix;
    uint16_t reserved_3;

    uint32_t reserved_2[4];

    int64_t tws_diff_ns;
    struct acts_ringbuf tws_buf;
    struct acts_ringbuf aout_buf;
    struct acts_ringbuf dae_out_buf;
} app_karaoke_t;

#endif /* SRC_APPLICATION_DSP_CMD_KARAOKE_H_ */
