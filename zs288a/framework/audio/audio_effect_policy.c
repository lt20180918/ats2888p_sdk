/*
 * Copyright (c) 2016 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio effect btmusic
*/

#include <string.h>
#include <media_player.h>
#include <audio_effect.h>
#include <sdfs.h>
#include <audio_policy.h>
#include <audio_system.h>
#include <dsp_hal.h>
#if (1 == CONFIG_DSP_HFP_VERSION)
#include <tflv/tflv.h>
#endif

#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include <property_manager.h>

#define CONFIG_XSPI_NOR_ACTS_DEV_NAME DEVICE_DT_NAME(DT_NODELABEL(spinor))


//第一组是窄带通话参数，第二组是宽带通话参数
static const char *effect_name_voice[2] = {"call", "call"};

//第一组是music默认参数(normal),第二组可以是其它参数(pop/rock/jazz/classic/country等)
static const char *effect_name_music[6] = {"music", "aux", "mus2", "mus3", "mus4", "mus5"};

static const char *mic_effec_name[] = {"karaoke", "prio_mic","shift"};


#define MAX_MIXER_NUM (12)

static mixer_param_t mixer_params[MAX_MIXER_NUM] = {
    {0, 100, 100}, //1: mic_mixer
    {0, 100, 100}, //2: guitar_mixer
    {0, 100, 100}, //3: record_mixer
    {0, 100, 100}, //4: uac_download_mixer
    {0, 100, 100}, //5: uac_upload_mixer
    {0, 100, 100}, //6: record_uac_mixer
    {0, 100, 100}, //7: monitor_mixer
    {0, 100, 100}, //
    {0, 100, 100}, //
    {0, 100, 100}, //
    {0, 100, 100}, //
    {0, 100, 100}, //
};

static int32_t adt_music_flow_id[ADT_MUSIC_FLOW_TYPE_NUM];
static const char *adt_music_flow_name[ADT_MUSIC_FLOW_TYPE_NUM] = {
    ADT_SVOL_MODULE_NAME,
    ADT_USER_GEQ_MODULE_NAME,
    ADT_DEQ_MODULE_NAME,
    ADT_PHASE_L_MODULE_NAME,
    ADT_PHASE_R_MODULE_NAME,
};

static int32_t adt_karaoke_flow_id[ADT_KARAOKE_FLOW_TYPE_NUM];
static const char *adt_karaoke_flow_name[ADT_KARAOKE_FLOW_TYPE_NUM] = {
    ADT_REVERB_MODULE_NAME,
    ADT_ECHO_MODULE_NAME,
    ADT_REVERB_DRY_GAIN_MODULE_NAME,
    ADT_MIC_IN_GAIN_MODULE_NAME,
    ADT_MIC_OUT_GAIN_MODULE_NAME,
    ADT_PITCH_SHIFTER_MODULE_NAME,
    ADT_USER_GEQ_MODULE_NAME,
};

#ifndef CONFIG_TOOL_RETT
uint8_t * audio_effect_get_rett_param_addr(void)
{
	return NULL;
}
#endif
#ifndef CONFIG_TOOL_ASET
uint8_t * audio_effect_get_aset_param_addr(void)
{
	return NULL;
}
#endif

int audio_effect_policy_set_mixer_param(uint32_t index, uint8_t *buf, uint8_t buf_len)
{
#if CONFIG_AUDIO_EFFECT_MUSIC_BYPASS || CONFIG_AUDIO_EFFECT_MIC_BYPASS
	return 0;
#else
	if(buf_len != sizeof(mixer_param_t) || !buf || (index > MAX_MIXER_NUM) || (index == 0)) {
		return -1;
	}

	memcpy(&mixer_params[index-1], buf, sizeof(mixer_param_t));
    printk("set mixer_param %d: %d_%d\n", index, mixer_params[index-1].m_percent, mixer_params[index-1].s_percent);
	return 0;
#endif
}

int audio_effect_policy_get_mic_mixer_param(uint8_t *buf, uint8_t buf_len)
{
    mixer_param_t *tmpbuf = (mixer_param_t*)buf;
	u8_t ratio = 100, bgmratio = 100;

	if(buf_len != sizeof(mixer_param_t) || !buf) {
		return -1;
	}

	ratio = audio_system_get_mixvol();
	tmpbuf->m_percent = mixer_params[0].m_percent * ratio / 100;
	tmpbuf->s_percent = mixer_params[0].s_percent * ratio / 100;

	bgmratio = audio_system_get_bgmratio();
	if (bgmratio < 100) {
		short tmpval = tmpbuf->s_percent * bgmratio / 100;
		if (tmpval == 0 && bgmratio > 0 && tmpbuf->s_percent > 0) {
			tmpval = 1;  // minimum to 1% if not mute
		}
		tmpbuf->s_percent = tmpval;
	}

	return 0;
}

int audio_effect_policy_get_mixer_param(uint32_t index, uint8_t *buf, uint8_t buf_len)
{
    mixer_param_t *tmpbuf = (mixer_param_t*)buf;

	if(buf_len != sizeof(mixer_param_t) || !buf || (index > MAX_MIXER_NUM) || (index == 0)) {
		return -1;
	}

    if(1 == index) {
        audio_effect_policy_get_mic_mixer_param(buf, buf_len);
    } else {
        memcpy(tmpbuf, &mixer_params[index-1], sizeof(mixer_param_t));
    }

	printk("get mixer_param %d: %d_%d\n", index, tmpbuf->m_percent, tmpbuf->s_percent);
	return 0;
}

static u8_t mse_sub_type = 0;
static mse_user_info_t mse_user_info[ARRAY_SIZE(mic_effec_name)][MSE_PARAM_MAX]={0};

//while set = 0
//	if change is 0, get mse_sub_type, or  change;
//
//while set = 1
//	set mse_sub_type as change;
u8_t audio_effect_policy_change_mse_sub_type(s8_t change, u8_t set)
{
	if(!set){
		if(change == 0){
			return mse_sub_type;
		}else{
			mse_sub_type += change;
		}
	}else{
		mse_sub_type = change;
	}

	if(mse_sub_type >= ARRAY_SIZE(mic_effec_name))
		mse_sub_type = 0;

	return mse_sub_type;
}

u8_t audio_effect_policy_set_mse_sub_type(s8_t sub_type)
{

	if(sub_type < 0)
	{
		mse_sub_type = ARRAY_SIZE(mic_effec_name) - 1;
	}else if (sub_type >=  ARRAY_SIZE(mic_effec_name)){
		mse_sub_type = 0;
	}else{
		mse_sub_type = sub_type;
	}

	return mse_sub_type;
}

u8_t audio_effect_policy_get_mse_sub_type(void)
{
	if(mse_sub_type >= ARRAY_SIZE(mic_effec_name))
		mse_sub_type = 0;

	return mse_sub_type;
}

int audio_effect_policy_set_mse_user_info(u8_t id, int val)
{
	if(id > MSE_PARAM_MAX)
		return -1;

	mse_user_info[mse_sub_type][id].val = val;
	mse_user_info[mse_sub_type][id].set = 1;
	return 0;
}

int audio_effect_policy_get_mse_user_info(u8_t id, int *val)
{
	if(!val)
		return -1;

	if(!mse_user_info[mse_sub_type][id].set) {
        return -1;
	}

    *val = mse_user_info[mse_sub_type][id].val;
	return 0;
}

int audio_effect = 1;

void audio_effect_open(int open)
{
    audio_effect = open;
}

int audio_effect_policy_get_open_effect(void)
{
	return audio_effect;
}

//#ifdef CONFIG_AUDIO_EFFECT_MUSIC_SWITCH_CONFIG
static __in_section_unique(DSP_SHARE_RAM) struct dae_switch_config dae_switch_user_config = {
	.fade_enable = 1,//default: 0, disable; 1, enable;
	.fade_out_ms = 40,//default:200		0~200
	.mute_ms = 40,//default:30			0~200
	.fade_in_ms = 40,//default:100		0~200
};
//#endif

void *audio_policy_get_dae_switch_config(void)
{
	void * addr = NULL;
//#ifdef CONFIG_AUDIO_EFFECT_MUSIC_SWITCH_CONFIG
	addr = (void*)&dae_switch_user_config;
//#endif
	return addr;
}

static void adt_music_search_flow_id(const char *file_base, adt_tag_info *tag_info)
{
	adt_module_id* p_module_id;
    int module_type = 0;

    //printk("sssssss line=%d, func=%s, %s, %d, %d, %d\n",
    //    __LINE__, __func__, tag_info->tag, tag_info->flow_node_offset,
    //    tag_info->flow_node_size, sizeof(adt_module_id));
	if (tag_info->flow_node_offset == 0) {
        return;
	}

    while(module_type < ADT_MUSIC_FLOW_TYPE_NUM) {
        adt_music_flow_id[module_type] = -1;
		p_module_id = (adt_module_id*)(file_base + tag_info->flow_node_offset);
		for (int i = 0; i < tag_info->flow_node_size/sizeof(adt_module_id); i++) {
            //printk("%d: %s, %s\n", i, p_module_id->flow_node_name, adt_music_flow_name[module_type]);
			if (strcmp(p_module_id->flow_node_name, adt_music_flow_name[module_type]) == 0) {
				adt_music_flow_id[module_type] = p_module_id->flow_id;
                //printk("get adt id %s:%d\n", adt_music_flow_name[module_type], adt_music_flow_id[module_type]);
				break;
			}
			p_module_id++;
		}

        module_type++;
    }
}

int audio_policy_get_effect_param_aadt(media_effect_param_t *param, void *addr, int subtype)
{
    uint8_t flag = 0;
    short data_id = 0;
    short data_size = 0;
    short off = 0;
    short check_id = 0;
    char *name = NULL;
    struct device *f_dev = (struct device *)device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
    const struct partition_entry *part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);
    
    if(subtype == 0){
	    name = "AADT_DAE";
	    off = 1024 * 4 * AADT_DAE;
	    check_id = AADT_DAE + 1;
    }else if(subtype == 1){
	    name = "AADT_AUX";
	    off = 1024 * 4 * AADT_AUX;
	    check_id = AADT_AUX + 1;
    }else{
	    return -1;
    }

    if (property_get(name, &flag, sizeof(flag)) > 0) {
	if (!part || !f_dev) {
	    printk("aadt save:%p,%p err\n", part, f_dev);
	    return -1;
	}

        if (flag) {
            u8_t *mapping_addr = soc_memctrl_create_temp_mapping(part->offset + off, 0, 0);

            SYS_LOG_INF("aadt dae info");

            data_id = ((mapping_addr[3] << 8) & 0xFF00) + mapping_addr[2];
            data_size = ((mapping_addr[5] << 8) & 0xFF00) + mapping_addr[4];
            if (data_id != check_id) {
                SYS_LOG_ERR("err dae info id:%d--%d", check_id, data_id);
		soc_memctrl_clear_temp_mapping(mapping_addr);
                return -1;
            }

            printk("data len:0x%x 0x%x %d\n", mapping_addr[4], mapping_addr[5], data_size);
	    
	    param->ptr = mapping_addr + 8;
	    param->size = data_size;
	    if (param->size > sizeof(adt_tag_info)) { 
		    adt_tag_info tmp_adt_tag_info;
		    char *pTagInfo = param->ptr;
		    pTagInfo = pTagInfo + param->size - sizeof(adt_tag_info);
		    memcpy(&tmp_adt_tag_info, pTagInfo, sizeof(adt_tag_info));
		    if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) == 0) {
			    param->size = tmp_adt_tag_info.flow_param_size;
			    LOG_INF("nor adt music param size:0x%x", param->size);

                adt_music_search_flow_id(param->ptr, &tmp_adt_tag_info);
		    }
	    }

	    memcpy(addr, param->ptr, param->size);
	    soc_memctrl_clear_temp_mapping(mapping_addr);
	    SYS_LOG_INF("\n********* nor music effect ********\n");
        }
    }
    return -1;
}

int audio_policy_get_effect_param(media_effect_param_t *param,
								media_effect_type_e type, int sub_type, int volume, int samplerate)
{
	int ret = 0;
	int i = 0;
	char efx_name[32];

	if (!param) {
		SYS_LOG_ERR("invalid param");
		return -EINVAL;
	}

	for(i = volume; i < 32; i ++){
	    if(type == MEDIA_EFFECT_TYPE_MUSIC){
	        if(sub_type >= 6){
	            SYS_LOG_ERR("type: %d, sub type: %d", type, sub_type);
                return -EINVAL;
	        }

			snprintf(efx_name, sizeof(efx_name), "%s_%d.adx", effect_name_music[sub_type], i);
		}else if(type == MEDIA_EFFECT_TYPE_BTSPEECH){
	        if(sub_type >= 2){
	            SYS_LOG_ERR("type: %d, sub type: %d", type, sub_type);
                return -EINVAL;
	        }
            snprintf(efx_name, sizeof(efx_name), "%s_%d.adx", effect_name_voice[sub_type], i);
	    }else{
            ;//need add
	    }

		ret = sd_fmap(efx_name, (void**)&param->ptr, &param->size);
		if (!ret) {
			if (param->size > sizeof(adt_tag_info)) { 
				adt_tag_info tmp_adt_tag_info;
				char *pTagInfo = param->ptr;
				pTagInfo = pTagInfo + param->size - sizeof(adt_tag_info);
				memcpy(&tmp_adt_tag_info, pTagInfo, sizeof(adt_tag_info));
				if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) == 0) {
					param->size = tmp_adt_tag_info.flow_param_size;
					LOG_INF("sdfs adt music param size:0x%x", param->size);

                    adt_music_search_flow_id(param->ptr, &tmp_adt_tag_info);
				}
		}
#if (1 == CONFIG_DSP_HFP_VERSION)
			if (type == MEDIA_EFFECT_TYPE_BTSPEECH) {
				param->size = tflv_get_hfp_size(
					param->ptr, (u16_t)param->size);
				param->ptr = tflv_get_hfp_addr(
					param->ptr, (u16_t)param->size);
			}
#endif
			SYS_LOG_INF("Load %s, size=%d\n", efx_name, param->size);
			return 0;
		}
	}

	SYS_LOG_WRN("%s not found\n", efx_name);
	return -ENOENT;
}

static void adt_karaoke_search_flow_id(const char *file_base, adt_tag_info *tag_info)
{
	adt_module_id* p_module_id;
    int module_type = 0;

    //printk("sssssss line=%d, func=%s, %s, %d, %d, %d\n",
    //    __LINE__, __func__, tag_info->tag, tag_info->flow_node_offset,
    //    tag_info->flow_node_size, sizeof(adt_module_id));
	if (tag_info->flow_node_offset == 0) {
        return;
	}

    while(module_type < ADT_KARAOKE_FLOW_TYPE_NUM) {
        adt_karaoke_flow_id[module_type] = -1;
		p_module_id = (adt_module_id*)(file_base + tag_info->flow_node_offset);
		for (int i = 0; i < tag_info->flow_node_size/sizeof(adt_module_id); i++) {
            //printk("%d: %s, %s\n", i, p_module_id->flow_node_name, adt_karaoke_flow_name[module_type]);
			if (strcmp(p_module_id->flow_node_name, adt_karaoke_flow_name[module_type]) == 0) {
				adt_karaoke_flow_id[module_type] = p_module_id->flow_id;
                //printk("get adt id %s:%d\n", adt_karaoke_flow_name[module_type], adt_karaoke_flow_id[module_type]);
				break;
			}
			p_module_id++;
		}

        module_type++;
    }
}

int audio_policy_get_mic_param_aadt(media_effect_param_t *param, void *addr)
{
    uint8_t flag = 0;
    short data_id = 0;
    short data_size = 0;
    struct device *f_dev = (struct device *)device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
    const struct partition_entry *part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);

    if (property_get("AADT_MSE", &flag, sizeof(flag)) > 0) {
	if (!part || !f_dev) {
	    printk("aadt save:%p,%p err\n", part, f_dev);
	    return -1;
	}

        if (flag) {
            u8_t *mapping_addr = soc_memctrl_create_temp_mapping(part->offset + 1024 * 4 * AADT_MSE, 0, 0);

            SYS_LOG_INF("aadt mse info");

            data_id = ((mapping_addr[3] << 8) & 0xFF00) + mapping_addr[2];
            data_size = ((mapping_addr[5] << 8) & 0xFF00) + mapping_addr[4];
            if (data_id != AADT_MSE + 1) {
                SYS_LOG_ERR("err mse info id");
		soc_memctrl_clear_temp_mapping(mapping_addr);
                return -1;
            }

            printk("data len:0x%x 0x%x %d\n", mapping_addr[4], mapping_addr[5], data_size);
	    
	    param->ptr = mapping_addr + 8;
	    param->size = data_size;

	    if (param->size > sizeof(adt_tag_info)) { 
		    adt_tag_info tmp_adt_tag_info;
		    char *pTagInfo = param->ptr;
		    pTagInfo = pTagInfo + param->size - sizeof(adt_tag_info);
		    memcpy(&tmp_adt_tag_info, pTagInfo, sizeof(adt_tag_info));
		    if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) == 0) {
			    param->size = tmp_adt_tag_info.flow_param_size;
			    LOG_INF("nor adt mic param size:0x%x", param->size);

                adt_karaoke_search_flow_id(param->ptr, &tmp_adt_tag_info);
		    }
	    }

	    memcpy(addr, param->ptr, param->size);
	    soc_memctrl_clear_temp_mapping(mapping_addr);
	    SYS_LOG_INF("\n********* nor mic effect ********\n");
        }
    }
    return -1;
}

int audio_policy_get_mic_param(media_effect_param_t *param,int sub_type, int volume, int samplerate)
{
	int ret = 0;
	//int i = 0;
	char efx_name[32];

	if (!param) {
		return -EINVAL;
	}

	//for(i = volume; i < 32; i ++){
	if(sub_type >= ARRAY_SIZE(mic_effec_name)){
		return -EINVAL;
	}

	snprintf(efx_name, sizeof(efx_name), "%s.adx", mic_effec_name[sub_type]);
	//}
	ret = sd_fmap(efx_name, (void**)&param->ptr, &param->size);
	if (!ret) {
		if (param->size > sizeof(adt_tag_info)) { 
			adt_tag_info tmp_adt_tag_info;
			char *pTagInfo = param->ptr;
			pTagInfo = pTagInfo + param->size - sizeof(adt_tag_info);
			memcpy(&tmp_adt_tag_info, pTagInfo, sizeof(adt_tag_info));
			if (memcmp(tmp_adt_tag_info.tag, "TAG", 4) == 0) {
				param->size = tmp_adt_tag_info.flow_param_size;
				LOG_INF("sdfs adt mic param size:0x%x", param->size);

                adt_karaoke_search_flow_id(param->ptr, &tmp_adt_tag_info);
			}
		}
		SYS_LOG_INF("Load %s, addr 0x%x, size=%d\n", efx_name, (int)param->ptr, param->size);
		return 0;
	}

	SYS_LOG_WRN("%s not found\n", efx_name);

	return -ENOENT;
}

int32_t audio_policy_get_adt_music_flow_id(adt_music_flow_type_e type)
{
    return adt_music_flow_id[type];
}

int32_t audio_policy_get_adt_karaoke_flow_id(adt_karaoke_flow_type_e type)
{
    return adt_karaoke_flow_id[type];
}

