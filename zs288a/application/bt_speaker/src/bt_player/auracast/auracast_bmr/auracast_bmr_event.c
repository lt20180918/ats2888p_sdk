/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bmr.h"

#define INVALID_VOL 0xFF
static u8_t synced_vol = INVALID_VOL;


#ifdef AURACAST_ENABLE_PADV
static int bmr_sync_padv_volume(u8_t sync_vol)
{
	int sync_diff_mode = 1;


	//Sync remote volume only one time to avoid shielding local volume change.
	if (synced_vol != sync_vol) {
		SYS_LOG_INF("sync %d, prev=%d", sync_vol, synced_vol);
		if (0 == sync_diff_mode) {
			if (sync_vol != system_volume_get(AURACAST_BMR_STREAM_TYPE)) {
				SYS_LOG_INF("pawr sync to %d", sync_vol);
				system_volume_set(AURACAST_BMR_STREAM_TYPE, sync_vol, false);
			}
		} else {
			if (synced_vol == INVALID_VOL) {
				//First time, sync to exact volume level.
				SYS_LOG_INF("sync to %d firstly", sync_vol);
				system_volume_set(AURACAST_BMR_STREAM_TYPE, sync_vol, false);
			} else {
				//Sync diff volume instead of exact volume level.
				int vol;
				vol = system_volume_get(AURACAST_BMR_STREAM_TYPE);
				if (vol >= 0) {
					if (sync_vol > synced_vol) {
						vol += (sync_vol - synced_vol);
						if (vol > audio_policy_get_max_volume(AURACAST_BMR_STREAM_TYPE)) {
							vol = audio_policy_get_max_volume(AURACAST_BMR_STREAM_TYPE);
						}
					} else {
						vol -= (synced_vol - sync_vol);
						if (vol < 0) {
							vol = 0;
						}
					}
					SYS_LOG_INF("sync to %d, diff=%d", vol, sync_vol - synced_vol);
					system_volume_set(AURACAST_BMR_STREAM_TYPE, vol, false);
				} else {
					SYS_LOG_ERR("vol get err\n");
					return 0;
				}
			}

		}
		synced_vol = sync_vol;
	}

	return 0;
}

static int bmr_sync_padv_effect_type(u8_t sync_effect_type)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();

	if (!bmr){
		return -EINVAL;
	}


	if (bmr->effect_type != sync_effect_type){
		SYS_LOG_INF("effect sync %d, prev=%d", sync_effect_type, bmr->effect_type);
		bmr->effect_type = sync_effect_type;
		if (bmr->player) {
			media_player_set_sub_effect(bmr->player, sync_effect_type);
		}	
	}
	return 0;
}
#endif

static int padv_rx_data(uint32_t handle, const uint8_t *buf, uint16_t len)
{
	uint8_t cmd_length = 0;
	uint8_t cmd_type = 0;
#ifdef  AURACAST_ENABLE_PADV
	uint8_t sync_vol;
#endif
	uint16_t offset = 0;

	SYS_LOG_DBG("h:0x%x len:%d", handle, len);

	if (((buf[offset]) | (buf[offset + 1] << 8)) != SERIVCE_UUID) {
		SYS_LOG_INF("Unknow data service.");
		return -1;
	}

	offset += 2;
	while (offset < len) {
		cmd_length = buf[offset++];
		cmd_type = buf[offset++];
		if (cmd_length < 1 || cmd_length > 30) {
			SYS_LOG_INF("wrong length.");
			break;
		}
		switch (cmd_type) {
		case PAWR_DT_LIGHT:
			//Fixme: do light effect
#ifdef CONFIG_SRRC_TEST
			SYS_LOG_INF("light:%d", buf[offset]);
#else
			SYS_LOG_DBG("light:%d", buf[offset]);
#endif
			break;
		case PAWR_DT_VOLUME:
			SYS_LOG_DBG("vol:%d", buf[offset]);
#ifdef  AURACAST_ENABLE_PADV
			sync_vol = padv_volume_map(buf[offset], 0);
			bmr_sync_padv_volume(sync_vol);

			break;
		case PAWR_DT_EFFECT_TYPE:
			SYS_LOG_DBG("effect:%d", buf[offset]);
			bmr_sync_padv_effect_type(buf[offset]);
			break;
#endif
		default:
			SYS_LOG_INF("Unkown type");
			break;
		}
		offset += (cmd_length - 1);
	}

	return 0;
}

static struct bmr_broad_dev* bmr_find_broad_dev(uint32_t handle)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bmr_broad_dev *dev;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bmr->broad_dev_list, dev, node) {
		if (dev->handle == handle) {
			os_sched_unlock();
			return dev;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bmr_broad_dev* bmr_new_broad_dev(uint32_t handle)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bmr_broad_dev *dev;

	dev = mem_malloc(sizeof(struct bmr_broad_dev));
	if (!dev) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}

	dev->handle = handle;

	os_sched_lock();
	sys_slist_append(&bmr->broad_dev_list, &dev->node);
	os_sched_unlock();

	SYS_LOG_INF("handle: 0x%x\n", handle);

	return dev;
}

static int bmr_delete_broad_dev(uint32_t handle)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bmr_broad_dev *dev;

	dev = bmr_find_broad_dev(handle);
	if (!dev) {
		SYS_LOG_ERR("not found (0x%x)", handle);
		return -ENODEV;
	}
	SYS_LOG_INF("handle: 0x%x\n", handle);

	os_sched_lock();

	sys_slist_find_and_remove(&bmr->broad_dev_list, &dev->node);

	mem_free(dev);

	os_sched_unlock();

	return 0;
}

/* find the existed broad chan */
static struct bt_broadcast_chan* find_broad_chan(uint32_t handle, uint8_t id)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < NUM_OF_BROAD_CHAN; i++) {
		chan = &bmr->broad_chan[i];
		if (chan->handle == handle && chan->id == id) {
			return chan;
		}
	}
	return NULL;
}

/* find a new broad chan */
static struct bt_broadcast_chan* new_broad_chan(uint32_t handle, uint8_t id)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < NUM_OF_BROAD_CHAN; i++) {
		chan = &bmr->broad_chan[i];
		if (chan->handle == 0 && chan->id == 0) {
			return chan;
		}
	}
	return NULL;
}


int auracast_bmr_handle_sink_config(struct bt_braodcast_configured *rep)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan *chan;

	if (!bmr){
		return -EINVAL;
	}


	chan = find_broad_chan(rep->handle, rep->id);
	if (!chan) {
		chan = new_broad_chan(rep->handle, rep->id);
		if (!chan) {
			SYS_LOG_ERR("no broad chan handle: %d, id: %d\n",
			    rep->handle, rep->id);
			return -EINVAL;
		}
		bmr->num_of_broad_chan++;
	}

	chan->handle = rep->handle;
	chan->id = rep->id;

	SYS_LOG_INF("h:0x%x,id:%d,n:%d\n", chan->handle, chan->id, bmr->num_of_broad_chan);
	if (bmr->num_of_broad_chan == 1) {
		//start to RX
		bmr->chan = chan;
	}

	return 0;
}

int auracst_bmr_handle_sink_base_config(struct bt_broadcast_base_cfg_info *rep)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	if (!bmr){
		return -EINVAL;
	}

#if !BIS_SYNC_LOCATIONS

	if (bmr->encryption) {
		bt_manager_bmr_sync(rep->broadcast_id, rep->bis_indexes,
		    bmr->broadcast_code);
	} else {
		//bt_manager_bmr_sync(chan->handle, BIT(chan->id), NULL);
	}
#endif

	//register padv rx handler ahead, to get remote volume value before player starting.
	synced_vol = INVALID_VOL;
	bt_manager_bmr_register_periodic_adv_rx_cb(rep->broadcast_id, padv_rx_data);

	return 0;
}

int auracast_bmr_handle_sink_enable(struct bt_broadcast_report *rep)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	uint8_t idx = rep->id - 1;
	int ret;
	struct bt_broadcast_chan_info chan_info;
	struct bt_broadcast_chan *chan;


	if (!bmr){
		return -EINVAL;
	}

	chan = find_broad_chan(rep->handle, rep->id);
	if (NULL == chan) {
		SYS_LOG_WRN("No chan 0x%x, %d", rep->handle, rep->id);
		return -1;
	}

	ret = bt_manager_broadcast_stream_info(chan, &chan_info);
	if (ret) {
		return ret;
	}

	bmr->sink_audio_handle[idx] = chan_info.audio_handle;

	if (btplayer_get_mode() == BTPLAYER_MODE_AURACAST_BMR && !bmr->broadcast_sink_enabled) {
		auracast_bmr_stop_playback();
		auracast_bmr_exit_playback();
		karaoke_player_pause();
		karaoke_player_resume(TWS_PAWR_ROLE_SECONDARY);
		auracast_bmr_init_playback();
		auracast_bmr_start_playback();
	}

	bmr->broadcast_sink_enabled = 1;

	return 0;
}

int auracast_bmr_handle_sink_disable(struct bt_broadcast_report *rep)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan *chan;

	if (!bmr){
		return -EINVAL;
	}


	chan = find_broad_chan(rep->handle, rep->id);

	if (bmr->player) {
		auracast_bmr_stop_playback();
		auracast_bmr_exit_playback();
		karaoke_player_pause();
		karaoke_player_resume(TWS_PAWR_ROLE_NONE);
	}


	bmr->broadcast_sink_enabled = 0;
	bmr->rx_start = 0;
#if 0
	if (chan){
		chan->handle = 0;
		chan->id = 0;
		if (bmr->num_of_broad_chan){
			bmr->num_of_broad_chan--;
		}
	}
#else
	int i;
	for (i = 0; i < NUM_OF_BROAD_CHAN; i++) {
		bmr->broad_chan[i].handle = 0;
		bmr->broad_chan[i].id = 0;
	}
	bmr->num_of_broad_chan = 0;
#endif
	bmr_delete_broad_dev(rep->handle);

	return 0;
}

int auracast_bmr_handle_sink_release(struct bt_broadcast_report *rep)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bt_broadcast_chan *chan;

	if (!bmr){
		return -EINVAL;
	}
	
	chan = find_broad_chan(rep->handle, rep->id);

	if (bmr->player) {
		auracast_bmr_stop_playback();
		auracast_bmr_exit_playback();
		karaoke_player_pause();
		karaoke_player_resume(TWS_PAWR_ROLE_NONE);
	}


	bmr->broadcast_sink_enabled = 0;
	bmr->rx_start = 0;
#if 0
	if (chan){
		chan->handle = 0;
		chan->id = 0;
		if (bmr->num_of_broad_chan){
			bmr->num_of_broad_chan--;
		}
	}
#else
	int i;
	for (i = 0; i < NUM_OF_BROAD_CHAN; i++) {
		bmr->broad_chan[i].handle = 0;
		bmr->broad_chan[i].id = 0;
	}
	bmr->num_of_broad_chan = 0;
#endif
	bmr_delete_broad_dev(rep->handle);
	return 0;
}

int auracast_bmr_handle_sink_sync(void *data)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	uint32_t sync_hdl;
	struct bmr_broad_dev *dev;

	if (!bmr){
		return -EINVAL;
	}

	
	memcpy((uint8_t *)&sync_hdl, (uint8_t *)data, 4);

	dev = bmr_find_broad_dev(sync_hdl);
	if (!dev) {

		dev = bmr_new_broad_dev(sync_hdl);
		if (!dev) {
			SYS_LOG_ERR("no dev");
			return -ENOMEM;
		}
	}
	SYS_LOG_INF("handle: 0x%x\n", sync_hdl);
	return 0;
}

void auracast_bmr_bt_event_proc(struct app_msg *msg)
{
	SYS_LOG_INF("cmd: %d\n", msg->cmd);

	switch (msg->cmd) {
	case BT_BMR_CONFIG:
		auracast_bmr_handle_sink_config(msg->ptr);
		break;
	case BT_BMR_ENABLE:
		auracast_bmr_handle_sink_enable(msg->ptr);
		//bmr_view_show_connected(true);
		break;
	case BT_BMR_DISABLE:
		auracast_bmr_handle_sink_disable(msg->ptr);
		auracst_bmr_sink_start_scan();
		break;
	case BT_BMR_RELEASE:
		auracast_bmr_handle_sink_release(msg->ptr);
		break;
	case BT_BMR_BASE_CONFIG:
		auracst_bmr_handle_sink_base_config(msg->ptr);
		break;
	case BT_BMR_SYNC:
		auracast_bmr_handle_sink_sync(msg->ptr);
		break;
//      case BT_TWS_CONNECTED: //18
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//      	break;
//
//      case BT_TWS_DISCONNECTED: //19
//      	bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
//      	break;

	default:
		break;
	}
}

static int _bmr_handle_volume(bool up)
{
	int ret;
	u8_t max;
	u8_t vol;
	u8_t sync_vol;

	ret = system_volume_get(AURACAST_BMR_STREAM_TYPE);
	if (ret < 0) {
		SYS_LOG_ERR("%d\n", ret);
		return -EINVAL;
	} else {
		vol = ret;
	}

	max = audio_policy_get_max_volume(AURACAST_BMR_STREAM_TYPE);

	if (up) {
		vol += 1;
		if (vol > max) {
			vol = max;
		}
	} else {
		if (vol >= 1) {
			vol -= 1;
		}
	}

	sync_vol = vol;
	SYS_LOG_INF("vol=%d/%d, sync=%d\n", vol, max, sync_vol);
	system_volume_set(AURACAST_BMR_STREAM_TYPE, vol, false);

	return 0;
}

void auracast_bmr_media_event_proc(struct app_msg *msg)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	btplayer_context_t *ctx = btplayer_get_context();

	/*只有音量加减，退出BMR放到main那边处理，这里调用的就是system_app_launcher的函数*/
	switch (msg->cmd) {
	case BTPLAYER_CMD_VOLUME_UP:
		{
			SYS_LOG_INF("volume up");
			_bmr_handle_volume(true);
			break;
		}
	case BTPLAYER_CMD_VOLUME_DOWN:
		{
			SYS_LOG_INF("volume down");
			_bmr_handle_volume(false);
			break;
		}

	case BTPLAYER_CMD_MEDIA_PLAY:
		{
			SYS_LOG_INF("start play");
			if (bmr->player_run) {
			    if (bmr->player_paused) {
				media_player_fade_in(bmr->player, 60);
				bmr->player_paused = 0;
			    }else{
				media_player_fade_out(bmr->player, 60);
				/* reserve time to fade out */
				os_sleep(60 + 10);
				bmr->player_paused = 1;
			    }
			}
			break;
		}
	case BTPLAYER_CMD_MEDIA_PAUSE:
		{
			SYS_LOG_INF("stop play");
			if (bmr->player_run) {
			    if (!bmr->player_paused) {
				media_player_fade_out(bmr->player, 60);
				/* reserve time to fade out */
				os_sleep(60 + 10);
				bmr->player_paused = 1;
			    }
			}
			break;
		}

	case BTPLAYER_CMD_AURACAST_EXIT:
	{
		if (ctx->auracast_mode == 1) {
			ctx->auracast_mode = 0;
			btplayer_do_mode_switch(BTPLAYER_MODE_BR_MUSIC);
		}else{
			SYS_LOG_WRN("already exit auracast");
		}
		break;
	}
		/*KEY_TBD + KEY_TYPE_SHORT_UP = MSG_BMR_PLAY_APP_EXIT*/
	default:
		break;
	}

}
