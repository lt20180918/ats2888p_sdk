#include "../main.h"
#include <sys_manager.h>
#include "key_process.h"
#include <bt_player.h>
//#include <bt_manager.h>
#include <tts_manager.h>
#include <property_manager.h>
#include <soc_pm.h>

static void _key_func_delay_process_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	uint32_t keyfunc = *(uint32_t*)expiry_fn_arg;

	switch(keyfunc)
	{
		case KEYFUNC_TWS_SEARCH:
		{
			if(TWS_STATE_CONNECTED == tws_get_state()) {
				SYS_LOG_INF("activly disconnect tws\n");
				tws_disconnect_process(ACTIVE_DISCONNECT);
			}
			else if(TWS_STATE_DISCONNECTED == tws_get_state()) {
				if(!auracast_handle_tws()) {
					#ifdef CONFIG_283F_TWS
					{
						btplayer_mode_e mode = btplayer_get_mode();

						if(btplayer_is_dev_connnected() ||
							mode == BTPLAYER_MODE_SDCARD_PLAYER ||
							mode == BTPLAYER_MODE_USB_PLAYER||
							mode == BTPLAYER_MODE_LINE_IN||
							mode == BTPLAYER_MODE_SPDIF||
							mode == BTPLAYER_MODE_USOUND)
						{
							SYS_LOG_INF("BTPLAYER MODE(%d)\n", mode);
							SYS_LOG_INF("TWS PRIMARY SEARCH\n");
							btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, BTPLAYER_TWS_ROLE_PRIMARY);
						}else {
							SYS_LOG_INF("TWS SECONDARY SEARCH\n");
							btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, BTPLAYER_TWS_ROLE_SECONDARY);
						}
					}
					#else
					btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, btplayer_get_tws_role(false));
					#endif
				}
			}
			else {
				SYS_LOG_INF("processing tws connection, drop tws input\n");
			}
			break;
		}
		case KEYFUNC_AURACAST_SWITCH:
		{	
			int auracast_state = auracast_get_state();
			if(AURACAST_STATE_ACTIVE == auracast_state) {
				auracast_deactivate();
			}
			else if(AURACAST_STATE_DEACTIVE == auracast_state){
				auracast_activate();
			}else {
				SYS_LOG_INF("drop input, auracast processing: %d\n", auracast_state);
			}
			break;
		}
		
	}
}

static void _key_func_delay_process(uint32_t keyfunc)
{
	static uint32_t filter_stamp = 0;
	static struct thread_timer delya_timer;
	static uint32_t last_key_func = -1;
	static uint32_t excute_key_func = -1;

	if(!delya_timer.inited) {
		thread_timer_init(&delya_timer, _key_func_delay_process_handle, &excute_key_func);
	}

	last_key_func = excute_key_func;
	excute_key_func = keyfunc;

	if(last_key_func != keyfunc && (os_uptime_get_32() - filter_stamp < 1000)) {
		thread_timer_start(&delya_timer, 1000, 0);
		filter_stamp = os_uptime_get_32();
		return;
	}

	_key_func_delay_process_handle(&delya_timer, (void*)&excute_key_func);
	filter_stamp = os_uptime_get_32();
}

void key_function_process(uint32_t keyfunc)
{
	SYS_LOG_INF("keyfunc: %d\n", keyfunc);
	main_context_t *main_ctx = get_main_context();
	switch(keyfunc)
	{
		case KEYFUNC_ERROR:
		{
			//SYS_LOG_ERR("unknown keyfunc\n");
			break;
		}
		
		case KEYFUNC_POWER_OFF:
		{
			SYS_LOG_INF("KEYFUNC_POWER_OFF\n");
			if(BTPLAYER_MODE_BR_CALL == btplayer_get_mode())
			{	
				SYS_LOG_INF("calling now, disable power off key\n");
				break;
			}
			//enter_poweroff_procedure(false);
			struct app_msg msg = {0};
			msg.type = MSG_POWER_OFF;
			send_async_msg("main", &msg);
			break;
		}

		case KEYFUNC_ADFU:
		{
			//#TODO
			sys_pm_reboot(REBOOT_TYPE_GOTO_ADFU);
			break;
		}

		case KEYFUNC_MEDIA_PLAY:
		{
			SYS_LOG_INF("KEYFUNC_MEDIA_PLAY\n");
			btplayer_start();
			break;
		}

		case KEYFUNC_MEDIA_PAUSE:
		{
			SYS_LOG_INF("KEYFUNC_MEDIA_PAUSE\n");
			btplayer_pause();
			break;
		}

		case KEYFUNC_PLAY_PREVIOUS_SONG:
		{
			btplayer_prev();
			break;
		}

		case KEYFUNC_PLAY_NEXT_SONG:
		{
			btplayer_next();
			break;
		}

		case KEYFUNC_SEEKFW_START:
		{
			btplayer_seekfw_start();
			break;
		}

		case KEYFUNC_SEEKFW_STOP:
		{
			btplayer_seekfw_stop();
			break;
		}

		case KEYFUNC_SEEKBW_START:
		{
			btplayer_seekbw_start();
			break;
		}

		case KEYFUNC_SEEKBW_STOP:
		{
			btplayer_seekbw_stop();
			break;
		}

		case KEYFUNC_SWITCH_MIC_MUTE:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TIP, "warning.pcm", false);
			bool mute = btplayer_mic_is_muted();
			btplayer_mic_mute(!mute);
			break;
		}

		case KEYFUNC_EQ_SWITCH:
		{
			SYS_LOG_INF("EQ switch\n");
			btplayer_switch_eq();
			break;
		}

		case KEYFUNC_MIC_FIRST:
		{
			btplayer_karaoke_set_mic_priomode();
			break;
		}

		case KEYFUNC_VOCAL_REMOVE:
		{
			btplayer_karaoke_set_mic_vocal_remove();
			break;
		}

		case KEYFUNC_REC_CONTROL:
		{
			if(btplayer_get_recoding_state()){
				btplayer_recorder_ctrl(false);
			}
			else{
				btplayer_recorder_ctrl(true);
			}
			break;
		}

		case KEYFUNC_REC_PLAY_CONTROL:
		{
			if(main_ctx->hotplug_record.usb_host_state || main_ctx->hotplug_record.sd_card_state)
			{
				if(BTPLAYER_MODE_RECORD != btplayer_get_mode()){
					btplayer_set_mode(BTPLAYER_MODE_RECORD);
				}
				else if(BTPLAYER_MODE_RECORD == btplayer_get_mode() && 
					BTPLAYER_STATE_PLAYING == btplayer_get_state()){
					btplayer_record_del();
					tts_event_notify(TTS_EVENT_START_PLAY_TTS, "del_rec.act", false);
				}
				else{
					btplayer_start();
				}
			}
			break;
		}
		
		case KEYFUNC_ACTIVE_DEVICE_SWITCH:
		{
			int cur_mode = btplayer_get_mode();
			if(BTPLAYER_MODE_BR_CALL == cur_mode 
			   || BTPLAYER_MODE_TWS_BMR == cur_mode 
			   /*|| BTPLAYER_MODE_AURACAST_BMR == cur_mode*/){
				SYS_LOG_INF("cur_mode:%d", cur_mode);
				return;
			}

#ifdef CONFIG_BT_MANAGER
			if(BTPLAYER_MODE_LE_AUDIO == cur_mode) {
				extern int leaudio_playback_is_working(void);
				if (leaudio_playback_is_working()) {
					btplayer_pre_stop();
					os_sleep(100); /*wait fadeout finish*/
					SYS_LOG_INF("pre stop over");
				}
			}
#endif
			btplayer_mode_scroll();
			break;
		}

#ifdef CONFIG_BT_MANAGER
		case KEYFUNC_CLEAR_PAIR_LIST:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "clrpair.act", false);
			btplayer_clear_bt_pairlist();
			break;
		}

		case KEYFUNC_ENTER_PAIRING_MODE:
		{
			tts_event_notify(TTS_EVENT_START_PLAY_TTS, "pairing.act", false);
			btplayer_enable_bt_pairing(true);
			break;
		}

		case KEYFUNC_TWS_SEARCH:
		{
			_key_func_delay_process(KEYFUNC_TWS_SEARCH);
			break;
		}
		
		case KEYFUNC_CLEAR_TWS_PAIR_INFO:
		{
			if(TWS_STATE_DISCONNECTED == tws_get_state() || TWS_STATE_CONNECTED == tws_get_state())
				btplayer_tws_control(BTPLAYER_TWS_CTL_CLEAR_PAIR_INFO, 0);
			else {
				SYS_LOG_INF("tws processing, drop input\n");
			}
			break;
		}

		case KEYFUNC_AURACAST_SWITCH:
		{
			_key_func_delay_process(KEYFUNC_AURACAST_SWITCH);
			break;
		}
		
		case KEYFUNC_HANGUP_CALL:	
		{
			SYS_LOG_INF("KEYFUNC_HANGUP_CALL\n");
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_HANG_UP);
			break;
		}

		case KEYFUNC_ACCEPT_CALL:	
		{
			SYS_LOG_INF("KEYFUNC_ACCEPT_CALL\n");
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_ACCEPT);
			break;
		}

		case KEYFUNC_REJECT_CALL:  
		{
			switch(btplayer_get_state())
			{
				case BTPLAYER_STATE_CALL_INCOMING:
				{
					SYS_LOG_INF("KEYFUNC_REJECT_CALL\n");
					btplayer_btcall_ctrl(BTPLAYER_BTCALL_REJECT);
					break;
				}
				case BTPLAYER_STATE_CALL_3WAYIN:  /*保持当前来电，挂断新来电*/
				{
					SYS_LOG_INF("KEYFUNC_REJECT_3WAY_CALL\n");
					btplayer_btcall_ctrl(BTPLAYER_BTCALL_KEEP_CALL_RELEASE_3WAY);
					break;
				}
				
				default:
					break;
			}
			break;
		}

		case KEYFUNC_DIAL_LAST_NO: 
		{
		#ifdef CONFIG_BT_HFP_HF
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_DIAL_LAST_CALL);
		#endif
			break;
		}
		
		case KEYFUNC_SWITCH_CALL_OUT:
		{
			SYS_LOG_INF("KEYFUNC_SWITCH_CALL_OUT\n");
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_SWITCH_CALL_OUT);
			break;
		}

		case KEYFUNC_HOLD_CALL_ACTIVE_3WAY:
		{
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_HOLD_CALL_ACTIVE_3WAY);
			break;
		}

		case KEYFUNC_HANGUP_CALL_ACTIVE_3WAY:
		{
			btplayer_btcall_ctrl(BTPLAYER_BTCALL_HANGUP_CALL_ACTIVE_3WAY);
			break;
		}
#endif

		default:
		{
			SYS_LOG_ERR("unknown keyfunc\n");
		}
		
	}

}
