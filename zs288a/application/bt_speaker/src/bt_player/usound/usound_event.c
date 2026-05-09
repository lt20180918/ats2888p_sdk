/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief usound event
 */

#include "usound.h"
//#include <usb/class/usb_audio.h>

#ifdef CONFIG_ESD_MANAGER
#include "esd_manager.h"
#endif
#include "tws_bms.h"
#include "auracast.h"

void usound_media_event_proc(struct app_msg *msg)
{
	usound_context_t *usound = usound_get_context();
	btplayer_context_t *ctx = btplayer_get_context();
	if (!usound)
		return;

	switch(msg->cmd)
	{
		case BTPLAYER_CMD_MEDIA_PLAY:
		{
//      		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
			usb_hid_pause_play();
			break;
		}

		case BTPLAYER_CMD_MEDIA_PAUSE:
		{
			usb_hid_pause_play();
//      		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
			break;
		}

		case BTPLAYER_CMD_MEDIA_RESTART:
			SYS_LOG_INF("media restart\n");
			usound_download_stop_play();
			usound_download_start_play();
			break;

		case BTPLAYER_CMD_MEDIA_PLAY_NEXT:
		{
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NEXT, NULL, 0);
			usb_hid_play_next();
			break;
		}

		case BTPLAYER_CMD_MEDIA_PLAY_PREV: 
		{
			bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PREV, NULL, 0);
			usb_hid_play_prev();
			break;
		}

		case BTPLAYER_CMD_VOLUME_UP:
		{
			u8_t max_volume = audio_policy_get_max_volume(AUDIO_STREAM_USOUND);
			if (usound->current_volume_level >= max_volume) {
				usound->current_volume_level = max_volume;
//				bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
//				break;
			}
			usound->volume_req_type = USOUND_VOLUME_INC;
			usound->volume_req_level = usound->current_volume_level + 1;
			usb_hid_volume_up();
			usound->current_volume_level = usound->volume_req_level;
//			system_volume_set(AUDIO_STREAM_USOUND, usound->current_volume_level, false);
			break;
		}

		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			u8_t min_volume = audio_policy_get_min_volume(AUDIO_STREAM_USOUND);
			if (usound->current_volume_level <= min_volume) {
				usound->current_volume_level = min_volume;
//				bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
//				break;
			}
			usound->volume_req_type = USOUND_VOLUME_DEC;
			usound->volume_req_level = usound->current_volume_level - 1;
			usb_hid_volume_down();
			usound->current_volume_level = usound->volume_req_level;
//			system_volume_set(AUDIO_STREAM_USOUND, usound->current_volume_level, false);
			break;
		}
		
		case BTPLAYER_CMD_VOLUME_SET:
		{
			int volume = 0;
			memcpy(&volume, msg->ptr, sizeof(volume));
			system_volume_set(AUDIO_STREAM_USOUND, volume, false);
			app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_USOUND), 1));
			break;
		}

		case BTPLAYER_CMD_BMS_INIT:
		{
			usound_download_stop_play();
			karaoke_player_pause();
			bms_source_init();
			karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			break;
		}

		case BTPLAYER_CMD_BMS_EXIT:
		{
			usound_download_stop_play();
			karaoke_player_pause();
			bms_source_exit();
			karaoke_player_resume(TWS_PAWR_ROLE_NONE);
			usound_download_start_play();
			break;
		}

		case BTPLAYER_CMD_AURACAST_ENTER:
		{
			if (ctx->auracast_mode == 0) {
				ctx->auracast_mode = 1;
				if (usound->playing || ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS) {
					SYS_LOG_INF("enter bms");
					usound_download_stop_play();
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
					usound_download_stop_play();
					karaoke_player_pause();
					auracast_bms_source_exit();
					karaoke_player_resume(TWS_PAWR_ROLE_NONE);
#ifndef CONFIG_SUPPORT_UAC_MIX
					usound_download_start_play();
#endif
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
				usound_download_stop_play();
				karaoke_player_pause();
				auracast_bms_source_init();
				karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
//      			usound_download_start_play();
			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_BMS_TO_BMR:
		{
			if (auracast_bms_source_inited()) {
				usound_download_stop_play();
				karaoke_player_pause();
				auracast_bms_source_exit();
				karaoke_player_resume(TWS_PAWR_ROLE_NONE);
				auracast_bmr_sink_init();
			}
			break;
		}

		default:
			break;
		
		
	}
}



void usound_event_proc(struct app_msg *msg)
{
	usound_context_t *usound = usound_get_context();
	if (!usound)
		return;
	
	switch (msg->cmd) 
	{	
		case MSG_USOUND_STREAM_START:  
		{
			SYS_LOG_INF("USOUND EXIT ENERGY SAVING MODE\n");
			//uac_set_download_stream(usound->download_stream);
			if (!usound->playing) {
				usound_download_start_play();
			}

			break;
		}
			
		case MSG_USOUND_STREAM_STOP:
		{
			SYS_LOG_INF("USOUND ENTER ENERGY SAVING MODE\n");
			//uac_set_download_stream(NULL);
			if (usound->playing) {
				usound_download_stop_play();
			}

			break;
		}

		default:
			break;
	}

#ifdef CONFIG_ESD_MANAGER
	{
		u8_t playing = usound->playing;

		esd_manager_save_scene(TAG_PLAY_STATE, &playing, 1);
	}
#endif

}


static int usound_bms_handle_source_config(void *req)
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

static int usound_handle_source_enable(void *req)
{	
	if (tws_bms_source_inited()) {
		bms_handle_source_enable(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_enable(req);
	}else{
		SYS_LOG_ERR("");
	}

//      karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
	usound_download_start_play();

	return 0;
}

static int usound_handle_source_disable(void *req)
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

static int usound_handle_source_release(void *req)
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


void usound_bt_event_proc(struct app_msg *msg)
{
	usound_context_t *usound = usound_get_context();

	if(!usound)
		return;

	SYS_LOG_INF("bt event %d\n", msg->cmd);
	switch (msg->cmd) {
//        case BT_TWS_CONNECTED: //18
////      	usound_handle_tws_connected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//		break;
//
//	case BT_TWS_DISCONNECTED: //19
////      	usound_handle_tws_disconnected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//		break;

	case BT_BMS_CONFIG:
		usound_bms_handle_source_config(msg->ptr);
		break;

	case BT_BMS_ENABLE:
		usound_handle_source_enable(msg->ptr);
		break;

	case BT_BMS_DISABLE:
		usound_handle_source_disable(msg->ptr);
		break;

	case BT_BMS_RELEASE:
		usound_handle_source_release(msg->ptr);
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

