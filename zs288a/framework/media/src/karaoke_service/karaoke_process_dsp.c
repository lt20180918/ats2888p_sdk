/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief karaoke decode dsp.
*/

#include <string.h>
#include <mem_manager.h>
#include <media_mem.h>
#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include <audio_system.h>
#include <audio_track.h>
#include "audio_processor.h"
#include "karaoke_service.h"
#include "karaoke_service_inner.h"
#include <property_manager.h>

#ifdef CONFIG_DVFS
#include "drivers/dvfs.h"
#endif

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "karaoke"
#endif

#include <zephyr/shell/shell.h>
int shell_cmd_dump_dsp_info(const struct shell *shell_p, size_t argc, char **argv);

static void _karaoke_dsp_irq_callback(void *usr_data)
{
#if 0
    karaoke_srv_handle_t *handle = (karaoke_srv_handle_t *)usr_data;
    handle->hw_trigger_pending = 1;
#else
    //karaoke_srv_handle_t *handle = (karaoke_srv_handle_t *)usr_data;
    //audio_track_set_hw_trigger(handle->audio_track);
#endif
}

static uint16_t get_dsp_audio_id_type(int channel_type)
{
    if(channel_type & AUDIO_CHANNEL_DAC) {
        return AUDIO_OUT_DAC;
    }

	switch (channel_type) {
	case AUDIO_CHANNEL_I2STX:
        return AUDIO_OUT_I2S_TX0;
    case AUDIO_CHANNEL_I2STX1:
        return AUDIO_OUT_I2S_TX1;
    case AUDIO_CHANNEL_SPDIFTX:
        return AUDIO_OUT_SPDIF_TX;
	default:
		return AUDIO_OUT_INVALID;
	}
}

static uint16_t _karaoke_get_property(const char *name, uint16_t default_val)
{
#ifdef CONFIG_PROPERTY
    char temp[8];

	memset(temp, 0, sizeof(temp));

	int ret = property_get(name, temp, sizeof(temp));

	if (ret >= 0) {
		return (uint16_t)atoi(temp);
	} else {
	    return default_val;
	}
#else
    return default_val;
#endif
}

static void _karaoke_update_volume(karaoke_srv_handle_t *handle)
{
    dsp_vol_t dsp_mic_vol;
    dsp_vol_t dsp_guitar_vol;
    dsp_vol_t dsp_system_vol;
    dsp_vol_t dsp_monitor_vol;
    dsp_vol_t dsp_lineout_vol;
    int volume_level_mic;
    int volume_level_guitar;
    int volume_level_sys;
    int volume_level_monitor;
    int volume_level_lineout;

    volume_level_mic = audio_system_get_stream_volume(AUDIO_STREAM_MIC_IN);
    if(volume_level_mic) {
        dsp_mic_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(AUDIO_STREAM_MIC_IN, volume_level_mic));
    } else {
        dsp_mic_vol.vol = 0;
    }

    dsp_session_submit_command(handle->dsp_session_handle,
        DSP_CMD_KARAOKE_SET_MIC_VOL, 0, &dsp_mic_vol, sizeof(dsp_mic_vol), NULL);

    volume_level_guitar = audio_system_get_stream_volume(AUDIO_STREAM_GUITAR);
    if(volume_level_guitar) {
        dsp_guitar_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(AUDIO_STREAM_GUITAR, volume_level_guitar));
    } else {
        dsp_guitar_vol.vol = 0;
    }

    dsp_session_submit_command(handle->dsp_session_handle,
        DSP_CMD_KARAOKE_SET_GUITAR_VOL, 0, &dsp_guitar_vol, sizeof(dsp_guitar_vol), NULL);

    volume_level_sys = audio_system_get_stream_volume(AUDIO_STREAM_SYSTEM);
    if(volume_level_sys) {
        dsp_system_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(AUDIO_STREAM_SYSTEM, volume_level_sys));
    } else {
        dsp_system_vol.vol = 0;
    }

    dsp_session_submit_command(handle->dsp_session_handle,
        DSP_CMD_KARAOKE_SET_SYSTEM_VOL, 0, &dsp_system_vol, sizeof(dsp_system_vol), NULL);
    SYS_LOG_INF("sys vol: 0x%x\n", dsp_system_vol.vol);

    volume_level_monitor = audio_system_get_stream_volume(AUDIO_STREAM_MONITOR);
    if(volume_level_monitor) {
        dsp_monitor_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(AUDIO_STREAM_MONITOR, volume_level_monitor));
    } else {
        dsp_monitor_vol.vol = 0;
    }

    dsp_session_submit_command(handle->dsp_session_handle,
        DSP_CMD_KARAOKE_SET_MONITOR_VOL, 0, &dsp_monitor_vol, sizeof(dsp_monitor_vol), NULL);

    volume_level_lineout = audio_system_get_stream_volume(AUDIO_STREAM_LINEOUT);
    if(volume_level_lineout) {
        dsp_lineout_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(AUDIO_STREAM_LINEOUT, volume_level_lineout));
    } else {
        dsp_lineout_vol.vol = 0;
    }

    dsp_session_submit_command(handle->dsp_session_handle,
        DSP_CMD_KARAOKE_SET_LINEOUT_VOL, 0, &dsp_lineout_vol, sizeof(dsp_lineout_vol), NULL);

    SYS_LOG_INF("VOL mic:%d/%d/0x%x guitar:%d/%d/0x%x sys:%d/%d/0x%x moni:%d/%d/0x%x line:%d/%d/0x%x",
        volume_level_mic, audio_system_get_current_da_volume(AUDIO_STREAM_MIC_IN), dsp_mic_vol.vol,
        volume_level_guitar, audio_system_get_current_da_volume(AUDIO_STREAM_GUITAR), dsp_guitar_vol.vol,
        volume_level_sys, audio_system_get_current_da_volume(AUDIO_STREAM_SYSTEM), dsp_system_vol.vol,
        volume_level_monitor, audio_system_get_current_da_volume(AUDIO_STREAM_MONITOR), dsp_monitor_vol.vol,
        volume_level_lineout, audio_system_get_current_da_volume(AUDIO_STREAM_LINEOUT), dsp_lineout_vol.vol);

    if(handle->freq_cut_vol_enable) {
        dsp_freq_cut_vol_t freq_cut_vol;

        memset(&freq_cut_vol, 0, sizeof(freq_cut_vol));
        freq_cut_vol.mic_lf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_MIC_LOW_FREQ));
        freq_cut_vol.mic_hf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_MIC_HIGH_FREQ));
        freq_cut_vol.guitar_lf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_GUITAR_LOW_FREQ));
        freq_cut_vol.guitar_hf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_GUITAR_HIGH_FREQ));
        freq_cut_vol.music_lf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_MUSIC_LOW_FREQ));
        freq_cut_vol.music_hf_vol = media_db_to_coef30(audio_system_get_current_da_volume(AUDIO_STREAM_MUSIC_HIGH_FREQ));

        dsp_session_submit_command(handle->dsp_session_handle,
            DSP_CMD_KARAOKE_SET_FREQ_CUT_VOL, 0, &freq_cut_vol, sizeof(freq_cut_vol), NULL);
        SYS_LOG_INF("freq cut vol: 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x\n",
            freq_cut_vol.mic_lf_vol, freq_cut_vol.mic_hf_vol,
            freq_cut_vol.guitar_lf_vol, freq_cut_vol.guitar_hf_vol,
            freq_cut_vol.music_lf_vol, freq_cut_vol.music_hf_vol);
    }
}

static void _karaoke_update_fade(karaoke_srv_handle_t *handle, uint32_t time)
{
    if(handle->karaoke_fadeout || handle->bgmusic_fadeout) {
		printk("kara fade out:%d, %d, %d\n", time, handle->karaoke_fadeout, handle->bgmusic_fadeout);
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_FADE_OUT, time, NULL, 0, NULL);
    } else {
		printk("kara fade in:%d, %d, %d\n", time, handle->karaoke_fadeout, handle->bgmusic_fadeout);
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_FADE_IN, time, NULL, 0, NULL);
    }
}

static void karaoke_update_dsp_dvfs_level(karaoke_srv_handle_t *handle, int pos)
{
#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
    if(0 == pos) {
        if((handle->mic_in || handle->guitar_in) && !handle->dvfs_set) {
            dsp_dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "karaoke");
            handle->dvfs_set = 1;
        }
    } else {
        if((!handle->mic_in && !handle->guitar_in) && handle->dvfs_set) {
            dsp_dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "karaoke");
            handle->dvfs_set = 0;
        }
    }
#endif
}

static int _karaoke_init_karaoke_library_dsp(karaoke_srv_handle_t *handle,media_init_param_t *param)
{
	struct dsp_session *session = NULL;
    app_main_t *app_info;
    dsp_karaoke_params_t karaoke_params;
    dsp_aout_id_params_t aout_id_params;
    uint16_t aux_left_chn = 0;
    uint16_t aux_right_chn = 0;
    uint16_t mic_chn = 0;
    uint16_t guitar_chn = 0;

	session = dsp_open_global_session("MAIN.dsp");
	if (!session) {
		SYS_LOG_ERR("dsp_open_global_session failed\n");
		return -ENODEV;
	}

	handle->dsp_session_handle = session;
    app_info = (app_main_t*)dsp_session_get_app_info(session);
    handle->karaoke = &app_info->karaoke;
    handle->last_work_cycle = k_cycle_get_32();

    dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_OPEN, 0, NULL, 0, NULL);

    memset(&karaoke_params, 0, sizeof(karaoke_params));
    karaoke_params.dsp_info = media_mem_get_cache_pool(DSP_INFO_PARAM, handle->stream_type);
    if(karaoke_params.dsp_info) {
        memset(karaoke_params.dsp_info, 0, sizeof(dsp_info_t));
        karaoke_params.dsp_info = (void*)mcu_to_dsp_data_address((uint32_t)karaoke_params.dsp_info);
    }

    if(audio_policy_get_output_support_multi_track(param->stream_type)) {
        karaoke_params.subwoofer_enable = 1;
    }

    audio_policy_get_record_channel_configs(&aux_left_chn, &aux_right_chn, &mic_chn, &guitar_chn);
    karaoke_params.guitar_support = _karaoke_get_property("GUITAR_SUPPORT", 1);
    karaoke_params.aux_left_chn = aux_left_chn;
    karaoke_params.aux_right_chn = aux_right_chn;
    karaoke_params.mic_chn = mic_chn;
    karaoke_params.guitar_chn = guitar_chn;
    if(audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1) {
        karaoke_params.multi_chn_mode_1dot1 = 1;
    }

    dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_PARAMS, 0, &karaoke_params, sizeof(karaoke_params), NULL);

    int master_channel = audio_policy_get_out_channel_type(handle->stream_type);
    int lineout_channel = audio_policy_get_out_channel_type(AUDIO_STREAM_LINEOUT);
    int monitor_channel = audio_policy_get_out_channel_type(AUDIO_STREAM_MONITOR);

    memset(&aout_id_params, 0, sizeof(aout_id_params));
    aout_id_params.aout_id_master = get_dsp_audio_id_type(master_channel);
    aout_id_params.aout_id_lineout = get_dsp_audio_id_type(lineout_channel);
    aout_id_params.aout_id_monitor = get_dsp_audio_id_type(monitor_channel);
    dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_AOUT_INTERFACE_PARAM, 0, &aout_id_params, sizeof(aout_id_params), NULL);

    dsp_freq_cut_param_t freq_cut_param;
    
    memset(&freq_cut_param, 0, sizeof(freq_cut_param));
    freq_cut_param.mic_fc_l = _karaoke_get_property("MIC_FREQ_CUT_LOW", 0);
    freq_cut_param.mic_fc_h = _karaoke_get_property("MIC_FREQ_CUT_HIGH", 0);
    freq_cut_param.guitar_fc_l = _karaoke_get_property("GUITAR_FREQ_CUT_LOW", 0);
    freq_cut_param.guitar_fc_h = _karaoke_get_property("GUITAR_FREQ_CUT_HIGH", 0);
    freq_cut_param.music_fc_l = _karaoke_get_property("MUSIC_FREQ_CUT_LOW", 0);
    freq_cut_param.music_fc_h = _karaoke_get_property("MUSIC_FREQ_CUT_HIGH", 0);

    if(freq_cut_param.mic_fc_l && freq_cut_param.mic_fc_h
        && freq_cut_param.guitar_fc_l && freq_cut_param.guitar_fc_h
        && freq_cut_param.music_fc_l && freq_cut_param.music_fc_h) {
        handle->freq_cut_vol_enable = 1;
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_FREQ_CUT_PARAM, 0,
            &freq_cut_param, sizeof(freq_cut_param), NULL);
    }

    dsp_tts_freq_cut_param_t tts_freq_cut_param;
    
    memset(&tts_freq_cut_param, 0, sizeof(tts_freq_cut_param));
    tts_freq_cut_param.fc_l = _karaoke_get_property("TTS_FREQ_CUT_LOW", 0);
    tts_freq_cut_param.fc_h = _karaoke_get_property("TTS_FREQ_CUT_HIGH", 0);

    if(tts_freq_cut_param.fc_l && tts_freq_cut_param.fc_h) {
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_TTS_FREQ_CUT_PARAM, 0,
            &tts_freq_cut_param, sizeof(tts_freq_cut_param), NULL);
    }

	_karaoke_update_volume(handle);
    if(audio_policy_get_output_support_lr_mix(param->stream_type)) {
        uint16_t output_mode = MEDIA_EFFECT_OUTPUT_L_R_MIX;
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_OUTPUT_MODE, output_mode, NULL, 0, NULL);
    }

    dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_PREPARE, 0, NULL, 0, NULL);
	SYS_LOG_INF("dsp_session_begin\n");
	return 0;
}

int karaoke_processor_stop(karaoke_srv_handle_t *handle)
{
	if (!handle->dsp_session_handle)
		return -ENOTCONN;

	dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_STOP, 0, NULL, 0, NULL);
    dsp_session_register_irq1_handler(handle->dsp_session_handle, NULL, NULL);
	SYS_LOG_INF("disable karaoke");
	return 0;
}

int karaoke_processor_close(karaoke_srv_handle_t *handle)
{
    os_sem sem;

	if (!handle->dsp_session_handle) {
        return 0;
	}

    os_sem_init(&sem, 0, 1);
	dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_CLOSE, 0, NULL, 0, &sem);
	if (os_sem_take(&sem, 1000)) {
		SYS_LOG_ERR("stop timeout");
	}

	dsp_close_global_session(handle->dsp_session_handle);
	handle->dsp_session_handle = NULL;
    handle->mic_in = 0;
    handle->guitar_in = 0;
    karaoke_update_dsp_dvfs_level(handle, 1);

	return 0;
}

int karaoke_processor_init(karaoke_srv_handle_t *handle, media_init_param_t *param)
{
	int ret = 0;

	ret = _karaoke_init_karaoke_library_dsp(handle, param);
	if (ret) {
		SYS_LOG_ERR("decoder library load failed\n");
	}

	if (!handle->dsp_session_handle) {
		SYS_LOG_ERR("dsp session handle NULL\n");
		ret = -ENOTCONN;
		goto err_exit;
	}

    //sys_write32(0, 0xC0068400);
    //sys_write32(0x21, 0xc0068410);
    //sys_write32((1 << 14) | (1 << 15), 0xc0068430); //14/15
    //sys_write32((1 << (48 - 32)) | (1 << (52 - 32)), 0xc0068434); //48/52
    //sys_write32((1 << (35 - 32)) | (1 << (36 - 32)) | (1 << (37 - 32)) | (1 << (38 - 32)) | (1 << (39 - 32)) | (1 << (40 - 32)), 0xc0068434); //48/52

err_exit:
	return ret;
}

int karaoke_processor_loop(karaoke_srv_handle_t *handle)
{
    uint32_t cur_cycle;

	if (!handle || !handle->dsp_session_handle) {
		return -EINVAL;
	}

    if (!handle->dsp_error_flag) {
		if (dsp_session_get_error(handle->dsp_session_handle)) {
            printk("dsp error: 0x%x\n", dsp_session_get_error(handle->dsp_session_handle));
			handle->dsp_error_flag = 1;
		}
	}

    cur_cycle = k_cycle_get_32();
    if(handle->dvfs_set_pending) {
        //reduce freq after dsp fadeout
        if(k_cyc_to_us_floor32(cur_cycle - handle->dvfs_set_cycle) > 500000) {
            handle->dvfs_set_pending = 0;
            karaoke_update_dsp_dvfs_level(handle, 1);
        }
    }

    //reset system if dsp long time no work
    if(handle->dsp_work_cnt != handle->karaoke->work_cnt) {
        handle->dsp_work_cnt = handle->karaoke->work_cnt;
        handle->last_work_cycle = cur_cycle;
    } else {
        uint32_t no_work_time = k_cyc_to_us_floor32(cur_cycle - handle->last_work_cycle);
        if(no_work_time > 30000000) {
            shell_cmd_dump_dsp_info(NULL, 0, NULL);
            os_sleep(10);
            shell_cmd_dump_dsp_info(NULL, 0, NULL);

            __ASSERT(0, "dsp no work");
        }
    }

#if 0
    if(handle->audio_track && handle->hw_trigger_pending) {
        //handle->hw_trigger_pending++;
        //if(handle->hw_trigger_pending == 3) {
            audio_track_set_hw_trigger(handle->audio_track);
            handle->hw_trigger_pending = 0;
            SYS_LOG_INF("set hw trigger, dac fifo ctl: 0x%x, allen: 0x%x, triger: 0x%x",
                sys_read32(0xc005c004), sys_read32(0xc005c0e0), sys_read32(0xc005c060));
        //}
    }
#endif

#if 0
	int pcm_time;
	struct system_dsp_profile_info profile_info;

	if (!handle || !handle->input_stream || !handle->dsp_session_handle) {
		return -EINVAL;
	}

	if (dsp_session_get_profile_info(handle->dsp_session_handle, &profile_info) == 0) {
		printk("dsp thread stat:\n");
		printk("     Thread name    DSP %%  Sleep  Preempted   Cycles\n");
		for (int i = 0; i < profile_info.items_count; i++) {
			printk("%16s%6u.%1u%8u%8u%12u\n", 
				profile_info.items[i].name,
				profile_info.items[i].cpu_pct/10, profile_info.items[i].cpu_pct%10,
				profile_info.items[i].normal_switches,
				profile_info.items[i].preempt_switches,
				profile_info.items[i].cycle_count);
		}
	}
#endif

	return 0;
}

int karaoke_processor_play(karaoke_srv_handle_t *handle)
{
	SYS_LOG_INF("karaoke_processor_start_dsp \n");

	if (!handle->dsp_session_handle)
		return -ENOTCONN;

    if(handle->tws_mode != 0) {
        dsp_session_register_irq1_handler(handle->dsp_session_handle, _karaoke_dsp_irq_callback, handle);
    }

	dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_START, 0, NULL, 0, NULL);
	SYS_LOG_INF("enable karaoke");
	return 0;
}

int karaoke_processor_pause(karaoke_srv_handle_t *handle)
{
	if (!handle->dsp_session_handle)
		return -ENOTCONN;

	//dsp_session_pause_func(handle->dsp_session_handle, DSP_FUNCTION_KARAOKE);
	return 0;
}

int karaoke_processor_resume(karaoke_srv_handle_t *handle)
{
	if (!handle->dsp_session_handle)
		return -ENOTCONN;

	//dsp_session_resume_func(handle->dsp_session_handle, DSP_FUNCTION_KARAOKE);
	return 0;
}

int karaoke_processor_get_parameter(karaoke_srv_handle_t *handle, media_param_t *param)
{
    if (handle->post_processor) {
	    return audio_processor_get_parameter(handle->post_processor, param->type, param->pbuf, param->plen);
	}
	return -EINVAL;
}

int karaoke_processor_set_parameter(karaoke_srv_handle_t *handle, media_param_t *param)
{
    switch(param->type) {
    case MEDIA_PARAM_SET_MIC_PLUGIN:
        handle->mic_in = (uint32_t)(param->pbuf) ? 1 : 0;
        karaoke_update_dsp_dvfs_level(handle, 0);
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_MIC_IN, handle->mic_in, NULL, 0, NULL);

        handle->dvfs_set_pending = 1;
        handle->dvfs_set_cycle = k_cycle_get_32();
        break;
    case MEDIA_PARAM_SET_GUITAR_PLUGIN:
        handle->guitar_in = (uint32_t)(param->pbuf) ? 1 : 0;
        karaoke_update_dsp_dvfs_level(handle, 0);
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_GUITAR_IN, handle->guitar_in, NULL, 0, NULL);

        handle->dvfs_set_pending = 1;
        handle->dvfs_set_cycle = k_cycle_get_32();
        break;
    case MEDIA_PARAM_UPDATE_VOLUME:
        _karaoke_update_volume(handle);
        break;
    case MEDIA_PARAM_SET_TWS_MODE:
        {
            dsp_tws_mode_t tws_mode;

            tws_mode.mode = (int32_t)(param->pbuf) & 0xFFFF;
            tws_mode.anchor_offest_us = (int32_t)(param->pbuf) >> 16;
            handle->tws_mode = tws_mode.mode;
    		dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_TWS_MODE, 0, &tws_mode, sizeof(tws_mode), NULL);
//          if((handle->tws_mode == TWS_MODE_SINGLE) && audio_policy_get_output_support_lr_mix(handle->stream_type)) {
//              uint16_t output_mode = MEDIA_EFFECT_OUTPUT_L_R_MIX;
//              dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_OUTPUT_MODE, output_mode, NULL, 0, NULL);
//          }
        }
        break;
    case MEDIA_PARAM_TWS_SET_MIC_RETRANSMIT:
        {
            uint16_t retranmit;

            retranmit = (uint32_t)(param->pbuf);
    		dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_RETRANSMIT_MIC, retranmit, NULL, 0, NULL);
        }
        break;
    case MEDIA_PARAM_SET_ADC_GAIN:
        {
            dsp_adc_gain_t dsp_adc_gain;
            int *params = (int*)param->pbuf;

            dsp_adc_gain.adc_index = params[0];
            dsp_adc_gain.gain_db = params[1];
    		dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_ADC_GAIN, 0, &dsp_adc_gain, sizeof(dsp_adc_gain), NULL);
        }
        break;
    case MEDIA_EFFECT_EXT_SET_DAE_OUTPUT_MODE:
        dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_OUTPUT_MODE, (uint32_t)(param->pbuf), NULL, 0, NULL);
		break;
    case MEDIA_EFFECT_EXT_FADEIN:
        handle->karaoke_fadeout = 0;
        _karaoke_update_fade(handle, (uint32_t)param->pbuf);
		break;
    case MEDIA_EFFECT_EXT_FADEOUT:
        handle->karaoke_fadeout = 1;
        _karaoke_update_fade(handle, (uint32_t)param->pbuf);
		break;
    case MEDIA_EFFECT_EXT_BGMUSIC_FADEIN:
        handle->bgmusic_fadeout = 0;
        _karaoke_update_fade(handle, (uint32_t)param->pbuf);
		break;
    case MEDIA_EFFECT_EXT_BGMUSIC_FADEOUT:
        handle->bgmusic_fadeout = 1;
        _karaoke_update_fade(handle, (uint32_t)param->pbuf);
		break;

    default:
    	if (handle->post_processor) {
    	    return audio_processor_set_parameter(handle->post_processor, param->type, param->pbuf, param->plen);
    	}
        return -EINVAL;
    }

	return 0;
}

int karaoke_processor_dump_data_dsp(karaoke_srv_handle_t *handle, media_data_dump_info_t *info)
{
    struct dsp_session_buf **debug_ringbuf = NULL;
	struct karaoke_dspfunc_debug debug;
	int i;

	memset(&debug, 0, sizeof(debug));

	for (i = 0; i < info->num; i++) {
		switch (info->tags[i]) {
		case MEDIA_DATA_TAG_MIC1:
			debug_ringbuf = &handle->debug_mic_data;
			break;
		case MEDIA_DATA_TAG_MIC1_EFFECT:
			debug_ringbuf = &handle->debug_mic_effect_data;
			break;
		case MEDIA_DATA_TAG_GUITAR:
			debug_ringbuf = &handle->debug_guitar_data;
			break;
        case MEDIA_DATA_TAG_GUITAR_EFFECT:
			debug_ringbuf = &handle->debug_guitar_effect_data;
			break;
        case MEDIA_DATA_TAG_DAC:
			debug_ringbuf = &handle->debug_dacbuf;
			break;
		default:
			debug_ringbuf = NULL;
			break;
		}

		if (!debug_ringbuf)
			continue;

        *debug_ringbuf = info->bufs ? (struct dsp_session_buf *)info->bufs[i] : NULL;
	}

	if (handle->debug_mic_data)
		debug.mic_data = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->debug_mic_data));

	if (handle->debug_mic_effect_data)
		debug.mic_effect_stream = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->debug_mic_effect_data));

	if (handle->debug_guitar_data)
		debug.guitar_data = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->debug_guitar_data));

    if (handle->debug_guitar_effect_data)
		debug.guitar_effect_stream = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->debug_guitar_effect_data));

	if (handle->debug_dacbuf)
		debug.dac_data = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->debug_dacbuf));

    dsp_session_submit_command(handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_DEBUG_DUMP, 0, &debug, sizeof(debug), NULL);
	return 0;
}

