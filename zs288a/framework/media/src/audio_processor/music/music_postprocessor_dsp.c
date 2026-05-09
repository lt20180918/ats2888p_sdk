/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <dsp_hal.h>
#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include <media_service.h>
//#include <media_effect_param.h>
#include "../audio_processor_inner.h"
//#include "music_postprocessor_dsp.h"
#include "media_service_inner.h"
#include "audio_effect.h"
#include "media_mem.h"

typedef struct music_postprocessor_data {
	uint8_t stream_type;
    uint8_t effect_sub_type;
    uint8_t format;
	struct dsp_session *dsp_session;
	btmusic_effect_param_t *music_para;
    void *external_effect_buffer;
	u16_t external_effect_size;
    void *effect_last_ptr;
    app_player_t *dsp_player;
} music_postprocessor_data_t;


static music_postprocessor_data_t global_postprocessor_data;
static uint8_t music_processor_refcnt = 0;

static int _music_postprocessor_destroy(audio_processor_t *handle);

static int music_effect_send_dsp_sync_msg(music_postprocessor_data_t *data, int cmd, void *param, int len)
{
	if((NULL == data)) {
        return -1;
    }

	os_sem sem;  
	os_sem_init(&sem, 0, 1); 
	dsp_session_submit_command(data->dsp_session, cmd, 0, param, len, &sem);

    uint32_t time1 = os_uptime_get_32();
	if (media_service_long_time_wait(&sem, 1000)) {
		SYS_LOG_ERR("cmd %d timeout", cmd);
		return -1;
	}

    uint32_t time2 = os_uptime_get_32();
	SYS_LOG_INF("cmd %d, %d", cmd, time2 - time1);
	return 0;
}

static void music_set_adt_usr_effect_update(audio_processor_t *handle, effect_set_user_params *param)
{
    music_postprocessor_data_t *data = handle->priv;
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->music_para->adt_msg_buffer_addr_mcu;

    if((NULL == usr_param_mem) || data->external_effect_buffer) {
        return;
    }

	if (param->info_size > 128) {
		SYS_LOG_INF("info_size > 128 bytes\n");
		return;
	}

    memcpy(usr_param_mem, param->info_buf, param->info_size);
    usr_param_mem = (usrparam_info_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(usr_param_mem));
    music_effect_send_dsp_sync_msg(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, &usr_param_mem, sizeof(usr_param_mem));
}

static void music_set_adt_module_flow_param(music_postprocessor_data_t *data, int cmd, adt_music_flow_type_e type, short offset, void *payload, int size)
{ 
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->music_para->adt_msg_buffer_addr_mcu;
	int flow_id = audio_policy_get_adt_music_flow_id(type); 

	if ((NULL == usr_param_mem) || (flow_id < 0) || ((sizeof(usrparam_info_t) + size) > 128)) {
        SYS_LOG_ERR("id:%d, type: %d, size:%d, usr_param_mem:%p", flow_id, type, size, usr_param_mem);
        return;
	}

    if(data->external_effect_buffer) {
        //local effect module id no same width online effect, will cause dsp crash
        return;
    }

	usr_param_mem->module_ID = flow_id;
	usr_param_mem->offset = offset;
	usr_param_mem->bytes = size;
	usr_param_mem->param = 0;
	memcpy(usr_param_mem->payload, payload, size);
    //end flag
    *(short*)(usr_param_mem->payload + size) = -1;

    usr_param_mem = (usrparam_info_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(usr_param_mem));
    music_effect_send_dsp_sync_msg(data, cmd, &usr_param_mem, sizeof(usr_param_mem));
}

static int btmusic_effect_fadein(audio_processor_t *handle, music_postprocessor_data_t *data, int fade_time)
{
    btmusic_effect_param_t *effect_param = data->music_para;

	/** set fade time */
	effect_param->fade_in_time_ms = fade_time;
	effect_param->fade_out_time_ms = 0;

	/** enable fade in*/
	effect_param->fade_in_flag = 1;
	effect_param->fade_out_flag = 0;

	/** updata change flage*/
	effect_param->pp_change_flag = 1;
	return 0;
}

static int btmusic_effect_fadeout(audio_processor_t *handle, music_postprocessor_data_t *data, int fade_time)
{
    btmusic_effect_param_t *effect_param = data->music_para;

	/** set fade out time */
	effect_param->fade_in_time_ms = 0;
	effect_param->fade_out_time_ms = fade_time;

	/** enable fade out*/
	effect_param->fade_in_flag = 0;
	effect_param->fade_out_flag = 1;

	/** updata change flage*/
	effect_param->pp_change_flag = 1;
	return 0;
}

static void music_effect_wait_dsp_flush(music_postprocessor_data_t *data)
{
	/*int i = 0;
	btmusic_effect_param_t *effect_param = data->music_para;

	// updata change flage timeout time:300ms
	if (effect_param->dae_enable && effect_param->pp_enable) {
		while (effect_param->dae_change_flag || effect_param->pp_change_flag) {
            if(!data->dsp_player->player_mix) {
                break;
            }

			os_sleep(10);
			i++;
			if (!effect_param->dae_change_flag && !effect_param->pp_change_flag) {
				break;
			}

			if (i > 30) {
				SYS_LOG_ERR("dsp flush timeout music, flag: %d, %d", effect_param->dae_change_flag, effect_param->pp_change_flag);
				break;
			}
		}

	}
	return;*/
}

static void music_effect_update_param_by_volume(audio_processor_t *handle, music_postprocessor_data_t *data, int subtype, int volume_level, int volume_set, int update_mode)
{
	btmusic_effect_param_t *effect_param = data->music_para;
	media_effect_param_t param;
    int ret = 0;
	int MUSIC_EFFECT_PARAM_SIZE = effect_param->adt_msg_buffer_size;
	int nEffectType = 0;

	/** clear param info*/
	memset(&param, 0, sizeof(media_effect_param_t));
    if(data->external_effect_buffer && (update_mode != MEDIA_EFFECT_UPDATE_BY_INIT)) {
        return;
    }

    ret = audio_policy_get_effect_param(&param, MEDIA_EFFECT_TYPE_MUSIC, subtype,
        volume_level, effect_param->pp_input_sample_rate);
	nEffectType = 1;
    //if (param.size > sizeof(effect_param->dae_para_info_array)) { 
	if ((param.size+8) > MUSIC_EFFECT_PARAM_SIZE ) {
		SYS_LOG_ERR("effect param size is over size %d \n",
				MUSIC_EFFECT_PARAM_SIZE);
        return;
	}

	if ((0 == ret) && (param.ptr != data->effect_last_ptr)){
		//memcpy((void*)effect_param->dae_para_info_array, param.ptr, param.size);
		if (nEffectType && update_mode != MEDIA_EFFECT_UPDATE_BY_INIT){
			short *adt_msg_buffer = (short*)effect_param->adt_msg_buffer_addr_mcu;
			adt_msg_buffer[0] = 0x05;
			adt_msg_buffer[1] = param.size+8;
			memcpy((void*)(effect_param->adt_msg_buffer_addr_mcu+8), param.ptr, param.size);
			// nor music effect
			audio_policy_get_effect_param_aadt(&param, (void*)(effect_param->adt_msg_buffer_addr_mcu+8), subtype);
		}
		else{
			memcpy((void*)effect_param->adt_msg_buffer_addr_mcu, param.ptr, param.size);
			// nor music effect
			audio_policy_get_effect_param_aadt(&param, (void*)(effect_param->adt_msg_buffer_addr_mcu), subtype);
		}

		printk("dae_dump: param_size %d\n",param.size); 
		//print_buffer( (const void *)effect_param->dae_para_info_array, 2, 16, 8, 0);

        data->effect_last_ptr = param.ptr;
		effect_param->dae_para_info_len = param.size;
		effect_param->pp_pa_volume = volume_level;
		effect_param->dae_change_flag = 1;
#ifndef CONFIG_AUDIO_EFFECT_MUSIC_BYPASS
		effect_param->pp_enable = 1; 
#endif
		effect_param->adt_msg_buffer_info_len = param.size;
		if (update_mode != MEDIA_EFFECT_UPDATE_BY_INIT) {
            if(volume_set < 0) {
    			music_effect_send_dsp_sync_msg(data, DSP_CMD_PLAYER_SET_DAE_UPDATE_FLOW, NULL, 0);
            } else {
                svol_param_t svol;

                svol.level = volume_set;
                svol.mode = 1;
                music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_UPDATE_FLOW,
                    ADT_MUSIC_FLOW_TYPE_SVOL, SVOL_LEVEL_OFFSET, &svol, SVOL_LEVEL_SIZE);
            }
		}
	}
}

static int _music_postprocessor_initialize(audio_processor_t *handle, void *init_param)
{
	audio_postprocessor_init_param_t *post_initparam = init_param;
	music_postprocessor_data_t *data = NULL;
	struct dae_dspfunc_params dae_params;
    btmusic_effect_param_t *music_para;
    app_main_t *app_info;
	int vol;

    if(media_mem_get_cache_pool_size(DAE_PARAM, post_initparam->stream_type) < sizeof(btmusic_effect_param_t)) {
		return -ENOMEM;
	}

	data = &global_postprocessor_data;
    music_processor_refcnt++;
    handle->priv = data;

    if(music_processor_refcnt == 1) {
    	memset(data, 0, sizeof(music_postprocessor_data_t));

    	data->dsp_session = dsp_open_global_session(NULL);
    	if (!data->dsp_session) {
    		SYS_LOG_ERR("dsp_open_global_session failed");
    		goto err_out;
    	}

    	music_para = media_mem_get_cache_pool(DAE_PARAM, post_initparam->stream_type);
        memset(music_para, 0, sizeof(btmusic_effect_param_t));

		music_para->adt_msg_buffer_addr_mcu = POINTER_TO_UINT(media_mem_get_cache_pool(ADT_MSG_BUFFER, post_initparam->stream_type));
		music_para->adt_msg_buffer_addr_dsp = mcu_to_dsp_data_address(POINTER_TO_UINT(music_para->adt_msg_buffer_addr_mcu));
		music_para->adt_msg_buffer_size = media_mem_get_cache_pool_size(ADT_MSG_BUFFER, post_initparam->stream_type);
		SYS_LOG_INF("adt_msg_buffer_addr_dsp:0x%x adt_msg_buffer_addr_mcu:0x%x",
            music_para->adt_msg_buffer_addr_dsp, music_para->adt_msg_buffer_addr_mcu);

        app_info = (app_main_t*)dsp_session_get_app_info(data->dsp_session);
        data->dsp_player = &app_info->player;
        data->music_para = music_para;
    	data->stream_type = post_initparam->stream_type;
        data->format = post_initparam->format;
        data->external_effect_buffer = audio_effect_get_aadt_music_param_addr();
		data->external_effect_size = audio_effect_get_aadt_music_param_size();
        if(data->external_effect_buffer) {
            dsp_session_submit_command(data->dsp_session, DSP_CMD_PLAYER_SET_URGENT_FADE_TIME, 0, 0, 0, NULL);
        }

    	music_para->pp_input_channels = post_initparam->channels;
    	music_para->pp_input_block_size = 128;
    	music_para->pp_input_sample_rate =
    			get_sample_rate_hz(post_initparam->sample_rate);
    	music_para->pp_output_channels =  2;
    	music_para->pp_output_mode_config = L_R_NORMAL_MODE;
    	music_para->pp_change_flag = 1;
    	music_para->dae_switch_conf_info_addr_dsp = (void*)mcu_to_dsp_data_address(POINTER_TO_UINT(audio_policy_get_dae_switch_config()));

        vol = audio_system_get_current_volume(post_initparam->stream_type);
    	music_para->dae_x_p1_xx_vol = audio_policy_get_da_volume_dot2ch(post_initparam->stream_type, vol, 0);
    	music_para->dae_x_xx_p1_vol = audio_policy_get_da_volume_dot2ch(post_initparam->stream_type, vol, 1);

    	data->effect_sub_type = post_initparam->stream_effect;
    	music_effect_update_param_by_volume(handle, data, data->effect_sub_type, vol, -1, MEDIA_EFFECT_UPDATE_BY_INIT);

#ifndef CONFIG_AUDIO_EFFECT_MUSIC_BYPASS
    	music_para->pp_enable = 1;
#endif
    	music_para->dae_enable = 1;

        btmusic_effect_fadein(handle, data, 60);

    	/* apply dae */
    	dae_params.pbuf = mcu_to_dsp_data_address(POINTER_TO_UINT(music_para));
    	dae_params.pbufsz = sizeof(btmusic_effect_param_t);
        music_effect_send_dsp_sync_msg(data, DSP_CMD_PLAYER_SET_DAE, &dae_params, sizeof(dae_params));

        svol_param_t svol;
        svol.level = vol;
        svol.mode = 1;
        music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_SVOL, SVOL_LEVEL_OFFSET, &svol, SVOL_LEVEL_SIZE);
    } else {
        if(post_initparam->stream_type != AUDIO_STREAM_USOUND_LIVE_DOWN) {
            music_para = data->music_para;
            app_info = (app_main_t*)dsp_session_get_app_info(data->dsp_session);
            data->dsp_player = &app_info->player;
        	data->stream_type = post_initparam->stream_type;
            data->format = post_initparam->format;
        	data->effect_sub_type = post_initparam->stream_effect;
            data->external_effect_buffer = audio_effect_get_aset_param_addr();

            vol = audio_system_get_current_volume(post_initparam->stream_type);
        	music_para->dae_x_p1_xx_vol = audio_policy_get_da_volume_dot2ch(post_initparam->stream_type, vol, 0);
        	music_para->dae_x_xx_p1_vol = audio_policy_get_da_volume_dot2ch(post_initparam->stream_type, vol, 1);

        	music_effect_update_param_by_volume(handle, data, data->effect_sub_type, vol, vol, MEDIA_EFFECT_UPDATE_BY_SCENE);
        }
    }

	return 0;

err_out:
    _music_postprocessor_destroy(handle);
	return -ENOMEM;
}

static int _music_postprocessor_destroy(audio_processor_t *handle)
{
	music_postprocessor_data_t *data = handle->priv;

    music_processor_refcnt--;
	if (data->dsp_session && (music_processor_refcnt == 0)) {
		dsp_close_global_session(data->dsp_session);
        data->dsp_session = NULL;
	}

	return 0;
}

static int music_effect_dae_enable(audio_processor_t *handle, music_postprocessor_data_t *data, int enable)
{
    btmusic_effect_param_t *effect_param = data->music_para;

	if(enable){
		/** enable dae */
		effect_param->dae_enable = 1;
        effect_param->pp_enable = 1;

		/** updata change flage*/
		effect_param->dae_change_flag =1;
		effect_param->pp_change_flag = 1;
	}else{
		/** disable dae */
		effect_param->dae_enable = 0;
        effect_param->pp_enable = 0;

		effect_param->dae_change_flag =1;
		effect_param->pp_change_flag = 1;

	}

	SYS_LOG_INF("enable: %d\n", enable);
	return 0;
}

static void music_effect_update(audio_processor_t *handle, music_postprocessor_data_t *data, int size)
{
	btmusic_effect_param_t *effect_param = data->music_para;

	/** updata change flage timeout time:50ms*/
	if (effect_param->dae_enable) {
		SYS_LOG_INF("external_effect_buffer: %p size %d\n", data->external_effect_buffer, size);

		if (data->external_effect_buffer) {
            data->effect_last_ptr = data->external_effect_buffer;
			//memcpy((void*)effect_param->dae_para_info_array, data->external_effect_buffer,
			//		sizeof(effect_param->dae_para_info_array));
			memcpy((void*)effect_param->adt_msg_buffer_addr_mcu, data->external_effect_buffer,
					effect_param->adt_msg_buffer_size < size ? effect_param->adt_msg_buffer_size:size);
			effect_param->adt_msg_buffer_info_len = size;
		}
	}
}

static void music_user_effect_update(audio_processor_t *handle, music_postprocessor_data_t *data, user_geq_para_t *param)
{
    int eq_band_size = sizeof(geq_point_t) * param->band_num;
    music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_USER_GEQ, GEQ_PARA_OFFSET,
        param->eq_points_info, eq_band_size);
}

static void music_set_dynamic_eq(audio_processor_t *handle, music_postprocessor_data_t *data, user_deq_para_t *param)
{
    if((NULL == data) || (NULL == param)) {
        return;
    }

    int gain = param->band1_gain;
    if ((gain < -400) || (gain > 120)){
        SYS_LOG_ERR("%d", gain);
        return;
    }

    music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_DEQ, DEQ_GAIN_OFFSET,
        &gain, DEQ_GAIN_SIZE);
}

static void music_set_phase_degree(audio_processor_t *handle, music_postprocessor_data_t *data, int degree)
{
    if(NULL == data) {
        return;
    }

    if ((degree < 0) || (degree > 360)){
        SYS_LOG_ERR("%d", degree);
        return;
    }

    music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_PHASE_L, PHASE_ADJUST_DEGREE_OFFSET,
        &degree, PHASE_ADJUST_DEGREE_SIZE);
    music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_PHASE_R, PHASE_ADJUST_DEGREE_OFFSET,
        &degree, PHASE_ADJUST_DEGREE_SIZE);
}

static int music_effect_set_volume(audio_processor_t *handle, music_postprocessor_data_t *data, void *param)
{
	btmusic_effect_param_t *effect_param = data->music_para;
	int volume = (int)param;
    int volume_old = effect_param->pp_pa_volume;

	music_effect_wait_dsp_flush(data);

	effect_param->pp_pa_volume = volume;
	//effect_param->pp_da_volume = audio_policy_get_da_volume(data->stream_type, volume);
	//effect_param->dae_x_p1_xx_vol = audio_policy_get_da_volume_dot2ch(data->stream_type, volume, 0);
	//effect_param->dae_x_xx_p1_vol = audio_policy_get_da_volume_dot2ch(data->stream_type, volume, 1);
	//effect_param->pp_change_flag = 1;
	//ACT_LOG_ID_INF(ALF_STR_music_effect_set_volume__VOLUMED, 1, volume);
	//ACT_LOG_ID_INF(ALF_STR_music_effect_set_volume__PP_DA_VOLUMED, 1, effect_param->pp_da_volume);
	SYS_LOG_INF("%d, volume_old:%d", volume, volume_old);

    //update effect param and set old volume at the same time, and then update new volue, to avoid noise
	music_effect_update_param_by_volume(handle, data, data->effect_sub_type, volume, volume_old, MEDIA_EFFECT_UPDATE_BY_VOLUME);

    svol_param_t svol;
    svol.level = volume;
    svol.mode = 0;
    music_set_adt_module_flow_param(data, DSP_CMD_PLAYER_SET_DAE_USR_PARAM, ADT_MUSIC_FLOW_TYPE_SVOL, SVOL_LEVEL_OFFSET, &svol, SVOL_LEVEL_SIZE);

	return 1;
}

static int music_effect_set_sub_effect(audio_processor_t *handle, music_postprocessor_data_t *data, void *param)
{
	int sub_type = (int)param;
	btmusic_effect_param_t *effect_param = data->music_para;
    int volume = effect_param->pp_pa_volume;

	music_effect_wait_dsp_flush(data);

	data->effect_sub_type = sub_type;
	music_effect_update_param_by_volume(handle, data, sub_type, volume, volume, MEDIA_EFFECT_UPDATE_BY_SCENE);

	SYS_LOG_INF("type: %d", sub_type);
	return 1;
}

static int _music_postprocessor_get_parameter(audio_processor_t *handle,
            int pname, void *param, unsigned int psize)
{
	//music_postprocessor_data_t *data = handle->priv;
	//btmusic_effect_param_t *music_para = data->music_para;
    int ret = 0;

	switch (pname) {
	default:
		return -EINVAL;
	}

	return ret;
}

static int music_get_dae_support_modules(audio_processor_t *handle, music_postprocessor_data_t *data, void *param)
{
	if((NULL == data)) {
        return -1;
    }

    //dsp_session_submit_command(data->dsp_session, DSP_CMD_PLAYER_GET_DAE_SUPPORT_MODULES, 0, 0, 0, NULL);
	music_effect_send_dsp_sync_msg(data, DSP_CMD_PLAYER_GET_DAE_SUPPORT_MODULES, param, 0);

	return 0;
}

static int _music_postprocessor_set_parameter(audio_processor_t *handle,
			int pname, void *param, unsigned int psize)
{
	music_postprocessor_data_t *data = handle->priv;
	btmusic_effect_param_t *music_para = data->music_para;
    int ret = 0;

	switch (pname) {
	case MEDIA_EFFECT_EXT_SET_VOLUME:
        music_effect_set_volume(handle, data, param);
		break;
    case MEDIA_EFFECT_EXT_SET_SUBEFFECT:
        music_effect_set_sub_effect(handle, data, param);
        break;
    case MEDIA_EFFECT_EXT_SET_DEBUG_ADDR:
		data->external_effect_buffer = param;
		break;
	case MEDIA_EFFECT_EXT_SET_DAE_ENABLE:
        music_effect_dae_enable(handle, data, (int)param);
		break;
	case MEDIA_EFFECT_EXT_UPDATE_PARAM:
		{
            if(!data->external_effect_buffer) {
                dsp_session_submit_command(data->dsp_session, DSP_CMD_PLAYER_SET_URGENT_FADE_TIME, 0, 0, 0, NULL);
            }

        	data->external_effect_buffer = param;
			data->external_effect_size = psize;
			music_effect_update(handle, data, psize);
		}
		break;
    case MEDIA_EFFECT_EXT_UPDATE_USER_PARAM:
        music_user_effect_update(handle, data, (user_geq_para_t *)param);
        break;
    case MEDIA_EFFECT_EXT_SET_DYNAMIC_EQ_PARAM:
        music_set_dynamic_eq(handle, data, (user_deq_para_t *)param);
        break;
	case MEDIA_EFFECT_EXT_SET_PHASE_DEGREE_PARAM:
		music_set_phase_degree(handle, data, (int)param);
		break;
	case MEDIA_EFFECT_EXT_SET_DAE_OUTPUT_MODE:
#if 0
		printk("MEDIA_EFFECT_EXT_SET_DAE_OUTPUT_MODE %d  \n",(int)param);
		if(music_para->pp_output_mode_config != (int)param){
			music_para->pp_output_mode_config = (int)param;
			/** updata change flage*/
			music_para->dae_change_flag =1;
			music_para->pp_change_flag = 1;
		}
#endif
		break;
	case MEDIA_EFFECT_EXT_FADEIN:
		{
			int fade_in_time = (int)param;
			if(music_para->fade_in_flag){
				return 0;
			}
			music_effect_wait_dsp_flush(data);
			btmusic_effect_fadein(handle, data, fade_in_time);
		}
		break;

	case MEDIA_EFFECT_EXT_FADEOUT:
		{
			int fade_out_time = (int)param;
			if(music_para->fade_out_flag){
				return 0;
			}
			music_effect_wait_dsp_flush(data);
			btmusic_effect_fadeout(handle, data, fade_out_time);
		}
		break;

	case MEDIA_EFFECT_EXT_GET_SUPPORT_MODULES:
		music_get_dae_support_modules(handle, data, param);
		break;

	case MEDIA_EFFECT_EXT_SET_UPDATE_FLOW:
		music_effect_send_dsp_sync_msg(data, DSP_CMD_PLAYER_SET_DAE_UPDATE_FLOW, NULL, 0);
		break;

	case MEDIA_EFFECT_EXT_SET_ADT_USR_PARAM:
        music_set_adt_usr_effect_update(handle, (effect_set_user_params *)param);
        break;

	default:
		return -EINVAL;
	}

	return ret;
}

static int _music_postprocessor_process(audio_processor_t *handle)
{
    return 0;
}

const audio_processor_module_t music_postprocessor = {
	.id = MUSIC_POSTPROCESSOR_MODULE_ID,
	.version = MAKE_AUDIO_PROCESSOR_VERSION(0, 0, 1),
	.name = "Actions music postprocessor",
	.initialize = _music_postprocessor_initialize,
	.destroy = _music_postprocessor_destroy,
	.get_parameter = _music_postprocessor_get_parameter,
	.set_parameter = _music_postprocessor_set_parameter,
	.process = _music_postprocessor_process,
};

/*-------------------------------------------------------------------------------------------------*/

static int _uac_live_postprocessor_set_parameter(audio_processor_t *handle,
			int pname, void *param, unsigned int psize)
{
	music_postprocessor_data_t *data = handle->priv;

	switch (pname) {
	case MEDIA_EFFECT_EXT_SET_DAE_ENABLE:
        music_effect_dae_enable(handle, data, (int)param);
		break;

	default:
		break;
	}

	return 0;
}

const audio_processor_module_t uac_live_postprocessor = {
	.id = UAC_LIVE_POSTPROCESSOR_MODULE_ID,
	.version = MAKE_AUDIO_PROCESSOR_VERSION(0, 0, 1),
	.name = "Actions uac postprocessor",
	.initialize = _music_postprocessor_initialize,
	.destroy = _music_postprocessor_destroy,
	.get_parameter = NULL,
	.set_parameter = _uac_live_postprocessor_set_parameter,
	.process = NULL,
};

