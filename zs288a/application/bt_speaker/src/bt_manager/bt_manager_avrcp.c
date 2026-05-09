/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager avrcp profile.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"
#include "bt_manager_mem.h"


static uint32_t _bt_manager_avrcp_to_music_volume(uint32_t avrcp_vol);
static void _bt_manager_avrcp_pass_ctrl_callback(uint16_t hdl, uint8_t cmd, uint8_t state);
static void _bt_manager_avrcp_set_volume_callback(uint16_t hdl, uint8_t volume, bool sync_to_remote_pending);

static void _bt_manager_avrcp_on_paused(bt_manager_dev_info_t* dev_info)
{
	struct bt_media_report rp;	

	if (!dev_info->a2dp_stream_started){
    	rp.handle = dev_info->hdl; 
    	bt_manager_media_event(BTEV_MEDIA_PAUSE, (void*)&rp, sizeof(rp));
	}

    if (btif_tws_get_dev_role() != BTSRV_TWS_SLAVE) {
        bt_manager_a2dp_user_pause(dev_info->hdl);
    }
}

static int _bt_manager_avrcp_callback(uint16_t hdl, btsrv_avrcp_evt_t event, void *param)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	if (dev_info == NULL)
		return 0;

	if (BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND != event &&
		BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM != event){
		SYS_LOG_INF("hdl: 0x%x event: %s\n",dev_info->hdl, bt_manager_avrcp_evt2str(event));
	}

	switch (event) {
	/** notifying that avrcp connected */
	case BTSRV_AVRCP_EVT_CONNECT_CFM:
	case BTSRV_AVRCP_EVT_CONNECT_IND:
		{
			dev_info->avrcp_remote_vol = BT_MANAGER_INVALID_VOLUME;
			dev_info->avrcp_connected = 1;
			bt_manager_paired_info_update();
			bt_manager_media_event(BTEV_MEDIA_CONNECTED, (void*)&hdl, sizeof(uint16_t));
			bt_manager_avrcp_sync_origin_vol(hdl);
			bt_manager_aal_request_high_preformance();
			auto_reconnect_proc_link_event(BT_LINK_EV_AVRCP_CONNECTED, &dev_info->addr, 0);
		}
		break;
	/** notifying that avrcp disconnected*/
	case BTSRV_AVRCP_EVT_DISCONNECT_IND:
		{
			uint8_t abnormal_discon = 0;
			if(!dev_info->avrcp_connected){
				abnormal_discon = 1;
			}

			dev_info->avrcp_connected = 0;
			bt_manager_paired_info_update();
		    dev_info->avrcp_ext_status = BT_MANAGER_AVRCP_EXT_STATUS_NONE;
			bt_manager_media_event(BTEV_MEDIA_DISCONNECTED, (void*)&hdl, sizeof(uint16_t));
			auto_reconnect_proc_link_event(BT_LINK_EV_AVRCP_DISCONNECTED, &dev_info->addr, 0);

			if (abnormal_discon && dev_info->a2dp_connected){
				SYS_LOG_INF("hdl: 0x%x avrcp abnormal, retry connect.\n", hdl);
				btif_avrcp_connect(dev_info->hdl);
			}
		}
		break;
	case BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND:
		{
			btsrv_avrcp_evt_notify_change_ind_t* notify = (btsrv_avrcp_evt_notify_change_ind_t*)param;
			switch (notify->evt) {
				case BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED:
					{
						SYS_LOG_INF("hdl: 0x%x playback status: %s\n",dev_info->hdl, bt_manager_avrcp_stat2str(notify->playback_status.status));
				
						if (notify->playback_status.status == BTSRV_AVRCP_PLAY_STATUS_STOPPED || 
							notify->playback_status.status == BTSRV_AVRCP_PLAY_STATUS_PAUSED) {

							struct bt_media_report rp;
							rp.handle = dev_info->hdl; 
							bt_manager_media_event(BTEV_MEDIA_FAKE_PAUSE, (void*)&rp, sizeof(rp));
							
							bt_manager_a2dp_update_avrcp_playstate(hdl, 0);
							if (dev_info->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_SUSPEND) {
				                dev_info->avrcp_ext_status = BT_MANAGER_AVRCP_EXT_STATUS_NONE;
				            } else {
				                dev_info->avrcp_ext_status = BT_MANAGER_AVRCP_EXT_STATUS_PAUSED;
								dev_info->avrcp_ext_status &= ~BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY;
				            }
							
				            if (!dev_info->a2dp_status_playing) {
				                break;
				            }
				            dev_info->a2dp_status_playing = 0;
				            
				            _bt_manager_avrcp_on_paused(dev_info);
						} else if (notify->playback_status.status == BTSRV_AVRCP_PLAY_STATUS_PLAYING) {
								bt_manager_a2dp_update_avrcp_playstate(hdl, 1);
								dev_info->avrcp_ext_status = BT_MANAGER_AVRCP_EXT_STATUS_PLAYING;
								dev_info->avrcp_ext_status |= BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY;								
								if (dev_info->a2dp_status_playing)
								{
									struct bt_media_report rep;
									rep.handle = hdl;
									bt_manager_media_event(BTEV_MEDIA_PLAY, &rep, sizeof(struct bt_media_report));
									break;
								}
								
								if (dev_info->a2dp_stream_started)
								{
									dev_info->a2dp_status_playing = 1;
								}
								
								if (dev_info->a2dp_status_playing)
								{
									bt_manager_avrcp_sync_playing_vol(hdl);
								
									struct bt_media_report rep;
									rep.handle = hdl;
									bt_manager_media_event(BTEV_MEDIA_PLAY, &rep, sizeof(struct bt_media_report));
								}
								
								if (!dev_info->a2dp_stream_started && bt_manager_get_a2dp_active_dev())
								{
									bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
									if (!a2dp_dev){
										SYS_LOG_INF("a2dp_dev null");
										break;
									}

									if (a2dp_dev->hdl == hdl)
									{
										/* FIX BUG02905791*/
										SYS_LOG_INF("hdl: 0x%x stream is open.\n", hdl);
										bt_manager_a2dp_check_state();
									}
								}			
						}
					}
					break;
				case BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED:
					bt_manager_avrcp_get_id3_info();
					break;
				case BTSRV_AVRCP_EVENT_ID_PLAYBACK_POS_CHANGED:
				{
					SYS_LOG_INF("pos: %d ms\n", notify->pos.pos_ms);
				}
					break;
				case BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED:
					_bt_manager_avrcp_set_volume_callback(hdl, notify->volume.volume, false);
					break;
				default:
					break;
			}			
		}
		break;

	/** notifying that id3 info */
	case BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM:
		{
#ifdef CONFIG_BT_AVRCP_GET_ID3
			int len = 0;
			btsrv_avrcp_get_element_attrs_t* attrs = (btsrv_avrcp_get_element_attrs_t*)param;
			SYS_LOG_INF("Get Element Attrs %d", attrs->count);

			len = sizeof(struct bt_manager_media_id3_info);
			len += attrs->count* sizeof(struct bt_manager_attribute_info);

			struct bt_manager_media_id3_info * p_id3_info = bt_manager_mem_malloc(len);
			if (!p_id3_info){
				break;
			}
			memset(p_id3_info, 0, len);

			p_id3_info->handle = hdl;
			p_id3_info->num_of_item = attrs->count;
			
			for(int i =0 ; i< attrs->count; i++){
				btsrv_avrcp_attr_info_t *pinfo = (btsrv_avrcp_attr_info_t *)&(attrs->attrs[i]);
				struct bt_manager_attribute_info *p_dinfo = (struct bt_manager_attribute_info *)&(p_id3_info->item[i]);

				//SYS_LOG_INF("Attrs [(%d) id: %d,chr id: %x %.*s]", i, pinfo->id, pinfo->character_id, pinfo->len, pinfo->data); 

				p_dinfo->id = pinfo->id;
				p_dinfo->character_id = pinfo->character_id;
				if(pinfo->len && pinfo->data){
					p_dinfo->len = pinfo->len + 1;
					p_dinfo->data = bt_manager_mem_malloc(pinfo->len+1);
					if (!p_id3_info){
						goto Free_Mem;
					}

					memcpy(p_dinfo->data, pinfo->data, pinfo->len);
					p_dinfo->data[p_dinfo->len - 1] = 0;
					//SYS_LOG_INF("id3 %d %s\n", p_dinfo->id,p_dinfo->data);
				}	
			}
			bt_manager_media_event(BTEV_MEDIA_UPDATE_ID3_INFO, (void *)p_id3_info,sizeof(struct bt_manager_media_id3_info));

Free_Mem:
			if(p_id3_info){
				for(int i =0 ; i< p_id3_info->num_of_item; i++){
					if(p_id3_info->item[i].data){
						bt_mem_free(p_id3_info->item[i].data);
					}
				}
				bt_manager_mem_free(p_id3_info);
			}
#endif
		}
		break;
	case BTSRV_AVRCP_EVT_CMD_IND:
		{
			btsrv_avrcp_evt_cmd_ind_t* cmd_ind = (btsrv_avrcp_evt_cmd_ind_t*)param;
			_bt_manager_avrcp_pass_ctrl_callback(hdl, cmd_ind->cmd, cmd_ind->button_status);
		}
		break;
	case BTSRV_AVRCP_EVT_SET_ABS_VOLUME_IND:
		{
			btsrv_avrcp_evt_set_abs_volume_cfm_t* volume_cfm = (btsrv_avrcp_evt_set_abs_volume_cfm_t*)param;
			SYS_LOG_INF("abs volume: %d", volume_cfm->volume);
			_bt_manager_avrcp_set_volume_callback(hdl, volume_cfm->volume, false);
		}
		break;
	case BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM:
	{
		btsrv_avrcp_evt_get_play_status_cfm_t* status_ind = (btsrv_avrcp_evt_get_play_status_cfm_t*)param;

		if (BT_STATUS_SUCCESS != status_ind->status){
			break;
		}

		struct bt_manager_media_play_pos pos;
		pos.handle = hdl;
		pos.pos_ms = status_ind->song_pos;
		pos.duration_ms = status_ind->song_len;
		SYS_LOG_INF("[duration: %d] [pos: %d]\n", pos.duration_ms, pos.pos_ms);
		bt_manager_media_event(BTEV_MEDIA_UPDATE_PLAY_POS, (void *)&pos,sizeof(struct bt_manager_media_play_pos));
	}
		break;

	
	default:
		break;
	}
	return 0;
}

static uint32_t _bt_manager_music_to_avrcp_volume(uint32_t music_vol)
{
	uint32_t  avrcp_vol = 0;
	uint32_t  max_volume = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_MUSIC);

	if (music_vol == 0) {
		avrcp_vol = 0;
	} else if (music_vol >= max_volume) {
		avrcp_vol = 0x7F;
	} else {
		avrcp_vol = (music_vol * 0x80 / max_volume);
	}

	return avrcp_vol;
}

static uint32_t _bt_manager_avrcp_to_music_volume(uint32_t avrcp_vol)
{
	uint32_t  music_vol = 0;
	uint32_t  max_volume = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_MUSIC);

	if (avrcp_vol == 0) {
		music_vol = 0;
	} else if (avrcp_vol >= 0x7F) {
		music_vol = max_volume;
	} else {
		music_vol = (avrcp_vol + 1) * max_volume / 0x80;
		if (music_vol == 0) {
			music_vol = 1;
		}
	}

	return music_vol;
}

static void _bt_manager_avrcp_get_volume_callback(uint16_t hdl, uint8_t *volume, bool remote_reg)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
	uint32_t  music_vol;
	uint8_t  need_update = 0;
	bool init_reg_flag = false;

	if (dev_info == NULL)
	{
		SYS_LOG_ERR("error \n");
		return;
	}

	if (remote_reg) 
	{
	    if (!dev_info->avrcp_remote_support_vol_sync) {
	        init_reg_flag = true;
	    }
		dev_info->avrcp_remote_support_vol_sync = 1;
		if(dev_info->new_dev)
		{
			SYS_LOG_INF("support_vol_sync, new_dev\n");
			dev_info->bt_music_vol = sync_ctrl_config->bt_music_default_volume;
			dev_info->new_dev = 0;
			need_update =1;
		}
	}

	if (dev_info && dev_info->bt_music_vol <= bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_MUSIC))
	{
		music_vol = dev_info->bt_music_vol;
	}
	else
	{
		music_vol = bt_manager_aal_get_volume(BT_AUDIO_STREAM_BR_MUSIC);
	}

	if (need_update)
	{
		bt_manager_dev_info_t * a2dp_active_dev = bt_manager_get_a2dp_active_dev();
		bool notify_app = true;
		/* no current A2DP active device
		 */
		if (a2dp_active_dev && dev_info->hdl != a2dp_active_dev->hdl)
		{
			SYS_LOG_INF("no active ad2p dev\n");
			notify_app = false;
		}
		bt_manager_save_dev_volume();	
		bt_manager_sync_volume_from_phone(&dev_info->addr, true, dev_info->bt_music_vol, false, notify_app);	
	}
	
	*volume = (uint8_t)_bt_manager_music_to_avrcp_volume(music_vol);
	

    /* init register avrcp volume 0x7f that not pop volume bar on phone device? */
	if (init_reg_flag) {
	    *volume = 0x7f;
	}
	SYS_LOG_INF("0x%x, %d, [%d, %d]\n", dev_info->hdl, remote_reg, music_vol, *volume);

}

static void _bt_manager_avrcp_set_volume_callback(uint16_t hdl, uint8_t volume, bool sync_to_remote_pending)
{
	uint32_t music_vol = (uint8_t)_bt_manager_avrcp_to_music_volume(volume);

	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	if(dev_info && dev_info->new_dev)
	{
		SYS_LOG_INF("new dev, remote support sync volume ");		
		dev_info->new_dev = 0;
	}

	SYS_LOG_INF("volume %d\n", volume);
	bt_manager_avrcp_sync_vol_to_local(hdl, music_vol, sync_to_remote_pending);
}


void bt_manager_avrcp_sync_vol_to_local(uint16_t hdl, uint8_t music_vol, bool sync_to_remote_pending)
{
    bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    uint8_t  avrcp_vol;
    bt_manager_dev_info_t * a2dp_active_dev = bt_manager_get_a2dp_active_dev();
    bool notify_app = true;

    if (dev_info == NULL || 
		dev_info->is_tws || 
		btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
    {
        return;
    }

    avrcp_vol = (uint8_t)_bt_manager_music_to_avrcp_volume(music_vol);
    dev_info->avrcp_remote_vol = avrcp_vol;

    if (sync_to_remote_pending) {
        SYS_LOG_INF("sync_to_remote_pending\n");
        return;
    }
    
    if (cfg->a2dp_volume_sync_when_playing)
    {	
        if (!dev_info->a2dp_stream_started)
        {
			SYS_LOG_INF("dev no playing\n");        
            return;
        }
    }

    dev_info->bt_music_vol = music_vol;
    bt_manager_save_dev_volume();	

    /* no current A2DP active device
     */
    if (a2dp_active_dev && dev_info->hdl != a2dp_active_dev->hdl)
    {
		SYS_LOG_INF("no active ad2p dev\n");
        notify_app = false;
    }
	SYS_LOG_INF("hdl 0x%x bt_music_vol: %d,avrcp_remote_vol: %d\n", dev_info->hdl, dev_info->bt_music_vol,dev_info->avrcp_remote_vol);
    bt_manager_sync_volume_from_phone(&dev_info->addr, true, music_vol, false, notify_app);
}



void bt_manager_avrcp_sync_origin_vol(uint16_t hdl)
{
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);

    if (dev_info == NULL ||
        dev_info->is_tws ||
        btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
    {
        return;
    }

    if (cfg->a2dp_origin_volume_sync_to_remote  == 0 ||
        cfg->a2dp_volume_sync_when_playing == 1)
    {
        return;
    }

    SYS_LOG_INF("volume %d\n", dev_info->bt_music_vol);

    bt_manager_avrcp_sync_vol_to_remote_by_addr(hdl, dev_info->bt_music_vol,
        cfg->a2dp_origin_volume_sync_delay_ms
    );
}


void bt_manager_avrcp_sync_playing_vol(uint16_t hdl)
{
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);

    if (dev_info == NULL ||
		dev_info->is_tws ||
        btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
    {
        return;
    }
	SYS_LOG_INF("volume %d\n", dev_info->bt_music_vol);

    if (cfg->a2dp_volume_sync_when_playing == 0)
    {
        return;
    }

    bt_manager_avrcp_sync_vol_to_remote_by_addr(hdl, dev_info->bt_music_vol, 
        cfg->a2dp_playing_volume_sync_delay_ms
    );
}

static void _bt_manager_avrcp_pass_ctrl_callback(uint16_t hdl, uint8_t cmd, uint8_t state)
{
	bt_manager_dev_info_t* dev_info = NULL;

	SYS_LOG_INF("cmd %d\n", cmd);
	if(state){//pushed
		uint32_t  music_vol = bt_manager_aal_get_volume(BT_AUDIO_STREAM_BR_MUSIC);
		uint32_t  max_volume = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_MUSIC);
		if(cmd == BTSRV_AVRCP_CMD_VOLUMEUP){
			if (music_vol == max_volume) {
				return;
			}
			bt_manager_avrcp_sync_vol_to_local(hdl, music_vol + 1, false);
		}else if(cmd == BTSRV_AVRCP_CMD_VOLUMEDOWN){
			if (music_vol == 0) {
				return;
			}
			bt_manager_avrcp_sync_vol_to_local(hdl, music_vol - 1, false);
		}
        else if((cmd == BTSRV_AVRCP_CMD_PLAY) || (cmd == BTSRV_AVRCP_CMD_PAUSE)){
            dev_info = bt_manager_get_dev_info(hdl);
            if(dev_info){
                SYS_LOG_INF("ext:0x%x cmd %d\n", dev_info->avrcp_ext_status,cmd);
                if(cmd == BTSRV_AVRCP_CMD_PLAY){
                    dev_info->avrcp_ext_status |= BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY;
                }
                else{
                    dev_info->avrcp_ext_status &= ~BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY;
                }
            }
        }
	}
}

int bt_manager_avrcp_profile_start(void)
{
	btsrv_avrcp_init_t param = {0};
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED);
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED);
#ifdef CONFIG_BT_AVRCP_GET_ID3
//	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_PLAYBACK_POS_CHANGED);
#endif
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED);
	param.volume.volume = 0x7F;
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	param.sync_volume = cfg_feature->sp_avrcp_vol_syn;
	return btif_avrcp_start(&param, _bt_manager_avrcp_callback);
}

int bt_manager_avrcp_profile_stop(void)
{
	return btif_avrcp_stop();
}

int bt_manager_avrcp_play(void)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (a2dp_dev){
		return btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_PLAY);
	}else{
		return 0;
	}
}

int bt_manager_avrcp_stop(void)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev){
		return btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_STOP);
	}else{
		return 0;
	}
}

int bt_manager_avrcp_pause(void)
{
	if (!bt_manager_is_ready()){
        return 0;
	}

	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

    if(!a2dp_dev){
        return -EINVAL;
    }

	if (a2dp_dev->a2dp_status_playing &&
	    a2dp_dev->a2dp_stream_started &&
	    a2dp_dev->avrcp_connected &&
	    a2dp_dev->avrcp_ext_status != BT_MANAGER_AVRCP_EXT_STATUS_NONE)	
	{
	    SYS_LOG_INF("force_paused\n");
	    a2dp_dev->a2dp_status_playing = 0;

		if (btif_tws_get_dev_role() != BTSRV_TWS_SLAVE) {
			bt_manager_a2dp_user_pause(a2dp_dev->hdl);
		}
	}

	return btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_PAUSE);
}


int bt_manager_avrcp_playpause(void)
{
	if (!bt_manager_is_ready()){
        return 0;
	}

	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev == NULL)
		return -EINVAL;

	SYS_LOG_INF("hdl: 0x%x play_status: 0x%x\n",a2dp_dev->hdl, a2dp_dev->avrcp_ext_status);

	if ((a2dp_dev->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_PASSTHROUGH_PLAY) ||
		(a2dp_dev->avrcp_ext_status & BT_MANAGER_AVRCP_EXT_STATUS_PLAYING)) {
		if(a2dp_dev->a2dp_stream_started){
			return bt_manager_avrcp_pause();
		} else {
			//bt_manager_a2dp_stream_restore();
			return bt_manager_avrcp_play();
		}
	}else{
		//bt_manager_a2dp_stream_restore();
		return bt_manager_avrcp_play();
	}
}


int bt_manager_avrcp_play_next(void)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev){
		return btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_FORWARD);
	}else{
		return 0;
	}
}

int bt_manager_avrcp_play_previous(void)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev){
		return btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_BACKWARD);
	}else{
		return 0;
	}	
}

int bt_manager_avrcp_fast_forward(bool start)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();
	if (a2dp_dev){
		if (start) {
			btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_FAST_FORWARD_START);
		} else {
			btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_FAST_FORWARD_STOP);
		}
	}
	return 0;
}

int bt_manager_avrcp_fast_backward(bool start)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev){	
		if (start) {
			btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_FAST_BACKWARD_START);
		} else {
			btif_avrcp_send_command(a2dp_dev->hdl, BTSRV_AVRCP_CMD_FAST_BACKWARD_STOP);
		}
	}
	return 0;
}

int bt_manager_avrcp_sync_vol_to_remote_by_addr(uint16_t hdl, uint32_t music_vol, uint16_t delay_ms)
{
	uint32_t  avrcp_vol = _bt_manager_music_to_avrcp_volume(music_vol);
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info;

	if (hdl)
		dev_info = bt_manager_get_dev_info(hdl);
    else
		dev_info = bt_manager_get_a2dp_active_dev();

    if (dev_info == NULL || 
		dev_info->is_tws || 
		btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
    {
        return 0;
    }

	if (cfg->a2dp_volume_sync_when_playing)
	{
		if (!dev_info->a2dp_stream_started)
		{
			SYS_LOG_INF("dev no playing\n");
			return 0;
		}
	}
		
	if (!dev_info->avrcp_connected)
	{
		SYS_LOG_INF("dev no avrcp_connected\n");
		return 0;
	}

    if (music_vol <= bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_MUSIC))
    {
        dev_info->bt_music_vol = music_vol;
    }
    else
    {
        dev_info->bt_music_vol = bt_manager_aal_get_volume(BT_AUDIO_STREAM_BR_MUSIC);
    }

	avrcp_vol = _bt_manager_music_to_avrcp_volume(music_vol);

    SYS_LOG_INF("0x%x, %d, %d->%d\n", dev_info->hdl, music_vol, dev_info->avrcp_remote_vol, avrcp_vol);
    if (dev_info->avrcp_remote_vol == avrcp_vol)
    {
        return 0;
    }

	dev_info->avrcp_remote_vol = avrcp_vol;
	bt_manager_save_dev_volume();

	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	if(!cfg_feature->sp_avrcp_vol_syn){
		return 0;
	}
	uint8_t volume = 0;
	_bt_manager_avrcp_get_volume_callback(dev_info->hdl, &volume, false);
	return btif_avrcp_sync_volume(dev_info->hdl, volume);
}

int bt_manager_avrcp_sync_vol_to_remote(uint32_t music_vol)
{
	bt_manager_update_system_volume(BT_AUDIO_STREAM_BR_MUSIC, music_vol);	
	return bt_manager_avrcp_sync_vol_to_remote_by_addr(0, music_vol, 0);
}


int bt_manager_avrcp_get_id3_info(void)
{
#ifdef CONFIG_BT_AVRCP_GET_ID3
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (!a2dp_dev){
		return -EIO;
	}

	uint32_t media_attr_id_mask = 0;
	media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_TITLE);
	media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_ARTIST);
	media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_ALBUM);
	//media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_TRACK_NUM);
	//media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_TOTAL_NUM_TRACKS);
	//media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_GENRE);
	media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_PLAYING_TIME);

	return btif_avrcp_get_element_attributes(a2dp_dev->hdl,  media_attr_id_mask);
#else
	return -EIO;
#endif
}



int bt_manager_avrcp_get_play_position(void)
{	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (!a2dp_dev){
		return -EIO;
	}

	return btif_avrcp_get_play_status(a2dp_dev->hdl);
}


int bt_manager_avrcp_set_absolute_volume(uint8_t *data, uint8_t len)
{
	bt_manager_dev_info_t* a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (a2dp_dev){
		return btif_avrcp_set_absolute_volume(a2dp_dev->hdl, data[0]);
	}else{
		return 0;
	}	
}
