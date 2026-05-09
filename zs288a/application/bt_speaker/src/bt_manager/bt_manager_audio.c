/*
 * Copyright (c) 2021 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * This is the abstraction layer provided for Application layer for
 * Bluetooth Audio Stream/Media/Call/Volume/Microphone control.
 */

#include "bt_manager_internal.h"
#include "bt_manager_property.h"
#include "bt_manager_mem.h"

/* NOTICE: please try to optimize if the entries are not necessary! */
static const struct bt_audio_kbps bt_audio_kbps_table[] = {
	/*
	 * codec frame without 4-byte header
	 */
	/* 48k * 16bit * 2ch: vendor-specific */
	{ 48, 198, 10000, 158, 2 },
#if 0
	{ 48, 98, 5000, 158, 2 },
	{ 48, 102, 5000, 164, 2 },
	{ 48, 118, 5000, 188, 2 },
#endif
	/* 48k * 16bit * 2ch: standard */
	{ 48, 150, 7500, 160, 2 },
	{ 48, 200, 10000, 160, 2 },
	{ 48, 180, 7500, 192, 2 },
	{ 48, 240, 10000, 192, 2 },
	{ 48, 234, 7500, 248, 2 },
	{ 48, 310, 10000, 248, 2 },

	/* 48k * 16bit * 1ch: vendor-specific */
#if 0
	{ 48, 150, 10000, 120, 1 },
	{ 48, 130, 10000, 104, 1 },
	{ 48, 110, 10000, 88, 1 },
	{ 48, 98, 10000, 79, 1 },
	{ 48, 90, 10000, 72, 1 },
	{ 48, 80, 10000, 64, 1 },
	{ 48, 70, 10000, 56, 1 },
	{ 48, 60, 10000, 48, 1 },
	{ 48, 50, 10000, 40, 1 },
	{ 48, 40, 10000, 32, 1 },
	{ 48, 30, 10000, 24, 1 },
	{ 48, 20, 10000, 16, 1 },
	{ 48, 50, 5000, 79, 1 },
	{ 48, 52, 5000, 82, 1 },
#endif
	/* 48k * 16bit * 1ch: standard */
	{ 48, 30, 7500, 32, 1 },
	{ 48, 40, 10000, 32, 1 },
	{ 48, 75, 7500, 80, 1 },
	{ 48, 100, 10000, 80, 1 },
	{ 48, 90, 7500, 96, 1 },
	{ 48, 120, 10000, 96, 1 },
	{ 48, 117, 7500, 124, 1 },
	{ 48, 155, 10000, 124, 1 },

	/* 32k * 16bit * 2ch: standard */
	{ 32, 120, 7500, 128, 2 },
	{ 32, 160, 10000, 128, 2 },

	/* 32k * 16bit * 1ch: standard */
	{ 32, 60, 7500, 64, 1 },
	{ 32, 80, 10000, 64, 1 },

	/* 24k * 16bit * 2ch: standard */
	{ 24, 120, 10000, 96, 2 },

	/* 24k * 16bit * 1ch: standard */
	{ 24, 60, 10000, 48, 1 },

	/* 16k * 16bit * 2ch: standard */
	{ 16, 60, 7500, 64, 2 },
	{ 16, 80, 10000, 64, 2 },

	/* 16k * 16bit * 1ch: vendor-specific */
#if 0
	{ 16, 20, 5000, 32, 1 },
#endif
	/* 16k * 16bit * 1ch: standard */
	{ 16, 30, 7500, 32, 1 },
	{ 16, 40, 10000, 32, 1 },

	/* 8k * 16bit * 1ch: vendor-specific */
#if 0
	{ 8, 150, 10000, 120, 1 },
	{ 8, 130, 10000, 104, 1 },
	{ 8, 120, 10000, 96, 1 },
	{ 8, 110, 10000, 88, 1 },
	{ 8, 100, 10000, 80, 1 },
	{ 8, 98, 10000, 79, 1 },
	{ 8, 90, 10000, 72, 1 },
	{ 8, 80, 10000, 64, 1 },
	{ 8, 70, 10000, 56, 1 },
#endif
};


static struct bt_audio_runtime bt_audio;
static leaudio_device_callback_t bt_leaudio_device_cb = NULL;

struct bt_audio_runtime *bt_audio_get_context(void)
{
	return &bt_audio;
}

void bt_manager_audio_avrcp_play_for_leaudio(uint16_t handle)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (!leaudio_config->br_strategy_when_leaudio_mode){
		return;
	}

	if (bt_audio.le_audio_pause_br_flag ){
	
		bt_manager_a2dp_check_state();

		if (bt_audio.le_audio_pause_br_flag & BR_PAUSE_STRATEGY_BY_AVRCP){
			bt_manager_avrcp_play();
		}	
		bt_audio.le_audio_pause_br_flag = 0;
		return;				
	}
	bt_audio.le_audio_pause_br_flag = 0;
}

void bt_manager_audio_avrcp_pause_for_leaudio(uint16_t handle)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (!leaudio_config->br_strategy_when_leaudio_mode){
		return;
	}

	if (bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_LE)
	{
		if (!bt_audio.le_audio_pause_br_flag || (os_uptime_get_32() - bt_audio.le_audio_pause_br_timestamp > 2000))
		{
			bt_audio.le_audio_pause_br_timestamp = os_uptime_get_32();
			bt_audio.le_audio_pause_br_flag |= BR_PAUSE_STRATEGY_BY_AVRCP;					
			btif_avrcp_send_command(handle,BTSRV_AVRCP_CMD_PAUSE);
		}
	}
}

int bt_manager_audio_check_filter_for_leaudio(uint16_t handle)
{
	if (bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_LE){

		bt_manager_audio_avrcp_pause_for_leaudio(handle);
		return 0;
	}
	return -1;
}


static int bt_manager_audio_event_notify(struct bt_audio_conn* audio_conn, int event_id, void *event_data, int event_data_size)
{
	if (!audio_conn){
		return bt_manager_event_notify(event_id, event_data, event_data_size);

	}
	if (audio_conn == find_active_slave()) {
		return bt_manager_event_notify(event_id, event_data, event_data_size);
	}
	return 0;
}



static inline bool is_bt_le_master(struct bt_audio_conn *audio_conn)
{
	if ((audio_conn->type == BT_GAP_CONN_TYPE_LE) &&
	    (audio_conn->role == BT_ROLE_MASTER)) {
		return true;
	}

	return false;
}

static uint8_t bt_le_master_count(void)
{
	struct bt_audio_conn *audio_conn;
	uint8_t count = 0;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (is_bt_le_master(audio_conn)) {
			count++;
		}
	}

	os_sched_unlock();

	return count;
}

static uint8_t get_slave_app(struct bt_audio_conn *audio_conn, uint8_t force_active_dev_type)
{
	if (!audio_conn) {
		return BT_AUDIO_STREAM_NONE;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR) {
		if (audio_conn->prio & BT_AUDIO_PRIO_CALL) {
			return BT_AUDIO_STREAM_BR_CALL;
		} else if (audio_conn->prio & BT_AUDIO_PRIO_MEDIA) {
			return BT_AUDIO_STREAM_BR_MUSIC;
		}else if(force_active_dev_type){
			return BT_AUDIO_STREAM_BR_MUSIC;
		}
	} else if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		if (audio_conn->le_tws) {
			return BT_AUDIO_STREAM_LE_TWS;
		}
		if (audio_conn->prio & BT_AUDIO_PRIO_CALL ||
			audio_conn->prio &BT_AUDIO_PRIO_DONGLE_CALL) {
			return BT_AUDIO_STREAM_LE_CALL;
		} else if (audio_conn->prio & BT_AUDIO_PRIO_MEDIA) {
			return BT_AUDIO_STREAM_LE_MUSIC;
		}else if(force_active_dev_type){
			return BT_AUDIO_STREAM_LE_MUSIC;
		}
	}

	return BT_AUDIO_STREAM_NONE;
}

struct bt_audio_conn *find_conn_by_prio(uint8_t type, uint8_t prio)
{
	struct bt_audio_conn *conn = NULL;
	struct bt_audio_conn *audio_conn;

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		if ((type == BT_GAP_CONN_TYPE_LE) && !audio_conn->is_lea){
			continue;
		}

		//SYS_LOG_INF("hdl 0x%x: prio %d",audio_conn->handle ,audio_conn->prio);

		if (!prio && (audio_conn->type == type)){
			conn = audio_conn;
			break;
		}else if ((audio_conn->type == type) && audio_conn->prio & prio){
			conn = audio_conn;
		}

	}
	return conn;
}
/*
 * get the slave with highest priority
 *
 * call's priority > media' priority, FIFO if priority is same
 *
 * @param except_active if except for current active_slave, true
 * means not include, false means include.
 */
static struct bt_audio_conn *get_highest_slave(struct bt_audio_conn *new_conn,
				bool except_active)
{
	struct bt_audio_conn *highest_slave;
	struct bt_audio_conn *audio_conn;
	uint8_t prio;
    bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();	

	if (except_active) {
		highest_slave = NULL;
		prio = BT_AUDIO_PRIO_NONE;
	} else {
		if (sync_ctrl_config->double_phone_preempt_playing){		
			/* enable preemption for new conn */
			highest_slave = new_conn;
		}else{
			highest_slave = bt_audio.active_slave;
		}
		prio = highest_slave->prio;
	}
	
	if (bt_audio.active_slave){
		SYS_LOG_INF("cur hdl 0x%x: prio %d", bt_audio.active_slave->handle, bt_audio.active_slave->prio);
	}

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		SYS_LOG_INF("hdl 0x%x: prio %d", audio_conn->handle, audio_conn->prio);

		if (!highest_slave){
			highest_slave = audio_conn;
			prio = audio_conn->prio;
			continue;
		}

		if (audio_conn->prio > prio) {
			highest_slave = audio_conn;
			prio = audio_conn->prio;
		}
	}

	if (((prio & BT_AUDIO_PRIO_CALL) == 0) && bt_audio.interrupted_active_slave){

		if (highest_slave&&
			!leaudio_config->force_active_dev_type_init && 
			(highest_slave->prio > bt_audio.interrupted_active_slave->prio))
		{
			goto Exit;
		}
		highest_slave = bt_audio.interrupted_active_slave;
		SYS_LOG_INF("resume hdl 0x%x: prio %d",highest_slave->handle ,highest_slave->prio);
	}	
Exit:
	if (highest_slave){
		SYS_LOG_INF("highest_slave hdl 0x%x: prio %d",highest_slave->handle ,highest_slave->prio);
	}

	return highest_slave;
}

static int temporary_disconn_leaudio(void)
{
	struct bt_audio_conn *leaudio_conn = find_conn_by_prio(BT_GAP_CONN_TYPE_LE, 0);
	if (leaudio_conn){
		bt_audio.temporary_dis_lea_flag = 1;
		//bt_manager_event_notify(BT_AUDIO_READY_TO_DISCONNECT_LEAUDIO, NULL, 0);	
		SYS_LOG_INF("discon 0x%x", leaudio_conn->handle);
		bt_manager_audio_conn_disconnect(leaudio_conn->handle);		
	}	
	return 0;
}

int bt_manager_get_current_audio_stream(void)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (leaudio_config->force_active_dev_type_init){
		return bt_audio.cur_active_stream;
	}

	if (!bt_audio.active_slave) {
		return BT_AUDIO_STREAM_NONE;
	}
					
	return bt_audio.cur_active_stream;
}

static int match_active_stream(struct bt_audio_conn *audio_conn, uint8_t force_active_dev_type)
{
	uint8_t new_stream = get_slave_app(audio_conn, force_active_dev_type);

	if (!force_active_dev_type){
		return new_stream;
	}

	if (new_stream == BT_AUDIO_STREAM_BR_CALL){
		return new_stream;
	}

	if (force_active_dev_type == BT_GAP_CONN_TYPE_LE){
		new_stream = BT_AUDIO_STREAM_LE_MUSIC;
	}

	if (force_active_dev_type == BT_GAP_CONN_TYPE_BR){
		new_stream = BT_AUDIO_STREAM_BR_MUSIC;
	}

	return new_stream;
}

static int switch_slave_app(struct bt_audio_conn *audio_conn, uint8_t force_active_dev_type)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();
	struct bt_manager_stream_report rep;
	uint8_t old_stream = bt_audio.cur_active_stream;
	uint16_t old_handle = bt_audio.cur_active_handle;
	uint8_t new_stream = match_active_stream(audio_conn,force_active_dev_type);
	uint16_t new_handle = audio_conn? audio_conn->handle: 0;
	uint8_t prio_update = audio_conn? audio_conn->prio_update: 0;
	uint8_t enter_leaudio_flag = 0;
		
	SYS_LOG_INF("active hdl: 0x%x, prio_update:%d, stream:%d -->%d", new_handle, prio_update, old_stream, new_stream);

	if ((old_stream == new_stream) && (old_handle == new_handle) && (!prio_update)) {
		SYS_LOG_INF("no need");
		return 0;
	}

	bt_audio.cur_active_stream = new_stream;
	bt_audio.cur_active_handle = new_handle;
	rep.handle = new_handle;
	rep.stream = new_stream;

	if ((bt_audio.cur_active_stream == BT_AUDIO_STREAM_LE_CALL) || 
		(bt_audio.cur_active_stream == BT_AUDIO_STREAM_LE_MUSIC))
	{
		enter_leaudio_flag = 1;
	}


	if(leaudio_config->br_mode_disable_leaudio && !enter_leaudio_flag){
		temporary_disconn_leaudio();	
		bt_manager_umr_stop_adv();
	}

	bt_manager_event_notify(BT_AUDIO_SWITCH,&rep, sizeof(rep));

	if (bt_audio.cur_active_stream == BT_AUDIO_STREAM_BR_MUSIC){ 
		if (audio_conn){
			bt_manager_audio_avrcp_play_for_leaudio(audio_conn->handle);
		}
	}
	
	if (enter_leaudio_flag){
		if (audio_conn && audio_conn->type == BT_GAP_CONN_TYPE_LE){
			bt_manager_dev_info_t* devinfo = bt_manager_get_dev_info(audio_conn->handle);
			if (!devinfo) {
				SYS_LOG_ERR("No devinfo");
				return 0;
			}
		
			SYS_LOG_INF("handle: 0x%x,volume: %d", audio_conn->handle,devinfo->bt_music_vol);
			bt_manager_aal_set_volume(audio_conn->handle, 0, BT_AUDIO_STREAM_LE_MUSIC, devinfo->bt_music_vol);
		}
	}

	return 0;
}

static void bt_manager_audio_stop_another(struct bt_audio_conn *audio_conn,struct bt_audio_conn *new_audio_conn)
{
    bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();   
    if (!sync_ctrl_config->stop_another_when_one_playing) {
       return;
	}
	if ((!audio_conn) || (!new_audio_conn)) {
	   return;
	}
    SYS_LOG_INF("type:%d:%d,prio:%d:%d,state:%d:%d \n",audio_conn->type,new_audio_conn->type,
	                                audio_conn->prio,new_audio_conn->prio,
	                                audio_conn->media_state,new_audio_conn->media_state);
	if ((audio_conn->type == BT_GAP_CONN_TYPE_BR)&&
	    (new_audio_conn->type == BT_GAP_CONN_TYPE_LE)) {
        if ((audio_conn->prio & BT_AUDIO_PRIO_MEDIA)&&
		    (new_audio_conn->prio & BT_AUDIO_PRIO_MEDIA)/*&&
			(audio_conn->media_state == BT_MEDIA_STATUS_PLAYING)*/ ) {
		       SYS_LOG_INF("avrcp pause:\n");
			   btif_avrcp_send_command(audio_conn->handle,BTSRV_AVRCP_CMD_PAUSE);
		} 		    
	}
	else if ((audio_conn->type == BT_GAP_CONN_TYPE_LE)) {

        if ((audio_conn->prio & BT_AUDIO_PRIO_MEDIA)&&
		    (new_audio_conn->prio & BT_AUDIO_PRIO_MEDIA)/*&&
			(audio_conn->media_state == BT_MEDIA_STATUS_PLAYING)*/ ) {
		      SYS_LOG_INF("lea pause:\n");
			  btif_audio_media_pause(audio_conn->handle);
		}          
	}
}

static struct bt_audio_conn * check_conn_active(struct bt_audio_conn *conn)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (!conn){
		return NULL;
	}

	if (!leaudio_config->force_active_dev_type_init){
		return conn;
	}else{	
		if((bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_LE && conn->type == BT_GAP_CONN_TYPE_LE) ||
			(bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_BR && conn->type == BT_GAP_CONN_TYPE_BR) ||
			(conn->prio & BT_AUDIO_PRIO_CALL)){
			return conn;
		}
	}
	return NULL;
}


/*
 * free: true if BT is disconnected and going to be freed, else false.
 *
 * case 1: add prio
 * case 2: remove prio
 * case 3: audio_conn disconnected
 */
static int update_active_slave(struct bt_audio_conn *audio_conn, bool free)
{
	struct bt_audio_conn *new_active_slave;
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (!audio_conn || audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
		return -EINVAL;
	}

	os_sched_lock();

	if (free) {
		if (audio_conn == bt_audio.interrupted_active_slave){
			bt_audio.interrupted_active_slave = NULL;
		}
	
		if (bt_audio.active_slave == audio_conn) {
			new_active_slave = get_highest_slave(NULL, true);
			bt_audio.active_slave = check_conn_active(new_active_slave);			
			goto update;
		} else {
			goto exit;
		}
	}

	if (!bt_audio.active_slave) {
		bt_audio.active_slave = check_conn_active(audio_conn);
		goto update;
	}

	new_active_slave = get_highest_slave(audio_conn, false);

#if 0
	if (bt_audio.active_slave == new_active_slave) {
		/*
		 * If active_slave not change, no need to switch for LE Audio,
		 * but may need to switch for BR Audio.
		 */
		if (new_active_slave->type == BT_GAP_CONN_TYPE_LE) {
			goto exit;
		}
	}
#endif
    if (bt_audio.active_slave != new_active_slave) {
        
		bt_manager_audio_stop_another(bt_audio.active_slave,new_active_slave);


		if (new_active_slave->prio & BT_AUDIO_PRIO_CALL){
			if (!bt_audio.interrupted_active_slave){
				SYS_LOG_INF("hdl 0x%x be interrupted",bt_audio.active_slave->handle);
				bt_audio.interrupted_active_slave = bt_audio.active_slave; 
			}
		}else{
			if (bt_audio.interrupted_active_slave == new_active_slave){
				SYS_LOG_INF("hdl 0x%x resume to be active dev",new_active_slave->handle);
				bt_audio.interrupted_active_slave = NULL;
			}else if (!leaudio_config->force_active_dev_type_init && bt_audio.active_slave){
				if (new_active_slave->type == BT_GAP_CONN_TYPE_BR && bt_audio.active_slave->type == BT_GAP_CONN_TYPE_BR){
					SYS_LOG_INF("2BR 0x%x -> 0x%x", bt_audio.active_slave->handle,new_active_slave->handle);
				}else{
					if (!check_conn_active(new_active_slave)){
						SYS_LOG_INF("hdl 0x%x dont automatic switch to be active dev",new_active_slave->handle);
						goto update;				
					}
				}
			}
		}
	
	}

	bt_audio.active_slave = new_active_slave;

update:
	if ((bt_audio.active_slave != NULL) && (bt_audio.active_slave->prio & BT_AUDIO_PRIO_CALL)){
		switch_slave_app(bt_audio.active_slave, 0);
	}else{	
		bt_audio.active_slave = check_conn_active(bt_audio.active_slave);
		switch_slave_app(bt_audio.active_slave, bt_audio.force_active_dev_type);
	}

exit:
	if (bt_audio.active_slave == bt_audio.inactive_slave) {
		bt_audio.inactive_slave = NULL;
	}
	os_sched_unlock();

	SYS_LOG_INF("active_slave: %p, %p\r\n", bt_audio.active_slave, bt_audio.inactive_slave);
	return 0;
}

/*
 * check if need to add or remove prio for the audio_conn (slave only)
 *
 * case 1: stream_enable
 * case 2: stream_stop
 * case 3: stream_update
 * case 4: stream_release
 */
static int update_slave_prio(struct bt_audio_conn *audio_conn)
{
	struct bt_audio_channel *chan;
	uint8_t old_prio;
	uint8_t new_prio;

	/* do nothing for master */
	if (audio_conn->role == BT_ROLE_MASTER) {
		return 0;
	}

	os_sched_lock();

	new_prio = BT_AUDIO_PRIO_NONE;
	old_prio = audio_conn->prio;
	audio_conn->prio_update = 0;

	if (audio_conn->fake_contexts & BT_AUDIO_CONTEXT_CALL) {
		new_prio = BT_AUDIO_PRIO_CALL;
		SYS_LOG_INF("hdl:0x%x fake_contexts %d",audio_conn->handle, audio_conn->fake_contexts);		
		goto done;
	}

	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->chan_list, chan, node) {
		if (chan->audio_contexts & BT_AUDIO_CONTEXT_CALL) {
			new_prio = BT_AUDIO_PRIO_CALL;
			break;
		}

		if (chan->dir == BT_AUDIO_DIR_SOURCE && chan->audio_contexts == BT_AUDIO_CONTEXT_UNSPECIFIED) {
			new_prio = BT_AUDIO_PRIO_DONGLE_CALL;
			break;
		}

		if (chan->audio_contexts != 0) {
			if (audio_conn->media_state == BT_MEDIA_STATUS_PAUSED){
				new_prio = BT_AUDIO_PRIO_MEDIA_PAUSE;
			}else{		
				new_prio = BT_AUDIO_PRIO_MEDIA;
				if (audio_conn->fake_paused || audio_conn->real_played){
					audio_conn->prio_update = 1;
				}
			}
		}	
	}

done:
	os_sched_unlock();
	SYS_LOG_INF("hdl: 0x%x prio %d -> %d", audio_conn->handle, old_prio, new_prio);
	SYS_LOG_INF("active_slave: %p, %p\r\n", bt_audio.active_slave, bt_audio.inactive_slave);

	if (old_prio != new_prio) {
		audio_conn->prio = new_prio;
		if (new_prio >= BT_AUDIO_PRIO_MEDIA){
			audio_conn->prio_update = 1;
		}
		return update_active_slave(audio_conn, false);
	}else if (new_prio == BT_AUDIO_PRIO_NONE && bt_audio.active_slave == audio_conn){
		SYS_LOG_INF("hdl:0x%x unactive, switch to others",audio_conn->handle);
		return update_active_slave(audio_conn, false);
	}else if(audio_conn->prio_update){
		SYS_LOG_INF("hdl:0x%x prio_update",audio_conn->handle);
		return update_active_slave(audio_conn, false);
	}

	return 0;
}

static struct bt_audio_conn *get_active_slave(void)
{
	return bt_audio.active_slave;
}

/* if no active_salve, find any one! */
struct bt_audio_conn *find_active_slave(void)
{
	struct bt_audio_conn *audio_conn = NULL;
	struct bt_audio_conn *active_conn = NULL;

	os_sched_lock();

	if ((bt_audio.device_num > 1) && (bt_audio.inactive_slave)) {
		SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
			if ((audio_conn->role == BT_ROLE_SLAVE) && (audio_conn != bt_audio.inactive_slave)) {
				active_conn = audio_conn;
			}
		}
	}else {
		if (bt_audio.active_slave) {
			active_conn = bt_audio.active_slave;
			goto done;
		}

		SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
			if (audio_conn->role == BT_ROLE_SLAVE) {
				active_conn = audio_conn;
			}
		}
	}

	if (active_conn){
		if (bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_LE){
			if (active_conn->type != BT_GAP_CONN_TYPE_LE){
				active_conn = NULL;
			}
		}else if(bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_BR){
			if (active_conn->type != BT_GAP_CONN_TYPE_BR){
				active_conn = NULL;
			}
		}
	}

done:

	os_sched_unlock();

	return active_conn;
}



uint16_t bt_manager_audio_get_kbps(uint16_t sample, uint16_t sdu, uint16_t interval, uint8_t channels)
{
	const struct bt_audio_kbps *kbps = bt_audio_kbps_table;
	uint8_t i;

	for (i = 0; i < ARRAY_SIZE(bt_audio_kbps_table); i++) {
		if ((kbps->sample == sample) &&
		    (kbps->sdu == sdu) &&
		    (kbps->interval == interval) &&
		    (kbps->channels == channels)) {
			return kbps->kbps;
		}
		kbps++;
	}

	return 0;
}

struct bt_audio_conn *find_conn(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->handle == handle) {
			os_sched_unlock();
			return audio_conn;
		}
	}

	os_sched_unlock();

	return NULL;
}

static int check_audio_conn_num(bd_address_t* new_dev_addr,uint16_t handle, int type){
#if 1
	int max_num = bt_manager_config_connect_phone_num();
	int match = 0;

	struct bt_audio_conn *audio_conn;
	struct bt_broadcast_conn *broadcast;

	os_sched_lock();

	if(bt_audio.broadcast_sink_enable){
		max_num = 1;
		SYS_LOG_INF("set max num to 1 for broadcast sink");
	}else{
		SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.broadcast_list, broadcast, node) {
			if (broadcast->role == BT_ROLE_BROADCASTER) {
				max_num = 1;
				SYS_LOG_INF("set max num to 1 for broadcast source");
				break;
			}
		}
	}

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if(!audio_conn->is_phone_dev){
			continue;
		}

		if(!memcmp(new_dev_addr,&audio_conn->addr,sizeof(bd_address_t))){
			if(audio_conn->type != type){
				match = 1;
			} else {
				SYS_LOG_ERR("type: %d", type);
				os_sched_unlock();
				bt_manager_audio_conn_disconnect(handle);
				return -EINVAL;
			}
		}
	}

	os_sched_unlock();

	if(!match){
		if(bt_audio.device_num + 1 > max_num){
			SYS_LOG_ERR("max conn: %d", max_num);
			bt_manager_audio_conn_disconnect(handle);
			return -EINVAL;
		} else {
			bt_audio.device_num += 1;
		}
	}
#endif	
	return 0;
}


int bt_manager_audio_disconnect_inactive_audio_conn(void)
{
	struct bt_audio_conn *audio_conn = NULL;
	struct bt_audio_conn *active_conn = NULL;

	SYS_LOG_INF("active_slave: %p, %p\r\n", bt_audio.active_slave, bt_audio.inactive_slave);

	if(bt_audio.device_num <= 1)
		return 0;

	os_sched_lock();

	if (bt_audio.inactive_slave) {
		bt_manager_audio_conn_disconnect(bt_audio.inactive_slave->handle);
	}else {
		bt_audio.inactive_slave = NULL;
		if (bt_audio.active_slave) {
			active_conn = bt_audio.active_slave;
		} else {
			SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
				if (audio_conn->role == BT_ROLE_SLAVE) {
					active_conn = audio_conn;
				}
			}
		}

		if(!active_conn)
			goto done;

		SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
			if(!audio_conn->is_phone_dev){
				continue;
			}

			if(memcmp(&active_conn->addr,&audio_conn->addr,sizeof(bd_address_t))){
				SYS_LOG_INF("disconnect: 0x%x\n", audio_conn->handle);
				bt_manager_audio_conn_disconnect(audio_conn->handle);
			}
		}
	}

done:
	os_sched_unlock();
	return 0;

}


static int le_set_cis_connected(uint16_t handle, uint8_t connected)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("not found");
		return -ENODEV;
	}

	os_sched_lock();
	audio_conn->cis_connected = connected;
	os_sched_unlock();

	SYS_LOG_INF("%p, handle: %d", audio_conn, handle);

	return 0;
}

static int check_audio_conn_preemption_pre_dev(bd_address_t* new_dev_addr, uint16_t handle, int type)
{
	struct bt_audio_conn *audio_conn;
	uint16_t exp_handle[6], diconnect_cnt, i;
	uint16_t br_hdl[4], br_cnt, match_le, active_hdl;
	char addr[13];

	if ((type != BT_GAP_CONN_TYPE_BR) && (type != BT_GAP_CONN_TYPE_LE)) {
		return 0;
	}

	memset(exp_handle, 0, sizeof(exp_handle));
	memset(br_hdl, 0, sizeof(br_hdl));
	diconnect_cnt = 0;
	br_cnt = 0;
	match_le = 0;

	os_sched_lock();
	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (!audio_conn->is_phone_dev) {
			continue;
		}

		if (type == BT_GAP_CONN_TYPE_LE) {
			if (memcmp(new_dev_addr, &audio_conn->addr, sizeof(bd_address_t))) {
				/* Kick all other phone le/br */
				exp_handle[diconnect_cnt++] = audio_conn->handle;
				bin2hex((char*)&audio_conn->addr, 6, addr, 13);
				
				SYS_LOG_INF("T1 kick %p, handle: 0x%x, addr %s \n", audio_conn, audio_conn->handle, addr);
			}
		} else if (type == BT_GAP_CONN_TYPE_BR) {
			if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
				/* Kick all other phone le expect current connecting BR phone is le */
				if (memcmp(new_dev_addr, &audio_conn->addr, sizeof(bd_address_t))) {
					exp_handle[diconnect_cnt++] = audio_conn->handle;
					bin2hex((char*)&audio_conn->addr, 6, addr, 13);
					SYS_LOG_INF("T2 kick %p, handle: 0x%x, addr %s\n", audio_conn, audio_conn->handle, addr);
					//if (bt_audio.take_over_num < sizeof(bt_audio.take_over_handle)) {
						bt_audio.take_over_flag = 1;
						SYS_LOG_INF("take_over:%d \n",bt_audio.take_over_flag);
					//	bt_audio.take_over_handle[bt_audio.take_over_num++] = audio_conn->handle;
					//}
				} else {
					match_le = 1;
				}
			} else {
				/* Record all other BR */
				br_hdl[br_cnt++] = audio_conn->handle;
			}
		}
	}

	if (type == BT_GAP_CONN_TYPE_BR) {
		if (match_le) {
			/* The BR phone is le already connected, disconnect all other BR */
			for (i=0; i<br_cnt; i++) {
				exp_handle[diconnect_cnt++] = br_hdl[i];
				SYS_LOG_INF("T3 kick handle: 0x%x\n", br_hdl[i]);
			}
		} else {
			if ((br_cnt + 1) >= bt_manager_config_connect_phone_num()) {
				if (br_cnt > 1) {
					/* Now only support connect 2 BR, kick inactive BR */
					bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
					if (!a2dp_dev){
						SYS_LOG_INF("a2dp_dev null");
						os_sched_unlock();
						return 0;
					}
				
					active_hdl = a2dp_dev->hdl;
					for (i=0; i<br_cnt; i++) {
						if (active_hdl != br_hdl[i]) {
							exp_handle[diconnect_cnt++] = br_hdl[i];
							SYS_LOG_INF("T4 kick handle: 0x%x\n", br_hdl[i]);
						}
					}
				} else if (br_cnt == 1) {
					/* Single phone mode support kick the connected BR */
					exp_handle[diconnect_cnt++] = br_hdl[0];
					SYS_LOG_INF("T5 kick handle: 0x%x\n", br_hdl[0]);
				}
			}
		}
	}
	os_sched_unlock();

	if ((diconnect_cnt > sizeof(exp_handle)) || (br_cnt > sizeof(br_hdl))) {
		SYS_LOG_ERR("Over memory %d %d\n", diconnect_cnt, br_cnt);
	}

	for (i=0; i<diconnect_cnt; i++) {
		SYS_LOG_INF("T6 kick handle: 0x%x\n", exp_handle[i]);
		/* This interface direct call to stack, not the better way */
		bt_manager_audio_conn_disconnect(exp_handle[i]);
	}

	return 0;
}


static int le_audio_connected(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();
	bt_addr_le_t *peer;
	int ret;
	int had_connected  = 0;

	bt_manager_dev_info_t* info = bt_manager_get_dev_info(handle);
	if (!info) {
		SYS_LOG_ERR("No devinfo");
		return 0;
	}
	
	info->is_lea = 1;	

	audio_conn = find_conn(handle);
	if (!audio_conn){
		return 0;
	}

	if (audio_conn->is_lea){
		had_connected = 1;
	}

	audio_conn->is_lea = 1;

	bt_manager_le_audio_set_connect(true);
	bt_manager_update_scan_mode();
	if(bt_manager_audio_in_btcall() || bt_manager_audio_in_btmusic()){
		if (leaudio_config->br_mode_disable_leaudio){
			temporary_disconn_leaudio();
			SYS_LOG_INF("in btcall or btmusic, unconnected Lea");
			return 0;
		}
	}

	SYS_LOG_INF("had_connected:%d, bt_audio.temporary_dis_lea_flag:%d",had_connected,
		bt_audio.temporary_dis_lea_flag);

	if (!had_connected && (bt_audio.temporary_dis_lea_flag == 0))
	{
		struct bt_manager_conn_report rep;
		rep.handle = handle;
		rep.type = BT_GAP_CONN_TYPE_LE;
		bt_manager_event_notify(BT_CONNECTED, &rep, sizeof(rep));
	}

	bt_audio.temporary_dis_lea_flag = 0;

	if (bt_manager_get_current_audio_stream() == BT_AUDIO_STREAM_LE_CALL||
		bt_manager_get_current_audio_stream() == BT_AUDIO_STREAM_LE_MUSIC)
	{
		bt_manager_le_audio_set_foreground_dev(true);
	}else{
		bt_manager_le_audio_set_foreground_dev(false);
	}

	bt_manager_le_audio_set_connect(1);
	
	if (bt_leaudio_device_cb){
		bt_leaudio_device_cb(audio_conn->handle, 1);
	}
	peer = btif_get_le_addr_by_handle(handle);
	ret = bt_manager_le_audio_save_peer_addr(peer);

	return 0;
}

static int le_audio_vnd_rx_cb(uint16_t handle, const uint8_t *buf, uint16_t len)
{
	struct bt_audio_conn *audio_conn;

	if (!buf || !len) {
		return 0;
	}

	SYS_LOG_INF("buf: %p, len: %d", buf, len);
	audio_conn = find_conn(handle);
	if (audio_conn && !memcmp(buf, "Dongle", len)) {
		SYS_LOG_INF("connected to Dongle");
		le_audio_connected(handle);
	}

	return 0;
}


static int new_audio_conn(uint16_t handle)
{
	SYS_LOG_INF("Handle: %x", handle);
	bt_manager_feature_config_t * cfg =  bt_manager_get_feature_config();
	struct bt_audio_conn *audio_conn;
	int type = 0;
	bt_gap_role_t role;
	uint8_t le_tws = 0,is_phone_dev = 1;
	char addr[13];
	bt_manager_dev_info_t* info = NULL; 
	bd_address_t* dev_addr = NULL;

	audio_conn = find_conn(handle);
	if (audio_conn) {
		SYS_LOG_ERR("0x%x alreay exist.", handle);
		return 0;
	}

	type = btif_br_conn_get_type(handle);
	if(type == BT_GAP_CONN_TYPE_SCO) {
		SYS_LOG_ERR("type: %d", type);
		return -EINVAL;
	}

	if (type == BT_GAP_CONN_TYPE_BR) {
		role = BT_GAP_ROLE_PERIPHERAL;
		info = bt_manager_get_dev_info(handle);
		if (!info) {
			SYS_LOG_ERR("No Device");
			return -EINVAL;
		}		

		if(info->is_tws){
			SYS_LOG_ERR("tws: 0x%x", handle);
			return -EINVAL;
		}
		dev_addr = &info->addr;		
		
	} else if (type == BT_GAP_CONN_TYPE_LE) {
		bt_addr_le_t* le_addr = btif_get_le_addr_by_handle(handle);
		if (!le_addr){
			return -EINVAL;
		}	
		dev_addr = &(le_addr->a);	
		info =  bt_manager_add_dev_info(dev_addr, handle);
		if(!info){
			SYS_LOG_ERR("add dev: 0x%x", handle);
			return -EINVAL;
		}
		info->dev_type = BT_GAP_CONN_TYPE_LE;
		is_phone_dev = 0;
		role = btif_br_conn_get_role(handle);
	} else {
		SYS_LOG_ERR("type: %d", type);
		return -EINVAL;
	}

	if(is_phone_dev){
		if(check_audio_conn_num(dev_addr,handle,type)){
			SYS_LOG_ERR("check conn num\n");
			return -EINVAL;
		}

		if (bt_audio.device_num <= 1) {
			bt_audio.inactive_slave = NULL;
		}		
	}

	if (cfg->sp_phone_takeover && is_phone_dev) {
		if (check_audio_conn_preemption_pre_dev(dev_addr, handle, type)) {
			SYS_LOG_ERR("check conn preemption\n");
			return -EINVAL;
		}
	}

	audio_conn = bt_manager_mem_malloc(sizeof(struct bt_audio_conn));
	if (!audio_conn) {
		SYS_LOG_ERR("no mem");
		return -ENOMEM;
	}
	memset(audio_conn, 0, sizeof(struct bt_audio_conn));
	audio_conn->handle = handle;
	audio_conn->type = type;
	audio_conn->role = role;
	audio_conn->le_tws = le_tws;
	audio_conn->is_phone_dev = is_phone_dev;
	audio_conn->media_state = BT_MEDIA_STATUS_PAUSED;
	audio_conn->call_state = BT_CALL_STATUS_NONE;
	memcpy(&audio_conn->addr, dev_addr, sizeof(bd_address_t));
	memset(addr, 0, 13);
	bin2hex((char*)&audio_conn->addr, 6, addr, 13);
		
	os_sched_lock();
	sys_slist_append(&bt_audio.conn_list, &audio_conn->node);
	os_sched_unlock();

#if 0 //TODO:
	if ((is_phone_dev) &&
		(bt_audio.active_slave) &&
		(bt_audio.device_num > 1) &&
		(!btif_a2dp_stream_is_open(bt_audio.active_slave->handle))) {
		bt_audio.inactive_slave = bt_audio.active_slave;
	}
#endif

	SYS_LOG_INF("active_slave: %p, %p\r\n", bt_audio.active_slave, bt_audio.inactive_slave);

	SYS_LOG_INF("%p, handle: %d, type: %d, role: %d addr %s num %d phone %d\n", audio_conn,
		handle, type, role, addr, bt_audio.device_num,audio_conn->is_phone_dev);

	if ((type == BT_GAP_CONN_TYPE_LE) && (role == BT_GAP_ROLE_PERIPHERAL)) {

		uint8_t vcs_volume = (info->bt_music_vol >=16)? (255): (info->bt_music_vol*16);
		btif_audio_volume_set(audio_conn->handle, vcs_volume);
	
		bt_manager_le_audio_vnd_register_rx_cb(handle, le_audio_vnd_rx_cb);
		bt_addr_le_t tmp_peer;
		if(bt_manager_le_audio_get_peer_addr(&tmp_peer) == 0){
			bt_addr_le_t* peer = btif_get_le_addr_by_handle(handle);			
			if (peer && memcmp((char*)peer, (char*)&tmp_peer, sizeof(bt_addr_le_t)) == 0){
				SYS_LOG_INF("peer addr is lea dev");
				le_audio_connected(audio_conn->handle); 	
			}
		}
	}
	
	return 0;
}


static int delete_audio_conn(uint16_t handle, uint8_t reason)
{
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan, *ch;
	struct bt_audio_call_inst *call;
	struct bt_audio_call_inst *tmp;
	uint8_t report = 1;
	struct bt_manager_discon_report rep;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("not found");
		return -ENODEV;
	}

	os_sched_lock();

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR){
		report = 0;
	}

	if (audio_conn->is_lea){
		bt_manager_le_audio_set_connect(false);
		bt_manager_save_dev_volume();
	}

	/* remove all channel */
	SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&audio_conn->chan_list, chan, ch, node) {
		sys_slist_remove(&audio_conn->chan_list, NULL, &chan->node);
		bt_manager_mem_free(chan);
	}

	if (audio_conn->caps) {
		bt_manager_mem_free(audio_conn->caps);
	}

	if (audio_conn->endps) {
		bt_manager_mem_free(audio_conn->endps);
	}

	/* NOTICE: need to free media/vol/mic if any */

	/* call list */
	if (is_bt_le_master(audio_conn)) {
		if (bt_le_master_count() == 0) {
			SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&bt_audio.cg_list, call,
							tmp, node) {
				sys_slist_find_and_remove(&bt_audio.cg_list, &call->node);
				bt_manager_mem_free(call);
			}
		}
	} else if (audio_conn->role == BT_ROLE_SLAVE) {
		SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&audio_conn->ct_list, call,
						tmp, node) {
			sys_slist_find_and_remove(&audio_conn->ct_list, &call->node);
			bt_manager_mem_free(call);
		}
	}

	sys_slist_find_and_remove(&bt_audio.conn_list, &audio_conn->node);
#if 1	
	if (audio_conn->is_phone_dev) {
		struct bt_audio_conn *p_audio_conn;
		int match = 0;
		SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, p_audio_conn, node) {
				if(!p_audio_conn->is_phone_dev){
					continue;
				}
			if(!memcmp(&audio_conn->addr,&p_audio_conn->addr,sizeof(bd_address_t))){
				if(audio_conn->type != p_audio_conn->type){
					match = 1;
				}
			}
		}
		if(!match)
			bt_audio.device_num--;
	}
#endif
	if (audio_conn->role == BT_ROLE_SLAVE) {
		/* filter non active_slave */
		if (get_active_slave() && (audio_conn != get_active_slave())) {
			;//report = 0;
		}

		/* NOTICE: should call until audio_conn has been removed from list */
		update_active_slave(audio_conn, true);
	}

	if ((audio_conn == bt_audio.inactive_slave) || (bt_audio.device_num <= 1)) {
		bt_audio.inactive_slave = NULL;
	}

	rep.handle = handle;
	rep.reason = reason;
	rep.type = audio_conn->type;

	SYS_LOG_INF("%p, handle: 0x%x, reason:0x%x", audio_conn, handle, reason);
	bt_manager_mem_free(audio_conn);

	os_sched_unlock();

	if ((report == 0) || (reason == BT_HCI_ERR_LOCALHOST_TERM_CONN)){
		return 0;
	}
	
	return bt_manager_event_notify(BT_DISCONNECTED, &rep, sizeof(rep));
}

static int tws_audio_conn(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("not found");
		return -ENODEV;
	}

	os_sched_lock();
	audio_conn->is_br_tws = 1;
	os_sched_unlock();

	SYS_LOG_INF("%p, handle: %d", audio_conn, handle);

	return 0;
}

static int ascs_connceted(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("not found");
		return -ENODEV;
	}

	//le_audio_connected(handle);

	SYS_LOG_INF("%p, handle: %d", audio_conn, handle);

	return 0;
}

void bt_manager_audio_conn_event(int event, void *data, int size)
{
	uint16_t handle;

	SYS_LOG_INF("%d", event);

	switch (event) {
	case BTEV_CONNECTED:
		handle = *(uint16_t *)data;
		new_audio_conn(handle);
		break;
	case BTEV_DISCONNECTED:
	{
		struct bt_audio_disconn_report* rep = (struct bt_audio_disconn_report*)data;	
		delete_audio_conn(rep->handle, rep->reason);
	}	
		break;
	case BTEV_TWS_CONNECTED:
		handle = *(uint16_t *)data;
		tws_audio_conn(handle);
		break;
	case BTEV_AUDIO_CONNECTED:
		handle = *(uint16_t *)data;
		le_set_cis_connected(handle, 1);
		bt_manager_event_notify(BT_CIS_CONNECTED, &handle, sizeof(uint16_t));
		break;
	case BTEV_AUDIO_DISCONNECTED:
		handle = *(uint16_t *)data;
		le_set_cis_connected(handle, 0);
		bt_manager_event_notify(BT_CIS_DISCONNECTED, &handle, sizeof(uint16_t));
		break;
	case BTEV_AUDIO_ASCS_CONNECTION:
		handle = *(uint16_t *)data;
		ascs_connceted(handle);
		break;
	case BTEV_AUDIO_ASCS_DISCONNECTION:
		break;
	default:
		break;
	}
}

uint8_t bt_manager_audio_get_type(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("not found");
		return 0;
	}

	return audio_conn->type;
}

int bt_manager_audio_get_role(uint16_t handle)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	return audio_conn->role;
}


struct bt_audio_channel *find_channel(uint16_t handle, uint8_t id)
{
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;

	audio_conn = find_conn(handle);
	if (!audio_conn) {
		return NULL;
	}

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->chan_list, chan, node) {
		if (chan->id == id) {
			os_sched_unlock();
			return chan;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bt_audio_channel *find_channel2(struct bt_audio_conn *audio_conn,
				uint8_t id)
{
	struct bt_audio_channel *chan;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->chan_list, chan, node) {
		if (chan->id == id) {
			os_sched_unlock();
			return chan;
		}
	}

	os_sched_unlock();

	return NULL;
}



static struct bt_audio_channel *new_channel(struct bt_audio_conn *audio_conn)
{
	struct bt_audio_channel *chan;

	chan = bt_manager_mem_malloc(sizeof(struct bt_audio_channel));
	if (!chan) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}

	os_sched_lock();
	sys_slist_append(&audio_conn->chan_list, &chan->node);
	os_sched_unlock();

	return chan;
}

static int stream_config_codec(void *data, int size)
{
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;
	struct bt_audio_codec *codec;

	codec = (struct bt_audio_codec *)data;

	audio_conn = find_conn(codec->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel2(audio_conn, codec->id);
	if (chan) {	/* update codec */
		SYS_LOG_DBG("update");
	} else {	/* new codec */
		chan = new_channel(audio_conn);
		if (!chan) {
			SYS_LOG_ERR("no mem");
			return -ENOMEM;
		}
	}

	chan->id = codec->id;
	chan->dir = codec->dir;
	chan->format = codec->format;
	chan->channels = bt_channels_by_locations(codec->locations);
	/* NOTICE: some masters may not set locations when config_codec */
	if (chan->channels == 0) {
		chan->channels = 1;
	}
	chan->duration = bt_frame_duration_to_ms(codec->frame_duration);

	/* sdu & interval: for master used to config qos */
	chan->sdu = chan->channels * codec->blocks * codec->octets;
	if (chan->duration == 7) {
		chan->interval = 7500;
	} else {
		chan->interval = chan->duration * 1000;
	}
	chan->interval *= codec->blocks;

	chan->sample = codec->sample_rate;
	chan->octets = codec->octets;
	chan->locations = codec->locations;
	chan->target_latency = codec->target_latency;

	SYS_LOG_INF("id %d dir %d format %d channels %d duration %d",
			chan->id, chan->dir, chan->format, chan->channels, chan->duration);
	SYS_LOG_INF("sdu %d interval %d sample %d octets %d locations %d",
			chan->sdu, chan->interval, chan->sample, chan->octets, chan->locations);

	SYS_LOG_INF("target_latency %d", codec->target_latency);

	/* if initiated by master, no need to report message */
	if (audio_conn->role == BT_ROLE_MASTER) {
		return 0;
	}

	chan->state = BT_AUDIO_STREAM_CODEC_CONFIGURED;

	/* LE Slave */
	if (audio_conn->type == BT_TYPE_LE) {
		bt_manager_lea_stream_prefer_qos_default(codec->handle, codec->id,
					codec->dir, codec->target_latency);
	}

	return 0;
}

static int stream_prefer_qos(void *data, int size)
{
	struct bt_audio_preferred_qos *qos;
	struct bt_audio_channel *chan;
	struct bt_audio_conn *audio_conn;

	qos = (struct bt_audio_preferred_qos *)data;

	audio_conn = find_conn(qos->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}
	
	chan = find_channel(qos->handle, qos->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->state = BT_AUDIO_STREAM_CODEC_CONFIGURED;

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_MASTER) {
		/* NOTE: only master will receive STREAM_PREFER_QOS */
		///return bt_manager_audio_event_notify(NULL, LE_UNICAST_STREAM_PREFER_QOS, data, size);
	}
	return 0;
}

static int stream_config_qos(void *data, int size)
{
	struct bt_audio_qos_configured *qos;
	struct bt_audio_channel *chan;
	struct bt_audio_conn *audio_conn;

	qos = (struct bt_audio_qos_configured *)data;

	audio_conn = find_conn(qos->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel(qos->handle, qos->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->framing = qos->framing;
	chan->interval = qos->interval;
	chan->delay = qos->delay;
	chan->max_latency= qos->latency;
	if(chan->octets == qos->max_sdu && chan->channels != 1){
		chan->channels = 1;
		SYS_LOG_INF("fix for sony phone\n");
	}
	chan->sdu = qos->max_sdu;
	chan->phy = qos->phy;
	chan->rtn = qos->rtn;
	chan->kbps = bt_manager_audio_get_kbps(chan->sample, chan->sdu, chan->interval, chan->channels);

	SYS_LOG_INF("framing %d interval %d delay %d max_latency %d sdu %d phy %d rtn %d kbps %d\n",
			chan->framing, chan->interval, chan->delay, chan->max_latency, chan->sdu,
			chan->phy, chan->rtn, chan->kbps);

	chan->state = BT_AUDIO_STREAM_QOS_CONFIGURED;

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE) {
		return bt_manager_audio_event_notify(NULL, BT_UMR_CONFIG_QOS, data, size);
	}
	return 0;
}

static int stream_enable(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

#ifdef CONFIG_BT_LE_AUDIO		
	if (audio_conn->type == BT_GAP_CONN_TYPE_LE)
	{
		le_audio_connected(rep->handle);
	}
#endif

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR){
		audio_conn->a2dp_media_rx_cid=  btif_a2dp_get_stream_channel_id(audio_conn->handle);
		SYS_LOG_INF("handle 0x%x, media cid:0x%x", audio_conn->handle, audio_conn->a2dp_media_rx_cid);
	}

	chan = find_channel2(audio_conn, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->audio_contexts = rep->audio_contexts;
	chan->state = BT_AUDIO_STREAM_ENABLED;

	if (chan->dir == BT_AUDIO_DIR_SINK) {
		audio_conn->media_state = BT_MEDIA_STATUS_PLAYING;
	}
	
	SYS_LOG_INF("dir:%d contexts: 0x%x", chan->dir, chan->audio_contexts);	

	update_slave_prio(audio_conn);
	
	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		return bt_manager_audio_event_notify(audio_conn, BT_UMR_STREAM_ENABLE, data, size);
	}

	return 0;
}

static int stream_update(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel2(audio_conn, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->audio_contexts = rep->audio_contexts;

	SYS_LOG_INF("contexts: 0x%x", chan->audio_contexts);

	update_slave_prio(audio_conn);

	return 0;
}

static int stream_disable(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_channel *chan;
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel(rep->handle, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->state = BT_AUDIO_STREAM_DISABLED;

	/* NOTICE: reset audio_contexts until stream_stop */

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		return bt_manager_audio_event_notify(audio_conn, BT_UMR_STREAM_DISABLE, data, size);
	}

	return 0;
}

static int stream_release(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;
	struct bt_audio_chan tmp;
	uint8_t released = 0;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel2(audio_conn, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	os_sched_lock();

	/* add released operation for LE Slave only */
	if ((audio_conn->type == BT_GAP_CONN_TYPE_LE) &&
	    (audio_conn->role == BT_ROLE_SLAVE)) {
		tmp.handle = audio_conn->handle;
		tmp.id = chan->id;
		released = 1;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR) {
		tmp.handle = audio_conn->handle;
		tmp.id = chan->id;
		bt_manager_br_sink_stream_set(&tmp, NULL);
	}

	/* BT_AUDIO_STREAM_IDLE */
	sys_slist_find_and_remove(&audio_conn->chan_list, &chan->node);
	bt_manager_mem_free(chan);

	os_sched_unlock();

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		update_slave_prio(audio_conn);		
		bt_manager_audio_event_notify(audio_conn, BT_UMR_STREAM_RELEASE, data, size);
	}

	/* released at last to avoid race condition */
	if (released == 1) {
		btif_audio_stream_released(&tmp);
	}

	return 0;
}

static int stream_start(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_channel *chan;
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel(rep->handle, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE && chan->dir == BT_AUDIO_DIR_SINK) {
		if (audio_conn->media_state != BT_MEDIA_STATUS_PLAYING){
			audio_conn->media_state = BT_MEDIA_STATUS_PLAYING;
			update_slave_prio(audio_conn);
		}
	}

	chan->state = BT_AUDIO_STREAM_STARTED;

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR){
		return bt_manager_audio_event_notify(audio_conn, BT_BR_STREAM_START, data, size);
	}else if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		return bt_manager_audio_event_notify(audio_conn, BT_UMR_STREAM_START, data, size);
	}

	return 0;
}

static int stream_stop(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_channel *chan;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	chan = find_channel2(audio_conn, rep->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->state = BT_AUDIO_STREAM_QOS_CONFIGURED;
	/* reset audio_contexts */
	chan->audio_contexts = 0;

	if (chan->dir == BT_AUDIO_DIR_SINK) {
		audio_conn->media_state = BT_MEDIA_STATUS_PAUSED;
	}
	
	SYS_LOG_INF("dir:%d", chan->dir);

	update_slave_prio(audio_conn);

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR){
		return bt_manager_audio_event_notify(audio_conn,BT_BR_STREAM_STOP, data, size);
	}else if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		return bt_manager_audio_event_notify(audio_conn,BT_UMR_STREAM_STOP, data, size);
	}

	return 0;	
}



static int stream_discover_cap(void *data, int size)
{
	struct bt_audio_conn *audio_conn;
	struct bt_audio_capabilities *caps;

	caps = (struct bt_audio_capabilities *)data;

	audio_conn = find_conn(caps->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	audio_conn->caps = bt_manager_mem_malloc(size);
	if (!audio_conn->caps) {
		SYS_LOG_ERR("no mem");
		return -ENOMEM;
	}

	memcpy(audio_conn->caps, caps, size);

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_MASTER){
		//return bt_manager_audio_event_notify(audio_conn, LE_UNICAST_DISCOVER_CAPABILITY, data, size);
	}
	return 0;
}

static int stream_discover_endp(void *data, int size)
{
	struct bt_audio_conn *audio_conn;
	struct bt_audio_endpoints *endps;

	endps = (struct bt_audio_endpoints *)data;

	audio_conn = find_conn(endps->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	audio_conn->endps = bt_manager_mem_malloc(size);
	if (!audio_conn->endps) {
		SYS_LOG_ERR("no mem");
		return -ENOMEM;
	}

	memcpy(audio_conn->endps, endps, size);

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_MASTER){
		//return bt_manager_audio_event_notify(audio_conn, LE_UNICAST_DISCOVER_ENDPOINTS, data, size);
	}

	return 0;
}

static int stream_params(void *data, int size)
{
	struct bt_audio_params *params = (struct bt_audio_params *)data;
	struct bt_audio_channel *chan;

	chan = find_channel(params->handle, params->id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	chan->nse = params->nse;
	chan->m_bn = params->m_bn;
	chan->s_bn = params->s_bn;
	chan->m_ft = params->m_ft;
	chan->s_ft = params->s_ft;
	chan->cig_sync_delay = params->cig_sync_delay;
	chan->cis_sync_delay = params->cis_sync_delay;
	chan->rx_delay = params->rx_delay;
	chan->cis_audio_handle = params->audio_handle;

	return 0;
}

int bt_manager_audio_stream_event(int event, void *data, int size)
{
	int ret = 0;
	
	SYS_LOG_INF("%d", event);

	switch (event) {
	case BTEV_AUDIO_STREAM_CONFIG_CODEC:
		ret = stream_config_codec(data, size);
		break;
	case BTEV_AUDIO_STREAM_PREFER_QOS:
		ret = stream_prefer_qos(data, size);
		break;
	case BTEV_AUDIO_STREAM_CONFIG_QOS:
		ret = stream_config_qos(data, size);
		break;
	case BTEV_AUDIO_STREAM_ENABLE:
		ret = stream_enable(data, size);
		break;
	case BTEV_AUDIO_STREAM_UPDATE:
		ret = stream_update(data, size);
		break;
	case BTEV_AUDIO_STREAM_START:
		ret = stream_start(data, size);
		break;
	case BTEV_AUDIO_STREAM_STOP:
		ret = stream_stop(data, size);
		break;
	case BTEV_AUDIO_STREAM_DISABLE:
		ret = stream_disable(data, size);
		break;
	case BTEV_AUDIO_STREAM_RELEASE:
		ret = stream_release(data, size);
		break;
	case BTEV_AUDIO_DISCOVER_CAPABILITY:
		ret = stream_discover_cap(data, size);
		break;
	case BTEV_AUDIO_DISCOVER_ENDPOINTS:
		ret = stream_discover_endp(data, size);
		break;
	case BTEV_AUDIO_PARAMS:
		ret = stream_params(data, size);
		break;
	default:
		SYS_LOG_WRN("UNKNOWN EVENT:%d",event);
		break;
	}

	return ret;
}


int bt_manager_audio_stream_fake(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	audio_conn->fake_contexts = rep->audio_contexts;

	SYS_LOG_INF("contexts: 0x%x", audio_conn->fake_contexts);

	update_slave_prio(audio_conn);

	return 0;
}



int bt_manager_audio_takeover_flag(void)
{             
    return bt_audio.take_over_flag;
}

void bt_manager_audio_set_takeover_flag(uint8_t flag)
{             
    bt_audio.take_over_flag = flag;
}



int bt_manager_audio_disconnect_leaudio(void)
{
#ifdef CONFIG_BT_LE_AUDIO				
	struct bt_audio_conn *leaudio_conn = find_conn_by_prio(BT_GAP_CONN_TYPE_LE, 0);
	if (leaudio_conn){
		SYS_LOG_INF("discon 0x%x", leaudio_conn->handle);
		bt_manager_audio_conn_disconnect(leaudio_conn->handle);
	}
#endif
	return 0;
}


int bt_manager_audio_conn_disconnect(uint16_t handle)
{
	return btif_br_disconnect(handle);
}


io_stream_t bt_manager_br_source_stream_create(struct bt_audio_chan *chans)
{
	struct bt_audio_channel *chan;
	uint8_t type, codec;

	if (!chans) {
		return NULL;
	}

	type = bt_manager_audio_get_type(chans->handle);

	if (type == BT_GAP_CONN_TYPE_BR) {
		if (chans->id != BT_AUDIO_ENDPOINT_CALL) {
			return NULL;
		}

		chan = find_channel(chans->handle, chans->id);
		if (!chan) {
			return NULL;
		}
		codec = BTSRV_HFP_CODEC_MASK_MSBC;

		if (chan->format == BT_AUDIO_CODEC_MSBC) {
			codec = BTSRV_HFP_CODEC_MASK_MSBC;
		} else if (chan->format == BT_AUDIO_CODEC_CVSD) {
			codec = BTSRV_HFP_CODEC_MASK_CVSD;
		}

		return sco_upload_stream_create(codec);
	}

	return NULL;
}



int bt_manager_br_sink_stream_set(struct bt_audio_chan *chan,
				io_stream_t stream)
{
	uint8_t type;

	if (!bt_manager_is_ready()){
        return 0;
	}

	if (!chan) {
		return -EINVAL;
	}

	type = bt_manager_audio_get_type(chan->handle);

	if (type == BT_GAP_CONN_TYPE_BR) {
		if (chan->id == BT_AUDIO_ENDPOINT_MUSIC) {
			return bt_manager_set_stream(STREAM_TYPE_A2DP, stream);
		} else if (chan->id == BT_AUDIO_ENDPOINT_CALL) {
			return bt_manager_set_stream(STREAM_TYPE_SCO, stream);
		}
	}

	return -EINVAL;
}


static int stream_restore_le(void)
{
	struct bt_audio_conn *audio_conn = get_active_slave();
	struct bt_audio_chan_restore_max restore;
	struct bt_audio_channel *chan;
	struct bt_audio_chan *ch;
	uint8_t count;

	/* could restore LE slave only */
	if (!audio_conn || audio_conn->type != BT_GAP_CONN_TYPE_LE) {
		return -EINVAL;
	}

	os_sched_lock();

	if (sys_slist_is_empty(&audio_conn->chan_list)) {
		os_sched_unlock();
		return -ENODEV;
	}

	count = 0;
	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->chan_list, chan, node) {
		if (count >= BT_AUDIO_CHAN_MAX) {
			break;
		}

		ch = &restore.chans[count];
		ch->handle = audio_conn->handle;
		ch->id = chan->id;

		count++;
	}

	restore.count = count;

	os_sched_unlock();

	if (audio_conn->type == BT_TYPE_LE && audio_conn->role == BT_ROLE_SLAVE){
		return bt_manager_audio_event_notify(audio_conn, BT_UMR_STREAM_RESTORE, &restore,
					sizeof(restore));
	}

	return 0;
}


int bt_manager_a2dp_stream_restore(void)
{
	if (!bt_manager_is_ready()){
        return 0;
	}

	return bt_manager_a2dp_check_state();
}


int bt_manager_umr_stream_restore(void)
{
	return stream_restore_le();
}



void bt_manager_media_event(int event, void *data, int size)
{
	struct bt_media_report *rep = (struct bt_media_report *)data;
	struct bt_audio_conn *audio_conn;
	int _event = 0;

	SYS_LOG_INF("%d", event);

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return;
	}

	if (audio_conn->role == BT_ROLE_MASTER) {
		//bt_manager_audio_event_notify(audio_conn, event, data, size);
		return;
	}

	switch (event) {
	case BTEV_MEDIA_PLAY:
		audio_conn->media_state = BT_MEDIA_STATUS_PLAYING;
		audio_conn->fake_paused = 0;
		audio_conn->real_played = 1;
		update_slave_prio(audio_conn);
		_event = BT_MEDIA_PLAY;
		break;
	case BTEV_MEDIA_PAUSE:
	case BTEV_MEDIA_STOP:
		audio_conn->media_state = BT_MEDIA_STATUS_PAUSED;
		audio_conn->fake_paused = 0;
		audio_conn->real_played = 0;
		update_slave_prio(audio_conn); 
		_event = BT_MEDIA_PAUSE;
		break;
	case BTEV_MEDIA_FAKE_PAUSE:
		audio_conn->fake_paused = 1;
		audio_conn->real_played = 0;
		break;
	}

	char* event_data ;
	int event_data_size;
	
	if (BTEV_MEDIA_UPDATE_ID3_INFO == event){
		event_data = data;
		event_data_size = size;
		_event = BT_MEDIA_UPDATE_ID3_INFO;	
	}else if (BTEV_MEDIA_UPDATE_PLAY_POS == event){
		event_data = data;
		event_data_size = size;
		_event = BT_MEDIA_UPDATE_PLAY_POS;	
	}
	else{
		struct bt_manager_media_report media_report;	
		media_report.handle = rep->handle;
		event_data = (char*)&media_report;
		event_data_size = sizeof(media_report);	
	}

	if (_event){
		bt_manager_audio_event_notify(audio_conn, _event, data, size);
	}
}


static struct bt_audio_call_inst *new_bt_call(struct bt_audio_conn *audio_conn,
				uint8_t index)
{
	struct bt_audio_call_inst *call;
	sys_slist_t *list;

	if (is_bt_le_master(audio_conn)) {
		list = &bt_audio.cg_list;
	} else if (audio_conn->role == BT_ROLE_SLAVE) {
		list = &audio_conn->ct_list;
	} else {
		return NULL;
	}

	call = bt_manager_mem_malloc(sizeof(struct bt_audio_call_inst));
	if (!call) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}

	call->handle = audio_conn->handle;
	call->index = index;

	os_sched_lock();
	sys_slist_append(list, &call->node);
	os_sched_unlock();

	return call;
}

static struct bt_audio_call_inst *find_bt_call(struct bt_audio_conn *audio_conn,
				uint8_t index)
{
	struct bt_audio_call_inst *call;
	sys_slist_t *list;

	if (is_bt_le_master(audio_conn)) {
		list = &bt_audio.cg_list;
	} else if (audio_conn->role == BT_ROLE_SLAVE) {
		list = &audio_conn->ct_list;
	} else {
		return NULL;
	}

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(list, call, node) {
		if (call->index == index) {
			os_sched_unlock();
			return call;
		}
	}

	os_sched_unlock();

	return NULL;
}

/* if not found, create a new call */
static struct bt_audio_call_inst *find_new_bt_call(struct bt_audio_conn *audio_conn,
				uint8_t index)
{
	struct bt_audio_call_inst *call;

	call = find_bt_call(audio_conn, index);
	if (!call) {
		call = new_bt_call(audio_conn, index);
	}

	if (!call) {
		return NULL;
	}

	return call;
}

static int delete_bt_call(struct bt_audio_conn *audio_conn, uint8_t index)
{
	struct bt_audio_call_inst *call;
	sys_slist_t *list;

	if (is_bt_le_master(audio_conn)) {
		list = &bt_audio.cg_list;
	} else if (audio_conn->role == BT_ROLE_SLAVE) {
		list = &audio_conn->ct_list;
	} else {
		return -EINVAL;
	}

	call = find_bt_call(audio_conn, index);
	if (!call) {
		SYS_LOG_ERR("no call");
		return -ENODEV;
	}

	os_sched_lock();

	sys_slist_find_and_remove(list, &call->node);
	bt_manager_mem_free(call);

	os_sched_unlock();

	return 0;
}



void bt_manager_call_event(int event, void *data, int size)
{
	struct bt_call_report *rep = (struct bt_call_report *)data;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_call_inst *call;
	struct phone_num_param {
		struct bt_call_report rep;
		uint8_t data[20];
	} sparam;
	int _event = 0;

	SYS_LOG_INF("%d", event);

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return;
	}

	/* FIXME: support master later ... */
	if (audio_conn->role != BT_ROLE_SLAVE) {
		return;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR) {
		if (event == BTEV_CALL_ENDED) {
			audio_conn->call_state = BT_CALL_STATUS_NONE;
			audio_conn->fake_contexts = 0;
			_event = BT_CALL_ENDED;
			goto report;
		}

		switch (event) {
		case BTEV_CALL_RING_STATR_EVENT:
			memset(&sparam,0,sizeof(sparam));
			sparam.rep.handle = rep->handle;
			sparam.rep.index = 1;
			if (strlen(rep->uri) > sizeof(sparam.data) -1)
				memcpy(sparam.data,rep->uri,sizeof(sparam.data) -1);
			else
				memcpy(sparam.data,rep->uri,strlen(rep->uri));

			bt_manager_event_notify(BT_CALL_RING_STATR_EVENT, (void*)&sparam, sizeof(struct phone_num_param));
			return;
		case BTEV_CALL_INCOMING:
			audio_conn->call_state = BT_CALL_STATUS_INCOMING;
			_event = BT_CALL_INCOMING;		
			break;
		case BTEV_CALL_DIALING:
			audio_conn->call_state = BT_CALL_STATUS_OUTGOING;
			_event = BT_CALL_DIALING;
			break;
		case BTEV_CALL_ALERTING:
			audio_conn->call_state = BT_CALL_STATUS_OUTGOING;
			_event = BT_CALL_ALERTING;
			break;
		case BTEV_CALL_ACTIVE:
			audio_conn->call_state = BT_CALL_STATUS_ONGOING;
			_event = BT_CALL_ACTIVE;
			break;
		case BTEV_CALL_3WAYIN:
			audio_conn->call_state = BT_CALL_STATUS_3WAYIN;
			_event = BT_CALL_3WAYIN;
			break;
		case BTEV_CALL_3WAYHOLD:
			audio_conn->call_state = BT_CALL_STATUS_3WAYHOLD;
			_event = BT_CALL_3WAYHOLD;
			break;
		case BTEV_CALL_3WAYOUT:
			audio_conn->call_state = BT_CALL_STATUS_3WAYOUT;
			_event = BT_CALL_3WAYOUT;
			break;
		case BTEV_CALL_SIRI_MODE:
			audio_conn->call_state = BT_CALL_STATUS_SIRI;
			_event = BT_CALL_SIRI_MODE;
			break;
		case BTEV_CALL_RING_STOP_EVENT:
			_event = BT_CALL_RING_STOP_EVENT;
			break;			
		default:
			break;
		}

		goto report;
	}

	/* LE Audio */
	if (event == BTEV_CALL_ENDED) {
		delete_bt_call(audio_conn, rep->index);
		_event = BT_CALL_ENDED;	
		goto report;
	}

	/* the first message may come with any state */
	call = find_new_bt_call(audio_conn, rep->index);
	if (!call) {
		SYS_LOG_ERR("no call");
		return;
	}

	switch (event) {
	case BTEV_CALL_INCOMING:
		call->state = BT_CALL_STATE_INCOMING;
		strncpy(call->remote_uri, rep->uri, BT_AUDIO_CALL_URI_LEN - 1);
		_event = BT_CALL_INCOMING;
		break;
	case BTEV_CALL_DIALING:
		call->state = BT_CALL_STATE_DIALING;
		_event = BT_CALL_DIALING;
		break;
	case BTEV_CALL_ALERTING:
		call->state = BT_CALL_STATE_ALERTING;
		_event = BT_CALL_ALERTING;
		break;
	case BTEV_CALL_ACTIVE:
		call->state = BT_CALL_STATE_ACTIVE;
		_event = BT_CALL_ACTIVE;
		break;
	case BTEV_CALL_LOCALLY_HELD:
		call->state = BT_CALL_STATE_LOCALLY_HELD;
		_event = BT_CALL_LOCALLY_HELD;
		break;
	case BTEV_CALL_REMOTELY_HELD:
		call->state = BT_CALL_STATE_REMOTELY_HELD;
		_event = BT_CALL_REMOTELY_HELD;
		break;
	case BTEV_CALL_HELD:
		call->state = BT_CALL_STATE_HELD;
		_event = BT_CALL_HELD;
		break;
	default:
		break;
	}

	/* report event */
report:
	if (_event){
		bt_manager_audio_event_notify(audio_conn, _event, data, size);
	}
}




int bt_manager_hfp_get_status(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return BT_CALL_STATUS_NONE;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_BR) {
		return audio_conn->call_state;
	}
	
	return BT_CALL_STATUS_NONE;
}


static int volume_client_connected(void *data, int size)
{
	struct bt_volume_report *rep = (struct bt_volume_report *)data;
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	audio_conn->vol_cli_connected = 1;

	return 0;
}

void bt_manager_volume_event(int event, void *data, int size)
{
	int _event = 0;

	SYS_LOG_INF("%d", event);

	if (event == BTEV_VOLUME_CLIENT_CONNECTED) {
		volume_client_connected(data, size);
	}

	if (event == BTEV_VOLUME_VALUE){
		struct bt_volume_report* rep = (struct bt_volume_report*)data; 
		bt_manager_aal_set_volume(rep->handle,rep->from_phone, BT_AUDIO_STREAM_LE_MUSIC, rep->value);
	}else{
		if (_event){
			bt_manager_event_notify(event, data, size);
		}
	}
}


static int microphone_client_connected(void *data, int size)
{
	struct bt_mic_report *rep = (struct bt_mic_report *)data;
	struct bt_audio_conn *audio_conn;

	audio_conn = find_conn(rep->handle);
	if (!audio_conn) {
		SYS_LOG_ERR("no conn");
		return -ENODEV;
	}

	audio_conn->mic_cli_connected = 1;

	return 0;
}

void bt_manager_mic_event(int event, void *data, int size)
{
	int _event = 0;

	SYS_LOG_INF("%d", event);

	if (event == BTEV_MIC_CLIENT_CONNECTED) {
		microphone_client_connected(data, size);
	}

	if (_event){
		bt_manager_event_notify(event, data, size);
	}
}


int bt_manager_audio_leaudio_dev_cb_register(leaudio_device_callback_t cb)
{
	bt_leaudio_device_cb = cb;
	return 0;
}

int bt_manager_get_connected_audio_dev_num(void)
{
	struct bt_audio_conn *audio_conn;
	int num = 0;

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		if (audio_conn->type == BT_GAP_CONN_TYPE_BR){
			num++;
		}else if (audio_conn->type == BT_GAP_CONN_TYPE_LE && audio_conn->is_lea){
			num++;
		}	
	}

	return num;
}


int bt_manager_audio_le_audio_is_connected(void)
{
	struct bt_audio_conn *audio_conn;

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		if (audio_conn->type == BT_GAP_CONN_TYPE_LE && audio_conn->is_lea){
			return 1;
		}	
	}

	return 0;
}


int bt_manager_audio_le_audio_is_playing(void)
{
	struct bt_audio_conn *audio_conn;

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		if (audio_conn->type == BT_GAP_CONN_TYPE_LE && 
			audio_conn->cis_connected){
			return 1;
		}	
	}

	return 0;
}



int bt_manager_audio_in_btcall(void)
{
	/* If br calling, don't advertising LEA */
	if ((bt_audio.active_slave != NULL) && (bt_audio.active_slave->prio & BT_AUDIO_PRIO_CALL)) {
		return 1;
	}

	if (bt_audio.cur_active_stream == BT_AUDIO_STREAM_BR_CALL) {
		return 1;
	}

	return 0;
}

int bt_manager_audio_in_btmusic(void)
{
	if (bt_audio.cur_active_stream == BT_AUDIO_STREAM_BR_MUSIC) {
		return 1;
	}

	return 0;
}


static int media_filter_callback(int16_t handle, uint16_t cid)
{
	struct bt_audio_conn *audio_conn;

	if (bt_audio.cur_active_stream != BT_AUDIO_STREAM_LE_MUSIC && 
		bt_audio.cur_active_stream != BT_AUDIO_STREAM_LE_CALL ){
		return 0;
	}

	audio_conn = find_conn(handle);
	if (!audio_conn || !audio_conn->a2dp_media_rx_cid) {
		return 0;
	}
	//SYS_LOG_INF("%x, %x, %x", handle, audio_conn->a2dp_media_rx_cid , cid);
	if (audio_conn->a2dp_media_rx_cid == cid){
		bt_manager_audio_avrcp_pause_for_leaudio(handle);
		return 1;
	}

	return 0;
}



int bt_manager_audio_base_init(void)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();
	memset(&bt_audio, 0, sizeof(struct bt_audio_runtime));

	bt_manager_le_audio_base_init();


	extern int bt_drv_register_media_filter_func(int (*media_filter_func)(int16_t handle, uint16_t cid));

	bt_drv_register_media_filter_func(media_filter_callback);	

	if (leaudio_config->force_active_dev_type_init){
		if (leaudio_config->force_active_dev_type_init == 1){
			bt_audio.force_active_dev_type = BT_GAP_CONN_TYPE_BR;
		}else{
			bt_audio.force_active_dev_type = BT_GAP_CONN_TYPE_LE;
		}

		bt_audio.cur_active_stream = match_active_stream(NULL, bt_audio.force_active_dev_type);
	}
	
	return 0;
}

int bt_manager_switch_active_device(void)
{
	struct bt_audio_conn *audio_conn = NULL;
	struct bt_audio_conn *first_audio_conn = NULL;	
	struct bt_audio_conn *second_audio_conn = NULL;

	if (!bt_manager_is_ready()){
		return 0;
	}
	
	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		if (audio_conn->role != BT_ROLE_SLAVE || audio_conn->is_br_tws) {
			continue;
		}

		if ((audio_conn->type == BT_GAP_CONN_TYPE_BR) ||
			(audio_conn->type == BT_GAP_CONN_TYPE_LE && audio_conn->is_lea)){

			if (!first_audio_conn){
				first_audio_conn = audio_conn;
			}else if (!second_audio_conn){
				second_audio_conn = audio_conn;
			}

		}	
	}

#if 1
	if (first_audio_conn && second_audio_conn){
		
		if (bt_audio.active_slave == first_audio_conn){
			bt_audio.active_slave = second_audio_conn;
			btif_avrcp_send_command(first_audio_conn->handle, BTSRV_AVRCP_CMD_PAUSE);
			btif_avrcp_send_command(second_audio_conn->handle, BTSRV_AVRCP_CMD_PLAY);
		
		}else{
			bt_audio.active_slave = first_audio_conn;
			btif_avrcp_send_command(first_audio_conn->handle, BTSRV_AVRCP_CMD_PLAY);
			btif_avrcp_send_command(second_audio_conn->handle, BTSRV_AVRCP_CMD_PAUSE);

		}
		SYS_LOG_INF("active dev switch :%x", bt_audio.active_slave->handle);

		switch_slave_app(bt_audio.active_slave, bt_audio.force_active_dev_type);		
	}
#endif
	return 0;
}


int bt_manager_audio_support_leaudio(void)
{
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

	if (!bt_manager_is_ready()){
		return 0;
	}
	
	if (!leaudio_config->force_active_dev_type_init){
		return 1;
	}
	
	if (bt_audio.force_active_dev_type == BT_GAP_CONN_TYPE_LE){
		return 1;
	}
	return 0;
}


void bt_manager_audio_dump_info(void)
{
	struct bt_audio_conn *audio_conn;
	char addr[13];

	printk("Bt manager audio info\n");

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio.conn_list, audio_conn, node) {
		bin2hex((char*)&audio_conn->addr, 6, addr, 13);	
		printk("Audio MAC %s hdl 0x%x type %d role %d\n", addr, audio_conn->handle, audio_conn->type, audio_conn->role);
		printk("\t prio %d is_phone %d lea %d le_tws %d br_tws %d\n", audio_conn->prio, audio_conn->is_phone_dev,
				 audio_conn->is_lea, audio_conn->le_tws, audio_conn->is_br_tws);
	}

	printk("\n");
}
