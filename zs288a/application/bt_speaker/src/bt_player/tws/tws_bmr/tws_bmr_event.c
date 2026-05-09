/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tws_bmr.h"





static struct bmr_broad_dev *bmr_find_broad_dev(uint32_t handle)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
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

static struct bmr_broad_dev *bmr_new_broad_dev(uint32_t handle)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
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
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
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
static struct bt_broadcast_chan *find_broad_chan(uint32_t handle, uint8_t id)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < BMR_NUM_OF_BROAD_CHAN; i++) {
		chan = &bmr->broad_chan[i];
		if (chan->handle == handle && chan->id == id) {
			return chan;
		}
	}
	return NULL;
}

/* find a new broad chan */
static struct bt_broadcast_chan *new_broad_chan(uint32_t handle, uint8_t id)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < BMR_NUM_OF_BROAD_CHAN; i++) {
		chan = &bmr->broad_chan[i];
		if (chan->handle == 0 && chan->id == 0) {
			return chan;
		}
	}
	return NULL;
}


static int bmr_handle_sink_config(struct bt_braodcast_configured *rep)
{
    struct tws_bmr_app_t *bmr = tws_bmr_get_app();
	struct bt_broadcast_chan *chan;

    chan = find_broad_chan(rep->handle,rep->id);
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

	SYS_LOG_INF("h:0x%x,id:%d,n:%d\n", chan->handle,chan->id,bmr->num_of_broad_chan);
    if (bmr->num_of_broad_chan == 1) {
		//start to RX
	    bmr->chan = chan;
	}

	return 0;
}

static int bmr_handle_sink_base_config(struct bt_broadcast_base_cfg_info *rep)
{
 #if !BIS_SYNC_LOCATIONS
    struct tws_bmr_app_t *bmr = tws_bmr_get_app();

	if (bmr->encryption) {
		bt_manager_bmr_sync(rep->broadcast_id, rep->bis_indexes,
					bmr->broadcast_code);
	} else {
		//bt_manager_bmr_sync(chan->handle, BIT(chan->id), NULL);
	}
#endif

	return 0;
}

static int bmr_handle_sink_enable(struct bt_broadcast_report *rep)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();	
	uint8_t idx = rep->id-1;
	int ret;
	struct bt_broadcast_chan_info chan_info;
	struct bt_broadcast_chan *chan;

	chan = find_broad_chan(rep->handle,rep->id);
	if(NULL == chan) {
		SYS_LOG_WRN("No chan 0x%x, %d", rep->handle, rep->id);
		return -1;
	}

	ret = bt_manager_broadcast_stream_info(chan, &chan_info);
	if (ret) {
		return ret;
	}

	bmr->sink_audio_handle[idx] = chan_info.audio_handle;	

	karaoke_player_pause();
	karaoke_player_resume(TWS_PAWR_ROLE_SECONDARY);
	tws_bmr_init_playback();
	tws_bmr_start_playback();
	app_tws_pawr_send_dt_cmd(PAWR_CMD_STOP_BIS_ADV);

	bmr->broadcast_sink_enabled = 1;

	return 0;
}

static int bmr_handle_sink_disable(struct bt_broadcast_report *rep)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
    struct bt_broadcast_chan *chan;

    chan = find_broad_chan(rep->handle,rep->id);
	tws_bmr_stop_playback();
	tws_bmr_exit_playback();
	karaoke_player_pause();
	karaoke_player_resume(TWS_PAWR_ROLE_NONE);

	bmr->broadcast_sink_enabled = 0;
	bmr->rx_start = 0;
#if 0
	if (chan) {
		chan->handle = 0;
		chan->id = 0;
		if (bmr->num_of_broad_chan) {
		    bmr->num_of_broad_chan--;
		}
	}
#else
   int i;
   for (i = 0; i < BMR_NUM_OF_BROAD_CHAN; i++) {
	   bmr->broad_chan[i].handle = 0;
	   bmr->broad_chan[i].id = 0;
   }
   bmr->num_of_broad_chan = 0;
#endif
   bmr_delete_broad_dev(rep->handle);

	return 0;
}

static int bmr_handle_sink_release(struct bt_broadcast_report *rep)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
    struct bt_broadcast_chan *chan;
    chan = find_broad_chan(rep->handle,rep->id);

	tws_bmr_stop_playback();
	tws_bmr_exit_playback();

	bmr->broadcast_sink_enabled = 0;
	bmr->rx_start = 0;
#if 0
	if (chan) {
		chan->handle = 0;
		chan->id = 0;
		if (bmr->num_of_broad_chan) {
		    bmr->num_of_broad_chan--;
		}
	}
#else
   int i;
   for (i = 0; i < BMR_NUM_OF_BROAD_CHAN; i++) {
	   bmr->broad_chan[i].handle = 0;
	   bmr->broad_chan[i].id = 0;
   }
   bmr->num_of_broad_chan = 0;
#endif
    bmr_delete_broad_dev(rep->handle);
	return 0;
}

static int bmr_handle_sink_sync(void *data)
{
    uint32_t sync_hdl;
	struct bmr_broad_dev *dev;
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

void tws_bmr_bt_event_proc(struct app_msg *msg)
{
	SYS_LOG_INF("cmd: %d\n", msg->cmd);

	switch (msg->cmd) {
	case BT_BMR_CONFIG:
		bmr_handle_sink_config(msg->ptr);
		break;
	case BT_BMR_ENABLE:
		bmr_handle_sink_enable(msg->ptr);
		//bmr_view_show_connected(true);
		break;
	case BT_BMR_DISABLE:
		bmr_handle_sink_disable(msg->ptr);
		//bmr_view_show_connected(false);
		bt_player_event_notify(BTPLAYER_EVENT_TWS_BMR_DISABLE, NULL, 0);
		break;
	case BT_BMR_RELEASE:
		bmr_handle_sink_release(msg->ptr);
		break;
	case BT_BMR_BASE_CONFIG:
		bmr_handle_sink_base_config(msg->ptr);
		break;
	case BT_BMR_SYNC:
		bmr_handle_sink_sync(msg->ptr);
		break;
//	case BT_TWS_CONNECTED: //18
//		bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
//		break;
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

	ret = system_volume_get(BMR_STREAM_TYPE);
	if (ret < 0) {
		SYS_LOG_ERR("%d\n", ret);
		return -EINVAL;
	} else {
		vol = ret;
	}

	max = audio_policy_get_max_volume(BMR_STREAM_TYPE);

	if (up) {
		vol += 1;
		if (vol > max) {
			vol = max;
		}
	} else {
		if(vol >= 1){
			vol -= 1;
		}
	}

	sync_vol = vol;
	SYS_LOG_INF("vol=%d/%d, sync=%d\n", vol, max, sync_vol);
	system_volume_set(BMR_STREAM_TYPE, vol, false);

	return 0;
}


void tws_bmr_media_event_proc(struct app_msg *msg)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
	/*只有音量加减，退出BMR放到main那边处理，这里调用的就是system_app_launcher的函数*/
	switch(msg->cmd)
	{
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

		case BTPLAYER_CMD_EFFECT_SWICH:
			{
				u8_t effect_type;
				memcpy(&effect_type, msg->ptr, sizeof(effect_type));
				if (bmr->effect_type != effect_type) {
					bmr->effect_type = effect_type;
					SYS_LOG_INF("effect type:%d", effect_type);
					if (bmr->player) {
						media_player_set_sub_effect(bmr->player, bmr->effect_type);
					}
				}
				break;
			}

		case BTPLAYER_CMD_TWS_BMR_SCAN:
			{
				printk("start scan\n");
				bmr_sink_init();
				break;
			}

		/*KEY_TBD + KEY_TYPE_SHORT_UP = MSG_BMR_PLAY_APP_EXIT*/
		default:
			break;
	}
	
}
