/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio policy.
*/

#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <media_type.h>


#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "audio policy"

static const struct audio_policy_t *user_policy;
static s16_t multi_channel = 1;

int audio_policy_get_out_channel_type(uint8_t stream_type)
{
	int out_channel = AUDIO_CHANNEL_DAC;

	switch (stream_type) {
    case AUDIO_STREAM_MONITOR:
        if (user_policy)
			out_channel = user_policy->audio_monitor_channel;
        break;
    case AUDIO_STREAM_LINEOUT:
        if (user_policy)
			out_channel = user_policy->audio_lineout_channel;
        break;
	default:
		if (user_policy)
			out_channel = user_policy->audio_out_channel;
		break;
	}

	return out_channel;
}

int audio_policy_get_out_channel_id(uint8_t stream_type)
{
	int out_channel_id = -1;
    int channel_type = audio_policy_get_out_channel_type(stream_type);

    if(channel_type & AUDIO_CHANNEL_DAC) {
        switch (stream_type) {
		case AUDIO_STREAM_TIP:
		case AUDIO_STREAM_TTS:
			out_channel_id = AOUT_FIFO_DAC1;
			break;
		default:
            if((audio_policy_get_multi_channle() == MULTI_CH_MODE_2_1) && (AUDIO_STREAM_KARAOKE == stream_type)) {
                out_channel_id = AOUT_FIFO1_DAC0;
            } else {
                out_channel_id = AOUT_FIFO_DAC0;
            }
			break;
    	}
    } else if(channel_type & AUDIO_CHANNEL_I2STX) {
        out_channel_id = AOUT_FIFO_I2STX0;
    } else if(channel_type & AUDIO_CHANNEL_I2STX1) {
#ifndef CONFIG_COMMON_RAM
        if(user_policy && user_policy->i2stx1_use_dac_fifo) {
            if((audio_policy_get_multi_channle() == MULTI_CH_MODE_2_1)
                || (audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1)) {
                out_channel_id = AOUT_FIFO1_DAC0;
            } else {
                out_channel_id = AOUT_FIFO_DAC0;
            }
        } else
#endif
        {
            out_channel_id = AOUT_FIFO_I2STX1;
        }
    } else if(channel_type & AUDIO_CHANNEL_SPDIFTX) {
        out_channel_id = AOUT_FIFO_SPDIFTX0;
    }

	return out_channel_id;
}

int audio_policy_get_out_fifo_in_sel(uint8_t stream_type)
{
    int channel_id;

    channel_id = audio_policy_get_out_channel_id(stream_type);
    if((channel_id == AOUT_FIFO_DAC0) || (channel_id == AOUT_FIFO1_DAC0) || (channel_id == AOUT_FIFO_DAC1)) {
        return 1; //FIFO_SEL_DMA
    } else {
        return 4; /*FIFO_SEL_DSP_DMA*/
    }
}

int audio_policy_get_out_channel_mode(uint8_t stream_type)
{
	int out_channel_mode = AUDIO_DMA_MODE;

	switch (stream_type) {
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
	case AUDIO_STREAM_LINEIN:
	case AUDIO_STREAM_FM:
	case AUDIO_STREAM_MIC_IN:
	case AUDIO_STREAM_MUSIC:
	case AUDIO_STREAM_LOCAL_MUSIC:
	case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
	case AUDIO_STREAM_VOICE:
		out_channel_mode = AUDIO_DMA_MODE;
		break;
    default:
		break;
	}
	return out_channel_mode;
}

int audio_policy_get_out_pcm_channel_num(uint8_t stream_type)
{
	int channel_num = 0;

	switch (stream_type) {
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
		break;
	case AUDIO_STREAM_VOICE:
		break;

	case AUDIO_STREAM_LINEIN:
	case AUDIO_STREAM_MIC_IN:
		break;

	case AUDIO_STREAM_MUSIC:
	case AUDIO_STREAM_LOCAL_MUSIC:
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
		break;

	default: /* decoder decided */
		channel_num = 0;
		break;
	}

#ifdef CONFIG_SOC_SERIES_FALCON
	//falcon support mono output at link mode
#else
	if ((user_policy && (user_policy->audio_out_channel & AUDIO_CHANNEL_I2STX5))
	|| (user_policy && (user_policy->audio_out_channel & AUDIO_CHANNEL_SPDIFTX))) {
		channel_num = 2;
	}
#endif

	return channel_num;
}

/* in usec */
int audio_policy_get_out_input_start_threshold(uint8_t stream_type, uint8_t sample_rate, uint8_t channels, uint8_t tws_mode, uint8_t format)
{
    int threshold;

	threshold =  audio_policy_get_reduce_threshold(stream_type, format, tws_mode);
    if(threshold < 0) {
        threshold = 0;
    } else if((threshold > 100000) || (stream_type == AUDIO_STREAM_USOUND_LIVE_DOWN)) {
        threshold -= 5000;
    }

    return threshold;
}

int audio_policy_get_out_audio_mode(uint8_t stream_type)
{
	int audio_mode = AUDIO_MODE_STEREO;

	switch (stream_type) {
	/**283D tts is mono ,but zs285A tts is stereo*/
	/* case AUDIO_STREAM_TTS: */
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LOCAL_RECORD:
	case AUDIO_STREAM_MIC_IN:
		audio_mode = AUDIO_MODE_MONO;
		break;
	}

	return audio_mode;
}

int audio_policy_get_record_audio_mode(uint8_t stream_type)
{
	int audio_mode = AUDIO_MODE_STEREO;

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LOCAL_RECORD:
		audio_mode = AUDIO_MODE_MONO;
		break;

	case AUDIO_STREAM_MIC_IN:
		audio_mode = AUDIO_MODE_STEREO;
		break;

	default:
		break;
	}

	return audio_mode;
}

int audio_policy_get_record_channel_id(uint8_t stream_type)
{
	int channel_id = ADC0_INPUT;

	/*FIXME?*/
	if (stream_type == AUDIO_STREAM_LE_AUDIO || stream_type == AUDIO_STREAM_LE_AUDIO_MUSIC) {
		stream_type = AUDIO_STREAM_VOICE;
	}
 
    if (user_policy && user_policy->record_configs_num) {
        int i;
        for(i=0; i<user_policy->record_configs_num; i++) {
            if(user_policy->record_configs[i].stream_type == stream_type) {
                channel_id = user_policy->record_configs[i].audio_device;
            }
        }
    }
    
	return channel_id;
}

void audio_policy_get_record_channel_configs(uint16_t *aux_left_chn, uint16_t *aux_right_chn, uint16_t *mic_chn, uint16_t *guitar_chn)
{
    if (user_policy) {
        if(aux_left_chn) {
            *aux_left_chn = user_policy->adc_aux_left_chn;
        }
        if(aux_right_chn) {
            *aux_right_chn = user_policy->adc_aux_right_chn;
        }
        if(mic_chn) {
            *mic_chn = user_policy->adc_mic_chn;
        }
        if(guitar_chn) {
            *guitar_chn = user_policy->adc_guitar_chn;
        }
    }
}

int audio_policy_get_record_adc_gain(uint8_t stream_type)
{
	int gain = 0;

	return gain;
}

int audio_policy_get_record_input_gain(uint8_t stream_type)
{
	int gain = 0;/* odb */

	switch (stream_type) {
	case AUDIO_STREAM_LINEIN:
		if (user_policy)
			gain = user_policy->audio_in_linein_gain;
		break;
	case AUDIO_STREAM_FM:
		if (user_policy)
			gain = user_policy->audio_in_fm_gain;
		break;

	case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_UP:
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LOCAL_RECORD:
	case AUDIO_STREAM_MIC_IN:
	case AUDIO_STREAM_LE_AUDIO:
	case AUDIO_STREAM_LE_AUDIO_MUSIC:
		if (user_policy)
			gain = user_policy->audio_in_mic_gain;
		break;
	}

	return gain;
}

int audio_policy_get_adc_gain_param(int channel, mic_param_t *mic_param)
{
	if (!user_policy)
		goto exit;
	if (channel == 0 && mic_param) {
		memcpy(mic_param, user_policy->mic_param, sizeof(mic_param_t));
	}else if(channel == 3 && mic_param){
		memcpy(mic_param, user_policy->guitar_param, sizeof(mic_param_t));
	}else{
		SYS_LOG_ERR("ERR channel:%d", channel);
                goto exit;
	}
        return 0;
exit:
	return -1;
}

int audio_policy_get_record_channel_mode(uint8_t stream_type)
{
	int channel_mode =  AUDIO_DMA_MODE | AUDIO_DMA_RELOAD_MODE;

	switch (stream_type) {

	}

	return channel_mode;
}

int audio_policy_get_record_channel_support_aec(uint8_t stream_type)
{
	int support_aec = false;

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
	case AUDIO_STREAM_LE_AUDIO_MUSIC:
    	support_aec = true;
		break;
	}

    return support_aec;
}

int audio_policy_get_local_record_mic_gain(void)
{
    //3db, 6db max
    return 30;
}

int audio_policy_is_out_channel_aec_reference(uint8_t stream_type)
{
	if(stream_type == AUDIO_STREAM_VOICE||
       stream_type == AUDIO_STREAM_LE_AUDIO||
	   stream_type == AUDIO_STREAM_LE_AUDIO_MUSIC){
        return true;
    }else{
        return false;
    }
}

int audio_policy_get_out_channel_aec_reference_stream_type(uint8_t stream_type)
{
	if(stream_type == AUDIO_STREAM_VOICE||
       stream_type == AUDIO_STREAM_LE_AUDIO||
	   stream_type == AUDIO_STREAM_LE_AUDIO_MUSIC){
        return AUDIO_MODE_MONO;
    }else{
        return 0;
    }
}

int audio_policy_get_channel_resample(uint8_t stream_type)
{
    int resample = false;

#ifdef CONFIG_FIXED_48KHZ_AUDIO_OUTPUT
    switch (stream_type) {
	case AUDIO_STREAM_LINEIN:
    case AUDIO_STREAM_MUSIC:
    case AUDIO_STREAM_LOCAL_MUSIC:
    case AUDIO_STREAM_VOICE:
    case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
	case AUDIO_STREAM_LE_AUDIO:
	case AUDIO_STREAM_LE_AUDIO_MUSIC:
    case AUDIO_STREAM_I2S_RX0:
	case AUDIO_STREAM_I2S_RX1:
	case AUDIO_STREAM_SPDIF_RX:
    case AUDIO_STREAM_TWS:
	case AUDIO_STREAM_AURACAST:
		resample = true;
		break;
    }
#endif
#ifdef CONFIG_FIXED_96KHZ_AUDIO_OUTPUT
    switch (stream_type) {
	case AUDIO_STREAM_LINEIN:
    case AUDIO_STREAM_MUSIC:
    case AUDIO_STREAM_LOCAL_MUSIC:
    case AUDIO_STREAM_VOICE:
    case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
	case AUDIO_STREAM_LE_AUDIO:
	case AUDIO_STREAM_LE_AUDIO_MUSIC:
    case AUDIO_STREAM_I2S_RX0:
	case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
    case AUDIO_STREAM_TWS:
	case AUDIO_STREAM_AURACAST:
		resample = true;
		break;
    }
#endif

    return resample;
}

int audio_policy_get_out_channel_support_resample_aps(u8_t stream_type)
{
    int resample = false;

    switch (stream_type) {
	//case AUDIO_STREAM_LINEIN:
    case AUDIO_STREAM_MUSIC:
    case AUDIO_STREAM_VOICE:
    case AUDIO_STREAM_USOUND:
	case AUDIO_STREAM_LE_AUDIO:
	case AUDIO_STREAM_LE_AUDIO_MUSIC:
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
		resample = true;
		break;
    }

    return resample;
}

int audio_policy_get_out_channel_support_resample_phase(u8_t stream_type)
{
    int resample = false;

    switch (stream_type) {
    case AUDIO_STREAM_TWS:
    case AUDIO_STREAM_TWS_MIC:
    case AUDIO_STREAM_AURACAST:
    case AUDIO_STREAM_AURACAST_MIC:
		resample = true;
		break;
    }

    return resample;
}

int audio_policy_get_output_support_multi_track(uint8_t stream_type)
{
	int support_multi_track = false;

	switch (stream_type) {
    case AUDIO_STREAM_KARAOKE:
        if((audio_policy_get_multi_channle() == MULTI_CH_MODE_2_1)
            || (audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1)) {
            support_multi_track = true;
        }
        break;
	}

	return support_multi_track;
}

int audio_policy_get_output_support_lr_mix(uint8_t stream_type)
{
	int mix = false;

	switch (stream_type) {
    case AUDIO_STREAM_KARAOKE:
        if((audio_policy_get_multi_channle() == MULTI_CH_MODE_1_0)
            || (audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1)) {
            mix = true;
        }
        break;
	}

	return mix;
}

int audio_policy_get_record_channel_type(uint8_t stream_type)
{
	int channel_type = AUDIO_CHANNEL_ADC;

    switch(stream_type) {
    case AUDIO_STREAM_I2S_RX0:
        channel_type = AUDIO_CHANNEL_I2SRX;
        break;
    case AUDIO_STREAM_I2S_RX1:
        channel_type = AUDIO_CHANNEL_I2SRX1;
        break;
    case AUDIO_STREAM_SPDIF_RX:
        channel_type = AUDIO_CHANNEL_SPDIFRX;
        break;
    default:
        break;
    }
	return channel_type;
}

int audio_policy_get_pa_volume(uint8_t stream_type, int volume_level)
{
	int pa_volume = 0;
    int max_volume = audio_policy_get_max_volume(stream_type);
    int min_volume = audio_policy_get_min_volume(stream_type);

	if (!user_policy)
		goto exit;

	if (volume_level > max_volume) {
		volume_level = max_volume;
	} else if (volume_level < min_volume) {
		volume_level = min_volume;
	}

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
        if(user_policy->voice_pa_table) {
			pa_volume = user_policy->voice_pa_table[volume_level];
        }
		break;
#if 0
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_USOUND_LIVE_UP:
        if(user_policy->usound_pa_table) {
			pa_volume = user_policy->usound_pa_table[volume_level];
        }
		break;
#endif

	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
        if(user_policy->tts_pa_table) {
			pa_volume = user_policy->tts_pa_table[volume_level];
        }
		break;
	default:
        if(user_policy->music_pa_table) {
			pa_volume = user_policy->music_pa_table[volume_level];
        }
		break;
	}

exit:
	return pa_volume;
}
// volume before dae
int audio_policy_get_da_volume(uint8_t stream_type, int volume_level)
{
	int da_volume = 0;
	int max_volume = audio_policy_get_max_volume(stream_type);
    int min_volume = audio_policy_get_min_volume(stream_type);

	if (!user_policy)
		goto exit;

	if (volume_level > max_volume) {
		volume_level = max_volume;
	} else if (volume_level < min_volume) {
		volume_level = min_volume;
	}

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
        if(user_policy->voice_da_table) {
    		da_volume = user_policy->voice_da_table[volume_level];
        }
		break;
    case AUDIO_STREAM_SYSTEM:
    case AUDIO_STREAM_MONITOR:
    case AUDIO_STREAM_LINEOUT:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_USOUND_LIVE_UP:
        if(user_policy->usound_da_table) {
            da_volume = user_policy->usound_da_table[volume_level];
        }
        break;
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
        if(user_policy->tts_da_table) {
    		da_volume = user_policy->tts_da_table[volume_level];
        }
		break;
    case AUDIO_STREAM_MIC_IN:
    case AUDIO_STREAM_GUITAR:
    case AUDIO_STREAM_KARAOKE:
        if(user_policy->karaoke_da_table) {
    		da_volume = user_policy->karaoke_da_table[volume_level];
        }
		break;
    case AUDIO_STREAM_MIC_LOW_FREQ:
    case AUDIO_STREAM_MIC_HIGH_FREQ:
    case AUDIO_STREAM_GUITAR_LOW_FREQ:
    case AUDIO_STREAM_GUITAR_HIGH_FREQ:
    case AUDIO_STREAM_MUSIC_LOW_FREQ:
    case AUDIO_STREAM_MUSIC_HIGH_FREQ:
        if(user_policy->freq_cut_da_table) {
    		da_volume = user_policy->freq_cut_da_table[volume_level];
        }
		break;
	default:
        if(user_policy->music_da_table) {
    		da_volume = user_policy->music_da_table[volume_level];
        }
		break;
	}

exit:
	return da_volume;
}
// volume after dae
int audio_policy_get_after_dae_da_volume(uint8_t stream_type, int volume_level)
{
	int da_volume = 0;
	int max_volume = audio_policy_get_max_volume(stream_type);
    int min_volume = audio_policy_get_min_volume(stream_type);

	if (!user_policy)
		goto exit;

	if (volume_level > max_volume) {
		volume_level = max_volume;
	} else if (volume_level < min_volume) {
		volume_level = min_volume;
	}

    if(user_policy->postprocess_da_table) {
        da_volume = user_policy->postprocess_da_table[volume_level];
    }

exit:
	return da_volume;
}

int16_t audio_policy_get_da_volume_dot2ch(uint8_t stream_type, uint8_t volume_level, uint8_t ch)
{
    int16_t da = 0;
    int max_volume = audio_policy_get_max_volume(stream_type);
    int min_volume = audio_policy_get_min_volume(stream_type);

    switch (stream_type)
    {
    case AUDIO_STREAM_VOICE:
        da = 0;
        break;
    default:
        if (!user_policy) {
            goto exit;
        }

	if (volume_level > max_volume) {
            volume_level = max_volume;
	}else if(volume_level < min_volume){
            volume_level = min_volume;
        }

	if (0 == ch) {
		da = user_policy->music_da_dot2ch_table[0][volume_level];
	} else {
		da = user_policy->music_da_dot2ch_table[1][volume_level];
	}
        break;
    }

exit:
    return da;
}

int audio_policy_get_volume_level_by_db_pa(uint8_t stream_type, int volume_db)
{
	int max_level = audio_policy_get_max_volume(stream_type);
	const int *volume_table = user_policy->music_pa_table;
	int volume_level = max_level;

	if (!user_policy)
		goto exit;

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
		volume_table = user_policy->voice_pa_table;
		break;
#if 0
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_USOUND_LIVE_UP:
		volume_table = user_policy->usound_pa_table;
		break;
#endif
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
		volume_table = user_policy->tts_pa_table;
		break;
    case AUDIO_STREAM_MIC_IN:
    case AUDIO_STREAM_GUITAR:
    case AUDIO_STREAM_KARAOKE:
		//volume_table = user_policy->karaoke_pa_table;
		break;
	default:
		volume_table = user_policy->music_pa_table;
		break;
	}

    if (!volume_table)
		goto exit;

	/* to 0.001 dB */
	volume_db *= 100;

	if (volume_db == volume_table[max_level - 1]) {
		volume_level = max_level;
	} else {
		for (int i = 0; i < max_level; i++) {
			if (volume_db < volume_table[i]) {
				volume_level = i;
				break;
			}
		}
	}

exit:
	return volume_level;
}

int audio_policy_get_volume_level_by_db(uint8_t stream_type, int volume_db)
{
	int volume_level = 0;
	int max_level = audio_policy_get_max_volume(stream_type);
	const int *volume_table_pa;
    const short *volume_table_da;
    int db_tmp;

	if (!user_policy)
		goto exit;

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
		volume_table_pa = user_policy->voice_pa_table;
        volume_table_da = user_policy->voice_da_table;
		break;
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
		volume_table_pa = user_policy->tts_pa_table;
        volume_table_da = user_policy->tts_da_table;
		break;
#if 0
	case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_USOUND_LIVE_UP:
		volume_table_pa = user_policy->usound_pa_table;
        volume_table_da = user_policy->usound_da_table;
		break;
#endif
    default:
        volume_table_pa = user_policy->music_pa_table;
        volume_table_da = user_policy->music_da_table;
        break;
	}

	for (volume_level = 0; volume_level <= max_level; volume_level++) {
        db_tmp = 0;
        if(volume_table_pa) {
            db_tmp += volume_table_pa[volume_level]/100;
        }
        if(volume_table_da) {
            db_tmp += volume_table_da[volume_level];
        }
		if (volume_db <= db_tmp) {
			break;
		}
	}
    if(volume_level > max_level) {
        volume_level = max_level;
    }

exit:
	return volume_level;
}

int audio_policy_get_aec_reference_type(void)
{
#ifdef CONFIG_AUDIO_VOICE_HARDWARE_REFERENCE
    return 2;
#else
    return 1;
#endif
}

int audio_policy_get_max_volume(uint8_t stream_type)
{
    int volume = 16;

    if (!user_policy) {
        return volume;
    }

    switch (stream_type) {
	case AUDIO_STREAM_VOICE:
	case AUDIO_STREAM_LE_AUDIO:
        volume = user_policy->voice_max_volume;
		break;
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
        volume = user_policy->tts_max_volume;
		break;
    default:
        volume = user_policy->music_max_volume;
        break;
	}

	return volume;
}

int audio_policy_get_min_volume(uint8_t stream_type)
{
    int volume = 0;

    if (!user_policy) {
        return volume;
    }

    switch (stream_type) {
	case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
        volume = user_policy->tts_min_volume;
		break;
    default:
        break;
	}

	return volume;
}

int audio_policy_check_tts_fixed_volume(void)
{
	if (user_policy)
		return user_policy->tts_fixed_volume;

	return 1;
}

int audio_policy_check_tip_fixed_volume(void)
{
	if (user_policy)
		return user_policy->tip_fixed_volume;

	return 1;
}

int audio_policy_check_save_volume_to_nvram(void)
{
	if (user_policy)
		return user_policy->volume_saveto_nvram;

	return 1;
}

/* in usec */
int audio_policy_get_reduce_threshold(uint8_t stream_type, int format, uint8_t tws_mode)
{
    int th = 0;

    switch(stream_type) {
    case AUDIO_STREAM_VOICE:
        th = 35*1000;
        break;
    case AUDIO_STREAM_MUSIC:
        if(SBC_TYPE == format) {
            th = 170*1000;
        } else { //AAC_TYPE
            th = 190*1000;
        }
        break;
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
        th = 12*1000;
        break;
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
        th = 12*1000;
        break;
    default:
        break;
    }

    th += audio_policy_get_urgent_fadeout_time(stream_type) * 1000;
    return th;
}

/* in usec */
int audio_policy_get_increase_threshold(uint8_t stream_type, int format, uint8_t tws_mode)
{
    int th = 0;

    switch(stream_type) {
    case AUDIO_STREAM_VOICE:
        th = 40*1000;
        break;
    case AUDIO_STREAM_MUSIC:
        if(SBC_TYPE == format) {
            th = 190*1000;
        } else { //AAC_TYPE
            th = 210*1000;
        }
        break;
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
        th = 14*1000;
        break;
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
        th = 14*1000;
        break;
    default:
        break;
    }

    th += audio_policy_get_urgent_fadeout_time(stream_type) * 1000;
    return th;
}

int audio_policy_check_snoop_tws_support(void)
{
#ifdef CONFIG_SNOOP_LINK_TWS
    return 1;
#else
    return 0;
#endif
}

int audio_policy_get_urgent_fadeout_time(uint8_t stream_type)
{
	int fadeout_ms = 0;

	switch (stream_type) {
	case AUDIO_STREAM_MUSIC:
        fadeout_ms = 5;
		break;
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
        fadeout_ms = 10;
		break;
	case AUDIO_STREAM_VOICE:
        fadeout_ms = 3;
		break;

	default:
		break;
	}

	return fadeout_ms;
}

int audio_policy_register(const struct audio_policy_t *policy)
{
	user_policy = policy;
	return 0;
}

void audio_policy_set_multi_channel(short multi_ch)
{
    multi_channel = multi_ch;
    printk("audio_policy_set_multi_channel %d\n", multi_channel);
}

short audio_policy_get_multi_channle()
{
    return multi_channel;
}