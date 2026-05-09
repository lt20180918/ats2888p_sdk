/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief le audio app ctrl
 */

#include "leaudio.h"
#include "ui_event.h"
#include <sys_event.h>
//#include "system_notify.h"

#if (defined CONFIG_CONSUMER_EQ || defined CONFIG_SPEAKER_EQ)
#include "consumer_eq.h"
#endif

void leaudio_switch_mic_mute(void)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	leaudio->mic_mute ^= 1;

	if (!leaudio->capture_player || !leaudio->capture_player_run) {
		SYS_LOG_INF("capture null\n");
		return;
	}

	audio_system_mute_microphone(leaudio->mic_mute);

	if (leaudio->mic_mute) {
		SYS_LOG_INF("mute");
		bt_player_event_notify(BTPLAYER_EVENT_MIC_MUTE_ON, NULL, 0);
	} else {
		SYS_LOG_INF("unmute");
		bt_player_event_notify(BTPLAYER_EVENT_MIC_MUTE_OFF, NULL, 0);
	}
}

/* 需要在配置工具中配置每个音效事件对应的语音
 */
uint8_t leaudio_get_dae_notify(uint8_t dae_notify_index)
{
    static const uint8_t dae_notify_array[] =
    {
        SYS_EVENT_DAE_DEFAULT,    // 默认音效
        SYS_EVENT_DAE_CUSTOM1,    // 自定义音效1
        SYS_EVENT_DAE_CUSTOM2,    // 自定义音效2
        SYS_EVENT_DAE_CUSTOM3,    // 自定义音效3
        SYS_EVENT_DAE_CUSTOM4,    // 自定义音效4
        SYS_EVENT_DAE_CUSTOM5,    // 自定义音效5
        SYS_EVENT_DAE_CUSTOM6,    // 自定义音效6
        SYS_EVENT_DAE_CUSTOM7,    // 自定义音效7
        SYS_EVENT_DAE_CUSTOM8,    // 自定义音效8
        SYS_EVENT_DAE_CUSTOM9,    // 自定义音效9
    };

    if (dae_notify_index >= ARRAY_SIZE(dae_notify_array))
        return SYS_EVENT_NONE;

    return dae_notify_array[dae_notify_index];
}

void leaudio_update_dae(void)
{
    struct leaudio_app_t *leaudio = (struct leaudio_app_t *)leaudio_get_app();

    if (!leaudio->playback_player) {
        return;
    }

#ifdef CONFIG_CONSUMER_EQ
    /*it requests the last multidae is CONSUMER EQ*/
    if (leaudio->multidae_enable && leaudio->current_dae == leaudio->dae_cfg_nums - 1) {
        consumer_eq_patch_param(leaudio->cfg_dae_data, sizeof(leaudio->cfg_dae_data));
    }
#endif
#ifdef CONFIG_SPEAKER_EQ
    speaker_eq_patch_param(leaudio->cfg_dae_data, sizeof(leaudio->cfg_dae_data));
#endif

	//media_player_update_effect_param(leaudio->playback_player, leaudio->cfg_dae_data, CFG_SIZE_BT_MUSIC_DAE_AL);
}

void leaudio_multi_dae_adjust(uint8_t dae_index)
{
#if 0
    struct leaudio_app_t *leaudio = (struct leaudio_app_t *)leaudio_get_app();

    uint8_t dae_id = CFG_ID_BT_MUSIC_DAE_AL;

	SYS_LOG_INF("%d\n", dae_index);

    if (dae_index > 0)
    {
        dae_id = CFG_ID_BTMUSIC_MULTIDAE_CUSTOM_AL + dae_index - 1;
        app_config_read(dae_id, &leaudio->dae_enalbe, CFG_SIZE_BT_MUSIC_DAE_AL, sizeof(cfg_uint8));
    }
    else
    {
        app_config_read
        (
            CFG_ID_BT_MUSIC_DAE,
            &leaudio->dae_enalbe, offsetof(CFG_Struct_BT_Music_DAE, Enable_DAE), sizeof(cfg_uint8)
        );
    }

    /* 已经播报语音 */
    if (app_config_read(dae_id, leaudio->cfg_dae_data, 0, CFG_SIZE_BT_MUSIC_DAE_AL) == 0)
    {
        SYS_LOG_ERR("no dae 0x%x\n", dae_id);
        leaudio->dae_enalbe = 0;
		leaudio->multidae_enable = 0;
        return;
    }

	leaudio->current_dae = dae_index;

	if (leaudio->playback_player)
	{
		media_player_set_effect_enable(leaudio->playback_player, leaudio->dae_enalbe);
		leaudio_update_dae();
	}

	property_set(BTMUSIC_MULTI_DAE, &leaudio->current_dae, sizeof(uint8_t));
#endif	
}

void leaudio_wl_mic_multi_dae_adjust(uint8_t dae_index, void *cfg_wl_mic_dae_data)
{
#if 0

    struct leaudio_app_t *leaudio = (struct leaudio_app_t *)leaudio_get_app();
	void *pbuf = cfg_wl_mic_dae_data;
	int malloc_inner_flag = 0; 

    uint8_t dae_id = CFG_ID_LEAUDIO_CALL_DAE_AL;
	uint8_t wl_mic_enable_dae;

	if (!leaudio->capture_player) {
		SYS_LOG_INF("capture_player null");
		return;
	}

	if (!pbuf) {
		pbuf = mem_malloc(CFG_SIZE_LEAUDIO_CALL_DAE_AL);
		if (!pbuf) {
			SYS_LOG_ERR("malloc fail");
			return;
		}
		malloc_inner_flag = 1;
	}

	SYS_LOG_INF("%d\n", dae_index);

    if (dae_index > 0) {
        dae_id = CFG_ID_WL_MIC_MULTIDAE_CUSTOM_AL + dae_index - 1;
        app_config_read(dae_id, &wl_mic_enable_dae, CFG_SIZE_LEAUDIO_CALL_DAE_AL, sizeof(cfg_uint8));
    } else {
		app_config_read
        (
            CFG_ID_LEAUDIO_CALL_MIC_DAE,
            &wl_mic_enable_dae, offsetof(CFG_Struct_LEAUDIO_Call_MIC_DAE, Enable_DAE), sizeof(cfg_uint8)
        );
    }

    if (app_config_read(dae_id, pbuf, 0, CFG_SIZE_LEAUDIO_CALL_DAE_AL) == 0)
    {
        SYS_LOG_ERR("no dae 0x%x\n", dae_id);
		goto __exit0;
    }

	leaudio->wl_mic_current_dae = dae_index;

	media_player_set_upstream_dae_enable(leaudio->capture_player, wl_mic_enable_dae);

	media_player_update_effect_param(leaudio->capture_player, pbuf, CFG_SIZE_LEAUDIO_CALL_DAE_AL);

	property_set(WL_MIC_MULTI_DAE, &leaudio->wl_mic_current_dae, sizeof(uint8_t));

	__exit0:

	if (malloc_inner_flag) {
		mem_free(pbuf);
	}
#endif	
}

