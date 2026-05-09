#include "../main.h"
#include <bt_player.h>
#include <hotplug_manager.h>
#include "tws_event_process.h"
#include "app_tws.h"
#include <zephyr/init.h>

extern int hotplug_get_usb_device_state(void);

static tws_status_t tws_status = {0};
static main_context_t *main_context = NULL;

int tws_get_current_mode(void)
{
	main_context_t *main_context = get_main_context();
	return main_context->tws_mode;
}

static void _tws_refresh_segled(void)
{
	/* refresh segled */
	int mode = btplayer_get_mode();
	ui_event_notify(SEGLED_EVENT_DISPLAY_STRING, mode);
	ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, mode);
}

static void _tws_context_reset(void)
{
	tws_status.tws_role = BTPLAYER_TWS_ROLE_NONE;
	tws_status.local_priority = 0;
	tws_status.remote_priority = 0;
	tws_status.tws_state = TWS_STATE_DISCONNECTED;
	main_context->tws_mode = BTPLAYER_TWS_ROLE_NONE;
	_tws_refresh_segled();
}

/*if tws connection can not be completed within time limit, reset state machine and stop connection process*/
static void _tws_connection_monitor(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	SYS_LOG_INF("connection timeout, reset tws state\n");

	if (!bt_manager_tws_pawr_is_connected()){
		tws_status.tws_state = TWS_STATE_DISCONNECTED;
	}else{
		tws_status.tws_state = TWS_STATE_MONITOR_RESETTING;
	}
	tws_status.tws_role = BTPLAYER_TWS_ROLE_NONE;

	btplayer_tws_control(BTPLAYER_TWS_CTL_DISCONNECT, 0);
}

//static void _tws_tts_status_monitor(struct thread_timer *ttimer, void *expiry_fn_arg)
//{
//        if(tts_player_is_playing()) {
//		thread_timer_start(&tws_status.tts_check_timer, tws_status.tts_check_period, 0);
//	}
//	else {
//		tts_manager_lock();
//
//		SYS_LOG_INF("tts play finished\n");
//		if(TWS_STATE_PENDING_CONNECTED == tws_status.tws_state && BTPLAYER_TWS_ROLE_TEMP_SECONDARY == tws_status.tws_role)
//		{
//			btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_ENTER, 0);
//			tws_status.tws_role = BTPLAYER_TWS_ROLE_SECONDARY;
//			main_context->tws_mode = BTPLAYER_TWS_ROLE_SECONDARY;
//			tws_status.tws_state = TWS_STATE_CONNECTED;
//
//			if(main_context->hotplug_record.mic_state || main_context->hotplug_record.guitar_state) {
//				btplayer_tws_raw_data_send(TWS_CMD_STOP_MIC_GUITAR_TRANSMIT, NULL, 0);
//			}
//			tts_manager_unlock();
//		}
//		else if(TWS_STATE_PENDING_CONNECTED == tws_status.tws_state && BTPLAYER_TWS_ROLE_TEMP_PRIMARY == tws_status.tws_role)
//		{
//			btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_ENTER, 0);
//			tws_status.tws_role = BTPLAYER_TWS_ROLE_PRIMARY;
//			main_context->tws_mode = BTPLAYER_TWS_ROLE_PRIMARY;
//			tws_status.tws_state = TWS_STATE_CONNECTED;
//			tts_manager_unlock();
//#ifdef CONFIG_SUPPORT_UAC_MIX
//			if(hotplug_get_usb_device_state()) {	// tws mode, add usound
//				mode_list_insert_mode(BTPLAYER_MODE_USOUND);
//			}
//#endif
//		}
//		else if(TWS_STATE_PASSIVE_DISCONNECTING == tws_status.tws_state || TWS_STATE_ACTIVE_DISCONNECTING == tws_status.tws_state)
//		{
//			if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role){
//				btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_EXIT, 0);
//			}
//			else if(BTPLAYER_TWS_ROLE_PRIMARY == tws_status.tws_role){
//				btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_EXIT, 0);
//			}
//			/* if TWS_DISCONNECT event arrives before this thread timer's execution, tws_role will still be TEMP_PRIMARY/SECONDARY */
//			_tws_context_reset();
//#ifdef CONFIG_SUPPORT_UAC_MIX
//			if(hotplug_get_usb_device_state()) {	// single mode, usound mix(live)
//				mode_list_remove_mode(BTPLAYER_MODE_USOUND);
//				if(BTPLAYER_MODE_USOUND == btplayer_get_mode()) {
//					btplayer_set_mode(BTPLAYER_MODE_BR_MUSIC);
//				}
//				btplayer_live_media_restart();
//			}
//#endif
//			ui_event_notify(LED_EVENT_OFF, LED_DEV0);
//			tts_manager_unlock();
//			tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, "tws_dis.act", false, false);
//		}
//
//		karaoke_player_fade_in();
//		_tws_refresh_segled();
//	}
//}

static void _event_notify_cb(struct app_msg *msg, int result, void *not_used)
{
	if (msg && msg->ptr)
		app_mem_free(msg->ptr);
}

int tws_event_notify(uint8_t msg_cmd, char *ptr, uint8_t size)
{
	struct app_msg  msg = {0};

	msg.type = MSG_TWS_EVENT;

	if(ptr)
	{
		msg.ptr = app_mem_malloc(size + 1);
		if (!msg.ptr)
			return -ENOMEM;
		memset(msg.ptr, 0, size + 1);
		memcpy(msg.ptr, ptr, size);
		msg.callback = _event_notify_cb;
	}
	
	msg.cmd = msg_cmd;

	return send_async_msg("main", &msg);
}

static uint8_t _get_tws_priority(void)
{
	uint8_t priority = TWS_PRIORITY_1;

	/*是否连接手机*/
	if(btplayer_is_dev_connnected()){
		priority = priority | TWS_PRIORITY_8;
	}
	if(BTPLAYER_STATE_PLAYING & btplayer_get_state()){
		priority = priority | TWS_PRIORITY_7;
	}
	if(main_context->hotplug_record.guitar_state || 
		main_context->hotplug_record.mic_state){
		priority = priority | TWS_PRIORITY_6;
	}

	SYS_LOG_INF("local tws priority: 0x%x\n", priority);
	return priority;
}

static void _tws_role_verified_process(void)
{
	SYS_LOG_INF("_tws_role_verified_process\n");
	if(tws_status.auracast_flag) {
		SYS_LOG_INF("tws error: auracast active\n");
		return;
	}
	
	if(!main_context)
		return;
	
	/*角色已确认正确，开始分别走primary和secondary的流程*/
	SYS_LOG_INF("local tws role: %d\n", tws_status.tws_role);

	if(BTPLAYER_TWS_ROLE_TEMP_SECONDARY == tws_status.tws_role)
	{
//      	karaoke_player_fade_out();
		tws_status.tws_state = TWS_STATE_PENDING_CONNECTED;
		tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, "tws_con.act", false, false);
//		thread_timer_start(&tws_status.tts_check_timer, tws_status.tts_check_period, 0);

		btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_ENTER, 0);
		tws_status.tws_role = BTPLAYER_TWS_ROLE_SECONDARY;
		main_context->tws_mode = BTPLAYER_TWS_ROLE_SECONDARY;
		tws_status.tws_state = TWS_STATE_CONNECTED;
		
		if(main_context->hotplug_record.mic_state || main_context->hotplug_record.guitar_state) {
			btplayer_tws_raw_data_send(TWS_CMD_STOP_MIC_GUITAR_TRANSMIT, NULL, 0);
		}

		ui_event_notify(LED_EVENT_OFF, LED_DEV0);
	}
	else if(BTPLAYER_TWS_ROLE_TEMP_PRIMARY == tws_status.tws_role)
	{
//      	karaoke_player_fade_out();
		tws_status.tws_state = TWS_STATE_PENDING_CONNECTED;
		tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, "tws_con.act", false, false);
//		thread_timer_start(&tws_status.tts_check_timer, tws_status.tts_check_period, 0);

		btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_ENTER, 0);
		tws_status.tws_role = BTPLAYER_TWS_ROLE_PRIMARY;
		main_context->tws_mode = BTPLAYER_TWS_ROLE_PRIMARY;
		tws_status.tws_state = TWS_STATE_CONNECTED;
		tts_manager_unlock();

#ifdef CONFIG_SUPPORT_UAC_MIX
		if(hotplug_get_usb_device_state()) {	// tws mode, add usound
			mode_list_insert_mode(BTPLAYER_MODE_USOUND);
		}
#endif

		ui_event_notify(LED_EVENT_ON, LED_DEV0);
	}
	else{
		SYS_LOG_ERR("invalid tws role\n");
		return;
	}

	thread_timer_stop(&tws_status.monitor_timer);
}

static void _tws_connect_secondary_process(int state, void *arg)
{
	SYS_LOG_INF("_tws_connect_secondary_process, state %d\n", state);
	if(tws_status.auracast_flag) {
		SYS_LOG_INF("tws error: auracast active\n");
		return;
	}

	switch(state)
	{
		case TWS_STATE_SECONDARY_1:
		{
			if(TWS_STATE_DISCONNECTED == tws_status.tws_state) {
				btplayer_tws_raw_data_send(TWS_CMD_PRIORITY, &tws_status.local_priority, sizeof(tws_status.local_priority));
				tws_status.tws_state = TWS_STATE_SECONDARY_1;
			}
			else {
				SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
			}
			
			break;
		}
		case TWS_STATE_SECONDARY_2:
		{
			if(TWS_STATE_SECONDARY_1 == tws_status.tws_state) {
				struct bt_manager_tws_report *tws_msg = (struct bt_manager_tws_report*)arg;
				tws_status.tws_state = TWS_STATE_SECONDARY_2;
		
				if(TWS_MSG_ROLE_SWITCH == tws_msg->cmd_data[0]) {
					SYS_LOG_INF("waiting for tws role switch\n");
					tws_status.tws_state = TWS_STATE_ROLE_SWITCH;
					btplayer_tws_raw_data_send(TWS_CMD_ROLE_SWITCH_ACK, NULL, 0);
					btplayer_tws_control(BTPLAYER_TWS_CTL_ROLE_SWITCH, TWS_PAWR_ROLE_PRIMARY);
				}
				else if(TWS_MSG_ROLE_VERIFIED == tws_msg->cmd_data[0]) {
					_tws_role_verified_process();
				}
			}
			else {
				SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
			}
			break;
		}
		default:
			SYS_LOG_ERR("invalid secondary state: %d\n", state);
			break;

	}
}

static void _tws_connect_primary_process(int state, void *arg)
{
	SYS_LOG_INF("_tws_connect_primary_process, state %d\n", state);
	if(tws_status.auracast_flag) {
		SYS_LOG_INF("tws error: auracast active\n");
		return;
	}

	switch(state)
	{
		case TWS_STATE_PRIMARY_1:
		{
			/*nothing here, waiting */
			if(TWS_STATE_DISCONNECTED == tws_status.tws_state) {
				tws_status.tws_state = TWS_STATE_PRIMARY_1;
			}else {
				SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
			}
			break;
		}
		case TWS_STATE_PRIMARY_2:
		{
			if(!arg)
				return;
			
			if(TWS_STATE_PRIMARY_1 == tws_status.tws_state) 
			{
				struct bt_manager_tws_report *tws_msg = (struct bt_manager_tws_report*)arg;
			
				if(TWS_CMD_PRIORITY == tws_msg->cmd_id && 
					TWS_PRIORITY_NONE == tws_status.remote_priority)
				{
					tws_status.tws_state = TWS_STATE_PRIMARY_2;
				
					tws_status.remote_priority = tws_msg->cmd_data[0];
					SYS_LOG_INF("remote tws priority: 0x%x\n", tws_status.remote_priority);

					/*need role switch*/
					if(tws_status.remote_priority > tws_status.local_priority)
					{
						uint8_t msg_payload = TWS_MSG_ROLE_SWITCH;
						btplayer_tws_raw_data_send(TWS_CMD_MSG, &msg_payload, sizeof(msg_payload));
					}
					else /*role verified*/
					{
						uint8_t msg_payload = TWS_MSG_ROLE_VERIFIED;
						btplayer_tws_raw_data_send(TWS_CMD_MSG, &msg_payload, sizeof(msg_payload));
						_tws_connect_primary_process(TWS_STATE_PRIMARY_3, NULL);
					}
				}
				else {
					SYS_LOG_INF("wrong tws msg_id: %d\n", tws_msg->cmd_id);
				}
			}
			else {
				SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
			}
			break;
		}
		case TWS_STATE_PRIMARY_3:
		{
			if(TWS_STATE_PRIMARY_2 == tws_status.tws_state) 
			{
				tws_status.tws_state = TWS_STATE_PRIMARY_3;
			
				if(!arg) {
					/* role verified */
					_tws_role_verified_process();
				}
				else 
				{
					/* role switch */
					struct bt_manager_tws_report *tws_msg = (struct bt_manager_tws_report*)arg;
				
					if(TWS_CMD_ROLE_SWITCH_ACK == tws_msg->cmd_id &&
						 TWS_PRIORITY_NONE != tws_status.remote_priority) {
						tws_status.tws_state = TWS_STATE_ROLE_SWITCH;
						btplayer_tws_control(BTPLAYER_TWS_CTL_ROLE_SWITCH, TWS_PAWR_ROLE_SECONDARY);
					}
				}
			}
			else {
				SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
			}
			break;
		}
		default:
			SYS_LOG_ERR("invalid secondary state: %d\n", state);
			break;
	}
}

static void _tws_connect_process(void)
{
	SYS_LOG_INF("tws_connect_process\n");

	if(!tws_status.monitor_timer.inited) {
		SYS_LOG_INF("init tws thread timer\n");
		thread_timer_init(&tws_status.monitor_timer, _tws_connection_monitor, NULL);
//		thread_timer_init(&tws_status.tts_check_timer, _tws_tts_status_monitor, NULL);
	}

	if(tws_status.auracast_flag) {
		SYS_LOG_INF("tws error: auracast active\n");
		return;
	}

	/* if previous tws connection remains unfinished, and a new connected event arrives, auto reset tws state. */
	if(BTPLAYER_TWS_ROLE_NONE != tws_status.tws_role && 
		(BTPLAYER_TWS_ROLE_PRIMARY != tws_status.tws_role || BTPLAYER_TWS_ROLE_SECONDARY != tws_status.tws_role))
	{
		SYS_LOG_INF("reset tws state\n");
		tws_status.tws_state = TWS_STATE_DISCONNECTED;
		thread_timer_stop(&tws_status.monitor_timer);
//		thread_timer_stop(&tws_status.tts_check_timer);
	}

	/* if a connected event arrives while the tws connection already established, ignore this event */
	if(TWS_STATE_CONNECTED == tws_status.tws_state && 
		(BTPLAYER_TWS_ROLE_PRIMARY == tws_status.tws_role || BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role)) 
	{
		SYS_LOG_INF("tws already connected, invalid BTPLAYER_EVENT_TWS_CONNECTED EVENT\n");
		return;
	}
	
	tws_status.tws_role = btplayer_get_tws_role(true);
	SYS_LOG_INF("local tws role: %d\n", tws_status.tws_role);

	thread_timer_start(&tws_status.monitor_timer, tws_status.connection_time_limit, 0);
			
	/*get local tws priority*/
	tws_status.local_priority = _get_tws_priority();
	
	if(BTPLAYER_TWS_ROLE_TEMP_SECONDARY == tws_status.tws_role)
	{
		_tws_connect_secondary_process(TWS_STATE_SECONDARY_1, NULL);
	}
	else if(BTPLAYER_TWS_ROLE_TEMP_PRIMARY == tws_status.tws_role)
	{
		_tws_connect_primary_process(TWS_STATE_PRIMARY_1, NULL);
	}
	else
		SYS_LOG_ERR("invalid tws role: %d\n", tws_status.tws_role);

}

void tws_reconnect_process(void)
{
	if(tws_status.auracast_flag) {
		SYS_LOG_INF("tws error: auracast active\n");
		return;
	}
	
	int recorded_role = btplayer_get_tws_role(false);
	SYS_LOG_INF("recorded tws role: %d\n", recorded_role);

	/*support single key pairing*/
	if(BTPLAYER_TWS_ROLE_NONE == recorded_role) {
		//btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, BTPLAYER_TWS_ROLE_SECONDARY);
		return;
	}
	if(BTPLAYER_TWS_ROLE_TEMP_PRIMARY == recorded_role) {
		btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, BTPLAYER_TWS_ROLE_PRIMARY);
	}
	else if(BTPLAYER_TWS_ROLE_TEMP_SECONDARY == recorded_role) {
		btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_START, BTPLAYER_TWS_ROLE_SECONDARY);
	}
}

static inline bool _tws_disconnect_state_check(void)
{
	if(TWS_STATE_CONNECTED != tws_status.tws_state &&
		TWS_STATE_PENDING_CONNECTED != tws_status.tws_state &&
		TWS_STATE_MONITOR_RESETTING != tws_status.tws_state &&
		TWS_STATE_ACTIVE_DISCONNECTING != tws_status.tws_state &&
		TWS_STATE_ROLE_SWITCH != tws_status.tws_state) {
		SYS_LOG_INF("invalid tws state switch, current state: %d\n", tws_status.tws_state);
		return false;
	}

	return true;
}

static void tws_disconnect_process_detail(void)
{
	if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role){
		btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_EXIT, 0);
	}
	else if(BTPLAYER_TWS_ROLE_PRIMARY == tws_status.tws_role){
		btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_EXIT, 0);
	}

	_tws_context_reset();
#ifdef CONFIG_SUPPORT_UAC_MIX
	if(hotplug_get_usb_device_state() && !auracast_get_state()) {	// single mode, usound mix(live)
		mode_list_remove_mode(BTPLAYER_MODE_USOUND);
		if(BTPLAYER_MODE_USOUND == btplayer_get_mode()) {
			btplayer_set_mode(BTPLAYER_MODE_BR_MUSIC);
		}
		btplayer_live_media_restart();
	}
#endif
	ui_event_notify(LED_EVENT_OFF, LED_DEV0);
	tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, "tws_dis.act", false, false);
}

void tws_disconnect_process(int flag)
{	

	SYS_LOG_INF("tws_disconnect_process:%d, flag:%d tws_state:%d\n",tws_status.tws_state, flag, tws_status.tws_state);

	if(!_tws_disconnect_state_check()) {
		return;
	}
	
	if(PASSIVE_DISCONNECT == flag)
	{		
		if(!main_context)
			return;

		switch(tws_status.tws_state)
		{
			case TWS_STATE_ROLE_SWITCH:
			{
				_tws_context_reset();
				break;
			}
			case TWS_STATE_MONITOR_RESETTING:
			{
				SYS_LOG_INF("tws reset by monitor\n");
				_tws_context_reset();
				ui_event_notify(LED_EVENT_OFF, LED_DEV0);
				break;
			}
			case TWS_STATE_PENDING_CONNECTED:
			{
//				/*此时不一定播了tws_con这个TTS，可能由于其他TTS的原因还没播出来*/
//				SYS_LOG_INF("disconnect tws from pending connected state\n");
//				if(thread_timer_is_running(&tws_status.tts_check_timer)) {
//					thread_timer_stop(&tws_status.tts_check_timer);
//				}else {
//					SYS_LOG_ERR("tws state switch error\n");
//					return;
//				}
				_tws_context_reset();
				ui_event_notify(LED_EVENT_OFF, LED_DEV0);
				tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, "tws_dis.act", false, false);
				
				/*piared with fade_out in _tws_role_verified_process*/
//				karaoke_player_fade_in();
				break;
			}
			case TWS_STATE_CONNECTED:
			{
//      			karaoke_player_fade_out();
				tws_status.tws_state = TWS_STATE_PASSIVE_DISCONNECTING;
//				thread_timer_start(&tws_status.tts_check_timer, tws_status.tts_check_period, 0);
				tws_disconnect_process_detail();
				break;
			}
			case TWS_STATE_ACTIVE_DISCONNECTING:
			{
//				thread_timer_start(&tws_status.tts_check_timer, tws_status.tts_check_period, 0);
				tws_disconnect_process_detail();
				break;
			}
			default:
				SYS_LOG_ERR("invalid tws state: %d\n", tws_status.tws_state);
		}
	}
	else if(ACTIVE_DISCONNECT == flag)
	{
		if(TWS_STATE_CONNECTED != tws_status.tws_state) {
			SYS_LOG_ERR("tws not connected\n");
			return;
		}
		SYS_LOG_INF("active disconnect\n");
//      	karaoke_player_fade_out();

		#if 0
		if(BTPLAYER_TWS_ROLE_PRIMARY == tws_status.tws_role){
			btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_EXIT, 0);
		}
		else if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role) {
			btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_EXIT, 0);
		}
		#endif
		
		btplayer_tws_raw_data_send(TWS_CMD_EXIT_TWS, NULL, 0);
		tws_status.tws_state = TWS_STATE_ACTIVE_DISCONNECTING;
		
		btplayer_tws_control(BTPLAYER_TWS_CTL_DISCONNECT, 0);
	}
}

static void _tws_message_process(struct bt_manager_tws_report* tws_msg)
{
	if(!tws_msg)
		return;

	switch(tws_msg->cmd_id)
	{
		case TWS_CMD_PRIORITY:
		{
			_tws_connect_primary_process(TWS_STATE_PRIMARY_2, (void *)tws_msg);
			break;
		}
		case TWS_CMD_MSG:
		{
			_tws_connect_secondary_process(TWS_STATE_SECONDARY_2, (void *)tws_msg);
			break;
		}
		case TWS_CMD_ROLE_SWITCH_ACK:
		{
			_tws_connect_primary_process(TWS_STATE_PRIMARY_3, (void*)tws_msg);
			break;
		}
		case TWS_CMD_SYNC_INPUT:
		{
			SYS_LOG_INF("TWS_CMD_SYNC_INPUT\n");
			if(msg_manager_get_free_msg_num() < 10) {
				SYS_LOG_INF("no enough free msg in msg queue, drop input msg\n");
				return;
			}

			tws_sync_input_t *input_info = (tws_sync_input_t*)&tws_msg->cmd_data;
			struct app_msg msg = {0};
			msg.type = input_info->type;
			msg.cmd = input_info->cmd;
			msg.value = input_info->value;
			SYS_LOG_INF("msg.value: 0x%x, %d", msg.value, msg.value);
			
			input_event_process(&msg);
			break;
		}
		case TWS_CMD_START_MIC_GUITAR_TRANSMIT:
		{
			btplayer_karaoke_tws_mic_state_transmit(true);
			SYS_LOG_INF("TWS start mic & guitar transmit\n");
			break;
		}
		case TWS_CMD_STOP_MIC_GUITAR_TRANSMIT:
		{
      		btplayer_karaoke_tws_mic_state_transmit(false);
			SYS_LOG_INF("TWS stop mic & guitar transmit\n");
			break;
		}
		case TWS_CMD_TTS_PLAY:
		{
			tts_event_direct_notify(TTS_EVENT_START_PLAY_TTS, tws_msg->cmd_data, false, false);
			break;
		}
		case TWS_CMD_EXIT_TWS:
		{
			btplayer_tws_control(BTPLAYER_TWS_CTL_DISCONNECT, 0);
			break;
		}
		
		default:
			break;
	}
}

void tws_event_process(struct app_msg *msg)
{
	SYS_LOG_INF("tws cmd:%d\n", msg->cmd);
	
	switch(msg->cmd)
	{
		case BTPLAYER_EVENT_TWS_CONNECTED:
		{
			_tws_connect_process();
			break;
		}
		case BTPLAYER_EVENT_TWS_DISCONNECTED:
		{
			tws_disconnect_process(PASSIVE_DISCONNECT);
			break;
		}
		case BTPLAYER_EVENT_TWS_MESSAGE:
		{
			SYS_LOG_INF("received tws message\n");
			_tws_message_process((struct bt_manager_tws_report*)msg->ptr);
			break;
		}
		case BTPLAYER_EVENT_TWS_BMR_DISABLE:
		{
			if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role) {
				SYS_LOG_INF("restart bmr scan\n");
				btplayer_tws_control(BTPLAYER_TWS_CTL_SCAN_START, 0);
			}
			break;
		}
		default:
			break;
	}
}

/*returns: 
	true, to execute the following msg processing function in local device
	false, to skip the following function in local device
*/
bool tws_sync_control(struct app_msg *msg)
{
	bool effective = true;

	uint8_t cmd_id = TWS_CMD_NONE;
	uint8_t *msg_ptr = NULL;
	int msg_len = 0;
	int msg_sync_wait = 0;
	SYS_LOG_INF("type:%d cmd:%d\n", msg->type, msg->cmd);
	switch(msg->type)
	{
		case MSG_INPUT_EVENT:
		{
			uint16_t key_code = msg->value & 0xffff;
			uint32_t key_type = msg->value & 0xffff0000;
			static bool dip_set_system_volume = false;
			
			if(INPUT_EVENT_DIPSWITCH == msg->cmd) 
			{
				if(!dip_set_system_volume && (key_type >> 16) == DIPSW_SYSTEM_VOL) {
					dip_set_system_volume = true;
				}
				else {
					dip_set_system_volume = false;
				}
				SYS_LOG_INF("update dip_set_system_volume: %d\n", dip_set_system_volume);
			}

			
			if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role) 
			{
				effective = false;
				cmd_id = TWS_CMD_SYNC_INPUT;

				/*do not transmit some specific input*/
				if(INPUT_EVENT_DIPSWITCH == msg->cmd) 
				{
					effective = true;
					cmd_id = TWS_CMD_NONE;
				}

				if(INPUT_EVENT_DIG_ROTARY_KNOB == msg->cmd)
				{
					if((main_context->hotplug_record.mic_state || 
						main_context->hotplug_record.guitar_state) &&
						!dip_set_system_volume) 
					{
						effective = true;
						cmd_id = TWS_CMD_NONE;
						break;
					}
				}

				if(INPUT_EVENT_KEY == msg->cmd) 
				{
					if(KEY_ACAST == key_code || KEY_TWS == key_code) {
						effective = true;
						cmd_id = TWS_CMD_NONE;
						break;
					}
//					if(main_context->hotplug_record.mic_state ||
//						main_context->hotplug_record.guitar_state)
//					{
//						if(KEY_TYPE_LONG_DOWN == key_type && (KEY_LIVE == key_code || KEY_MENU == key_code)) {
//							effective = true;
//#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
//							cmd_id = TWS_CMD_NONE;
// 							break;
//#else
//							cmd_id = TWS_CMD_SYNC_INPUT;
//#endif
//						}
//					}
				}
			}

			if(INPUT_EVENT_KEY == msg->cmd) 
			{
				if(KEY_POWER == key_code && KEY_TYPE_LONG_DOWN == key_type) {
					cmd_id = TWS_CMD_SYNC_INPUT;
					msg_sync_wait = 800;//500;
					effective = true;
				}

				if(KEY_TYPE_LONG_DOWN == key_type && (KEY_LIVE == key_code || KEY_MENU == key_code)) {
					effective = true;
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
					cmd_id = TWS_CMD_NONE;
					break;
#else
					cmd_id = TWS_CMD_SYNC_INPUT;
					SYS_LOG_INF("sync :%d\n", key_code);
#endif
				}
			}
			
			if(TWS_CMD_NONE != cmd_id)
			{
				tws_sync_input_t input_info = {0};
				input_info.cmd = msg->cmd;
				input_info.type = msg->type;
				input_info.value = msg->value;
				
				msg_ptr = (uint8_t*)&input_info;
				msg_len = sizeof(input_info);

				SYS_LOG_INF("beforec sending input_info: ");
				SYS_LOG_INF("input_info.value: 0x%x", input_info.value);
				SYS_LOG_INF("msg_len: %d\n", msg_len);
				for(int i = 0;i < msg_len; i++) {
					printk("0x%x ", msg_ptr[i]);
				}
				printk("\n");
			}

			break;
		}
		case MSG_TTS_EVENT:
		{
			if(BTPLAYER_TWS_ROLE_PRIMARY == tws_status.tws_role) {
				btplayer_tws_raw_data_send(TWS_CMD_TTS_PLAY, msg->ptr, strlen((char*)msg->ptr)+1);
			}
			else if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role) {
				effective = false;
			}
			
			if(!strncmp(msg->ptr, "tws_con.act", sizeof("tws_con.act")))
				effective = true;

			break;
		}
		case MSG_UI_EVENT:
		{

			break;
		}
		case MSG_HOTPLUG_EVENT:
		{
			if(BTPLAYER_TWS_ROLE_SECONDARY == tws_status.tws_role) 
			{
				if(HOTPLUG_GUITAR == msg->cmd || HOTPLUG_MIC == msg->cmd) {
					if(HOTPLUG_IN == msg->value || HOTPLUG_IN_AT_BOOT == msg->value) {
						cmd_id = TWS_CMD_STOP_MIC_GUITAR_TRANSMIT;
					}
					else if(HOTPLUG_OUT == msg->value) {
						cmd_id = TWS_CMD_START_MIC_GUITAR_TRANSMIT;
					}
				}
				else {
					effective =false;
				}
			}
			break;
		}
		default:
			break;
	}
	
	if(TWS_CMD_NONE != cmd_id) {
		btplayer_tws_raw_data_send(cmd_id, msg_ptr, msg_len);
		if(msg_sync_wait)
		{
			os_sleep(msg_sync_wait);
		}
	}
	
	return effective;
}

int tws_get_state(void)
{
	return tws_status.tws_state;
}

int tws_handle_auracast(int event)
{
	int times = 10;

	if(AURACAST_EVENT_ACTIVATE == event)
	{	
		btplayer_tws_control(BTPLAYER_TWS_CTL_BMS_EXIT, 0);

		if (btplayer_get_mode() == BTPLAYER_MODE_TWS_BMR){
			btplayer_tws_control(BTPLAYER_TWS_CTL_BMR_EXIT, 0);
		}
	
		/*tws connection process already finished*/
		if(TWS_STATE_CONNECTED == tws_get_state()) {
			tws_disconnect_process(ACTIVE_DISCONNECT);
		}
		/*tws connection process not finished*/
		else if(BTPLAYER_TWS_ROLE_NONE != tws_status.tws_role) {
			SYS_LOG_INF("reset tws state\n");
			thread_timer_stop(&tws_status.monitor_timer);
//			thread_timer_stop(&tws_status.tts_check_timer);
			_tws_context_reset();

			btplayer_tws_control(BTPLAYER_TWS_CTL_DISCONNECT, 0);
		}
		/*tws not synced*/
		else if(btplayer_get_bt_link_status() & BTPLAYER_LINK_TWS_PAIR_SERACH){
			btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_STOP, 0);
		}

		btplayer_tws_control(BTPLAYER_TWS_CTL_PAIR_STOP, 0);
		
		while ( btplayer_get_mode() == BTPLAYER_MODE_TWS_BMR || 
			bt_manager_tws_pawr_is_connected()){
			if(times-- < 0){
				break;
			}
			os_sleep(10);
		}

		tws_status.auracast_flag = 1;
	}
	else if(AURACAST_EVENT_DEACTIVATE == event){
		tws_status.auracast_flag = 0;
		//tws_reconnect_process();
	}

	return 0;
}

static int _tws_process_init(void)
{
	tws_status.connection_time_limit = 10000;
	tws_status.tts_check_period = 100;

	tws_status.local_priority = TWS_PRIORITY_NONE;
	tws_status.remote_priority = TWS_PRIORITY_NONE;
	tws_status.tws_role = BTPLAYER_TWS_ROLE_NONE;
	tws_status.tws_state = TWS_STATE_DISCONNECTED;

	main_context = get_main_context();
	if(!main_context) {
		SYS_LOG_ERR("no main_context\n");
	}
	SYS_LOG_INF("tws_process init finished\n");

	return 0;
}

SYS_INIT(_tws_process_init, APPLICATION, 1);
