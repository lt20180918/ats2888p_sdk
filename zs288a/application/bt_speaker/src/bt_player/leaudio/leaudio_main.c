/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief le audio app main.
 */

#include "leaudio.h"
//#include "app_config.h"
#include <bt_player.h>


static struct leaudio_app_t *p_leaudio_app;


#ifdef CONFIG_TOOL
void _leaudio_sys_cmd_process_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	extern void leaudio_process_sys_cmd(struct leaudio_app_t *leaudio);
	leaudio_process_sys_cmd(p_leaudio_app);
}
#endif

static int _leaudio_init(void)
{
	//CFG_Struct_BTMusic_Multi_Dae_Settings multidae_setting;
	//CFG_Struct_Audio_More_Settings wl_mic_multidae_setting;

	p_leaudio_app = app_mem_malloc(sizeof(struct leaudio_app_t));
	if (!p_leaudio_app) {
		SYS_LOG_ERR("malloc fail!\n");
		return -ENOMEM;
	}

	memset(p_leaudio_app, 0, sizeof(struct leaudio_app_t));

#if 0
	app_config_read
    (
        CFG_ID_BTMUSIC_MULTI_DAE_SETTINGS,
        &multidae_setting, 0, sizeof(CFG_Struct_BTMusic_Multi_Dae_Settings)
    );

	p_leaudio_app->multidae_enable = multidae_setting.Enable;
	p_leaudio_app->dae_cfg_nums = multidae_setting.Cur_Dae_Num + 1;
	p_leaudio_app->current_dae = 0;

    /* 从vram读回当前音效 */
    if (p_leaudio_app->multidae_enable) {
        if (property_get(BTMUSIC_MULTI_DAE, &p_leaudio_app->current_dae, sizeof(uint8_t)) < 0) {
            p_leaudio_app->current_dae = 0;
			property_set(BTMUSIC_MULTI_DAE, &p_leaudio_app->current_dae, sizeof(uint8_t));
		}

        if (p_leaudio_app->current_dae > p_leaudio_app->dae_cfg_nums) {
            p_leaudio_app->current_dae = 0;
			property_set(BTMUSIC_MULTI_DAE, &p_leaudio_app->current_dae, sizeof(uint8_t));
		}

		leaudio_multi_dae_adjust(p_leaudio_app->current_dae);
    } else {
		app_config_read
		(
			CFG_ID_BT_MUSIC_DAE,
			&p_leaudio_app->dae_enalbe, offsetof(CFG_Struct_BT_Music_DAE, Enable_DAE), sizeof(cfg_uint8)
		);

		app_config_read
		(
			CFG_ID_BT_MUSIC_DAE_AL,
			p_leaudio_app->cfg_dae_data, 0, CFG_SIZE_BT_MUSIC_DAE_AL
		);
	}

	app_config_read
	(
		CFG_ID_AUDIO_MORE_SETTINGS,
		&wl_mic_multidae_setting, 0, sizeof(CFG_Struct_Audio_More_Settings)
	);
	
	p_leaudio_app->wl_mic_multidae_enable = wl_mic_multidae_setting.WirelessMic_Multi_Dae_Enable;
	p_leaudio_app->wl_mic_dae_cfg_nums = wl_mic_multidae_setting.WirelessMic_Multi_Dae_Cur_Dae_Num + 1;
	p_leaudio_app->wl_mic_current_dae = 0;

    /* 从vram读回当前音效Index */
    if (p_leaudio_app->wl_mic_multidae_enable) {
        if (property_get(WL_MIC_MULTI_DAE, &p_leaudio_app->wl_mic_current_dae, sizeof(uint8_t)) < 0) {
            p_leaudio_app->current_dae = 0;
			property_set(WL_MIC_MULTI_DAE, &p_leaudio_app->wl_mic_current_dae, sizeof(uint8_t));
		}

        if (p_leaudio_app->wl_mic_current_dae > p_leaudio_app->wl_mic_dae_cfg_nums) {
            p_leaudio_app->wl_mic_current_dae = 0;
			property_set(WL_MIC_MULTI_DAE, &p_leaudio_app->wl_mic_current_dae, sizeof(uint8_t));
		}
    }
#endif

	//audio_system_set_stream_volume(AUDIO_STREAM_LE_AUDIO_MUSIC, audio_system_get_stream_volume(AUDIO_STREAM_LE_AUDIO_MUSIC));	


#ifdef CONFIG_TOOL
	thread_timer_init(&p_leaudio_app->sys_cmd_process_timer, _leaudio_sys_cmd_process_handler, NULL);
	thread_timer_start(&p_leaudio_app->sys_cmd_process_timer, 200, 50);
#endif

	bt_manager_umr_stream_restore();

	return 0;
}


static int _leaudio_exit(void)
{
	if (!p_leaudio_app) {
		goto exit;
	}

#ifdef CONFIG_DEV_ROLE_LOG
	if (thread_timer_is_running(&p_leaudio_app->dev_role_log_timer))
		thread_timer_stop(&p_leaudio_app->dev_role_log_timer);
#endif

	if (thread_timer_is_running(&p_leaudio_app->monitor_timer))
		thread_timer_stop(&p_leaudio_app->monitor_timer);

#ifdef CONFIG_TOOL
    thread_timer_stop(&p_leaudio_app->sys_cmd_process_timer);
#endif

	leaudio_stop_capture();
	leaudio_stop_playback();

	if ((!p_leaudio_app->playback_player || !p_leaudio_app->playback_player_run)
		&& (!p_leaudio_app->capture_player || !p_leaudio_app->capture_player_run)) {
		leaudio_set_share_info(false, false);
		leaudio_exit_playback();
		leaudio_exit_capture();
	}

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

	app_mem_free(p_leaudio_app);
	p_leaudio_app = NULL;

exit:

	SYS_LOG_INF("exit finished\n");
	return 0;
}


static int leaudio_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, cmd %d, value %d\n", msg->type, msg->cmd, msg->value);
	switch (msg->type) {
	case MSG_BT_EVENT:
		leaudio_bt_event_proc(msg);
		break;

	case MSG_MEDIA_EVENT:
		leaudio_media_event_proc(msg);
		break;
#if 0
	case MSG_APP_SYNC_MUSIC_DAE:
	{
		u8_t dae_index = msg->value;
		if (p_leaudio_app->multidae_enable == 0 || dae_index >= p_leaudio_app->dae_cfg_nums)
			break;
		
		leaudio_multi_dae_adjust(dae_index);
		break;
	}

	case MSG_APP_UPDATE_MUSIC_DAE:
	{
		if (msg->type == 0) {
			if (p_leaudio_app->dae_cfg_nums > 1) {
				leaudio_multi_dae_adjust(p_leaudio_app->dae_cfg_nums - 1);
			}
		} else {
			leaudio_update_dae();
		}
		break;
	}

	case MSG_APP_SYNC_MIC_MUTE:
	{
		int mic_mute = (int) msg->value;
		SYS_LOG_INF("mic mute:%d", mic_mute);
		p_leaudio_app->mic_mute = mic_mute;
		audio_system_mute_microphone(p_leaudio_app->mic_mute);
		break;
	}

	case MSG_APP_SYNC_NR_FLAG:
	{
		int nr_flag = (int) msg->value;
		SYS_LOG_INF("nr flag:%d", nr_flag);
		//audio_system_set_microphone_nr_flag(nr_flag);
		break;
	}
#endif	
	default:
		SYS_LOG_DBG("error: 0x%x!\n", msg->type);
		break;
	}

	return 0;
}

struct leaudio_app_t *leaudio_get_app(void)
{
	return p_leaudio_app;
}

typedef struct state_map
{
	u32_t bt_manager_state;
	u32_t main_ui_state;
}state_map_t;

static const state_map_t leaudio_state_map[] = {
	{BT_MEDIA_STATUS_PAUSED, BTPLAYER_STATE_PAUSED},
	{BT_MEDIA_STATUS_PLAYING, BTPLAYER_STATE_PLAYING},
	
	{BT_CALL_STATUS_NONE, BTPLAYER_STATE_CALL_NONE},
	{BT_CALL_STATUS_INCOMING, BTPLAYER_STATE_CALL_INCOMING},
	{BT_CALL_STATUS_OUTGOING, BTPLAYER_STATE_CALL_OUTGOING},
	{BT_CALL_STATUS_ONGOING, BTPLAYER_STATE_CALL_ONGOING},
	//{BT_CALL_STATUS_3WAYOUT, BTPLAYER_STATE_CALL_3WAYOUT},
	//{BT_CALL_STATUS_MULTIPARTY, BTPLAYER_STATE_CALL_MULTIPARTY},
	{BT_CALL_STATUS_3WAYIN, BTPLAYER_STATE_CALL_3WAYIN},
	{BT_CALL_STATUS_SIRI, BTPLAYER_STATE_CALL_SIRI},
	{0xffffffff, 0},
};
	
static uint32_t _leaudio_get_state(void)
{
	struct leaudio_app_t *leaudio_context = leaudio_get_app();
	if(!leaudio_context)
	{
		SYS_LOG_ERR("leaudio_context err\n");
		return BT_MEDIA_STATUS_PAUSED;
	}

	uint32_t bt_manager_status = 0;
	uint32_t leaudio_state = 0;
	uint32_t index = 0;
	
	switch(leaudio_context->current_scene)
	{
		case SCENE_LE_CALL:
			SYS_LOG_INF("LE CALL\n");
			bt_manager_status = bt_manager_umr_call_get_status();
			break;

		case SCENE_LE_MUSIC:
			SYS_LOG_INF("LE MUSIC\n");
			bt_manager_status = bt_manager_umr_media_get_status();
			break;
	}

	while(leaudio_state_map[index].bt_manager_state != 0xffffffff)
	{
		if(leaudio_state_map[index].bt_manager_state & bt_manager_status)
			leaudio_state |= leaudio_state_map[index].main_ui_state;
		
		index++;
	}

	return leaudio_state;
}


BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_LE_AUDIO, BTPLAYER_LE_AUDIO_PRIORITY, _leaudio_init, _leaudio_exit, 
leaudio_proc_msg, _leaudio_get_state);

