/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt call ctrl.
 */
#include "btcall.h"


void _btcall_sco_check(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct btcall_app_t *btcall = btcall_get_app();

    switch(btcall->switch_source_mode) {
    case SWITCH_SOURCE_MODE_IN:
        //先播放提示音，再切换音源，播放sco
    	bt_manager_hfp_switch_sound_source();

        thread_timer_start(&btcall->sco_check_timer, 1500, 0);
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_NONE;
        break;

    case SWITCH_SOURCE_MODE_OUT:
        //协商200毫秒后停止播放，100毫秒后切音源，200毫秒后播放提示音
        btcall_stop_play();
        thread_timer_start(&btcall->sco_check_timer, 100, 0);
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_OUT_STEP2;
        break;

    case SWITCH_SOURCE_MODE_OUT_STEP2:
    	bt_manager_hfp_switch_sound_source();

        thread_timer_start(&btcall->sco_check_timer, 200, 0);
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_OUT_STEP3;
        break;
		
    case SWITCH_SOURCE_MODE_OUT_STEP3:
        thread_timer_start(&btcall->sco_check_timer, 1000, 0);
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_NONE;
        break;

    default:
        if(!btcall->player && btcall->sco_established && !btcall->need_resume_play) {
    		SYS_LOG_INF("### resume call start.\n");
    		btcall_start_play();
    	} else {
    		SYS_LOG_INF("### not resume call start.\n");
    	}
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_NONE;
        break;
    }
}
void btcall_volume_set(int vol, bool set_to_bt)
{
	int volume = vol;

	u8_t max = audio_policy_get_max_volume(AUDIO_STREAM_VOICE);

	if (volume > max) {			/*手机不触发最大最小音量提示音*/
		volume = max;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	} else if(volume < 0) {
		volume = 0;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
	}

	SYS_LOG_INF("vol=%d/%d, sync=%d\n", volume, max, volume);
	volume = system_volume_set(AUDIO_STREAM_VOICE, vol, false);

	if(set_to_bt)
		bt_manager_hfp_sync_vol_to_remote(vol);

	return;
}


void _btcall_volume_adjust(int updown)
{
//	struct btcall_app_t *btcall = btcall_get_app();
	int old_volume = system_volume_get(AUDIO_STREAM_VOICE);
	int new_volume = old_volume;

	if(updown) 
		new_volume += 1; 
	else
		new_volume -= 1; 
	
	if(new_volume < 0){
		new_volume = 0;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
		system_volume_set(AUDIO_STREAM_VOICE, new_volume, false);
	}
	else if(old_volume == system_volume_set(AUDIO_STREAM_VOICE, new_volume, false))
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	
	bt_manager_hfp_sync_vol_to_remote(new_volume);

}

void _btcall_accept_call(void)
{
	SYS_LOG_INF("btcall accept call\n");
	bt_manager_hfp_accept_call();
}

void _btcall_reject_call(void)
{
	bt_manager_hfp_hangup_call();
}

void _btcall_hangup_call(void)
{
	SYS_LOG_INF("btcall hang up call\n");
	bt_manager_hfp_hangup_call();
}

void _btcall_hangup_another_call(void)
{
	bt_manager_hfp_hangup_another_call();
}

void _btcall_holdcur_answer_call(void)
{
	bt_manager_hfp_holdcur_answer_call();
}

void _btcall_hangupcur_answer_call(void)
{
	
	bt_manager_hfp_hangupcur_answer_call();
}

void _btcall_switch_sound_source(void)
{
	struct btcall_app_t *btcall = btcall_get_app();

    if(btcall->switch_source_mode != SWITCH_SOURCE_MODE_NONE) {
        SYS_LOG_WRN("cur mode: %d\n", btcall->switch_source_mode);
        return;
    }

    thread_timer_stop(&btcall->sco_check_timer);
	thread_timer_init(&btcall->sco_check_timer, _btcall_sco_check, NULL);

    if(btcall->player) {
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_OUT;
		thread_timer_start(&btcall->sco_check_timer, 200, 0);
    } else {
        btcall->switch_source_mode = SWITCH_SOURCE_MODE_IN;
        thread_timer_start(&btcall->sco_check_timer, 200, 0);
    }
}

void _btcall_switch_mic_mute(void)
{
	struct btcall_app_t *btcall = btcall_get_app();

	btcall->mic_mute ^= 1;

	audio_system_mute_microphone(btcall->mic_mute);
}

void btcall_media_event_proc(struct app_msg *msg)
{
	switch(msg->cmd)
	{
		case BTPLAYER_CMD_MEDIA_RESTART:
			SYS_LOG_INF("media restart\n");
			btcall_stop_play();
			btcall_start_play();
			break;

		case BTPLAYER_CMD_VOLUME_UP:
		{
			_btcall_volume_adjust(1);
			break;
		}
		case BTPLAYER_CMD_VOLUME_DOWN:
		{
			_btcall_volume_adjust(0);
			break;
		}
		case BTPLAYER_CMD_VOLUME_SET:
		{
			int new_volume = 0;
			memcpy(&new_volume, msg->ptr, sizeof(new_volume));

			btcall_volume_set(new_volume, false);
			break;
		}
		case BTPLAYER_CMD_VOLUME_SET_SYNC_BT:
		{
			int new_volume = 0;
			memcpy(&new_volume, msg->ptr, sizeof(new_volume));

			btcall_volume_set(new_volume, true);
			break;
		}
		case BTPLAYER_CMD_ACCEPT_CALL:
		{
			_btcall_accept_call();
			break;
		}	
		case BTPLAYER_CMD_REJECT_CALL:
		{
			_btcall_reject_call();
			break;
		}
		case BTPLAYER_CMD_HANG_UP_CALL:
		{
			_btcall_hangup_call();
			break;
		}
		case BTPLAYER_CMD_KEEP_CALL_RELEASE_3WAY:
		{
			_btcall_hangup_another_call();
			break;
		}
		case BTPLAYER_CMD_HOLD_CALL_ACTIVE_3WAY:
		{
			_btcall_holdcur_answer_call();
			break;
		}
		case BTPLAYER_CMD_HANGUP_CALL_ACTIVE_3WAY:
		{
			_btcall_hangupcur_answer_call();
			break;
		}
		case BTPLAYER_CMD_SWITCH_CALL_OUT:
		{
			_btcall_switch_sound_source();
			break;
		}
		case BTPLAYER_CMD_MEDIA_MIC_OFF:
		case BTPLAYER_CMD_MEDIA_MIC_ON:
		{
			_btcall_switch_mic_mute();
			break;
		}

		default:
			SYS_LOG_ERR("unknow msg cmd %d\n", msg->cmd);
			break;
		
	}
}
