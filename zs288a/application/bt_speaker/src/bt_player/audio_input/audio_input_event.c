/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio_input event
 */

#include "audio_input.h"
#include "tws_bms.h"
#include "auracast.h"
#ifdef CONFIG_ESD_MANAGER
#include "esd_manager.h"
#endif

#include <sdfs.h>

int audio_input_get_stream_type(u16_t audio_mode)
{
    int stream_type;

    switch(audio_mode) {
    case AUDIO_INPUT_MODE_I2SRX:
        stream_type = AUDIO_STREAM_I2S_RX0;
        break;
    case AUDIO_INPUT_MODE_I2SRX1:
        stream_type = AUDIO_STREAM_I2S_RX1;
        break;
    case AUDIO_INPUT_MODE_SPDIF:
        stream_type = AUDIO_STREAM_SPDIF_RX;
        break;
    default:
        stream_type = AUDIO_STREAM_LINEIN;
        break;
    }
	return stream_type;
}

static void _audio_input_volume_adjust(int adjust)
{
	if(0 == adjust)
		return;
	
	struct audio_input_app_t *audio_input = audio_input_get_app();
	int stream_type = audio_input_get_stream_type(audio_input->audio_input_mode);
	int old_volume = system_volume_get(stream_type);
	int new_volume = old_volume + adjust;
	if(new_volume < 0){
		new_volume = 0;
		system_volume_set(stream_type, new_volume, false);
		app_tws_pawr_send_volume(padv_volume_map(system_volume_get(stream_type), 1));
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
		return;
	}
	
	if(old_volume == system_volume_set(stream_type, new_volume, false))
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(stream_type), 1));
	return;
}

static void _audio_input_volume_set_level(int level)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();
	int stream_type = audio_input_get_stream_type(audio_input->audio_input_mode);

	int old_volume = system_volume_get(stream_type);
	int new_volume = level;
	if(old_volume == new_volume)
		return;
	
	if(new_volume < 0){
		new_volume = 0;
		system_volume_set(stream_type, new_volume, false);
		app_tws_pawr_send_volume(padv_volume_map(system_volume_get(stream_type), 1));
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
		return;
	}
	
	if(old_volume == system_volume_set(stream_type, new_volume, false))
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(stream_type), 1));
	return;
}

void audio_input_media_event_proc(struct app_msg *msg)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();
	btplayer_context_t *ctx = btplayer_get_context();
	int volume = 0;

	if(!audio_input)
		return;

	switch(msg->cmd)
	{ 
		case BTPLAYER_CMD_MEDIA_PLAY:
		{
			SYS_LOG_INF("play\n");
			audio_input_start_play();
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
			break;
		}
		case BTPLAYER_CMD_MEDIA_PAUSE:
		{
			SYS_LOG_INF("pause\n");
			audio_input_stop_play();
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
			break;
		}
		case BTPLAYER_CMD_MEDIA_RESTART:
		{
			SYS_LOG_INF("media restart\n");
			audio_input_stop_play();
			audio_input_start_play();
			break;
		}
		case BTPLAYER_CMD_BMS_INIT:
		{
			if(audio_input->playing) {
				audio_input->player_run = 1;
			}
			audio_input_stop_play();
			karaoke_player_pause();
			bms_source_init();
			karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			break;
		}
		case BTPLAYER_CMD_BMS_EXIT:
		{
			if(audio_input->playing) {
				audio_input->player_run = 1;
			}
			audio_input_stop_play();
			karaoke_player_pause();
			bms_source_exit();
			karaoke_player_resume(TWS_PAWR_ROLE_NONE);
			if(audio_input->player_run) {
				audio_input_start_play();
				audio_input->player_run = 0;
			}
			break;
		}


		case BTPLAYER_CMD_AURACAST_ENTER:
		{
			if (ctx->auracast_mode == 0) {
				ctx->auracast_mode = 1;

				if (audio_input->playing || ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS) {
					SYS_LOG_INF("enter bms");
					audio_input_stop_play();
					karaoke_player_pause();
					auracast_bms_source_init();
					karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
				}else{
					auracast_bmr_sink_init();
				}
			}else{
				SYS_LOG_WRN("already enter auracast");
			}

			break;
		}

		case BTPLAYER_CMD_AURACAST_EXIT:
		{
			if (ctx->auracast_mode == 1) {
				if (auracast_bms_source_inited()) {
					//bms inited
					SYS_LOG_INF("exit bms");

					if(audio_input->playing) {
						audio_input->player_run = 1;
					}
					audio_input_stop_play();
					karaoke_player_pause();
					auracast_bms_source_exit();
					karaoke_player_resume(TWS_PAWR_ROLE_NONE);
					if(audio_input->player_run) {
						audio_input_start_play();
						audio_input->player_run = 0;
					}
				}
				else{
					//bmr inited
					SYS_LOG_INF("exit bmr");
					auracast_bmr_sink_exit();
				}
				ctx->auracast_mode = 0;
			}else{
				SYS_LOG_WRN("already exit auracast");
 			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_BMR_TO_BMS:
		{
			if (auracast_bmr_sink_inited()) {
				printk("switch bmr to bms");
				auracast_bmr_sink_exit();
				audio_input_stop_play();
				karaoke_player_pause();
				auracast_bms_source_init();
				karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_BMS_TO_BMR:
		{
			if (auracast_bms_source_inited()) {
				audio_input_stop_play();
				karaoke_player_pause();
				auracast_bms_source_exit();
				karaoke_player_resume(TWS_PAWR_ROLE_NONE);
				auracast_bmr_sink_init();
			}
			break;
		}

		case BTPLAYER_CMD_VOLUME_SET_SYNC_BT:
		case BTPLAYER_CMD_VOLUME_SET:
		{
			memcpy(&volume, msg->ptr, sizeof(volume));
			_audio_input_volume_set_level(volume);
			break;
		}
		case BTPLAYER_CMD_VOLUME_UP:
		{
			SYS_LOG_INF("volume up");
			_audio_input_volume_adjust(1);
			break;
		}
		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			SYS_LOG_INF("volume down");
			_audio_input_volume_adjust(-1);
			break;
		}
		case BTPLAYER_CMD_EQ_SWITCH:
		{
			break;
		}
		case BTPLAYER_CMD_AUDIO_INPUT_SWITCH:
		{
#ifdef CONFIG_AUDIO_INPUT_I2SRX
			if (audio_input->audio_input_mode == AUDIO_INPUT_MODE_AUXIN) {
				audio_input->audio_input_mode = AUDIO_INPUT_MODE_I2SRX;
				SYS_LOG_INF("audio input switch to I2SRX");
			} else {
				audio_input->audio_input_mode = AUDIO_INPUT_MODE_AUXIN;
				SYS_LOG_INF("audio input switch to AUXIN");
			}
			audio_input->need_restart_play = 1;
#endif
			#if 0
			{
				static int alc_onoff = 1;
				alc_onoff = !alc_onoff;
				SYS_LOG_INF("ALC onoff: %d\n", alc_onoff);
				media_voice_ds_effect_alc_onoff("v_ds_alc.adt", "AUX_ALC", alc_onoff, audio_input->player);
			}
			#endif
			#if 0
			{
				audio_system_set_nrf_enable(!audio_system_get_nrf_enable());
				SYS_LOG_INF("switch nrf:%d", audio_system_get_nrf_enable());
			}
			#endif
			#if 0
			{
				int level = audio_system_get_nrf_level();
				level ++;
				if (level > 5) {
					level = 0;
				}
				audio_system_set_nrf_level(level);
				SYS_LOG_INF("set nrf level:%d", audio_system_get_nrf_level());
			}
			#endif
			break;
		}
		default:
		{
			SYS_LOG_ERR("unknow media event %d\n", msg->cmd);
			break;
		}
	}
}

static int audio_input_bms_handle_source_config(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_config(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_config(req);
	}else{
		SYS_LOG_ERR("");
	}

	return 0;
}

static int audio_input_handle_source_enable(void *req)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();

	if (tws_bms_source_inited()) {
		bms_handle_source_enable(req);
//      	karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		if(audio_input->player_run) {
			audio_input_start_play();
			audio_input->player_run = 0;
		}
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_enable(req);
//      	karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		audio_input_start_play();
	}else{
		SYS_LOG_ERR("");
	}

	return 0;
}

static int audio_input_handle_source_disable(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_disable(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_disable(req);
	}else{
		SYS_LOG_ERR("");
	}
	return 0;
}

static int audio_input_handle_source_release(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_release(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_release(req);
	}else{
		SYS_LOG_ERR("");
	}
	return 0;
}

void audio_input_bt_event_proc(struct app_msg *msg)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();

	if(!audio_input)
		return;

	SYS_LOG_INF("bt event %d\n", msg->cmd);
	switch (msg->cmd) {
//      case BT_TWS_CONNECTED: //18
//      	//audio_input_handle_tws_connected();
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//      	break;
//
//      case BT_TWS_DISCONNECTED: //19
//      	//audio_input_handle_tws_disconnected();
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//      	break;

	case BT_BMS_CONFIG:
		audio_input_bms_handle_source_config(msg->ptr);
		break;

	case BT_BMS_ENABLE:
		audio_input_handle_source_enable(msg->ptr);
		break;

	case BT_BMS_DISABLE:
		audio_input_handle_source_disable(msg->ptr);
		break;

	case BT_BMS_RELEASE:
		audio_input_handle_source_release(msg->ptr);
		break;

	case BT_BMR_BASE_CONFIG:
		auracst_bmr_handle_sink_base_config(msg->ptr);
		break;
	
	case BT_BMR_CONFIG:
		auracast_bmr_handle_sink_config(msg->ptr);
		break;
	
	case BT_BMR_ENABLE:
		auracast_bmr_handle_sink_enable(msg->ptr);
		btplayer_do_mode_switch(BTPLAYER_MODE_AURACAST_BMR);
		break;
	case BT_BMR_DISABLE:
		auracast_bmr_handle_sink_disable(msg->ptr);
		auracst_bmr_sink_start_scan();
		break;
	case BT_BMR_RELEASE:
		auracast_bmr_handle_sink_release(msg->ptr);
		break;	

	default:
		break;
	}
}
