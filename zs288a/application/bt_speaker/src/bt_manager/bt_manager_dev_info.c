#include "bt_manager_internal.h"

#define CFG_BTMGR_SAVED_VOLUME	"BTMGR_SAVED_VOLUME"
#define BT_MAX_SAVE_DEV_NUM 3

typedef struct
{
    bd_address_t  addr;
    u8_t  bt_music_vol;
    u8_t  bt_call_vol;
} bt_mgr_saved_dev_volume_t;

static bt_mgr_saved_dev_volume_t  saved_dev_volume[BT_MAX_SAVE_DEV_NUM];


void bt_manager_init_dev_volume(void)
{
	memset(saved_dev_volume, 0, sizeof(bt_mgr_saved_dev_volume_t)*BT_MAX_SAVE_DEV_NUM);
    bt_manager_property_get(CFG_BTMGR_SAVED_VOLUME, (char *)saved_dev_volume, sizeof(bt_mgr_saved_dev_volume_t) * BT_MAX_SAVE_DEV_NUM);
}


void bt_manager_save_dev_volume(void)
{
    bt_manager_context_t*  bt_manager = bt_manager_get_context();
    bt_mgr_saved_dev_volume_t*  p = saved_dev_volume;
	bt_manager_dev_info_t* dev_info;
    bool  changed = false;
    int     i, j;

    for (j = 0; j < MAX_MGR_DEV; j++) 
    {
        dev_info = &bt_manager->dev[j];
        if ((dev_info->used == 0) || (dev_info->is_tws != 0) || (dev_info->hdl == 0) || 
			(dev_info->dev_type == BT_GAP_CONN_TYPE_LE && dev_info->is_lea == 0)) {
            continue;
        }

        for (i = 0; i < BT_MAX_SAVE_DEV_NUM; i++)
        {
            if (memcmp(&p[i].addr, &dev_info->addr, sizeof(bd_address_t)) == 0)
            {
                if (p[i].bt_music_vol != dev_info->bt_music_vol ||
                    p[i].bt_call_vol  != dev_info->bt_call_vol)
                {
                    p[i].bt_music_vol = dev_info->bt_music_vol;
                    p[i].bt_call_vol  = dev_info->bt_call_vol;
                    
                    changed = true;
                }
                break;
            }
        }

        if (i >= BT_MAX_SAVE_DEV_NUM)
        {
            for (i = 0; i < BT_MAX_SAVE_DEV_NUM - 1; i++)
            {
                p[i] = p[i+1];
            }
            
            memcpy(&p[i].addr, &dev_info->addr, sizeof(bd_address_t));
            
            p[i].bt_music_vol = dev_info->bt_music_vol;
            p[i].bt_call_vol  = dev_info->bt_call_vol;
            
            changed = true;
        }
	}

    if (changed)
    {
		bt_manager_property_set(CFG_BTMGR_SAVED_VOLUME, (char *)saved_dev_volume, sizeof(bt_mgr_saved_dev_volume_t) * BT_MAX_SAVE_DEV_NUM);
    }
}


bool bt_manager_read_dev_volume(bd_address_t *addr, u8_t* bt_music_vol, u8_t* bt_call_vol)
{
    bt_mgr_saved_dev_volume_t*  p = saved_dev_volume;
	bt_manager_sync_ctrl_config_t *sync_ctrl_config = bt_manager_get_sync_ctrl_config();
    int  i;
    
    for (i = 0; i < BT_MAX_SAVE_DEV_NUM; i++)
    {
        if (memcmp(&p[i].addr, addr, sizeof(bd_address_t)) == 0)
        {
            if (bt_music_vol){
				*bt_music_vol = p[i].bt_music_vol;
            }
			if (bt_call_vol){
            	*bt_call_vol  = p[i].bt_call_vol;
			}
            return true;
        }
    }

	if (bt_music_vol){
		*bt_music_vol = sync_ctrl_config->bt_music_default_volume_ex;
	}
	if (bt_call_vol){
		*bt_call_vol  = sync_ctrl_config->bt_call_default_volume;
	}
    return false;
}


bt_manager_dev_info_t* bt_manager_add_dev_info(bd_address_t *addr, uint16_t hdl)
{
	int i;
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used && !memcmp(&bt_manager->dev[i].addr, addr, sizeof(bd_address_t))) {
			SYS_LOG_WRN("Already exist!\n");
			goto Exit_Alreay_exit;
		}
	}

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used == 0) {
			bt_manager->dev[i].used = 1;
			bt_manager->dev[i].hdl = hdl;
			memcpy(&bt_manager->dev[i].addr, addr, sizeof(bd_address_t));
			goto Exit;
		}
	}

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if ((bt_manager->dev[i].timeout_disconnected || bt_manager->dev[i].halt_phone)&&
			bt_manager->dev[i].hdl == 0) {
			bt_manager->dev[i].used = 1;
			bt_manager->dev[i].hdl = hdl;
			memcpy(&bt_manager->dev[i].addr, addr, sizeof(bd_address_t));
			SYS_LOG_WRN("use timeout_disconnected or halt phone dev info!\n");		
			goto Exit;
		}
	}

	SYS_LOG_WRN("Without new dev info!\n");
	return NULL;

Exit_Alreay_exit:
	bt_manager->dev[i].hdl = hdl;

Exit:

#ifdef CONFIG_BT_HID
	if (!bt_manager->dev[i].hid_delay_timer){
		bt_manager->dev[i].hid_delay_timer = bt_manager_timer_create(bt_manager_hid_delay_work, &bt_manager->dev[i]);
	}
#endif
	if (!bt_manager->dev[i].a2dp_stop_delay_timer){
		bt_manager->dev[i].a2dp_stop_delay_timer = bt_manager_timer_create(bt_manager_a2dp_stop_delay_proc, &bt_manager->dev[i]);
	}
#ifdef CONFIG_BT_HFP_HF
	if (!bt_manager->dev[i].hfp_vol_to_remote_timer){
		bt_manager->dev[i].hfp_vol_to_remote_timer = bt_manager_timer_create(bt_manager_hfp_sync_origin_vol_proc, &bt_manager->dev[i]);
	}
#endif
	if (!bt_manager->dev[i].resume_play_delay_timer){
		bt_manager->dev[i].resume_play_delay_timer = bt_manager_timer_create(bt_manager_resume_play_proc, &bt_manager->dev[i]);
	}
#ifdef CONFIG_BT_HFP_HF
	if (!bt_manager->dev[i].sco_disconnect_delay_timer){
		bt_manager->dev[i].sco_disconnect_delay_timer = bt_manager_timer_create(bt_manager_hfp_sco_disconnect_proc, &bt_manager->dev[i]);
	}
#endif
	if (!bt_manager->dev[i].profile_disconnected_delay_timer){
		bt_manager->dev[i].profile_disconnected_delay_timer = bt_manager_timer_create(bt_manager_profile_disconnected_delay_proc, &bt_manager->dev[i]);
	}

	bt_manager->dev[i].new_dev = !bt_manager_read_dev_volume(addr, 
		&bt_manager->dev[i].bt_music_vol, &bt_manager->dev[i].bt_call_vol);

	SYS_LOG_INF("hdl:0x%x, new_dev:%d, bt_music_vol:%d, bt_call_vol:%d\n",
		hdl, bt_manager->dev[i].new_dev,
		bt_manager->dev[i].bt_music_vol, bt_manager->dev[i].bt_call_vol);

	return &bt_manager->dev[i];
}

void bt_manager_free_dev_info(bt_manager_dev_info_t*info)
{
	if (!info){
		SYS_LOG_INF("info null");
		return;
	}


#ifdef CONFIG_BT_HID
	bt_manager_timer_delete(info->hid_delay_timer);
#endif
	bt_manager_timer_delete(info->a2dp_stop_delay_timer);
	bt_manager_timer_delete(info->hfp_vol_to_remote_timer);
	bt_manager_timer_delete(info->resume_play_delay_timer);
	bt_manager_timer_delete(info->sco_disconnect_delay_timer);
	bt_manager_timer_delete(info->profile_disconnected_delay_timer);

	if (!info->timeout_disconnected && !info->halt_phone)
	{
		memset(info, 0, sizeof(bt_manager_dev_info_t));
		return;	
	}

	bd_address_t bd_addr;
	u8_t  need_resume_play			  = info->need_resume_play;
	u8_t  timeout_disconnected		  = info->timeout_disconnected;
	u8_t  halt_phone		          = info->halt_phone;
	memcpy(&bd_addr, &info->addr, sizeof(bd_address_t));
	memset(info, 0, sizeof(bt_manager_dev_info_t));

	memcpy(&info->addr, &bd_addr, sizeof(bd_address_t));
	info->need_resume_play			  = need_resume_play;
	info->timeout_disconnected		  = timeout_disconnected;
	info->halt_phone		          = halt_phone;
	info->used = 1;
	SYS_LOG_INF("need_resume_play:%d,timeout_disconnected:%d,halt_phone %d\n"
		,need_resume_play,timeout_disconnected,halt_phone);
}

bt_manager_dev_info_t* bt_manager_find_dev_info(bd_address_t *addr)
{
	int i;
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	if (!addr){
		return NULL;
	}

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used && 
			bt_manager->dev[i].acl_connected &&
			!memcmp(&bt_manager->dev[i].addr, addr, sizeof(bd_address_t))) {
			return &bt_manager->dev[i];
		}
	}

	return NULL;
}

bt_manager_dev_info_t* bt_manager_get_dev_info(uint16_t hdl)
{
	int i;
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	if (hdl == 0){
		return NULL;
	}

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used && bt_manager->dev[i].hdl == hdl) {
			return &bt_manager->dev[i];
		}
	}

	return NULL;
}


bool btmgr_is_snoop_link_created(void)
{
	uint8_t i;
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used && (bt_manager->dev[i].snoop_role != BTSRV_SNOOP_NONE)) {
			return true;
		}
	}

	return false;
}


uint8_t bt_manager_a2dp_get_active(bt_manager_dev_info_t *dev)
{
	if (!dev){
		SYS_LOG_INF("info null");
		return 0;
	}

	return dev->a2dp_active;
}


bt_manager_dev_info_t* bt_manager_get_a2dp_active_dev(void)
{
	bt_manager_dev_info_t *dev;
	bt_manager_dev_info_t *a2dp_active_dev = NULL, *high_prio_dev = NULL, *a2dp_connected_dev = NULL;
	uint8_t prio = 0;

	struct bt_manager_context_t* manager_ctx = bt_manager_get_context();
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		dev = &manager_ctx->dev[i];
		if (dev->is_tws || !dev->a2dp_connected) {
			continue;
		}

		if (!a2dp_active_dev && dev->a2dp_active) {
			a2dp_active_dev = dev;
		}

		if (dev->a2dp_priority > prio) {
			high_prio_dev = dev;
			prio = dev->a2dp_priority;
		}

		if (!a2dp_connected_dev) {
			a2dp_connected_dev = dev;
		}
	}

	if (a2dp_active_dev) {
		return a2dp_active_dev;
	} else if (high_prio_dev) {
		return high_prio_dev;
	} else if (a2dp_connected_dev) {
		return a2dp_connected_dev;
	} else {
		return NULL;
	}
}



bt_manager_dev_info_t *bt_manager_get_a2dp_second_dev(void)
{
	bt_manager_dev_info_t* act_dev = bt_manager_get_a2dp_active_dev();
	bt_manager_dev_info_t *dev = NULL;
	bool paired = false;

	struct bt_manager_context_t* manager_ctx = bt_manager_get_context();
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		dev = &manager_ctx->dev[i];
		if (dev->dev_type == BT_GAP_CONN_TYPE_BR && dev->acl_connected) {
			paired = true;
		}else{
			paired = false;
		}

		if (paired && dev != act_dev && !dev->is_tws)
			return dev;
	}

	return NULL;
}




bt_manager_dev_info_t *bt_manager_get_hfp_active_dev(void)
{
	bt_manager_dev_info_t *dev;
	bt_manager_dev_info_t *connected_actived_dev = NULL, *connected_pending_dev = NULL;
	bt_manager_dev_info_t *actived_dev = NULL, *pending_dev = NULL;
	bt_manager_dev_info_t *hfp_connected_dev = NULL, *phone_dev = NULL;
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {

		dev = &bt_manager->dev[i];

		if (dev->is_tws || !dev->acl_connected) {
			continue;
		}

		if (dev->hfp_active_state == BT_HFP_DEV_ACTIVED) {
			if (dev->hfp_connected) {
				if (!connected_actived_dev) {
					connected_actived_dev = dev;
				}
			} else {
				if (!actived_dev) {
					actived_dev = dev;
				}
			}
		} else if (dev->hfp_active_state == BT_HFP_DEV_ACTIVE_PENDING) {
			if (dev->hfp_connected) {
				if (!connected_pending_dev) {
					connected_pending_dev = dev;
				}
			} else {
				if (!pending_dev) {
					pending_dev = dev;
				}
			}
		}

		if (!hfp_connected_dev && dev->hfp_connected) {
			hfp_connected_dev = dev;
		}

		if (!phone_dev) {
			phone_dev = dev;
		}
	}

	if (connected_actived_dev) {
		return connected_actived_dev;
	} else if (connected_pending_dev) {
		return connected_pending_dev;
	} else if (actived_dev) {
		return actived_dev;
	} else if (pending_dev) {
		return pending_dev;
	} else if (hfp_connected_dev) {
		return hfp_connected_dev;
	} else if (phone_dev) {
		return phone_dev;
	} else {
		return NULL;
	}
}

bt_manager_dev_info_t *bt_manager_get_hfp_second_dev(void)
{
	bt_manager_dev_info_t* act_dev = bt_manager_get_hfp_active_dev();
	bt_manager_dev_info_t *dev = NULL;
	bool paired = false;

	struct bt_manager_context_t* manager_ctx = bt_manager_get_context();
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		dev = &manager_ctx->dev[i];
		if (dev->dev_type == BT_GAP_CONN_TYPE_BR && dev->acl_connected) {
			paired = true;
		}else{
			paired = false;
		}

		if (paired && dev != act_dev && !dev->is_tws)
			return dev;
	}

	/* SYS_LOG_INF("base_conn : %p second %d\n", dev->base_conn, dev->hfp_actived); */
	return dev;
}



bool bt_manager_hfp_in_call_state(bt_manager_dev_info_t* dev)
{
	if (!dev){
		SYS_LOG_INF("dev null");
		return false;
	}

	if (dev && dev->hfp_state > BT_MANAGER_HFP_STATE_LINKED) {
		return true;
	}
	return false;
}

bool bt_manager_hfp_is_audio_connected()
{
	bt_manager_dev_info_t* dev = NULL;
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {
		dev = &bt_manager->dev[i];
		if (dev->acl_connected && dev->sco_connected) {
			return true;
		}
	}
	return false;
}



bt_manager_dev_info_t* bt_manager_get_active_device(void)
{
	bt_manager_dev_info_t *hfp_dev = bt_manager_get_hfp_active_dev();
	bt_manager_dev_info_t *a2dp_dev = bt_manager_get_a2dp_active_dev();

	if (!hfp_dev && !a2dp_dev) {
		return NULL;
	}

	if (hfp_dev && !a2dp_dev) {
		return hfp_dev;
	} else if (!hfp_dev && a2dp_dev) {
		return a2dp_dev;
	}else {
		if (hfp_dev->hfp_active_state == BT_HFP_DEV_ACTIVED) {
			return hfp_dev;
		} else {
			return a2dp_dev;
		}
	}
	return NULL;
}

bt_manager_dev_info_t *bt_manager_get_nonactived_device(void)
{
	bt_manager_dev_info_t *active_conn = bt_manager_get_active_device();
	bt_manager_dev_info_t *dev;

	if (!active_conn) {
		return NULL;
	} else {
		struct bt_manager_context_t* manager_ctx = bt_manager_get_context();
		for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {
			dev = &manager_ctx->dev[i];
			if (dev->acl_connected && dev != active_conn) {
				return dev;
			}
		}
		return NULL;
	}
}

