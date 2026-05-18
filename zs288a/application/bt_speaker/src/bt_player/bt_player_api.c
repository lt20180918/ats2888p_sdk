#include <msg_manager.h>
#include <app_defines.h>
#include <bt_manager.h>
#include "audio_system.h"
#include "bt_player_private.h"
#include <volume_manager.h>


/*-----------------APIs-------------------*/
void btplayer_karaoke_tws_mic_state_transmit(int enable)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_TWS_MIC_TRANSMIT, &enable, sizeof(enable));
}

int btplayer_karaoke_mic_state_change(bool insert)
{
	if (insert) {
		send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_MIC_INSERT, NULL, 0);
	}else{
		send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_MIC_DRAWOUT, NULL, 0);
	}

	return 0;
}

int btplayer_karaoke_guitar_state_change(bool insert)
{
	if (insert) {
		send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_GUITAR_INSERT, NULL, 0);
	}else{
		send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_GUITAR_DRAWOUT, NULL, 0);
	}

	return 0;
}

int btplayer_karaoke_mic_adjust_vol(int level)
{
	if(level == 0)
		return 0;

	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_MIC_VOL, &level, sizeof(level));

	return 0;
}

int btplayer_karaoke_set_mic_mix(int level)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_REVERB_DEPTH, &level, sizeof(level));

	return 0;
}

int btplayer_karaoke_set_mic_trible(int level)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_TREBLE, &level, sizeof(level));

	return 0;
}

int btplayer_karaoke_set_mic_bass(int level)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_BASS, &level, sizeof(level));

	return 0;
}

int btplayer_karaoke_update_gse_eq(void)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_GSE_EQ, NULL, 0);

	return 0;
}

int btplayer_karaoke_guitar_adjust_vol(int level)
{
	if(level == 0)
		return 0;

	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_KARAOKE_GUITAR_VOL, &level, sizeof(level));

	return 0;
}

int btplayer_karaoke_set_mic_priomode(void)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_MIC_PRIOMODE, NULL, 0);

	return 0;
}

int btplayer_karaoke_set_mic_tone_coef(int coef)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_EFFECT_TONE, &coef, sizeof(coef));

	return 0;
}

int btplayer_karaoke_set_mic_vocal_remove(void)
{
	send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, BTPLAYER_CMD_MSE_MIC_VOCAL_REMOVE, NULL, 0);

	return 0;
}

int btplayer_recorder_ctrl(bool start)
{
	if (btplayer_get_mode() == BTPLAYER_MODE_RECORD
	    || btplayer_get_mode() == BTPLAYER_MODE_SDCARD_PLAYER
	    || btplayer_get_mode() == BTPLAYER_MODE_USB_PLAYER) {
		SYS_LOG_WRN("current mode not support recorder");
		return 0;
	}
	send_msg_to_btplayer(MSG_RECORDER_START_STOP, start, NULL, 0);
	return 0;
}

int btplayer_record_del(void)
{
	send_msg_to_btplayer(MSG_RECORD_FILE_DEL, 0, 0, 0);
	return 0;
}

int btplayer_usb_ctrl(bool insert)
{
	if (insert) {
		send_msg_to_btplayer(MSG_HOTPLUG_EVENT, BTPLAYER_CMD_USB_INSERT, NULL, 0);
	}else{
		send_msg_to_btplayer(MSG_HOTPLUG_EVENT, BTPLAYER_CMD_USB_DRAWOUT, NULL, 0);
	}
	return 0;
}

int btplayer_live_media_restart(void)
{
	send_msg_to_btplayer(MSG_LIVE_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);
	return 0;
}

int btplayer_adjust_vol(int level)
{
	btplayer_context_t *btplayer_ctx = btplayer_get_context();

	if(0 == level)
		return 0;

	if (level > 0) {
		btplayer_ctx->volume_flag = 1;
	}else{
		btplayer_ctx->volume_flag = -1;
	}
	os_delayed_work_cancel(&btplayer_ctx->volume_work);
	os_delayed_work_submit(&btplayer_ctx->volume_work, 100);

//	if(level > 0)
//		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_UP, NULL, 0);
//	else
//		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_DOWN, NULL, 0);

	return 0;
}

int btplayer_set_vol_sync_bt(int volume)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_SET_SYNC_BT, &volume, sizeof(volume));
	return 0;
}

int btplayer_set_vol(int volume)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_SET, &volume, sizeof(volume));
	return 0;
}


int btplayer_get_vol(void)
{
	int stream_type = AUDIO_STREAM_DEFAULT;
	int volume;

	btplayer_mode_e mode = btplayer_get_mode();
	switch(mode) 
	{
		case BTPLAYER_MODE_BR_MUSIC:
			stream_type = AUDIO_STREAM_MUSIC;
			break;

		case BTPLAYER_MODE_BR_CALL:
			stream_type = AUDIO_STREAM_VOICE;
			break;

		case BTPLAYER_MODE_LINE_IN:
			stream_type = AUDIO_STREAM_LINEIN;
			break;

		case BTPLAYER_MODE_LE_AUDIO:
			stream_type = AUDIO_STREAM_LE_AUDIO_MUSIC;  //AUDIO_STREAM_LE_AUDIO_CALL
			break;

		case BTPLAYER_MODE_USOUND:
			stream_type = AUDIO_STREAM_USOUND;
			break;

		case BTPLAYER_MODE_SPDIF:
			stream_type = AUDIO_STREAM_SPDIF_RX;
			break;

		default:
			stream_type = AUDIO_STREAM_DEFAULT;
			SYS_LOG_INF("audio type default");
			break;
	}
	SYS_LOG_INF("stream type: %d\n", stream_type);
	volume = system_volume_get(stream_type);
	
	return volume;
}

void btplayer_start(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_PLAY, NULL, 0);
}

void btplayer_pause(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_PAUSE, NULL, 0);
}

void btplayer_stop(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_PAUSE, NULL, 0);
}

void btplayer_prev(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_PLAY_PREV, NULL, 0);
}

void btplayer_next(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_PLAY_NEXT, NULL, 0);
}

void btplayer_seekfw_start(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_SEEKFW_START, NULL, 0);
}

void btplayer_seekfw_stop(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_SEEKFW_STOP, NULL, 0);
}

void btplayer_seekbw_start(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_SEEKBW_START, NULL, 0);
}

void btplayer_seekbw_stop(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_SEEKBW_STOP, NULL, 0);
}

void btplayer_set_play_num(int num)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_SET_PLAY_NUM, &num, sizeof(num));
}

void btplayer_switch_eq(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_EQ_SWITCH, NULL, 0);
}


int btplayer_restart_cur_mode(void)
{
	send_msg_to_btplayer(MSG_MODE_RESTART, 0, NULL, 0);
	return 0;
}

void btplayer_mic_mute(bool enable)
{
	if(!enable)
		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_MIC_ON, NULL, 0);
	else 
		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_MIC_OFF, NULL, 0);
}

bool btplayer_mic_is_muted(void)
{
#ifdef CONFIG_AUDIO_INPUT_WITH_KARAOKE
	struct audio_input_app_t *audio_input = audio_input_get_app();
	if (!audio_input)
		return true;

	if(audio_input->karaoke_playing)
		return false;
#endif
	return true;
}

#ifdef CONFIG_BT_MANAGER
void btplayer_clear_bt_pairlist(void)
{
	SYS_LOG_INF("PAIR LIST CLEARED\n");
	bt_manager_br_clear_paired_list();
}

void btplayer_enable_bt_pairing(bool enable)
{
	if(enable) {
		SYS_LOG_INF("ENTER PARING MODE\n");	
		bt_manager_br_enter_pair_mode();
	}
	else {
		bt_manager_br_end_pair_mode();
	}
}

int btplayer_get_bt_link_status(void)
{
	return bt_manager_br_get_link_status();
}

bool btplayer_is_dev_connnected(void)
{
	int ret = 0;
	ret = bt_manager_get_connected_dev_num();
	return ret;
}


/*set TWS_ROLE defined in btplayer, not bt_manager*/
static void _btplayer_tws_search(int role)
{
	if(!bt_manager_tws_pawr_is_connected()) {
		if(BTPLAYER_TWS_ROLE_PRIMARY == role || BTPLAYER_TWS_ROLE_TEMP_PRIMARY == role) {
			bt_manager_tws_pawr_start_pair(TWS_PAWR_ROLE_PRIMARY);
		}
		else if(BTPLAYER_TWS_ROLE_SECONDARY == role || BTPLAYER_TWS_ROLE_TEMP_SECONDARY == role) {
			bt_manager_tws_pawr_start_pair(TWS_PAWR_ROLE_SECONDARY);
		}
		else if(BTPLAYER_TWS_ROLE_NONE == role){
			printk("tws start pair\n");
			/*invoking bt_manager_tws_pawr_start_pair while tws already connected will cause auto tws disconnect*/
			bt_manager_tws_pawr_start_pair(TWS_PAWR_ROLE_NONE);
		}
	}
	else {
		SYS_LOG_ERR("tws already connected\n");
	}
}

void btplayer_tws_control(btplayer_tws_control_e event, int arg)
{
	btplayer_context_t *btplayer_ctx = btplayer_get_context();

	switch(event)
	{
		case BTPLAYER_TWS_CTL_PAIR_START:{
			_btplayer_tws_search(arg);
			break;
		}
		case BTPLAYER_TWS_CTL_PAIR_STOP:{
			bt_manager_tws_pawr_stop_pair();
			break;
		}
		case BTPLAYER_TWS_CTL_SCAN_START:
		{
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_TWS_BMR_SCAN, NULL, 0);
			break;
		}
		case BTPLAYER_TWS_CTL_CLEAR_PAIR_INFO:
		{
			bt_manager_tws_pawr_clear_pair_info();
			break;
		}
		case BTPLAYER_TWS_CTL_ROLE_SWITCH:{
			bt_manager_tws_pawr_role_switch((tws_pawr_role_e)arg);
			break;
		}
		case BTPLAYER_TWS_CTL_DISCONNECT:{
			if(bt_manager_tws_pawr_is_connected()) {
				bt_manager_tws_pawr_stop_pair();
				bt_manager_tws_pawr_disconnect();
			}else {
				SYS_LOG_ERR("tws not connected\n");
			}
			break;
		}
		case BTPLAYER_TWS_CTL_BMS_ENTER:{
			if (!btplayer_ctx->tws_bms_inited) {
				send_sync_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_BMS_INIT, NULL);
				btplayer_ctx->tws_bms_inited = 1;
				app_tws_set_mic_effect(MIC_PRO_BIT, karaoke_media_get_mic_pro_state());
				app_tws_set_mic_effect(VOCAL_REMOVE_BIT, karaoke_media_get_vocal_remove_state());
				app_tws_pawr_send_mic_effect();
			}
			break;
		}
		case BTPLAYER_TWS_CTL_BMS_EXIT:{
			if (btplayer_ctx->tws_bms_inited) {
				send_sync_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_BMS_EXIT, NULL);
				btplayer_ctx->tws_bms_inited = 0;
			}
			break;
		}
		case BTPLAYER_TWS_CTL_BMR_ENTER:{
			btplayer_sync_set_mode(BTPLAYER_MODE_TWS_BMR);
			break;
		}
		case BTPLAYER_TWS_CTL_BMR_EXIT:{
			btplayer_sync_set_mode(BTPLAYER_MODE_IDLE);
			break;
		}
		
		default:
			break;
	}
}



void btplayer_auracast_enter(int auracast_role)
{
	btplayer_context_t *ctx = btplayer_get_context();

	ctx->auracast_force_role = auracast_role;

	if (ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMR){
		ctx->auracast_mode = 1;
		btplayer_sync_set_mode(BTPLAYER_MODE_AURACAST_BMR);
		return;
	}

	send_sync_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_AURACAST_ENTER, NULL);
}

void btplayer_auracast_exit(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	send_sync_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_AURACAST_EXIT, NULL);

	ctx->auracast_force_role = BTPLAYER_AURACAST_ROLE_NONE;
}


void btplayer_auracast_bms_to_bmr(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMS){
		SYS_LOG_INF("disallow switch to bmr in \"Force auracast bms\"");
		return;
	}

	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_AURACAST_BMS_TO_BMR, NULL, 0);
}

void btplayer_auracast_bmr_to_bms(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMR){
		SYS_LOG_INF("disallow switch to bms in \"Force auracast bmr\"");		
		return;
	}

	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_AURACAST_BMR_TO_BMS, NULL, 0);
}

int btplayer_auracast_get_role(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->auracast_mode){
		if (auracast_bms_source_inited()){
			return BTPLAYER_AURACAST_ROLE_BMS;
		}else{
			return BTPLAYER_AURACAST_ROLE_BMR;
		}
	}
	return BTPLAYER_AURACAST_ROLE_NONE;
}


/*bt_manager will record the device's role in the last tws connection*/
/*real_time_role: return current tws role, not the recorded one*/
int btplayer_get_tws_role(bool real_time_role)
{
	if(real_time_role) {
		if (bt_manager_tws_pawr_is_connected()) {
			return bt_manager_tws_pawr_get_role();
		}else{
			return BTPLAYER_TWS_ROLE_NONE;
		}
	}
	else {
		return bt_manager_tws_pawr_get_role();
	}
}

int btplayer_tws_msg_send(uint8_t msg_cmd, uint8_t* payload, int payload_len)
{
	return bt_manager_tws_pawr_send_message(msg_cmd, payload, payload_len);
}

int btplayer_tws_raw_data_send(uint8_t msg_cmd, uint8_t* payload, int payload_len)
{
	return pawr_send_ext_cmd(msg_cmd, payload, payload_len);
}

//1-DUT_TEST 2-LE_TEST 3-DUT_TEST&LE_TEST
int btplayer_enter_bqb_mode(int bqb_mode)
{
	return bt_enter_bqb_test_mode(bqb_mode);

}

int btplayer_exit_bqb_mode(void)
{
	return bt_exit_bqb_test_mode();
}


int btplayer_enter_fcc_mode(void)
{
	return bt_enter_fcc_test_mode();
}

int btplayer_exit_fcc_mode(void)
{
	return bt_exit_fcc_test_mode();
}


int btplayer_enter_srrc_mode(void)
{
	return bt_enter_srrc_test_mode();
}

int btplayer_exit_srrc_mode(void)
{
	return bt_exit_srrc_test_mode();
}


#endif

void btplayer_btcall_ctrl(btplayer_call_ctrl_e type)
{
	
	switch(type) {
#ifdef CONFIG_BT_HFP_HF
		case BTPLAYER_BTCALL_DIAL_LAST_CALL:
			bt_manager_hfp_dial_last_number();
			break;
#endif
		case BTPLAYER_BTCALL_ACCEPT:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_ACCEPT_CALL, NULL, 0);
			break;

		case BTPLAYER_BTCALL_HANG_UP:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_HANG_UP_CALL, NULL, 0);
			break;

		case BTPLAYER_BTCALL_REJECT:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_REJECT_CALL, NULL, 0);
			break;

		case BTPLAYER_BTCALL_SWITCH_CALL_OUT:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_SWITCH_CALL_OUT, NULL, 0);
			break;

		case BTPLAYER_BTCALL_KEEP_CALL_RELEASE_3WAY:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_KEEP_CALL_RELEASE_3WAY, NULL, 0);
			break;

		case BTPLAYER_BTCALL_HOLD_CALL_ACTIVE_3WAY:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_HOLD_CALL_ACTIVE_3WAY, NULL, 0);
			break;

		case BTPLAYER_BTCALL_HANGUP_CALL_ACTIVE_3WAY:
			send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_HANGUP_CALL_ACTIVE_3WAY, NULL, 0);
			break;

		default:
			SYS_LOG_WRN("default\n");
			break;
	}
}

void btplayer_btcall_switch_source(void)
{
#ifdef CONFIG_BT_HFP_HF
	bt_manager_hfp_switch_sound_source();
#endif
}

void btplayer_audio_input_switch(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_AUDIO_INPUT_SWITCH, NULL, 0);
}

void btplayer_phone_switch(u16_t new_handle)
{
	send_msg_to_btplayer(MSG_BT_EVENT, BT_AUDIO_SWITCH, &new_handle, sizeof(new_handle));
}

void btplayer_autotest_start(void)
{
	btplayer_context_t *ctx = btplayer_get_context();
	ctx->autotest_flag = 1;
}

void btplayer_pre_stop(void)
{
	send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_PRE_STOP, NULL, 0);
}

