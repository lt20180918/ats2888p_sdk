/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief lcmusic app event
 */

#include "lcmusic.h"
#include "tts_manager.h"
#include <bt_manager.h>
#ifdef CONFIG_BT_TRANSMIT
#include "../bt_transmit/bt_transmit.h"
#endif
#include "tws_bms.h"
#include "auracast.h"

//#todo 去掉该API，热插拔检测由main负责
#ifndef CONFIG_LAUNCHER_APP
/*检查disk是否已经拔出
Returns: 1.disk已拔出     0.disk未拔出
*/
__unused static bool _check_disk_plugout(void)
{
#ifdef CONFIG_SOUNDBAR_LCMUSIC
	if (disk_access_status("USB"))
		return true;
#else
#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
	//fix
	if (btplayer_get_mode() == BTPLAYER_MODE_USB_PLAYER) {
		if (disk_access_status("USB"))
			return true;
	} else if (btplayer_get_mode() == BTPLAYER_MODE_SDCARD_PLAYER) {
		if (disk_access_status("SD"))
			return true;
	}
#endif
#endif
	return false;
}
#endif


/*
获取当前local_player的断点信息并保存在NVRAM中
*/
void lcmusic_bp_info_save(struct lcmusic_app_t *lcmusic)
{
	if (lcmusic->music_state == LCMUSIC_MUSIC_STATE_NULL)
		return;
	mplayer_update_breakpoint(lcmusic->lcplayer, &lcmusic->music_bp_info.bp_info);	//【local_player】

	if (lcmusic->music_bp_info.bp_info.file_offset == 0 && lcmusic->music_bp_info.bp_info.time_offset == 0) {
		lcmusic->music_bp_info.bp_info.file_offset = lcmusic->media_bp_info.file_offset;
		lcmusic->music_bp_info.bp_info.time_offset = lcmusic->media_bp_info.time_offset;
		SYS_LOG_INF("resume bp info");
	}

	lcmusic_bpinfo_save(lcmusic->cur_dir, lcmusic->music_bp_info);
}

//#todo 考虑去掉
static int _lcmusic_esd_restore_bp_info(struct lcmusic_app_t *lcmusic, u8_t *play_state)
{
	int res = -EINVAL;

#ifdef CONFIG_ESD_MANAGER
	if (esd_manager_check_esd()) {
		res = 0;
		esd_manager_restore_scene(TAG_PLAY_STATE, play_state, 1);
		esd_manager_restore_scene(TAG_BP_INFO, (u8_t *)&lcmusic->music_bp_info, sizeof(lcmusic->music_bp_info));

		SYS_LOG_INF("music_bp_info:time_offset=%d,file_offset=%d\n",
			lcmusic->music_bp_info.bp_info.time_offset, lcmusic->music_bp_info.bp_info.file_offset);

		//print_buffer(&lcmusic->music_bp_info, 1, sizeof(lcmusic->music_bp_info), 16, -1);
	}
#endif
	return res;
}

void lcmusic_switch_app_check(struct lcmusic_app_t *lcmusic)
{
#ifndef CONFIG_SOUNDBAR_LCMUSIC
	if (lcmusic->mplayer_state == MPLAYER_STATE_ERROR) 
	{
		if (_check_disk_plugout()) {
			SYS_LOG_WRN("disk mount point not found\n");
		} else {
			if (!lcmusic->scan_thread_running) {
				SYS_LOG_WRN("no music in disk\n");
				/* change to next app */
				bt_player_event_notify(BTPLAYER_EVENT_MEDIA_NO_SOURCE, NULL, 0);
			}else{
				SYS_LOG_INF("disk scanning");
			}
		}
	} 
	else 
	{
		/*update play time to 00:00*/
		//lcmusic_display_play_time(lcmusic, 0);
		//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_PLAY_TIME, NULL);
		lcmusic->music_state = LCMUSIC_MUSIC_STATE_ERROR;
		SYS_LOG_INF("not switch\n");
	}
#else
	lcmusic->music_state = LCMUSIC_MUSIC_STATE_ERROR;

	if (_check_disk_plugout()) {
		/* disk out */
		lcmusic->is_init = 1;
		lcmusic_exit_iterator();
		lcmusic->soundbar_check_disk_out = 0;
	} else {
		/* disk in but no file */
		lcmusic->soundbar_check_disk_out = 1;
	}
#ifdef CONFIG_THREAD_TIMER
	thread_timer_start(&lcmusic->soundbar_disk_timer, 1000, 0);
#endif
#endif
}

#if 0
static void _lcmusic_tts_delay_resume(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();
	if(!lcmusic)
	{
		SYS_LOG_INF("not init yet\n");
		return;
	}
	
	if ((lcmusic->music_state != LCMUSIC_MUSIC_STATE_PLAYING) && (lcmusic->music_state != LCMUSIC_MUSIC_STATE_ERROR)) 
	{
		lcmusic->filter_track_no = 1; //从第一首开始播
		lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);
	}
	lcmusic->need_resume_play = 0;
}

//#todo 删除API
//看起来是为了回避TTS而暂停lcmusic播放

void lcmusic_tts_event_proc(struct app_msg *msg)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	if (!lcmusic)
		return;

	SYS_LOG_INF("lcmusic: msg->value=%d,music_state=%d,need_resume_play=%d\n",
		msg->value, lcmusic->music_state, lcmusic->need_resume_play);

	switch (msg->value) {
	case TTS_EVENT_START_PLAY:
		if (lcmusic->music_state == LCMUSIC_MUSIC_STATE_PLAYING)
			lcmusic->need_resume_play = 1;
		if (lcmusic->lcplayer)
			lcmusic_stop_play(lcmusic, true);
		break;
	case TTS_EVENT_STOP_PLAY:
		if (lcmusic->need_resume_play) {
		#ifdef CONFIG_THREAD_TIMER
			if (thread_timer_is_running(&lcmusic->tts_resume_timer)) {
				thread_timer_stop(&lcmusic->tts_resume_timer);
			}
			thread_timer_init(&lcmusic->tts_resume_timer, _lcmusic_tts_delay_resume, NULL);
			thread_timer_start(&lcmusic->tts_resume_timer, 2000, 0);
		#endif
		}
		break;
	}
}
#endif


/*need to clear bp when failed*/
//#todo 再封一层是否有必要
static int _lcmusic_get_bp_url(struct lcmusic_app_t *lcmusic)
{
	SYS_LOG_INF("_lcmusic_get_bp_url\n");
	return lcmusic_get_url_by_cluster(lcmusic);
}

void lcmusic_event_proc(struct app_msg *msg)
{
	struct app_msg new_msg = {0};
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();
	int res = 0;
	u8_t init_play_state = 0;

	if (!lcmusic)
		return;

	SYS_LOG_INF("lcmusic: proc cmd %d\n", msg->cmd);

	switch (msg->cmd) 
	{
		case MSG_LCMPLAYER_INIT:
			if (lcmusic->is_init || btplayer_get_mode() != msg->reserve) {
				SYS_LOG_WRN("not init %d\n", msg->reserve);
				return;
			}
			init_play_state = lcmusic_get_play_state(lcmusic->cur_dir);

		#ifdef CONFIG_SOUNDBAR_LCMUSIC
			/* auto start play when disk plug in */
			init_play_state = LCMUSIC_MUSIC_STATE_PLAYING;
		#endif

			res = _lcmusic_esd_restore_bp_info(lcmusic, &init_play_state);/*need to consider reset when getting bp*/
			if (res)
				lcmusic_bpinfo_resume(lcmusic->cur_dir, &lcmusic->music_bp_info); //【esd无法读取bp信息，从这里读取】
			
			res = _lcmusic_get_bp_url(lcmusic);//【如果bp_info有效，此处会取得对应的url】

			lcmusic_scan_disk();//【初始化file selector及plist】

			if (init_play_state != LCMUSIC_MUSIC_STATE_STOP) {	
				if (!res) {//【取得了url】
					new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
					new_msg.type = MSG_LCMUSIC_EVENT;   //MSG_APP_MESSAGE_START;
					send_async_msg(APP_ID_BTPLAYER, &new_msg);	
				} else {//【未取得url】
					//new_msg.cmd = MSG_LCMPLAYER_AUTO_PLAY_NEXT;	
				}
				//new_msg.type = MSG_LCMUSIC_EVENT;   //MSG_APP_MESSAGE_START;
				//send_async_msg(APP_ID_BTPLAYER, &new_msg);
			}
			else
			{
				lcmusic->music_state = LCMUSIC_MUSIC_STATE_STOP;
				if (res) 
					lcmusic_play_next_url(lcmusic, false);
				SYS_LOG_INF("init cur url %s\n", lcmusic->cur_url);
				//lcmusic_display_icon_pause();
				//lcmusic_display_play_time(lcmusic, 0);
				//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_ICON_PAUSE, NULL);
				//bt_player_event_notify(MSG_DISPLAY_EVENT, BTPLAYER_MODE_SDCARD_PLAYER, LCMUSIC_UI_DISPLAY_PLAY_TIME, NULL);
			}
			break;

		case MSG_LCMPLAYER_AUTO_PLAY_NEXT:
		#ifdef CONFIG_SOUNDBAR_LCMUSIC
			if (_check_disk_plugout()) {
				/* disk out, play error */
				lcmusic_stop_play(lcmusic, true);
				lcmusic_bpinfo_save(lcmusic->cur_dir, lcmusic->music_bp_info);
				lcmusic_switch_app_check(lcmusic);
				break;
			}
		#endif
			if (lcmusic->disk_scanning || lcmusic->seek_direction || lcmusic->is_init)
				break;

			/* avoid wrong track_no display */
			lcmusic->filter_track_no = 0;

			lcmusic_stop_play(lcmusic, false);
			if (lcmusic_play_next_url(lcmusic, false)) {
				lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);	
			} else {
//				lcmusic_switch_app_check(lcmusic);
				// No songs have been scanned yet
				if (lcmusic->cur_url[0] != 0) {
					SYS_LOG_INF("not scanned yet");
					new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
					new_msg.type = MSG_LCMUSIC_EVENT;
					send_async_msg(APP_ID_BTPLAYER, &new_msg);
				}
			}
			break;
		case MSG_LCMPLAYER_PLAY_URL:
			if (lcmusic->lcplayer) {
				lcmusic_stop_play(lcmusic, false);
			}
			lcmusic_start_play(lcmusic, lcmusic->cur_url, 0); 
			break;
		case MSG_LCMPLAYER_PLAY_CUR:
			lcmusic_stop_play(lcmusic, false);	
			lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);
			break;
#ifdef	CONFIG_INPUT_DEV_ACTS_IRKEY
		case MSG_LCMPLAYER_PLAY_TRACK_NO:
			lcmusic->filter_track_no = 0;
			if (lcmusic->disk_scanning || lcmusic->track_no == 0
				|| lcmusic->track_no > lcmusic->sum_track_no) {
				lcmusic->track_no = 0;
			#ifdef CONFIG_SEG_LED_MANAGER
				seg_led_manager_set_timeout_event(0, NULL);
			#endif
				break;
			}

			lcmusic->music_bp_info.track_no = lcmusic->track_no;
			lcmusic->track_no = 0;
			lcmusic_stop_play(lcmusic, false);
			if (lcmusic_play_set_track_no(lcmusic, lcmusic->music_bp_info.track_no)) {
				new_msg.type = MSG_LCMUSIC_EVENT;
				new_msg.cmd = MSG_LCMPLAYER_PLAY_URL;
				send_async_msg(APP_ID_BTPLAYER, &new_msg);
			} else {
				lcmusic_switch_app_check(lcmusic);
			}
			break;
#endif
		default:
			SYS_LOG_WRN("unknow msg cmd =%d\n", msg->cmd);
			break;
	}
}


static int lcmusic_bms_handle_source_config(void *req)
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

static int lcmusic_handle_source_enable(void *req)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	if (tws_bms_source_inited()) {
		bms_handle_source_enable(req);
//      	karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		if (lcmusic->need_resume_play) {
			lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);
			lcmusic->need_resume_play = 0;
		}
	}else if(auracast_bms_source_inited()){
		auracast_bms_handle_source_enable(req);
//      	karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
		lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);
	}else{
		SYS_LOG_ERR("");
	}

	return 0;
}

static int lcmusic_handle_source_disable(void *req)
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

static int lcmusic_handle_source_release(void *req)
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

//#todo tws相关，先不管
void lcmusic_bt_event_proc(struct app_msg *msg)
{
	struct lcmusic_app_t *lcmusic = lcmusic_get_app();

	if (!lcmusic)
		return;

	SYS_LOG_INF("lcmusic: bt cmd %d\n", msg->cmd);

	switch (msg->cmd) {
//        case BT_TWS_CONNECTED: //18
////      	lcmusic_handle_tws_connected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//		break;
//
//	case BT_TWS_DISCONNECTED: //19
////      	lcmusic_handle_tws_disconnected();
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//		break;

	case BT_BMS_CONFIG:
		lcmusic_bms_handle_source_config(msg->ptr);
		break;

	case BT_BMS_ENABLE:
		lcmusic_handle_source_enable(msg->ptr);
		break;

	case BT_BMS_DISABLE:
		lcmusic_handle_source_disable(msg->ptr);
		break;

	case BT_BMS_RELEASE:
		lcmusic_handle_source_release(msg->ptr);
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

	
	if (0){//(msg->cmd == BT_REQ_RESTART_PLAY) {
		if (lcmusic->lcplayer)
			lcmusic_stop_play(lcmusic, true);
		os_sleep(200);
		lcmusic->filter_track_no = 1;
		lcmusic_start_play(lcmusic, lcmusic->cur_url, 0);
	}
}

