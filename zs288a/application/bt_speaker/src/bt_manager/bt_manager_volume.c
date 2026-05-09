/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager event notify.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"
#include "bt_manager_internal.h"


typedef struct
{
	bd_address_t addr;
	uint8_t vol;
	uint8_t used;
}volume_table_t;
#define VOLUME_TABLE_SIZE 2
static volume_table_t	phone_music_volume[VOLUME_TABLE_SIZE]={0};
static volume_table_t	phone_call_volume[VOLUME_TABLE_SIZE] = {0};
static volume_table_t	phone_lea_volume[VOLUME_TABLE_SIZE] = {0};
static OS_MUTEX_DEFINE(bt_manager_volume_mutex);


uint8_t put_phone_volume(bd_address_t *addr, int stream_type, uint8_t volume)
{
	int  i;
	volume_table_t* volume_table = (volume_table_t*)phone_music_volume;

	if (stream_type == BT_AUDIO_STREAM_BR_CALL){
		volume_table = (volume_table_t*)phone_call_volume;
	}else if (stream_type == BT_AUDIO_STREAM_LE_MUSIC){
		volume_table = (volume_table_t*)phone_lea_volume;
	}

	os_mutex_lock(&bt_manager_volume_mutex, OS_FOREVER);
	for (i = 0; i < VOLUME_TABLE_SIZE; i++)
	{
		if (volume_table[i].used == 0)
		{
			volume_table[i].vol = volume;
			volume_table[i].used = 1;
			memcpy(&volume_table[i].addr, addr, sizeof(bd_address_t));
		    break;
		}
	}

	if (i >= VOLUME_TABLE_SIZE)
	{
		for (i = 0; i < VOLUME_TABLE_SIZE - 1; i++)
		{
		    volume_table[i].vol = volume_table[i+1].vol;
			memcpy(&volume_table[i].addr, &volume_table[i+1].addr, sizeof(bd_address_t));
		}
		volume_table[i].vol = volume;
		memcpy(&volume_table[i].addr, addr, sizeof(bd_address_t));
	}

	os_mutex_unlock(&bt_manager_volume_mutex);
	return 0;
}


int16_t get_phone_volume(int stream_type, bd_address_t *addr)
{
	int  i;
	int16_t volume = 0;
	volume_table_t* volume_table = (volume_table_t*)phone_music_volume;

	if (stream_type == BT_AUDIO_STREAM_BR_CALL){
		volume_table = (volume_table_t*)phone_call_volume;
	}else if (stream_type == BT_AUDIO_STREAM_LE_MUSIC){
		volume_table = (volume_table_t*)phone_lea_volume;
	}

	os_mutex_lock(&bt_manager_volume_mutex, OS_FOREVER);

	if (!volume_table[0].used){
		os_mutex_unlock(&bt_manager_volume_mutex);
		return -1;
	}
	volume = volume_table[0].vol;
	memcpy(addr, &volume_table[0].addr, sizeof(bd_address_t));
	volume_table[0].used = 0;
	memset(&volume_table[0].addr, 0, sizeof(bd_address_t));

	for (i = 1; i < VOLUME_TABLE_SIZE; i++)
	{
		if (volume_table[i].used)
		{
			volume_table[i-1].vol = volume_table[i].vol;
			memcpy(&volume_table[i-1].addr, &volume_table[i].addr, sizeof(bd_address_t));
			volume_table[i-1].used = 1;
			volume_table[i].used = 0;
		}
	}
	SYS_LOG_INF("volume:%d",volume);
	os_mutex_unlock(&bt_manager_volume_mutex);
	return volume;
}



void phone_volume_notify_timer(void* param, bt_manager_timer_id_t timer_id)
{
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	int current_stream = bt_manager_get_current_audio_stream();
	int16_t volume;
	bd_address_t addr;
	bt_manager_dev_info_t* devinfo;
	bt_manager_dev_info_t* active_dev;

	if (current_stream == BT_AUDIO_STREAM_BR_MUSIC){
		volume = get_phone_volume(BT_AUDIO_STREAM_BR_MUSIC, &addr);
		if (volume < 0){
			return;
		}

		devinfo = bt_manager_find_dev_info(&addr);
		active_dev = bt_manager_get_a2dp_active_dev();
		if (devinfo && active_dev == devinfo){
			bt_manager_aal_set_volume(devinfo->hdl, 1, BT_AUDIO_STREAM_BR_MUSIC, volume);
		}
	}


	if (current_stream == BT_AUDIO_STREAM_BR_CALL){
		volume = get_phone_volume(BT_AUDIO_STREAM_BR_CALL, &addr);
		if (volume < 0){
			return;
		}

		devinfo = bt_manager_find_dev_info(&addr);
		active_dev = bt_manager_get_hfp_active_dev();
		if (devinfo && active_dev == devinfo){
			bt_manager_aal_set_volume(devinfo->hdl, 1, BT_AUDIO_STREAM_BR_MUSIC, volume);
		}
	}
	bt_manager_timer_restart(bt_manager->phone_volume_timer,200,0);
}



void bt_manager_sync_volume_from_phone(bd_address_t *addr, bool is_avrcp, uint8_t volume, bool sync_wait, bool notify_app)
{
	int new_volume, old_volume;
	int stream_type = BT_AUDIO_STREAM_BR_CALL;
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE){
		return;
	}

	if (is_avrcp){
		stream_type = BT_AUDIO_STREAM_BR_MUSIC;
	}
	new_volume = volume;
	old_volume = bt_manager_aal_get_volume(stream_type);
    SYS_LOG_INF("volume:%d, %d",volume, old_volume);

	int current_stream = bt_manager_get_current_audio_stream();
	bool fg_app_btcall = false;
	bool can_update = true;
	if (current_stream  == BT_AUDIO_STREAM_BR_CALL)
	{
		fg_app_btcall = true;
	}

	if (fg_app_btcall && is_avrcp)
	{
		SYS_LOG_INF("volume ignore from avrcp");		
		can_update = false;	
	}
	else if (!fg_app_btcall && !is_avrcp)
	{
		SYS_LOG_INF("volume ignore from hfp");	
		can_update = false;		
	}

	if (current_stream == BT_AUDIO_STREAM_LE_MUSIC || 
		current_stream == BT_AUDIO_STREAM_LE_CALL  ||
		current_stream == BT_AUDIO_STREAM_LE_TWS )
	{
		SYS_LOG_INF("volume ignore when le_audio");	
		can_update = false;	
		notify_app = false;
	}


	if (can_update && notify_app)
	{
		put_phone_volume(addr, stream_type, volume);
		bt_manager_timer_restart(bt_manager->phone_volume_timer,200,0);
#if 0
		bt_manager_dev_info_t* devinfo =bt_manager_find_dev_info(addr);
		if(devinfo){
			bt_manager_aal_set_volume(devinfo->hdl, 1, stream_type, volume);
		}else{
			bt_manager_aal_set_volume(0, 1, stream_type, volume);
		}
#endif
	}

	return;
}


void bt_manager_update_phone_volume(uint16_t hdl,int a2dp)
{
	int current_stream = bt_manager_get_current_audio_stream();
	if (current_stream == BT_AUDIO_STREAM_NONE)
		return;

	bt_manager_dev_info_t* phone_dev = bt_manager_get_dev_info(hdl);
	if (!phone_dev || phone_dev->is_tws)
	{
		return;
	}

	SYS_LOG_INF("0x%x, %d, %d", phone_dev->hdl, phone_dev->bt_music_vol,phone_dev->bt_call_vol);

	if (a2dp && (current_stream == BT_AUDIO_STREAM_BR_CALL))	
	{
		SYS_LOG_INF("ignore");	
		return;
	}

	if (current_stream == BT_AUDIO_STREAM_LE_MUSIC || 
		current_stream == BT_AUDIO_STREAM_LE_CALL  ||
		current_stream == BT_AUDIO_STREAM_LE_TWS )
	{
		SYS_LOG_INF("volume ignore when le_audio");	
		return;	
	}

	if (current_stream == BT_AUDIO_STREAM_BR_CALL)
	{
		bt_manager_aal_set_volume(hdl, 1, BT_AUDIO_STREAM_BR_CALL, phone_dev->bt_call_vol);		
	}
	else
	{
		bt_manager_aal_set_volume(hdl, 1, BT_AUDIO_STREAM_BR_MUSIC, phone_dev->bt_music_vol);
	}
}


