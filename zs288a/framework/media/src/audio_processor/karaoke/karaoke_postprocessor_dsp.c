/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <dsp_hal.h>
#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include <media_service.h>
#include "../audio_processor_inner.h"
#include "media_service_inner.h"
#include "audio_effect.h"
#include "media_mem.h"

typedef struct karaoke_processor_data {
	uint8_t stream_type;
    uint8_t format;
	struct dsp_session *dsp_session;
    app_karaoke_t *dsp_karaoke;

	karaoke_effect_param_t *karaoke_para;
    void *external_karaoke_effect_buffer;
    uint8_t effect_sub_type;
	u16_t external_effect_size;

    guitar_effect_param_t *guitar_para;
    void *external_guitar_effect_buffer;

#ifdef CONFIG_SUPPORT_ENERGY
    dsp_energy_params_t *energy_param;
    struct dsp_session_buf *session_energy;
#endif //CONFIG_SUPPORT_ENERGY
} karaoke_processor_data_t;


static karaoke_processor_data_t global_karaoke_processor_data;

static const mse_set_info_t mse_set_info[MSE_PARAM_MAX] =
{
    //MSE_REVERB_WET_RATIO              reverb 湿声增益, 范围-720~120, default: -31
	{ADT_KARAOKE_FLOW_TYPE_REVERB, REVERB_WET_RATIO_SIZE, REVERB_WET_RATIO_OFFSET, -720, 120},
    //MSE_REVERB_LOW_FRE_TIME           reverb 低频混响时间, LowBand Ratio, 10~200, default: 100.
	{ADT_KARAOKE_FLOW_TYPE_REVERB, REVERB_LBAND_RATIO_SIZE, REVERB_LBAND_RATIO_OFFSET, 10, 200},
    //MSE_REVERB_MID_FRE_TIME           reverb 中频混响时间, MidBandRT60, 40~500, default: 120.
	{ADT_KARAOKE_FLOW_TYPE_REVERB, REVERB_MID_FRE_TIME_SIZE, REVERB_MID_FRE_TIME_OFFSET, 40, 500},
 	//MSE_REVERB_HIGH_FRE_TIME          reverb 高频混响时间, HighBand Ratio, 10~200, default:50.
	{ADT_KARAOKE_FLOW_TYPE_REVERB, REVERB_HBAND_RATIO_SIZE, REVERB_HBAND_RATIO_OFFSET, 10, 200},

    //MSE_ECHO_DELAY_TIME               echo 延迟时间, 范围0~300, default: 200
	{ADT_KARAOKE_FLOW_TYPE_ECHO, ECHO_DELAY_TIME_SIZE, ECHO_DELAY_TIME_OFFSET, 0, 300},
 	//MSE_WET_ECHO_GAIN                 echo 回声增益, 范围-720~50, default: 0, offset 34
	{ADT_KARAOKE_FLOW_TYPE_ECHO, ECHO_WET_GAIN_SIZE, ECHO_WET_GAIN_OFFSET, -720, 50},

    //MSE_REVERB_DRY_GAIN               干声增益, 范围:-720~200, default: 0
	{ADT_KARAOKE_FLOW_TYPE_REVERB_DRY_GAIN, DGAIN_GAIN_SIZE, DGAIN_GAIN_OFFSET, -720, 200},
    //MSE_MIC_OUT_GAIN                  输出增益, 范围:-720~200, default: 0
	{ADT_KARAOKE_FLOW_TYPE_MIC_OUT_GAIN, DGAIN_GAIN_SIZE, DGAIN_GAIN_OFFSET, -720, 200},
    //MSE_MIC_IN_GAIN                   输入增益, 范围:-720~300, default: 0
	{ADT_KARAOKE_FLOW_TYPE_MIC_IN_GAIN, DGAIN_GAIN_SIZE, DGAIN_GAIN_OFFSET, -720, 300},
    //MSE_MODFIY_TONE_COEF              变调系数, 范围:-64~64, default: 0
	{ADT_KARAOKE_FLOW_TYPE_PITCH_SHIFTER, PITCH_FACTOR_SIZE, PITCH_FACTOR_OFFSET, -64, 64},

    //MSE_ECHO_DECAY              	    echo 衰减比例, 范围1~100, default: 50
	{ADT_KARAOKE_FLOW_TYPE_ECHO, ECHO_DECAY_SIZE, ECHO_DECAY_OFFSET, 1, 100},
};

/*static const gse_set_info_t gse_set_info[GSE_PARAM_MAX] =
{
	{333, -720, 200}, 	//GSE_GUITAR_OUT_GAIN              输出增益, 范围:-720~200, default: 0, offset 333
	{334, -720, 300}, 	//GSE_GUITAR_IN_GAIN               输入增益, 范围:-720~200, default: 0, offset 334
	{106, -120, 120},  	//GSE_EQ_GAIN1                     EQ增益, 范围:-120~120, default: 0, offset 106
	{110, -120, 120},   	//GSE_EQ_GAIN2                     EQ增益, 范围:-120~120, default: 0, offset 110
};*/

static int _karaoke_processor_destroy(audio_processor_t *handle);
static int _effect_set_mic_save_dae_tmp_flow(audio_processor_t *handle, karaoke_processor_data_t *data, void *param);

static int mic_effect_send_dsp_sync_msg(karaoke_processor_data_t *data, int cmd, void *param, int len)
{
	if((NULL == data)) {
        return -1;
    }
    if((cmd == DSP_CMD_KARAOKE_SET_MIC_USR_PARAM) && data->external_karaoke_effect_buffer) {
        return -1;
    }

	os_sem sem;  
	os_sem_init(&sem, 0, 1); 
	dsp_session_submit_command(data->dsp_session, cmd, 0, param, len, &sem);

	if (media_service_long_time_wait(&sem, 1000)) {
		SYS_LOG_ERR("cmd %d timeout", cmd);
		return -1;
	}

	SYS_LOG_INF("cmd %d", cmd);
	return 0;
}

#if 0
static void karaoke_set_adt_usr_effect_update(audio_processor_t *handle, effect_set_user_params *param)
{
    karaoke_processor_data_t *data = handle->priv;
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->karaoke_para->adt_msg_buffer_addr_mcu;

    if(NULL == usr_param_mem) {
        return;
    }

	if (param->info_size > 128) {
		SYS_LOG_INF("info_size > 128 bytes\n");
		return;
	}

    memcpy(usr_param_mem, param->info_buf, param->info_size);
    usr_param_mem = (usrparam_info_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(usr_param_mem));
    mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_USR_PARAM, &usr_param_mem, sizeof(usr_param_mem));
}
#endif

static void karaoke_set_adt_module_flow_param(karaoke_processor_data_t *data, adt_karaoke_flow_type_e type, short offset, void *payload, int size)
{ 
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->karaoke_para->adt_msg_buffer_addr_mcu;
	int flow_id = audio_policy_get_adt_karaoke_flow_id(type);

	if ((NULL == usr_param_mem) || (flow_id < 0) || ((sizeof(usrparam_info_t) + size) > 128)) {
        SYS_LOG_ERR("id:%d, size:%d, usr_param_mem:%p", flow_id, size, usr_param_mem);
        return;
	}
    if(data->external_karaoke_effect_buffer) {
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
    mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_USR_PARAM, &usr_param_mem, sizeof(usr_param_mem));
}

static int karaoke_get_adt_module_flow_param(karaoke_processor_data_t *data, adt_karaoke_flow_type_e type, short offset, void *payload, int size)
{ 
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->karaoke_para->adt_msg_buffer_addr_mcu;
	int flow_id = audio_policy_get_adt_karaoke_flow_id(type);

	memset(payload, 0, size);
	if ((NULL == usr_param_mem) || (flow_id < 0) || ((sizeof(usrparam_info_t) + size) > 128)) {
        SYS_LOG_ERR("id:%d, size:%d, usr_param_mem:%p", flow_id, size, usr_param_mem);
        return -1;
	}

	usr_param_mem->module_ID = flow_id;
	usr_param_mem->offset = offset;
	usr_param_mem->bytes = size;
	usr_param_mem->param = 0;
    memcpy(&usr_param_mem->payload[0], payload, size);

    usr_param_mem = (usrparam_info_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(usr_param_mem));
    int ret = mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_GET_MIC_USR_PARAM, &usr_param_mem, sizeof(usr_param_mem));
    if(ret == 0) {
        usr_param_mem = (usrparam_info_t *)data->karaoke_para->adt_msg_buffer_addr_mcu;
        memcpy(payload, &usr_param_mem->payload[0], size);
    }
    return ret;
}

static void karaoke_update_all_user_adt_param(karaoke_processor_data_t *data)
{
    usrparam_info_t *usr_param_mem = (usrparam_info_t *)data->karaoke_para->adt_msg_buffer_addr_mcu;
    int total_size = 0;
    int ret = 0;
    int val;
    mse_param_e id;
    int flow_id;

    if (NULL == usr_param_mem) {
        return;
    }

	for(id = 0; id<MSE_PARAM_MAX; id++) {
        ret = audio_effect_policy_get_mse_user_info(id, &val);
        if(ret < 0) {
            continue;
        }

    	flow_id = audio_policy_get_adt_karaoke_flow_id(mse_set_info[id].flow_type);
        total_size += sizeof(usrparam_info_t) + mse_set_info[id].size;
    	if ((flow_id < 0)
            || ((total_size + sizeof(short)) > data->karaoke_para->adt_msg_buffer_size)) {
            continue;
    	}

        printk("update id %d value: %d\n", id, val);
    	usr_param_mem->module_ID = flow_id;
    	usr_param_mem->offset = mse_set_info[id].offset;
    	usr_param_mem->bytes = mse_set_info[id].size;
    	usr_param_mem->param = 0;
    	memcpy(usr_param_mem->payload, &val, mse_set_info[id].size);

        //end flag
        usr_param_mem = (usrparam_info_t *)((char*)usr_param_mem + sizeof(usrparam_info_t) + mse_set_info[id].size);
        usr_param_mem->module_ID = -1;
	}

    if(total_size) {
        //printk("sssssss line=%d, func=%s\n", __LINE__, __func__);
        usr_param_mem = (usrparam_info_t*)data->karaoke_para->adt_msg_buffer_addr_dsp;
        mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_USR_PARAM, &usr_param_mem, sizeof(usr_param_mem));
    }
}

static void _karaoke_effect_wait_dsp_flush(karaoke_processor_data_t *data)
{
	/*int i = 0;
	karaoke_effect_param_t *effect_param = data->karaoke_para;

	// updata change flage timeout time:300ms
	if (effect_param->mse_enable) {
		while (effect_param->mse_change_flag || effect_param->kk_change_flag) {
			os_sleep(2);
			i++;
			if (!effect_param->mse_change_flag && !effect_param->kk_change_flag) {
				break;
			}

			if (i > 6) {
				SYS_LOG_ERR("dsp flush timeout, flag: %d, %d", effect_param->mse_change_flag, effect_param->kk_change_flag);
				break;
			}
		}

	}*/
}

static void _mic_effect_update_param_by_volume(audio_processor_t *handle, karaoke_processor_data_t *data, int subtype, int volume_level, int update_mode)
{
    karaoke_effect_param_t *karaoke_para = data->karaoke_para;
	int MIC_EFFECT_PARAM_SIZE = karaoke_para->adt_msg_buffer_size;//sizeof(karaoke_para->mse_para_info_array);
	media_effect_param_t param;
    mixer_param_t mixer_param;

	/** clear param info*/
	memset(&param, 0, sizeof(media_effect_param_t));
    if(data->external_karaoke_effect_buffer && (update_mode != MEDIA_EFFECT_UPDATE_BY_INIT)) {
        return;
    }

	SYS_LOG_INF("subtype %d", subtype);
	/** find effect param */
	if (!audio_policy_get_mic_param(&param, subtype, volume_level, 48000)) {
		/** copy audio effect to dsp*/
		if (param.size > MIC_EFFECT_PARAM_SIZE) {
			SYS_LOG_ERR("effect param size is over size %d \n",
					MIC_EFFECT_PARAM_SIZE);
		}else {
			//memcpy((void*)karaoke_para->mse_para_info_array, param.ptr, param.size);
			memcpy((void*)karaoke_para->adt_msg_buffer_addr_mcu, param.ptr, param.size);
			// nor mic effect
			audio_policy_get_mic_param_aadt(&param, (void*)karaoke_para->adt_msg_buffer_addr_mcu);

			//printk("mse_dump: param_size %d\n",param.size);
			//print_buffer( (const void *)karaoke_para->mse_para_info_array, 2, 16, 8, 0);

			audio_effect_policy_get_mixer_param(1, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->mic_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->mic_mixer_secondary_ratio = mixer_param.s_percent;

			audio_effect_policy_get_mixer_param(2, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->guitar_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->guitar_mixer_secondary_ratio = mixer_param.s_percent;

			audio_effect_policy_get_mixer_param(3, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->record_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->record_mixer_secondary_ratio = mixer_param.s_percent;

            audio_effect_policy_get_mixer_param(4, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->uac_download_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->uac_download_mixer_secondary_ratio = mixer_param.s_percent;

            audio_effect_policy_get_mixer_param(5, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->uac_upload_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->uac_upload_mixer_secondary_ratio = mixer_param.s_percent;

            audio_effect_policy_get_mixer_param(6, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->record_uac_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->record_uac_mixer_secondary_ratio = mixer_param.s_percent;

            audio_effect_policy_get_mixer_param(7, (u8_t*)&mixer_param, sizeof(mixer_param));
            karaoke_para->monitor_mixer_primary_ratio = mixer_param.m_percent;
            karaoke_para->monitor_mixer_secondary_ratio = mixer_param.s_percent;
		}

		karaoke_para->mse_para_info_len = param.size;
		karaoke_para->adt_msg_buffer_info_len = param.size;
		karaoke_para->mse_change_flag = 1;
		karaoke_para->kk_change_flag = 1;
		if (update_mode != MEDIA_EFFECT_UPDATE_BY_INIT) {
			mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_UPDATE_FLOW, NULL, 0);
            karaoke_update_all_user_adt_param(data);
		}
	}
}

static void _guitar_freq_cut_param_update(audio_processor_t *handle, karaoke_processor_data_t *data, void *param, int size)
{
	//int i = 0;
    guitar_effect_param_t *effect_param = data->guitar_para;
    freq_cut_param_t *fc = (freq_cut_param_t*)param;

    if(!effect_param || !param || (size != sizeof(freq_cut_param_t))) {
        return;
    }

	if (!effect_param->gse_enable) {
        return;
	}

	/*while (effect_param->fc_change_flag) {
		os_sleep(2);
		i++;
		if ((!effect_param->fc_change_flag) || (i > 6)) {
			break;
		}
	}*/

	effect_param->fc_h = fc->fc_h;
    effect_param->fc_l = fc->fc_l;
    effect_param->fc_enable = fc->enable;
	effect_param->fc_change_flag = 1;
    SYS_LOG_INF("guitar fc: %d, %d", fc->fc_h, fc->fc_l);
}

static void _guitar_effect_update_param(audio_processor_t *handle, karaoke_processor_data_t *data)
{
    /*guitar_effect_param_t *guitar_para = data->guitar_para;
	media_effect_param_t param;

	// clear param info
	memset(&param, 0, sizeof(media_effect_param_t));

	// find effect param
	if (!audio_policy_get_guitar_param(&param)) {
		/// copy audio effect to dsp
		if (param.size > sizeof(guitar_para->gse_para_info_array)) {
			SYS_LOG_ERR("effect param size is over size %d \n", sizeof(guitar_para->gse_para_info_array));
		}else {
			if (!data->external_guitar_effect_buffer) {
				memcpy((void*)guitar_para->gse_para_info_array, param.ptr, param.size);
				//printk("mse_dump: param_size %d\n",param.size);
			}else {
				memcpy((void*)guitar_para->gse_para_info_array, data->external_guitar_effect_buffer, param.size);
			}
		}

		guitar_para->gse_para_info_len = param.size;
		guitar_para->gse_change_flag = 1;
		guitar_para->kk_change_flag = 1;
	}

    if(!audio_policy_get_guitar_freq_cut_param(&param)) {
        _guitar_freq_cut_param_update(handle, data, param.ptr, param.size);
    } else {
        //set default value
        guitar_para->fc_h = 1000;
        guitar_para->fc_l = 1000;
    	guitar_para->fc_change_flag = 1;
    }*/
}

static int _karaoke_mic_effect_initialize(audio_processor_t *handle, karaoke_processor_data_t *data)
{
	struct mse_dspfunc_params mse_params;
    karaoke_effect_param_t *karaoke_para;

    if(media_mem_get_cache_pool_size(KARAOKE_MSE_PARAM, data->stream_type) < sizeof(karaoke_effect_param_t)) {
		return -ENOMEM;
	}

	karaoke_para = media_mem_get_cache_pool(KARAOKE_MSE_PARAM, data->stream_type);
    memset(karaoke_para, 0, sizeof(karaoke_effect_param_t));

	karaoke_para->adt_msg_buffer_addr_mcu = POINTER_TO_UINT(media_mem_get_cache_pool(ADT_MSG_BUFFER, data->stream_type));
	karaoke_para->adt_msg_buffer_addr_dsp = mcu_to_dsp_data_address(POINTER_TO_UINT(karaoke_para->adt_msg_buffer_addr_mcu));
	karaoke_para->adt_msg_buffer_size = media_mem_get_cache_pool_size(ADT_MSG_BUFFER, data->stream_type);
	printk("adt_msg_buffer_addr init 0x%x\n", karaoke_para->adt_msg_buffer_addr_dsp);

    data->karaoke_para = karaoke_para;
    data->external_karaoke_effect_buffer = audio_effect_get_aadt_param_addr();
    data->effect_sub_type = audio_effect_policy_get_mse_sub_type();

	_mic_effect_update_param_by_volume(handle, data, data->effect_sub_type, 31, MEDIA_EFFECT_UPDATE_BY_INIT);
	karaoke_para->kk_input_sample_rate = 48000;
	karaoke_para->kk_change_flag = 1;
	karaoke_para->mse_change_flag = 1;

#ifndef CONFIG_AUDIO_EFFECT_MIC_BYPASS
	karaoke_para->mse_enable = audio_effect_policy_get_open_effect();
#endif

	/* apply dae */
	mse_params.pbuf = mcu_to_dsp_data_address(POINTER_TO_UINT(karaoke_para));
	mse_params.pbufsz = sizeof(karaoke_effect_param_t);
    mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_PARAM, &mse_params, sizeof(mse_params));
    karaoke_update_all_user_adt_param(data);
	return 0;
}

static int _karaoke_guitar_initialize(audio_processor_t *handle, karaoke_processor_data_t *data)
{
	struct gse_dspfunc_params gse_params;
    guitar_effect_param_t *guitar_para;

    if(media_mem_get_cache_pool_size(GUITAR_MSE_PARAM, data->stream_type) < sizeof(guitar_effect_param_t)) {
		return -ENOMEM;
	}

	guitar_para = media_mem_get_cache_pool(GUITAR_MSE_PARAM, data->stream_type);
    //init guitar_para except mse_para_info_array
    //memset(guitar_para, 0, offsetof(guitar_effect_param_t, gse_para_info_array));

    data->guitar_para = guitar_para;
    data->external_guitar_effect_buffer = NULL;

	guitar_para->kk_input_sample_rate = 48000;
#ifndef CONFIG_AUDIO_EFFECT_GUITAR_BYPASS
	guitar_para->gse_enable = 1;
#endif

	_guitar_effect_update_param(handle, data);
	guitar_para->kk_change_flag = 1;
	guitar_para->gse_change_flag = 1;

	/* apply dae */
	gse_params.pbuf = mcu_to_dsp_data_address(POINTER_TO_UINT(guitar_para));
	gse_params.pbufsz = sizeof(guitar_effect_param_t);
    dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_SET_GUITAR_PARAM, 0, &gse_params, sizeof(gse_params), NULL);
	return 0;
}

static int _karaoke_energy_initialize(audio_processor_t *handle, karaoke_processor_data_t *data)
{
#ifdef CONFIG_SUPPORT_ENERGY
	dsp_energy_params_t *energy_params;

    if(media_mem_get_cache_pool_size(ENERGY_PARAMS, data->stream_type) < sizeof(lte_param_t)) {
		return -ENOMEM;
	}
    if(media_mem_get_cache_pool(ENERGY_BUFFER, data->stream_type) == NULL) {
		return -ENOMEM;
	}

	data->energy_param = media_mem_get_cache_pool(ENERGY_PARAMS, data->stream_type);
    memset(data->energy_param, 0, sizeof(lte_param_t));

	data->session_energy = dsp_session_buf_init(data->dsp_session,
		media_mem_get_cache_pool(ENERGY_BUFFER, data->stream_type),
		media_mem_get_cache_pool_size(ENERGY_BUFFER, data->stream_type));
	if (!data->session_energy) {
		SYS_LOG_ERR("dsp_session_energy_alloc failed");
		return -ENOMEM;
	}

	data->energy_param->energy_buf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(data->session_energy));
	energy_params = (dsp_energy_params_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(data->energy_param));

    dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_SET_ENERGY_PARAM, 0, &energy_params, sizeof(energy_params), NULL);
    printk("karaoke energy inited\n");
#endif // CONFIG_SUPPORT_ENERGY

	return 0;
}

static int _karaoke_processor_initialize(audio_processor_t *handle, void *init_param)
{
    audio_postprocessor_init_param_t *post_initparam = init_param;
	karaoke_processor_data_t *data;
    app_main_t *app_info;
    int ret;

	data = &global_karaoke_processor_data;
	memset(data, 0, sizeof(*data));

	data->dsp_session = dsp_open_global_session(NULL);
	if (!data->dsp_session) {
		SYS_LOG_ERR("dsp_open_global_session failed");
		goto err_out;
	}

    app_info = (app_main_t*)dsp_session_get_app_info(data->dsp_session);
    data->dsp_karaoke = &app_info->karaoke;
	data->stream_type = post_initparam->stream_type;
    data->format = post_initparam->format;

	ret = _karaoke_mic_effect_initialize(handle, data);
    if (ret) {
		SYS_LOG_ERR("init mic effect failed");
	}

    ret = _karaoke_guitar_initialize(handle, data);
    if (ret) {
		SYS_LOG_ERR("init guitar effect failed");
	}

    _karaoke_energy_initialize(handle, data);

	handle->priv = data;
	return 0;

err_out:
    _karaoke_processor_destroy(handle);
	return -ENOMEM;
}

static int _karaoke_processor_destroy(audio_processor_t *handle)
{
	karaoke_processor_data_t *data = handle->priv;

	if (data->dsp_session) {
		dsp_close_global_session(data->dsp_session);
        data->dsp_session = NULL;
	}

#ifdef CONFIG_SUPPORT_ENERGY
	if (data->session_energy) {
		dsp_session_buf_destroy(data->session_energy);
		data->session_energy = NULL;
	}
#endif // CONFIG_SUPPORT_ENERGY

    return 0;
}

static int _mic_effect_set_mse_param(audio_processor_t *handle, karaoke_processor_data_t *data, mse_set_param_t *mse_user_p)
{
	int ret = 0;
    int val;
    mse_param_e id;

	karaoke_effect_param_t *mic_param = data->karaoke_para;
	if(!mic_param || data->external_karaoke_effect_buffer){
		ret = -2;
        goto EXIT;
	}

	if(mse_user_p->id < ARRAY_SIZE(mse_set_info)) {
        id = mse_user_p->id;
        ret = audio_effect_policy_get_mse_user_info(id, &val);
        if(ret < 0) {
            ret = karaoke_get_adt_module_flow_param(data,
                mse_set_info[id].flow_type, mse_set_info[id].offset, &val, mse_set_info[id].size);
            printk("module %d default value: %d, ret: %d\n", id, val, ret);
        }

		val += mse_user_p->increase;
		if(val > mse_set_info[mse_user_p->id].max){
			val = mse_set_info[mse_user_p->id].max;
		}else if(val < mse_set_info[mse_user_p->id].min){
			val = mse_set_info[mse_user_p->id].min;
		}

		mse_user_p->val = val;
		audio_effect_policy_set_mse_user_info(mse_user_p->id, val);
        karaoke_set_adt_module_flow_param(data,
                mse_set_info[id].flow_type, mse_set_info[id].offset, &val, mse_set_info[id].size);
		printk("set_mse_param: [%d] = %d\n", mse_user_p->id, val);
	}else{
		ret = -3;
	}

EXIT:
	mse_user_p->result = ret;
	return ret;
}

static void _mic_effect_update(audio_processor_t *handle, karaoke_processor_data_t *data, int size)
{
	karaoke_effect_param_t *effect_param = data->karaoke_para;

	//if(audio_policy_get_input_support_dsp_mix(data->stream_type)){
		/** updata change flage timeout time:50ms*/
		if (effect_param->mse_enable) {
			if (data->external_karaoke_effect_buffer) {
				//memcpy((void*)effect_param->mse_para_info_array, data->external_karaoke_effect_buffer,
				//		sizeof(effect_param->mse_para_info_array));
				memcpy((void*)effect_param->adt_msg_buffer_addr_mcu, data->external_karaoke_effect_buffer,
						effect_param->adt_msg_buffer_size < size ? effect_param->adt_msg_buffer_size:size);
				effect_param->adt_msg_buffer_info_len = size;
			}
		}
	//}
	return;
}

static int _mic_effect_set_sub_effect(audio_processor_t *handle, karaoke_processor_data_t *data, void *param)
{
	int sub_type = (int)param;
	karaoke_effect_param_t *mic_param = data->karaoke_para;

	_karaoke_effect_wait_dsp_flush(data);

	data->effect_sub_type = sub_type;
	_mic_effect_update_param_by_volume(handle, data, sub_type, mic_param->kk_volume_0, MEDIA_EFFECT_UPDATE_BY_SCENE);
	return 1;
}

static int _guitar_effect_set_gse_param(audio_processor_t *handle, karaoke_processor_data_t *data, gse_set_param_t * gse_user_p)
{
	int ret = 0;
	/*guitar_effect_param_t *guitar_param = data->guitar_para;

	if(!guitar_param || data->external_guitar_effect_buffer){
		ret = -2;
	}

	s16_t* gse_ptr = (s16_t*)guitar_param->gse_para_info_array;

	if(gse_user_p->id < ARRAY_SIZE(gse_set_info))
	{
		s16_t* param_ptr = gse_ptr + gse_set_info[gse_user_p->id].offset;

		(*param_ptr) += gse_user_p->increase;

		if(*param_ptr > gse_set_info[gse_user_p->id].max){
			*param_ptr = gse_set_info[gse_user_p->id].max;
		}else if(*param_ptr < gse_set_info[gse_user_p->id].min){
			*param_ptr = gse_set_info[gse_user_p->id].min;
		}

		gse_user_p->val = *param_ptr;

		guitar_param->gse_change_flag = 1;
		guitar_param->kk_change_flag = 1;

//		audio_effect_policy_set_gse_user_info(gse_user_p->id, *param_ptr);
		printk("set_gse_param: [%d] = %d\n", gse_user_p->id, *param_ptr);
	}else{
		ret = -1;
	}

	gse_user_p->result = ret;*/

	return ret;
}

static void _guitar_effect_update(audio_processor_t *handle, karaoke_processor_data_t *data)
{
	/*int i = 0;
    guitar_effect_param_t *effect_param = data->guitar_para;

	// updata change flage timeout time:50ms
	if (effect_param->gse_enable) {
		while (effect_param->gse_change_flag) {
			os_sleep(2);
			i++;
			if ((!effect_param->gse_change_flag) || (i > 6)) {
				break;
			}
		}

        printk("gse param update, flag: %d gse_para_info:%p\n", effect_param->gse_change_flag, effect_param->gse_para_info_array);
		if (data->external_guitar_effect_buffer) {
			memcpy((void*)effect_param->gse_para_info_array, data->external_guitar_effect_buffer,
					sizeof(effect_param->gse_para_info_array));
		}else{
			audio_effect_policy_update_guitar_user_eq(effect_param->gse_para_info_array);
		}

		effect_param->gse_change_flag = 1;
	}*/
	return;
}

static int _effect_f_energy_set(audio_processor_t *handle, karaoke_processor_data_t *data, effect_f_energy_set_t *f_energy_set)
{
#ifdef CONFIG_SUPPORT_ENERGY
    lte_param_t *lte_param;
	dsp_energy_params_t *energy_params;

    if(NULL == data->energy_param) {
        return -1;
    }

    lte_param = &data->energy_param->lte_param;

	/* freq domain(band mode) setting */
	lte_param->f_c[0] = f_energy_set->f_band_energy_f0;
	lte_param->f_c[1] = f_energy_set->f_band_energy_f1;
	lte_param->f_c[2] = f_energy_set->f_band_energy_f2;
	lte_param->f_c[3] = f_energy_set->f_band_energy_f3;
	lte_param->f_c[4] = f_energy_set->f_band_energy_f4;
	lte_param->f_c[5] = f_energy_set->f_band_energy_f5;
	lte_param->f_c[6] = f_energy_set->f_band_energy_f6;
	lte_param->f_c[7] = f_energy_set->f_band_energy_f7;
	lte_param->f_c[8] = f_energy_set->f_band_energy_f8;
	lte_param->f_c[9] = f_energy_set->f_band_energy_f9;

    lte_param->lteprocess_input_sample_rate = 48000;
	lte_param->duration_ms = f_energy_set->f_band_energy_timewindow_ms;
    lte_param->num_band = f_energy_set->f_band_energy_num;
    lte_param->Freqwidth_perband = f_energy_set->f_band_bandwidth;

    //enable lteprocess
    lte_param->lteprocess_enable = 1;
    //time energy caculation enable
    lte_param->TimeDomainEnergy_enable = f_energy_set->t_energy_en;
    //MultiFreqBandEnergy
    lte_param->MultiFreqBandEnergy_enable = f_energy_set->f_band_energy_en;

	energy_params = (dsp_energy_params_t*)mcu_to_dsp_data_address(POINTER_TO_UINT(data->energy_param));
    dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_SET_ENERGY_PARAM, 0, &energy_params, sizeof(energy_params), NULL);
#endif // CONFIG_SUPPORT_ENERGY

	return 0;
}

static int _effect_get_mic_support_modules(audio_processor_t *handle, karaoke_processor_data_t *data, void *param)
{
	if((NULL == data)) {
        return -1;
    }

    //dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_GET_MIC_SUPPORT_MODULES, 0, 0, 0, NULL);
	mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_GET_MIC_SUPPORT_MODULES, param, 0);

	return 0;
}

static int _effect_set_mic_save_dae_tmp_flow(audio_processor_t *handle, karaoke_processor_data_t *data, void *param)
{
	if((NULL == data)) {
        return -1; 
    }

    //dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_SET_MIC_UPDATE_FLOW, 0, 0, 0, NULL);

	os_sem sem;  
	os_sem_init(&sem, 0, 1); 
	dsp_session_submit_command(data->dsp_session, DSP_CMD_KARAOKE_SET_MIC_SAVE_DAE_TMP_FLOW, 0, 0, 0, &sem);

	if (media_service_long_time_wait(&sem, 1000)) {
		SYS_LOG_ERR("save dae tmp flow timeout"); 
		return -1;
	}

	printk("_effect_set_mic_save_dae_tmp_flow\n");   

	return 0; 
}

static void _karaoke_update_mixer_params(karaoke_effect_param_t *karaoke_para, uint32_t index, mixer_param_t *mixer_param)
{
    //1: mic_mixer
    //2: guitar_mixer
    //3: record_mixer
    //4: uac_download_mixer
    //5: uac_upload_mixer
    //6: record_uac_mixer
    //7: monitor_mixer
    switch(index) {
    case 1:
		karaoke_para->mic_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->mic_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("mic mar %d, slr %d\n", karaoke_para->mic_mixer_primary_ratio, karaoke_para->mic_mixer_secondary_ratio);
        break;
    case 2:
        karaoke_para->guitar_mixer_primary_ratio = mixer_param->m_percent;
        karaoke_para->guitar_mixer_secondary_ratio = mixer_param->s_percent;
        SYS_LOG_INF("guitar mar %d, slr %d\n", karaoke_para->guitar_mixer_primary_ratio, karaoke_para->guitar_mixer_secondary_ratio);
        break;
    case 3:
		karaoke_para->record_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->record_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("rec mar %d, slr %d\n", karaoke_para->record_mixer_primary_ratio, karaoke_para->record_mixer_secondary_ratio);
        break;
    case 4:
		karaoke_para->uac_download_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->uac_download_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("uacd mar %d, slr %d\n", karaoke_para->uac_download_mixer_primary_ratio, karaoke_para->uac_download_mixer_secondary_ratio);
        break;
    case 5:
		karaoke_para->uac_upload_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->uac_upload_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("uacu mar %d, slr %d\n", karaoke_para->uac_upload_mixer_primary_ratio, karaoke_para->uac_upload_mixer_secondary_ratio);
        break;
    case 6:
		karaoke_para->record_uac_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->record_uac_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("rec uac mar %d, slr %d\n", karaoke_para->record_uac_mixer_primary_ratio, karaoke_para->record_uac_mixer_secondary_ratio);
        break;
    case 7:
		karaoke_para->monitor_mixer_primary_ratio = mixer_param->m_percent;
		karaoke_para->monitor_mixer_secondary_ratio = mixer_param->s_percent;
		SYS_LOG_INF("moni mar %d, slr %d\n", karaoke_para->monitor_mixer_primary_ratio, karaoke_para->monitor_mixer_secondary_ratio);
        break;
    default:
        break;
    }

}

static void karaoke_user_effect_update(audio_processor_t *handle, karaoke_processor_data_t *data, user_geq_para_t *param)
{
    int eq_band_size = sizeof(geq_point_t) * param->band_num;

    karaoke_set_adt_module_flow_param(data, ADT_KARAOKE_FLOW_TYPE_USER_GEQ, GEQ_PARA_OFFSET,
        param->eq_points_info, eq_band_size);
}

static int _karaoke_processor_get_parameter(audio_processor_t *handle,
            int pname, void *param, unsigned int psize)
{
	karaoke_processor_data_t *data = handle->priv;
	karaoke_effect_param_t *karaoke_para = data->karaoke_para;

	switch (pname) {
	case MEDIA_MIC_EFFECT_EXT_GET_ENDOUT_ENERGY:
		{
			int* endout_energy = (int*)param;

            if(!karaoke_para) {
                break;
            }
			if(psize == 4) {
				*endout_energy = karaoke_para->endout_energy;
			} else {
				SYS_LOG_ERR("param_len error %d\n", __LINE__);
			}
		}
		break;
	case MEDIA_MIC_EFFECT_GET_MIC_ENERGY:
		{
			int* mic_energy = (int*)param;

            if(!karaoke_para) {
                break;
            }
			if(psize == 4) {
				*mic_energy = karaoke_para->mic_energy;
			}else{
				SYS_LOG_ERR("param_len error %d\n",__LINE__);
			}
		}
		break;
	case MEDIA_MIC_EFFECT_EXT_GET_DATA_SIZE:
        if(!karaoke_para) {
            break;
        }

		//*(int*)param = sizeof(karaoke_para->mse_para_info_array);
		break;
	case MEDIA_MIC_EFFECT_EXT_GET_DATA_PTR:
    	{
    		//u8_t ** ptr = param;

            if(!karaoke_para) {
                break;
            }
    		//*ptr =(u8_t*)(&(karaoke_para->mse_para_info_array[0]));
    		//printk("mic effect ptr 0x%x\n", (int)*ptr);
    	}
		break;

#ifdef CONFIG_SUPPORT_ENERGY
    case MEDIA_EFFECT_EXT_GET_TIMEDOMAIN_ENERGY:
		{
			short* p_td_energy = (short*)param;

            if(!data->energy_param) {
                break;
            }

			if(data->energy_param->lte_param.TimeDomainEnergy_enable == 0) {
				SYS_LOG_ERR("tde no enable\n", 0);
                return -EINVAL;
			} else {
				*p_td_energy = data->energy_param->TimeDomainEnergyMean;
			}
		}
		break;

    case MEDIA_EFFECT_EXT_GET_FREQBAND_ENERGY:
        if (data->session_energy) {
    		int ret = dsp_session_buf_read(data->session_energy, param, psize);
            if(ret != 0){
        		return 0;
        	}else{
        		return -ENODATA;
        	}
    	}
        break;
#endif // CONFIG_SUPPORT_ENERGY

	default:
		return -EINVAL;
	}

	return 0;
}



static int _karaoke_processor_set_parameter(audio_processor_t *handle,
			int pname, void *param, unsigned int psize)
{
	karaoke_processor_data_t *data = handle->priv;
	karaoke_effect_param_t *karaoke_para = data->karaoke_para;

	SYS_LOG_INF("%d", pname);
	switch (pname) {
    case MEDIA_MIC_EFFECT_EXT_SET_SUBEFFECT:
        if(!karaoke_para) {
            break;
        }
		_mic_effect_set_sub_effect(handle, data, param);
		break;
	case MEDIA_MIC_EFFECT_EXT_SET_DEBUG_ADDR:
		data->external_karaoke_effect_buffer = param;
		break;
	case MEDIA_MIC_EFFECT_EXT_PARAM_UPDATE:
        if(!karaoke_para) {
            break;
        }
		data->external_effect_size = psize;
		_mic_effect_update(handle, data, psize);
		break;
	case MEDIA_MIC_EFFECT_EXT_SET_VOCAL_REMOVE:
        if(!karaoke_para) {
            break;
        }
		memcpy(&karaoke_para->vr_params, param, sizeof(karaoke_para->vr_params));
        karaoke_para->vr_params.change_flag = 1;
		break;
    case MEDIA_MIC_EFFECT_SET_MIXER_PARAMS:
        if(!karaoke_para) {
            break;
        }
        
		{
            void **params = (void**)param;
            uint32_t index = (uint32_t)params[0];
			mixer_param_t mixer_param;

            memcpy(&mixer_param, params[1], sizeof(mixer_param));
            _karaoke_update_mixer_params(karaoke_para, index, &mixer_param);
		}
        break;

	case MEDIA_MIC_EFFECT_SET_MSE_PARAM:
        if(!karaoke_para) {
            break;
        }
		_mic_effect_set_mse_param(handle, data, param);
		break;

    case MEDIA_GUITAR_EFFECT_EXT_SET_DEBUG_ADDR:
		data->external_guitar_effect_buffer = param;
		break;
	case MEDIA_GUITAR_EFFECT_EXT_PARAM_UPDATE:
        if(!data->guitar_para) {
            break;
        }
		_guitar_effect_update(handle, data);
		break;
    case MEDIA_GUITAR_EFFECT_EXT_FREQ_CUT_PARAM_UPDATE:
        _guitar_freq_cut_param_update(handle, data, param, psize);
        break;
		
	case MEDIA_GUITAR_EFFECT_SET_GSE_PARAM:
        if(!data->guitar_para) {
            break;
        }
		_guitar_effect_set_gse_param(handle, data, param);
		break;

    case MEDIA_EFFECT_EXT_SET_ENERGY_PARAM:
		_effect_f_energy_set(handle, data, (effect_f_energy_set_t * )param);
		break;

	case MEDIA_MIC_EFFECT_EXT_GET_SUPPORT_MODULES:
		_effect_get_mic_support_modules(handle, data, param);
		break;

	case MEDIA_MIC_EFFECT_EXT_SET_UPDATE_FLOW:
		mic_effect_send_dsp_sync_msg(data, DSP_CMD_KARAOKE_SET_MIC_UPDATE_FLOW, NULL, 0);
		break;

	case MEDIA_MIC_EFFECT_EXT_SET_SAVE_DAE_TMP_FLOW:
		_effect_set_mic_save_dae_tmp_flow(handle, data, param);
        break;
    case MEDIA_EFFECT_EXT_UPDATE_USER_PARAM:
        karaoke_user_effect_update(handle, data, (user_geq_para_t *)param);
        break;

	default:
		return -EINVAL;
	}

	return 0;
}

static int _karaoke_processor_process(audio_processor_t *handle)
{
    return 0;
}

const audio_processor_module_t karaoke_processor = {
	.id = KARAOKE_POSTPROCESSOR_MODULE_ID,
	.version = MAKE_AUDIO_PROCESSOR_VERSION(0, 0, 1),
	.name = "Actions karaoke processor",
	.initialize = _karaoke_processor_initialize,
	.destroy = _karaoke_processor_destroy,
    .get_parameter = _karaoke_processor_get_parameter,
	.set_parameter = _karaoke_processor_set_parameter,
	.process = _karaoke_processor_process,
};


