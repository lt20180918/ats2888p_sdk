/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bms.h"


/* find the existed broad chan */
static struct bt_broadcast_chan* find_broad_chan(uint32_t handle, uint8_t id)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < BROADCAST_NUM_OF_BROAD_CHAN; i++) {
		chan = &auracast_bms->broad_chan[i];
		if (chan->handle == handle && chan->id == id) {
			return chan;
		}
	}
	return NULL;
}

/* find a new broad chan */
static struct bt_broadcast_chan* new_broad_chan(uint32_t handle, uint8_t id)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();
	struct bt_broadcast_chan *chan;
	int i;

	for (i = 0; i < BROADCAST_NUM_OF_BROAD_CHAN; i++) {
		chan = &auracast_bms->broad_chan[i];
		if (chan->handle == 0 && chan->id == 0) {
			return chan;
		}
	}
	return NULL;
}


int auracast_bms_handle_source_config(struct bt_braodcast_configured *rep)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();
	struct bt_broadcast_chan *chan;
	uint8_t vnd_buf[20] = { 0 };
	uint8_t type = 0;

	SYS_LOG_INF("h:0x%x id:%d\n", rep->handle, rep->id);

	chan = find_broad_chan(rep->handle, rep->id);
	if (!chan) {
		chan = new_broad_chan(rep->handle, rep->id);
		if (!chan) {
			SYS_LOG_ERR("no broad chan handle: %d, id: %d\n",
			    rep->handle, rep->id);
			return -EINVAL;
		}
		auracast_bms->num_of_broad_chan++;
	}


	chan->handle = rep->handle;
	chan->id = rep->id;

	vnd_buf[0] = VS_ID & 0xFF;
	vnd_buf[1] = VS_ID >> 8;
	memcpy(&vnd_buf[2], auracast_bms->broadcast_code, 16);
	vnd_buf[18] = SERIVCE_UUID & 0xFF;
	vnd_buf[19] = SERIVCE_UUID >> 8;

#if !VS_COMPANY_ID
	type = BT_DATA_SVC_DATA16;
#endif

	SYS_LOG_INF("type: %d\n", type);

	if (auracast_bms->num_of_broad_chan == 1) {
		bt_manager_bms_vnd_ext_adv_send(chan->handle, vnd_buf,
		    sizeof(vnd_buf), type);
		auracast_bms->chan = chan;
	}

	SYS_LOG_INF("num_of_broad_chan:%d, %d", auracast_bms->num_of_broad_chan, BROADCAST_NUM_OF_BROAD_CHAN);
	if (BROADCAST_NUM_OF_BROAD_CHAN == auracast_bms->num_of_broad_chan){
		bt_manager_bms_enable(auracast_bms->broad_chan[0].handle);
	}


	return 0;
}

int auracast_bms_handle_source_enable(struct bt_broadcast_report *rep)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();
	struct bt_broadcast_chan *chan;

	if (NULL == auracast_bms) {
		return -1;
	}

	SYS_LOG_INF("handle 0x%x, id %d\n", rep->handle, rep->id);

	if (NULL == auracast_bms->chan) {
		SYS_LOG_INF("no chan.");
		return -2;
	}

	chan = find_broad_chan(rep->handle, rep->id);
	if (!chan) {
		SYS_LOG_INF("unfound this chan.");
		return -3;
	}

	if (BROADCAST_NUM_OF_BROAD_CHAN != auracast_bms->num_of_broad_chan) {
		SYS_LOG_INF("Skip this chan,still all chan enable.");
		return -4;
	}

	auracast_bms_init_capture();
	auracast_bms_start_capture();
	//auracast_bms_start_playback();

	auracast_bms->broadcast_source_enabled = 1;

	//bt_manager_br_sink_stream_set(&auracast_bms->br_sink_chan,
	//				auracast_bms->sink_stream);

#if AURACAST_ENABLE_PADV
	padv_tx_init(auracast_bms->chan->handle, AUDIO_STREAM_MUSIC);
#endif
	return 0;
}

int auracast_bms_handle_source_disable(struct bt_broadcast_report *rep)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();

#if AURACAST_ENABLE_PADV
	padv_tx_deinit();
#endif

	auracast_bms_stop_capture();
	auracast_bms_exit_capture();

	auracast_bms->broadcast_source_enabled = 0;
	auracast_bms->tx_start = 0;
	auracast_bms->tx_sync_start = 0;

	return 0;
}

int auracast_bms_handle_source_release(struct bt_broadcast_report *rep)
{
	auracast_bms_t *auracast_bms = auracast_bms_get_info();

	if (NULL == auracast_bms) {
		return -1;
	}

	auracast_bms->chan = NULL;

	return 0;
}

#if 0
static int soundbar_handle_volume_value(struct bt_volume_report *rep){
	SYS_LOG_INF("%d\n", rep->value);
#ifdef  AURACAST_ENABLE_PADV
	padv_tx_data(padv_volume_map(rep->value,1));
#endif
	return 0;
}

void soundbar_bt_event_proc(struct app_msg *msg){
	//struct soundbar_app_t *soundbar = soundbar_get_app();
	//struct bt_audio_report rep;

	SYS_LOG_INF("cmd: %d\n", msg->cmd);

	switch (msg->cmd) {
	case BT_CONNECTED:
		break;
	case BT_DISCONNECTED:
		soundbar_handle_disconnect(msg->ptr);
		break;

	case BT_BR_STREAM_START:
		soundbar_handle_start(msg->ptr);
		break;
	case BT_BR_STREAM_STOP:
		soundbar_handle_stop(msg->ptr);
		break;

	case BT_VOLUME_VALUE:
		soundbar_handle_volume_value(msg->ptr);
		break;
	case BT_MEDIA_PLAY:
	case BT_MEDIA_PAUSE:
		soundbar_handle_playback_status(msg->cmd);
		break;

		/* Broadcast Source */
	case BT_BMS_CONFIG:
		soundbar_handle_source_config(msg->ptr);
		break;
	case BT_BMS_ENABLE:
		soundbar_handle_source_enable(msg->ptr);
		break;
	case BT_BMS_DISABLE:
		soundbar_handle_source_disable(msg->ptr);
		break;
	case BT_BMS_RELEASE:
		soundbar_handle_source_release(msg->ptr);
		break;
	default:
		break;
	}
}

static int soundbar_handle_client_volume(bool up){
	int ret;
	u8_t max;
	u8_t vol;
	u8_t sync_vol;

	ret = system_volume_get(AUDIO_STREAM_MUSIC);
	if (ret < 0) {
		SYS_LOG_ERR("%d\n", ret);
		return -EINVAL;
	} else{
		vol = ret;
	}

	max = audio_policy_get_max_volume(AUDIO_STREAM_MUSIC);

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
	system_volume_set(AUDIO_STREAM_MUSIC, vol, false);
	bt_manager_avrcp_sync_vol_to_remote(sync_vol);
#if AURACAST_ENABLE_PADV
	padv_tx_data(padv_volume_map(vol,1));
#endif
	return 0;
}

void soundbar_media_event_proc(struct app_msg *msg){
	struct soundbar_app_t *soundbar = soundbar_get_app();

	switch (msg->cmd) {
	case BTPLAYER_CMD_MEDIA_PLAY:
	case BTPLAYER_CMD_MEDIA_PAUSE:
		if (soundbar->playing) {
			bt_manager_avrcp_pause();
			soundbar->playing = 0;
		} else {
			bt_manager_avrcp_play();
			soundbar->playing = 1;
			bt_manager_a2dp_stream_restore();
		}
		break;

	case BTPLAYER_CMD_MEDIA_PLAY_NEXT:
		bt_manager_avrcp_play_next();
		break;

	case BTPLAYER_CMD_MEDIA_PLAY_PREV:
		bt_manager_avrcp_play_previous();
		break;

	case BTPLAYER_CMD_VOLUME_UP:
		soundbar_handle_client_volume(true);
		break;

	case BTPLAYER_CMD_VOLUME_DOWN:
		soundbar_handle_client_volume(false);
		break;

	case BTPLAYER_CMD_MEDIA_SEEKFW_START:
		if (soundbar->playing) {
			bt_manager_avrcp_fast_forward(true);
		}
		break;

	case BTPLAYER_CMD_MEDIA_SEEKFW_STOP:
		if (soundbar->playing) {
			bt_manager_avrcp_fast_forward(false);
		}
		break;

	case BTPLAYER_CMD_MEDIA_SEEKBW_START:
		if (soundbar->playing) {
			bt_manager_avrcp_fast_backward(true);
		}
		break;

	case BTPLAYER_CMD_MEDIA_SEEKBW_STOP:
		if (soundbar->playing) {
			bt_manager_avrcp_fast_backward(false);
		}
		break;

	case BTPLAYER_CMD_MEDIA_RESTART:
		SYS_LOG_INF("media restart\n");
		soundbar_stop_playback();
		/* always exit playback for BR */
		soundbar_exit_playback();
		os_sleep(1000);
		bt_manager_a2dp_stream_restore();
		break;

	default:
		break;
	}
}
#endif
