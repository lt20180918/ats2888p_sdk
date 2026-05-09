/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <dsp_hal.h>
#include <media_service.h>
#include <media_effect_param.h>
#include "../audio_processor_inner.h"
#include "btcall_processor_dsp.h"
#include "media_mem.h"

typedef struct{
    char magic[4];
    int version;
    int ourSinTable[256];
    int ourCosTable[256];
    short gainadjust_flag;
    short gain_table_size;//若ffv_param.gainadjust_flag=0，则gain_table_size=0，即不需要g_gain_table
    short gainadjust_low;
    short gainadjust_high;
    short g_gain_table[256];
}ffv16_para_t;

typedef struct{
    char magic[4];
    int version;
    short Gain_ad_int_flag;
    short Gain1_ad_int_size;
    short Gain2_ad_int_size;
    short Gain1_ad_int[268];
    short Gain2_ad_int[268];
    short limit_t_flag;
    short limit_t_lo_size;
    short limit_t_hi_size;
    short limit_t_lo[67];
    short limit_t_hi[67];
    short nr_resi_flag;
}polar_para_t;

typedef struct{
	short samplerate;
	short numtaps;
	short echoadjust_flag;
	short gainadjust_flag;
	short gainadjust_low;
	short gainadjust_high;
	short *gainadjust_pt;
	int adecay;
	int adecay2;
	short shiftbits;
	int *ourCosTableQ23;
	int *ourSinTableQ23;
	short *Gain1_ad_int;
	short *Gain2_ad_int;
	short *limit_t_lo;
	short *limit_t_hi;
	short nr_resi_flag;
}ffv_init_para_t;

typedef struct{
    char magic[4]; //ANR1
    int version; //"00 20 00 20" for 302A, "00 21 00 21" for 308A
}anr1_para_t;

typedef struct{
    char magic[4]; //ANN1
    int type;
    int data_size;
    char data[0];
}ann1_para_t;

typedef struct{
    char magic[4]; //ANN2
    int type;
    int data_size;
    char data[0];
}ann2_para_t;

typedef struct btcall_preprocessor_data {
	uint8_t stream_type;
    uint8_t format;
	struct dsp_session *dsp_session;
	hfp_dae_para_t *hfp_para;
} btcall_preprocessor_data_t;


static btcall_preprocessor_data_t global_preprocessor_data;

static int _btcall_preprocessor_destroy(audio_processor_t *handle);

int _btcall_dmvp_param_load(hfp_dae_para_t *hfp_para, uint8_t stream_type)
{
    const ffv16_para_t *ffv16 = NULL;
    const polar_para_t *polar = NULL;
    ffv_init_para_t *dmvp_para;
    char *p;

    hfp_para->dmvp_para = NULL;
    media_dmvp_get_param(stream_type, 0, (const void **)&ffv16, (const void **)&polar);
    if((NULL == ffv16) || (NULL == polar)) {
        return -1;
    }
    printk("ffv16: %s, %x, polar: %s, %x\n", ffv16->magic, ffv16->version, polar->magic, polar->version);

    dmvp_para = media_mem_get_cache_pool(DMVP_PARAM, stream_type);
    if(NULL == dmvp_para) {
        return -1;
    }

    if(strncmp((char*)ffv16 + 8, "EXTL", 4) == 0) {
        int ext_size = *((int*)ffv16 + 3);

        printk("ext param size: %d\n", ext_size);
        memcpy(dmvp_para, (char*)ffv16 + 16, ext_size);
        goto EXIT;
    }

    dmvp_para->samplerate = hfp_para->sample_rate;
    dmvp_para->numtaps = 4;
    dmvp_para->echoadjust_flag = 1;
    dmvp_para->gainadjust_flag = ffv16->gainadjust_flag;
    dmvp_para->gainadjust_low = ffv16->gainadjust_low;
    dmvp_para->gainadjust_high = ffv16->gainadjust_high;
    dmvp_para->adecay = 2146409906;
    dmvp_para->adecay2 = 2145336164;
    dmvp_para->shiftbits = 27;
    dmvp_para->nr_resi_flag = polar->nr_resi_flag;
    
    dmvp_para->ourSinTableQ23 = (int*)((char*)dmvp_para + sizeof(ffv_init_para_t));
    dmvp_para->ourCosTableQ23 = (int*)((char*)dmvp_para->ourSinTableQ23 + sizeof(ffv16->ourSinTable));
    dmvp_para->gainadjust_pt = (short*)((char*)dmvp_para->ourCosTableQ23 + sizeof(ffv16->ourCosTable));

    dmvp_para->Gain1_ad_int = (short*)((char*)dmvp_para->gainadjust_pt + ffv16->gain_table_size);
    dmvp_para->Gain2_ad_int = (short*)((char*)dmvp_para->Gain1_ad_int + polar->Gain1_ad_int_size);
    dmvp_para->limit_t_lo = (short*)((char*)dmvp_para->Gain2_ad_int + polar->Gain2_ad_int_size);
    dmvp_para->limit_t_hi = (short*)((char*)dmvp_para->limit_t_lo + polar->limit_t_lo_size);
    
    memcpy(dmvp_para->ourSinTableQ23, ffv16->ourSinTable, sizeof(ffv16->ourSinTable));
    memcpy(dmvp_para->ourCosTableQ23, ffv16->ourCosTable, sizeof(ffv16->ourCosTable));
    if(dmvp_para->gainadjust_flag) {
        memcpy(dmvp_para->gainadjust_pt, ffv16->g_gain_table, ffv16->gain_table_size);
    } else {
        dmvp_para->gainadjust_pt = NULL;
    }

    p = (char*)polar->Gain1_ad_int;
    memcpy(dmvp_para->Gain1_ad_int, p, polar->Gain1_ad_int_size);
    p += polar->Gain1_ad_int_size;
    
    memcpy(dmvp_para->Gain2_ad_int, p, polar->Gain2_ad_int_size);
    p += polar->Gain2_ad_int_size;

    p += sizeof(short) * 3;
    memcpy(dmvp_para->limit_t_lo, p, polar->limit_t_lo_size);
    p += polar->limit_t_lo_size;
    
    memcpy(dmvp_para->limit_t_hi, p, polar->limit_t_hi_size);

    dmvp_para->ourSinTableQ23 = (int*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->ourSinTableQ23));
    dmvp_para->ourCosTableQ23 = (int*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->ourCosTableQ23));
    dmvp_para->gainadjust_pt = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->gainadjust_pt));
    dmvp_para->Gain1_ad_int = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->Gain1_ad_int));
    dmvp_para->Gain2_ad_int = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->Gain2_ad_int));
    dmvp_para->limit_t_lo = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->limit_t_lo));
    dmvp_para->limit_t_hi = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para->limit_t_hi));

EXIT:
    hfp_para->dmvp_para = (short*)mcu_to_dsp_data_address(POINTER_TO_UINT(dmvp_para));
    return 0;
}

int _btcall_effect_load(hfp_dae_para_t *hfp_para, uint8_t stream_type)
{
	const void *dae_para = NULL;
    const void *aec_para = NULL;

    _btcall_dmvp_param_load(hfp_para, stream_type);
    media_effect_get_param(stream_type, 0, &dae_para, &aec_para);

	if (!dae_para) {
        memset(hfp_para->dae_para_info_array, 0, sizeof(hfp_para->dae_para_info_array));
	} else {
	    printk("load dae from cache\n");
    	memcpy(hfp_para->dae_para_info_array, dae_para, sizeof(hfp_para->dae_para_info_array));
	}

    if (!aec_para) {
        memset(hfp_para->aec_para, 0, sizeof(hfp_para->aec_para));
	} else {
    	printk("load aec from cache\n");
    	memcpy(hfp_para->aec_para, aec_para, sizeof(hfp_para->aec_para));
	}
	return 0;
}

static int _btcall_ai_data_load(struct dsp_session_buf *ai_param_buf, char *ai_param)
{
    uint32_t start_time;
    uint32_t end_time;
    anr1_para_t *anr1 = (anr1_para_t*)ai_param;
    ann1_para_t *ann1;
    ann2_para_t *ann2;
    int data_size;
    int space;
    int len;
    
	if(!ai_param_buf || !ai_param) {
        return -1;
	}

    printk("ai version: 0x%x\n", anr1->version);
    start_time = os_uptime_get_32();
    
    ann1 = (ann1_para_t*)(anr1 + 1);
    data_size = sizeof(ann1_para_t) + ann1->data_size;
    ai_param = (char*)ann1;
    printk("ann1: %s, %d\n", ann1->magic, ann1->data_size);
    
    while(data_size > 0) {
        if((os_uptime_get_32() - start_time) > 50) {
            goto ERROUT;
        }
        
        space = dsp_session_buf_space(ai_param_buf);
        len = min(data_size, space);
        if(!len)
            continue;

        dsp_session_buf_write(ai_param_buf, ai_param, len);
        ai_param += len;
        data_size -= len;
        //printk("anrw: %d, %d\n", len, data_size);
    }

    ann2 = (ann2_para_t*)ai_param;
    data_size = sizeof(ann2_para_t) + ann2->data_size;
    printk("ann2: %s, %d\n", ann2->magic, ann2->data_size);
    
    while(data_size > 0) {
        if((os_uptime_get_32() - start_time) > 50) {
            goto ERROUT;
        }
        
        space = dsp_session_buf_space(ai_param_buf);
        len = min(data_size, space);
        if(!len)
            continue;

        dsp_session_buf_write(ai_param_buf, ai_param, len);
        ai_param += len;
        data_size -= len;
        //printk("anrw2: %d, %d\n", len, data_size);
    }

    while(dsp_session_buf_length(ai_param_buf)) {
        if((os_uptime_get_32() - start_time) > 50) {
            goto ERROUT;
        }
    }
    
    dsp_session_buf_destroy(ai_param_buf);

    end_time = os_uptime_get_32();
    printk("ai data fill time: %d\n", end_time - start_time);
    
	return 0;

ERROUT:
    SYS_LOG_ERR("timeout");
    dsp_session_buf_destroy(ai_param_buf);
    return -1;
}

static int _btcall_preprocessor_initialize(audio_processor_t *handle, void *init_param)
{
	audio_preprocessor_init_param_t *pre_initparam = init_param;
	btcall_preprocessor_data_t *data = NULL;
	struct dae_dspfunc_params dae_params;
    char *ai_param = NULL;
    struct dsp_session_buf *ai_param_buf = NULL;
    int vol_l;
    int vol_r;

	if (pre_initparam->sample_rate != 16 && pre_initparam->sample_rate != 8) {
		SYS_LOG_ERR(" error param %d ",pre_initparam->sample_rate);
		return -EINVAL;
	}

    if(media_mem_get_cache_pool_size(DAE_PARAM, pre_initparam->stream_type) < sizeof(hfp_dae_para_t)) {
		return -EINVAL;
	}

	data = &global_preprocessor_data;
	memset(data, 0, sizeof(*data));
	data->stream_type = pre_initparam->stream_type;
    data->format = pre_initparam->format;

	data->dsp_session = dsp_open_global_session(NULL);
	if (!data->dsp_session) {
		SYS_LOG_ERR("dsp_open_global_session failed");
		goto err_out;
	}

	data->hfp_para = media_mem_get_cache_pool(DAE_PARAM, pre_initparam->stream_type);
    //init music_para except dae_para_info_array
    memset(data->hfp_para, 0, offsetof(hfp_dae_para_t, dae_para_info_array));
    data->hfp_para->sample_rate = get_sample_rate_hz(pre_initparam->sample_rate);

    //load effect param
	_btcall_effect_load(data->hfp_para, pre_initparam->stream_type);

    //load ai param
    data->hfp_para->ai_param_buf = 0;
    ai_param = media_ai_get_param(pre_initparam->stream_type, 0);
    if(ai_param && media_mem_get_cache_pool_size(AI_PARAM, pre_initparam->stream_type)) {
        ai_param_buf = dsp_session_buf_init(data->dsp_session,
			media_mem_get_cache_pool(AI_PARAM, pre_initparam->stream_type),
			media_mem_get_cache_pool_size(AI_PARAM, pre_initparam->stream_type));
        
        data->hfp_para->ai_param_buf = mcu_to_dsp_data_address(POINTER_TO_UINT(ai_param_buf));
    }

	data->hfp_para->pcm_debugmode = 0;
  	data->hfp_para->hfp_connect_mod = 0;
  	data->hfp_para->mic_channel = 0;
    data->hfp_para->upstream_enc_enable = 1;
    data->hfp_para->upstream_dae_enable = 1;
    data->hfp_para->upstream_cng_enable = 1;
    data->hfp_para->upstream_ai_enable = 1;
    data->hfp_para->upstream_agc_enable = 1;
    data->hfp_para->downstream_dae_enable = 1;
    data->hfp_para->downstream_agc_enable = 1;
    data->hfp_para->downstream_speaker_nr_enable = 1;
    data->hfp_para->downstream_tail_nr_enable = 1;
    data->hfp_para->channels = pre_initparam->channels;
    if(data->hfp_para->channels == 2)
        data->hfp_para->mic_channel = 2;

    data->hfp_para->dual_mic_swap = audio_policy_get_record_channel_swap(
        pre_initparam->stream_type, pre_initparam->stream_effect);
    data->hfp_para->main_mic_gain = audio_policy_get_record_main_mic_gain(
        pre_initparam->stream_type, pre_initparam->stream_effect);

    audio_system_get_stream_volume_lr(pre_initparam->stream_type, &vol_l, &vol_r);
	data->hfp_para->pp_da_volume_l = media_db_to_coef30(audio_policy_get_da_volume(data->stream_type, vol_l, data->format));
    data->hfp_para->pp_da_volume_r = media_db_to_coef30(audio_policy_get_da_volume(data->stream_type, vol_r, data->format));
 	data->hfp_para->change_flag = 1;
	printk("pp_da_volume %u, %u\n", data->hfp_para->pp_da_volume_l, data->hfp_para->pp_da_volume_r);

	/* apply dae */
	dae_params.pbuf = mcu_to_dsp_data_address(POINTER_TO_UINT(data->hfp_para));
	dae_params.pbufsz = sizeof(data->hfp_para);

	dsp_session_config_func(data->dsp_session, DSP_FUNCTION_PLAYER,
			DSP_CONFIG_DAE, sizeof(dae_params), &dae_params);

	dsp_session_config_func(data->dsp_session, DSP_FUNCTION_PREPROCESS,
			DSP_CONFIG_DAE, sizeof(dae_params), &dae_params);

    _btcall_ai_data_load(ai_param_buf, ai_param);

	handle->priv = data;
	SYS_LOG_INF("init ok, channels: %d", data->hfp_para->channels);
	return 0;
err_out:
    _btcall_preprocessor_destroy(handle);
	return -ENOMEM;
}

static int _btcall_preprocessor_destroy(audio_processor_t *handle)
{
	btcall_preprocessor_data_t *data = handle->priv;

	if (data->dsp_session) {
		dsp_close_global_session(data->dsp_session);
	}

	return 0;
}

static int _btcall_update_dae_para(audio_processor_t *handle, btcall_preprocessor_data_t *data, hfp_dae_para_t *hfp_para, void *dae_para)
{
	int try_cnt = 0;

	/** updata change flage*/
	while (hfp_para->change_flag && try_cnt++ < 5) {
		os_sleep(4);
	}

	SYS_LOG_INF("change_flag=%d", hfp_para->change_flag);
	memcpy(hfp_para->dae_para_info_array, dae_para, sizeof(hfp_para->dae_para_info_array));

	hfp_para->change_flag = 1;
	SYS_LOG_INF("--ok");
	return 0;
}

static int _btcall_update_aec_para(audio_processor_t *handle, btcall_preprocessor_data_t *data, hfp_dae_para_t *hfp_para, void *aec_para)
{
	int try_cnt = 0;

	/** updata change flage*/
	while (hfp_para->change_flag && try_cnt++ < 5) {
		os_sleep(4);
	}

	SYS_LOG_INF("change_flag=%d", hfp_para->change_flag);
	memcpy(hfp_para->aec_para, aec_para, sizeof(hfp_para->aec_para));

	hfp_para->change_flag = 1;
	SYS_LOG_INF("--ok");
	return 0;
}

static int _btcall_preprocessor_set_parameter(audio_processor_t *handle, int pname, void *param, unsigned int psize)
{
	btcall_preprocessor_data_t *data = handle->priv;
	hfp_dae_para_t *hfp_para = data->hfp_para;

	switch (pname) {
	case MEDIA_EFFECT_EXT_SET_VOLUME:
		hfp_para->pp_da_volume_l = media_db_to_coef30(audio_policy_get_da_volume(data->stream_type, (unsigned int)param & 0xff, data->format));
        hfp_para->pp_da_volume_r = media_db_to_coef30(audio_policy_get_da_volume(data->stream_type, ((unsigned int)param >> 8) & 0xff, data->format));
        printk("pp_da_volume %u, %u\n", hfp_para->pp_da_volume_l, hfp_para->pp_da_volume_r);
		break;
	case MEDIA_EFFECT_EXT_HFP_CONNECTED:
		hfp_para->hfp_connect_mod = (short)(int)param;
		SYS_LOG_INF("connected = %d", hfp_para->hfp_connect_mod);
		break;
	case MEDIA_EFFECT_EXT_UPDATE_PARAM:
		if (psize != sizeof(hfp_para->dae_para_info_array))
			return -EINVAL;

		_btcall_update_dae_para(handle, data, hfp_para, param);
		break;
    case MEDIA_EFFECT_EXT_UPDATE_AEC_PARAM:
		if (psize != sizeof(hfp_para->aec_para))
			return -EINVAL;

		_btcall_update_aec_para(handle, data, hfp_para, param);
		break;
	case MEDIA_EFFECT_EXT_SET_UPSTREAM_ENC_ENABLE:
        hfp_para->upstream_enc_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_UPSTREAM_AI_ENC_ENABLE:
        hfp_para->upstream_ai_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_UPSTREAM_DAE_ENABLE:
        hfp_para->upstream_dae_enable = (short)(int)param;
        hfp_para->change_flag = 1;
		break;
    case MEDIA_EFFECT_EXT_SET_UPSTREAM_CNG_ENABLE:
        hfp_para->upstream_cng_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_DAE_ENABLE:
        hfp_para->downstream_dae_enable = (short)(int)param;
        hfp_para->change_flag = 1;
		break;
    case MEDIA_EFFECT_EXT_SET_DOWNSTREAM_AGC_ENABLE:
        hfp_para->downstream_agc_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_DOWNSTREAM_SPEAKER_NR_ENABLE:
        hfp_para->downstream_speaker_nr_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_DOWNSTREAM_TAIL_NR_ENABLE:
        hfp_para->downstream_tail_nr_enable = (short)(int)param;
		break;
    case MEDIA_EFFECT_EXT_SET_MIC_CHANNEL_SEL:
        if(hfp_para->channels != 2)
            break;
        hfp_para->mic_channel = (uint8_t)(uint32_t)param;
		break;
	case MEDIA_EFFECT_EXT_FADEIN:
		break;
	case MEDIA_EFFECT_EXT_FADEOUT:
		break;
        
	default:
		return -EINVAL;
	}
	return 0;
}

static int _btcall_preprocessor_process(audio_processor_t *handle)
{
    return 0;
}

const audio_processor_module_t btcall_preprocessor = {
	.id = BTCALL_PREPROCESSOR_MODULE_ID,
	.version = MAKE_AUDIO_PROCESSOR_VERSION(0, 0, 1),
	.name = "Actions btcall preprocessor",
	.initialize = _btcall_preprocessor_initialize,
	.destroy = _btcall_preprocessor_destroy,
	.set_parameter = _btcall_preprocessor_set_parameter,
	.process = _btcall_preprocessor_process,
};

static int _btcall_postprocessor_initialize(audio_processor_t *handle, void *init_param)
{
	return 0;
}

static int _btcall_postprocessor_destroy(audio_processor_t *handle)
{
	return 0;
}

const audio_processor_module_t btcall_postprocessor = {
	.id = BTCALL_POSTPROCESSOR_MODULE_ID,
	.version = MAKE_AUDIO_PROCESSOR_VERSION(0, 0, 1),
	.name = "Actions btcall postprocessor",
	.initialize = _btcall_postprocessor_initialize,
	.destroy = _btcall_postprocessor_destroy,
};


