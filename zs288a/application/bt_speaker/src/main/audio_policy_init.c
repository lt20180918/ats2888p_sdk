/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system audio policy
 */

#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <string.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <property_manager.h>
#include <sdfs.h>
#include "audio_effect.h"

#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include <property_manager.h>

#define MAX_AUDIO_VOL_LEVEL (16)
#define MAX_VOICE_VOL_LEVEL (15)
#define MAX_RECORD_CONFIGS (4)

#define CONFIG_XSPI_NOR_ACTS_DEV_NAME DEVICE_DT_NAME(DT_NODELABEL(spinor))

/* unit: 0.1 dB */
const short voice_da_table[MAX_VOICE_VOL_LEVEL + 1] = {
	-1003, -423, -383,  -343, -303, -263, -228, -198,
	-168, -138, -113,  -93, -73, -53,  -23,   -3,
};

/* unit: 0.1 dB */
const short tts_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	-600, -450, -380, -340, -300, -270, -240, -210, -180,
	-150, -120, -100, -80,  -60, -40, -20, 0,
};

/* unit: 0.1 dB */
static short music_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	-1480, -1080, -570, -470, -402, -346, -300, -264, -228,
	-192, -156, -130, -104,  -78, -52, -26, 0,
};

/* unit: 0.1 dB */
const short karaoke_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	-1400, -1000, -490, -390, -330, -280, -240, -210, -180,
	-150, -120, -100, -80,  -60, -40, -20, 0,
};

/* unit: 0.1 dB */
const short usound_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	-900, -600, -387, -302, -247, -207, -176, -146, -121,
	-99, -80, -63, -48, -35, -22, -10, 0,
};

/* unit: 0.1 dB */
static short postprocess_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0,
};

static short music_da_dot2ch_table[2][MAX_AUDIO_VOL_LEVEL + 1];

/* unit: 0.1 dB */
static short freq_cut_da_table[MAX_AUDIO_VOL_LEVEL + 1] = {
	-1080, -570, -470, -402, -346, -300, -264, -228,
	-192, -156, -130, -104,  -78, -52, -26, 0, 30,
};

static mic_param_t mic_param = {0};
static mic_param_t guitar_param = {0};

static record_config_t record_config[MAX_RECORD_CONFIGS];

static struct audio_policy_t system_audio_policy = {
	.audio_out_channel = AUDIO_CHANNEL_DAC | AUDIO_CHANNEL_I2STX1,
	.audio_monitor_channel = 0,
	.audio_lineout_channel = 0, //should be zero or same to audio_monitor_channel
	.i2stx1_use_dac_fifo = 0,

	.audio_in_linein_gain = 270, // 0db
#ifdef CONFIG_AUDIO_INPUT_ADC2_ADC3_DIFF_LINEIN
	.audio_in_mic_gain = 0, // 0db
#else
#ifndef CONFIG_SOC_TESTCHIP
	.audio_in_mic_gain = 270, // 27db
#else
	.audio_in_mic_gain = 150, // 15db
#endif
#endif
    .mic_param = &mic_param,
    .guitar_param = &guitar_param,
#ifdef CONFIG_TTS_FIX_VOLUME
	.tts_fixed_volume = 1,
	.tip_fixed_volume = 1,
#endif
	.tts_max_volume = 15,
	.tts_min_volume = 2,
	.music_max_volume = MAX_AUDIO_VOL_LEVEL,
	.voice_max_volume = MAX_VOICE_VOL_LEVEL,
	.volume_saveto_nvram = 1,

	.record_configs_num = MAX_RECORD_CONFIGS,
	.record_configs = record_config,

	.voice_da_table = voice_da_table,
	.voice_pa_table = NULL,

	.tts_da_table = tts_da_table,
	.tts_pa_table = NULL,

	.music_da_table = music_da_table,
	.music_pa_table = NULL,

    .usound_da_table = usound_da_table,
    .usound_pa_table = NULL,

    .karaoke_da_table = karaoke_da_table,

    .postprocess_da_table = postprocess_da_table,

    .music_da_dot2ch_table[0] = music_da_dot2ch_table[0],
    .music_da_dot2ch_table[1] = music_da_dot2ch_table[1],
    .freq_cut_da_table = freq_cut_da_table,
};


static int system_audio_load_music_vol_table(void)
{
	struct sd_file *f;
	char *name;
    int ret = -1;
    
    name = "music_da.bin";
    f = sd_fopen(name);
    if(f != NULL) {
        SYS_LOG_INF("load %s\n", name);
        ret = sd_fread(f, music_da_table, sizeof(music_da_table));
        if (ret != sizeof(music_da_table)) {
            SYS_LOG_WRN("read %s ret=%d\n", name, ret);
        }
        sd_fclose(f);
    }else{
        SYS_LOG_WRN("Failed to open %s.\n", name);
    }

    name = "post_da.bin";
    f = sd_fopen(name);
    if(f != NULL) {
        SYS_LOG_INF("load %s\n", name);
        ret = sd_fread(f, postprocess_da_table, sizeof(postprocess_da_table));
        if (ret != sizeof(postprocess_da_table)) {
            SYS_LOG_WRN("read %s ret=%d\n", name, ret);
        }
        sd_fclose(f);
    }else{
        SYS_LOG_WRN("Failed to open %s.\n", name);
    }

    name = "musiceda.bin";
    f = sd_fopen(name);
    if(f != NULL) {
        SYS_LOG_INF("load %s\n", name);
        ret = sd_fread(f, music_da_dot2ch_table, sizeof(music_da_dot2ch_table));
        if (ret != sizeof(music_da_dot2ch_table)) {
            SYS_LOG_WRN("read %s ret=%d\n", name, ret);
        }
        sd_fclose(f);
    }else{
        SYS_LOG_WRN("Failed to open %s.\n", name);
    }

#if 0 //1.1 use 2.1 effect params
    if(audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1) {
        name = "music1_1.bin";
        f = sd_fopen(name);
        if(f != NULL) {
            u8_t buf[8];
            SYS_LOG_INF("load %s\n", name);
            for (int i = 0; i < MAX_AUDIO_VOL_LEVEL + 1; i++) {
                ret = sd_fread(f, buf, 8);
                if (ret == 8) {
//                  music_da_table[i] = 0;
                    music_da_dot2ch_table[0][i] = buf[4] | (buf[5] << 8);
                    music_da_dot2ch_table[1][i] = buf[6] | (buf[7] << 8);
//                  printk("vol_%d:%d %d\n", i, music_da_dot2ch_table[0][i], music_da_dot2ch_table[1][i]);
                } else {
                    SYS_LOG_WRN("Can not load music1_1.bin\n");
				}
			}
			sd_fclose(f);
        }else{
            SYS_LOG_WRN("Failed to open %s.\n", name);
        }
    }
#endif
    return 0;
}

static int system_audio_load_karaoke_info_aadt(void)
{
    uint8_t flag = 0;
	short data_id = 0;
	short data_size = 0;
    struct device *f_dev = (struct device *)device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
    const struct partition_entry *part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);

    if (property_get("AADT_MIC", &flag, sizeof(flag)) > 0) {
		if (!part || !f_dev) {
		    printk("aadt save:%p,%p err\n", part, f_dev);
		    return -1;
		}

        if (flag) {
            u8_t *mapping_addr = soc_memctrl_create_temp_mapping(part->offset + 1024 * 4 * AADT_MIC, 0, 0);
            
            karaoke_param_t *param = (karaoke_param_t *)(mapping_addr + 8);

            SYS_LOG_INF("aadt mic info");


            data_id = ((mapping_addr[3] << 8) & 0xFF00) + mapping_addr[2];
            data_size = ((mapping_addr[5] << 8) & 0xFF00) + mapping_addr[4];
            if (data_id != AADT_MIC + 1) {
                SYS_LOG_ERR("err mic info id");
                soc_memctrl_clear_temp_mapping(mapping_addr);
                return -1;
            }

            printk("data len:0x%x 0x%x %d\n", mapping_addr[4], mapping_addr[5], data_size);

            memcpy(&mic_param, &param->mic_gain, sizeof(mic_param_t));
            memcpy(&guitar_param, &param->guitar_gain, sizeof(mic_param_t));

            audio_effect_policy_set_mixer_param(1, (uint8_t*)&param->mic_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(2, (uint8_t*)&param->guitar_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(3, (uint8_t*)&param->record_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(4, (uint8_t*)&param->uac_download_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(5, (uint8_t*)&param->uac_upload_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(6, (uint8_t*)&param->record_uac_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(7, (uint8_t*)&param->mixer7, sizeof(mixer_param_t));
            soc_memctrl_clear_temp_mapping(mapping_addr);
            SYS_LOG_INF("\n********* nor mic_bin ********\n");
            return 0;
        }
    }
    return -1;
}

void system_audio_load_karaoke_info(void)
{
    void* ptr = NULL;
    int size = 0;

    if (!system_audio_load_karaoke_info_aadt()) {
        return;
    }
    if(!sd_fmap("mic.bin", &ptr, &size)){
        karaoke_param_t *param = (karaoke_param_t *)ptr;
        memcpy(&mic_param, &param->mic_gain, sizeof(mic_param_t));
        memcpy(&guitar_param, &param->guitar_gain, sizeof(mic_param_t));

        audio_effect_policy_set_mixer_param(1, (uint8_t*)&param->mic_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(2, (uint8_t*)&param->guitar_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(3, (uint8_t*)&param->record_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(4, (uint8_t*)&param->uac_download_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(5, (uint8_t*)&param->uac_upload_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(6, (uint8_t*)&param->record_uac_mixer, sizeof(mixer_param_t));
        audio_effect_policy_set_mixer_param(7, (uint8_t*)&param->mixer7, sizeof(mixer_param_t));
    }else{
        SYS_LOG_WRN("load karaoke info err");
    }
}

static int system_audio_load_multi_channel_info_aadt(void)
{
    uint8_t flag = 0;
    u8_t header_buf[8];
	short data_id = 0;
	short data_size = 0;
    struct device *f_dev = (struct device *)device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
    const struct partition_entry *part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);

    if (property_get("AADT_CH", &flag, sizeof(flag)) > 0) {
        short multi_ch = 1;
		if (!part || !f_dev) {
		    printk("aadt save:%p,%p err\n", part, f_dev);
		    return -1;
		}

        if (flag) {
            SYS_LOG_INF("aadt ch info");
            if(flash_read(f_dev, part->offset + 1024 * 4 * AADT_CH, header_buf, 8)){
                SYS_LOG_INF("aadt channel info read err");
                return -1;
            }

            data_id = ((header_buf[3] << 8) & 0xFF00) + header_buf[2];
            data_size = ((header_buf[5] << 8) & 0xFF00) + header_buf[4];

            if (data_id != AADT_CH + 1) {
                SYS_LOG_ERR("err channel info id:%d 0x%x 0x%x addr:0x%x", data_id, header_buf[2], header_buf[3], part->offset + 1024 * 4 * AADT_CH);
                return -1;
            }

            if(flash_read(f_dev, part->offset + 1024 * 4 * AADT_CH + 8, &multi_ch, sizeof(short))){
                SYS_LOG_INF("aadt channel:%d", multi_ch);
                return -1;
            }

            audio_policy_set_multi_channel(multi_ch);
            SYS_LOG_INF("\n********* nor multi_ch ********\n");
            return 0;
        }
    }
    return -1;
}

void system_audio_load_multi_channel_info(void)
{
    void* ptr = NULL;
    int size = 0;

    if (!system_audio_load_multi_channel_info_aadt()) {
        return;
    }

    if(!sd_fmap("multi_ch.bin", &ptr, &size)){
        short multi_ch = 1;
        memcpy(&multi_ch, ptr, sizeof(short));
        audio_policy_set_multi_channel(multi_ch);
    }
    else{
        SYS_LOG_WRN("load multi ch info err");
    }
}

void system_audio_policy_init(void)
{
    system_audio_policy.adc_aux_left_chn = (uint8_t)property_get_int("LINEIN_LEFT", 1);
    system_audio_policy.adc_aux_right_chn = (uint8_t)property_get_int("LINEIN_RIGHT", 2);
    system_audio_policy.adc_mic_chn = (uint8_t)property_get_int("KARAOKE_MIC", 0);
    system_audio_policy.adc_guitar_chn = (uint8_t)property_get_int("KARAOKE_GUITAR", 3);

    memset(&record_config[0], 0, sizeof(record_config));

    record_config[0].stream_type = AUDIO_STREAM_KARAOKE;
    
    if(system_audio_policy.adc_aux_left_chn < 4) {
        record_config[0].channels++;
        record_config[0].audio_device |= (uint16_t) (1 << system_audio_policy.adc_aux_left_chn);
    }
    if(system_audio_policy.adc_aux_right_chn < 4) {
        record_config[0].channels++;
        record_config[0].audio_device |= (uint16_t) (1 << system_audio_policy.adc_aux_right_chn);
    }
    if(system_audio_policy.adc_mic_chn < 4) {
        record_config[0].channels++;
        record_config[0].audio_device |= (uint16_t) (1 << system_audio_policy.adc_mic_chn);
    }
    if(system_audio_policy.adc_guitar_chn < 4) {
        record_config[0].channels++;
        record_config[0].audio_device |= (uint16_t) (1 << system_audio_policy.adc_guitar_chn);
    }

    system_audio_load_karaoke_info();
    system_audio_load_music_vol_table();
    system_audio_load_multi_channel_info();

    audio_policy_register(&system_audio_policy);
}

void system_audio_volume_update_music_postprocess_da(short pa, u8_t vol)
{
	if(vol > MAX_AUDIO_VOL_LEVEL ){
		return;
	}

    postprocess_da_table[vol] = pa;
}


void system_audio_volume_update_music_da(short da, u8_t vol)
{
	if(vol > MAX_AUDIO_VOL_LEVEL ){
		return;
	}

	music_da_table[vol]=da;
}

void system_audio_volume_update_music_da_dot2ch(const s16_t* da0, const s16_t* da1, u8_t num)
{
	if (num > MAX_AUDIO_VOL_LEVEL + 1) {
		return;
	}
	for (int i=0; i < num; i++){
		music_da_dot2ch_table[0][i] = da0[i];
		music_da_dot2ch_table[1][i] = da1[i];
	}
}

void system_audio_volume_reset_music_da(void)
{
	for (int i = 0; i <= MAX_AUDIO_VOL_LEVEL; i++) {
        music_da_table[i] = 0;
        postprocess_da_table[i] = 0;
        music_da_dot2ch_table[0][i] = 0;
        music_da_dot2ch_table[1][i] = 0;
	}
}

