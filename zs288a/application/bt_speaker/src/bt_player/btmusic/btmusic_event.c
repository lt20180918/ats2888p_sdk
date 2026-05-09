/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt music event
 */
#include "btmusic.h"
#include "app_defines.h"
#include "tws_bms.h"
#include "auracast.h"
#include <esd_manager.h>


void bt_music_delay_resume(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	bt_manager_avrcp_play();
	bt_manager_a2dp_stream_restore();
}

#ifdef CONFIG_ESD_MANAGER
void bt_music_esd_restore(void)
{
	struct btmusic_app *btmusic = btmusic_get_app();

	if (esd_manager_check_esd()) {
		u8_t play_state = 0;

		esd_manager_restore_scene(TAG_PLAY_STATE, &play_state, 1);

		if (play_state) {
			if (thread_timer_is_running(&btmusic->monitor_timer)) {
				thread_timer_stop(&btmusic->monitor_timer);
			}
			thread_timer_init(&btmusic->monitor_timer,
					  bt_music_delay_resume, NULL);
			thread_timer_start(&btmusic->monitor_timer, 500, 0);
		}
		esd_manager_reset_finished();
		return;
	}
}
#endif

static int btmusic_bms_handle_source_config(void *req)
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

static int btmusic_handle_source_enable(void *req)
{
	if (tws_bms_source_inited()) {
		bms_handle_source_enable(req);
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_enable(req);
	}else{
		SYS_LOG_ERR("");
	}

//      karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
	bt_manager_a2dp_stream_restore();

	return 0;
}

static int btmusic_handle_source_disable(void *req)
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

static int btmusic_handle_source_release(void *req)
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

void btmusic_bt_event_proc(struct app_msg *msg)
{
	//btmusic_app_t *btmusic_context = btmusic_get_app();
	struct bt_audio_report *rep;
	struct bt_audio_chan *sink_chan = &btmusic_get_app()->sink_chan;
	
#ifdef CONFIG_ESD_MANAGER
	u8_t playing = 0;
#endif

	SYS_LOG_INF("bt event %d\n", msg->cmd);
	switch (msg->cmd) {
	case BT_MEDIA_PLAY: //67
		bt_manager_a2dp_stream_restore();
		//btmusic_context->playing = 1;
		break;

	case BT_MEDIA_PAUSE: //68
		//bt_music_a2dp_stop_play();
		bt_music_stop_play();
		//btmusic_context->playing = 0;
		break;

	case BT_VOLUME_VALUE: //122
	{
		struct bt_manager_volume_report *vol_rep = (struct bt_manager_volume_report *)msg->ptr;

		if (BT_AUDIO_STREAM_BR_MUSIC != vol_rep->stream_source) {
			break;
		}
		btmusic_set_volume(vol_rep->volume, false);
		break;
	}

	/* BT Audio switched, need to restore */
	case BT_AUDIO_SWITCH: 
	{	uint16_t new_handle = *(uint16_t*)msg->ptr;
		if(new_handle != sink_chan->handle)
		{
			sink_chan->handle = new_handle;
			bt_music_handle_stop(msg->ptr);
			os_sleep(200);
			bt_manager_a2dp_stream_restore();
		}
		break;
	}

	case BT_BR_STREAM_START: //36
		rep = (struct bt_audio_report*)msg->ptr;
		SYS_LOG_INF("STREAM_START:0x%x\n", rep->handle);

		if ((rep->audio_contexts & BT_AUDIO_CONTEXT_MEDIA) == 0) {
			break;
		}

		if ((rep->handle != sink_chan->handle) ||
			(rep->id != sink_chan->id)) {
			bt_music_handle_stop(msg->ptr);
		}
		sink_chan->handle = rep->handle;
		sink_chan->id = rep->id;
		
		bt_music_handle_start(msg->ptr);
#ifdef CONFIG_ESD_MANAGER
		playing = btmusic_context->playing;
		esd_manager_save_scene(TAG_PLAY_STATE, &playing, 1);
#endif
		break;

	case BT_BR_STREAM_STOP: //37
		rep = (struct bt_audio_report*)msg->ptr;
		SYS_LOG_INF("STREAM_STOP:0x%x\n", rep->handle);			
		if ((rep->audio_contexts & BT_AUDIO_CONTEXT_MEDIA) == 0) {
			break;
		} 

		if ((rep->handle == sink_chan->handle) &&
			(rep->id == sink_chan->id)) {
		
			bt_music_handle_stop(msg->ptr);
			//btmusic_context->playing = 0;
#ifdef CONFIG_ESD_MANAGER
			playing = btmusic->playing;
			esd_manager_save_scene(TAG_PLAY_STATE, &playing, 1);
#endif
		}
		break;

//      case BT_TWS_CONNECTED: //18
//      	//btmusic_handle_tws_connected();
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//      	break;
//
//      case BT_TWS_DISCONNECTED: //19
//      	//btmusic_handle_tws_disconnected();
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//      	break;

	case BT_BMS_CONFIG:
		btmusic_bms_handle_source_config(msg->ptr);
		break;

	case BT_BMS_ENABLE:
		btmusic_handle_source_enable(msg->ptr);
		break;

	case BT_BMS_DISABLE:
		btmusic_handle_source_disable(msg->ptr);
		break;

	case BT_BMS_RELEASE:
		btmusic_handle_source_release(msg->ptr);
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


void btmusic_media_event_proc(struct app_msg *msg)
{
	btmusic_app_t *btmusic_context = btmusic_get_app();
	btplayer_context_t *ctx = btplayer_get_context();
	int volume = 0;
	SYS_LOG_INF("media event %d\n", msg->cmd);

	switch(msg->cmd)
	{
		case BTPLAYER_CMD_MEDIA_PAUSE:
		case BTPLAYER_CMD_MEDIA_PLAY:	
		{
			bt_manager_avrcp_playpause();
			//bt_manager_avrcp_pause();
			//if (btmusic_context->media_ctrl_connected)
			//	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
			break;
		}
#if 0		
		case BTPLAYER_CMD_MEDIA_PLAY:
		{
			bt_manager_avrcp_play();
			bt_manager_a2dp_stream_restore();
				
			//btmusic_context->playing = 1;
			if (btmusic_context->media_ctrl_connected) {
				bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
			}
			break;
		}
#endif
		case BTPLAYER_CMD_MEDIA_RESTART:
			SYS_LOG_INF("media restart\n");
			bt_music_stop_play();
			bt_manager_a2dp_stream_restore();
			break;

		case BTPLAYER_CMD_MEDIA_PLAY_NEXT:
		{	
			SYS_LOG_INF("%s: PLAY NEXT\n", __FUNCTION__);
			bt_manager_avrcp_play_next();
			break;
		}

		case BTPLAYER_CMD_MEDIA_PLAY_PREV:
		{
			SYS_LOG_INF("%s: PLAY PREV\n", __FUNCTION__);
			bt_manager_avrcp_play_previous();
			break;
		}
		case BTPLAYER_CMD_BMS_INIT:
		{
			bt_music_stop_play();
			karaoke_player_pause();
			bms_source_init();
			karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			break;
		}
		case BTPLAYER_CMD_BMS_EXIT:
		{
			bt_music_stop_play();
			karaoke_player_pause();
			bms_source_exit();
			karaoke_player_resume(TWS_PAWR_ROLE_NONE);
			bt_manager_a2dp_stream_restore();
			break;
		}
		case BTPLAYER_CMD_AURACAST_ENTER:
		{
			if (ctx->auracast_mode == 0) {
				ctx->auracast_mode = 1;

				if (btmusic_context->playing || ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS) {
					SYS_LOG_INF("enter bms");
					bt_music_stop_play();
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
					bt_music_stop_play();
					karaoke_player_pause();
					auracast_bms_source_exit();
					karaoke_player_resume(TWS_PAWR_ROLE_NONE);
					bt_manager_a2dp_stream_restore();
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
			if (ctx->auracast_mode && auracast_bmr_sink_inited()) {
				SYS_LOG_INF("switch bmr to bms");
				auracast_bmr_sink_exit();
				bt_music_stop_play();
				karaoke_player_pause();
				auracast_bms_source_init();
				karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
			}
			break;
		}

		case BTPLAYER_CMD_AURACAST_BMS_TO_BMR:
		{
			if (ctx->auracast_mode && auracast_bms_source_inited()) {
				SYS_LOG_INF("switch bms to bmr");
				bt_music_stop_play();
				karaoke_player_pause();
				auracast_bms_source_exit();
				karaoke_player_resume(TWS_PAWR_ROLE_NONE);
				auracast_bmr_sink_init();
				bt_manager_a2dp_stream_restore();
			}
			break;
		}

//      	case BTPLAYER_CMD_MEDIA_SEEKFW_START:
//      	{
//      		if (btmusic_context->playing) {
//      			bt_manager_avrcp_fast_forward(true);
//      		}
//      		break;
//      	}
//
//      	case BTPLAYER_CMD_MEDIA_SEEKFW_STOP:
//      	{
//      		if (btmusic_context->playing) {
//      			bt_manager_avrcp_fast_forward(false);
//      		}
//      		break;
//      	}
//
//      	case BTPLAYER_CMD_MEDIA_SEEKBW_START:
//      	{
//      		if (btmusic_context->playing) {
//      			bt_manager_avrcp_fast_backward(true);
//      		}
//      		break;
//      	}
//
//      	case BTPLAYER_CMD_MEDIA_SEEKBW_STOP:
//      	{
//      		if (btmusic_context->playing) {
//      			bt_manager_avrcp_fast_backward(false);
//      		}
//      		break;
//      	}

		case BTPLAYER_CMD_VOLUME_SET:
		{
			memcpy(&volume, msg->ptr, sizeof(volume));
			btmusic_set_volume(volume, false);
			break;
		}

		case BTPLAYER_CMD_VOLUME_SET_SYNC_BT:
		{
			memcpy(&volume, msg->ptr, sizeof(volume));
			btmusic_set_volume(volume, true);
			break;
		}

		case BTPLAYER_CMD_VOLUME_UP:
		{
			btmusic_handle_volume(true);
			break;
		}

		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			btmusic_handle_volume(false);
			break;
		}
	}

}

#ifdef CONFIG_TOOL
#include <dsp_hal_system.h>
#include <acts_ringbuf.h>

void btmusic_process_sys_cmd(struct btmusic_app *btmusic)
{
	if (btmusic->aadt_session_set.system_cmd_session && acts_ringbuf_length(btmusic->aadt_session_set.system_cmd_session) > 0) {
		struct system_command recv_sys_cmd;
		if (acts_ringbuf_get(btmusic->aadt_session_set.system_cmd_session, &recv_sys_cmd, SYS_COMMAND_HEADER_SIZE) > 0) {
			printf("recv sys cmd:%d,size:%d\n", recv_sys_cmd.id, recv_sys_cmd.size);
			if (recv_sys_cmd.size > 0) {
				if (acts_ringbuf_get(btmusic->aadt_session_set.system_cmd_session, recv_sys_cmd.data, recv_sys_cmd.size) <= 0) {
					acts_ringbuf_drop_all(btmusic->aadt_session_set.system_cmd_session);
					return;
				}
			}
			switch (recv_sys_cmd.id) {
			case SYS_CMD_ID_VOL_SET_LEVEL:
				{
					int level = recv_sys_cmd.data[0];
					if (level < 0) {
						printk("error:volume level < 0\n");
						break;
					}
					btmusic_set_volume(level, false);
				}
				break;

			case SYS_CMD_ID_VOL_SET_MAX:
				if (btmusic->player) {
					int max_level = recv_sys_cmd.data[0];
					media_player_set_volume_max_level_playback(btmusic->player, max_level);
				}
				break;

			case SYS_CMD_ID_ADC_GAIN_SET_DB:
				if (btmusic->player) {
					int adc_gain = recv_sys_cmd.data[0];
					audio_system_set_microphone_volume(AUDIO_STREAM_MUSIC, adc_gain);
				}
				break;

			default:
				break;
			}
		}
	}
}
#endif
