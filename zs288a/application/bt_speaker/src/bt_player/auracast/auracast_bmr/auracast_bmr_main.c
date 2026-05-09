/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bmr.h"
#include "broadcast.h"
#include "live.h"

static struct auracast_bmr_app_t *p_bmr = NULL;

static int bmr_vnd_ext_rx(uint32_t handle, const uint8_t *buf, uint16_t len)
{
	SYS_LOG_INF("h: 0x%x, l: %d, v: 0x%x 0x%x 0x%x 0x%x\n",
	    handle, len, buf[0], buf[1], buf[2], buf[3]);

#if ENABLE_ENCRYPTION
	if ((buf[0] == (VS_ID & 0xFF)) &&
	    (buf[1] == (VS_ID >> 8)) &&
	    (buf[2] != 0)) {
		p_bmr->encryption = 1;
		memcpy(p_bmr->broadcast_code, &buf[2], 16);

		SYS_LOG_INF("encryption\n");
	}
#endif

	return 0;
}

//#define SCAN_FILTER_BY_USER 1
#if SCAN_FILTER_BY_USER
static int scan_filter_cb(struct bt_broadcast_info *info)
{
	printk("local name: %s\n", info->local_name);

	printk("broadcast name: %s\n", info->broadcast_name);

	printk("uuid16: %d\n", info->uuid16);
	if (!strcmp(broadcast_get_broadcast_name(), info->broadcast_name)){	
		printk("Match\n");
		return 0;
	}else{
		return -1;
	}
}
#endif

int auracast_bmr_sink_inited(void)
{
	return p_bmr?1:0;
}

int auracst_bmr_sink_start_scan(void)
{
	struct bt_manager_bmr_create_param param = { 0 };

	if (!p_bmr) {
		SYS_LOG_ERR("sink not init");
		return 0;
	}

	SYS_LOG_INF("broadcast_sink_enabled:%d", p_bmr->broadcast_sink_enabled);

#if BIS_SYNC_LOCATIONS
	param.sync_by_locations = 1;
	param.sync_locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
#endif

#if FILTER_LOCAL_NAME
	param.filter_by_local_name = 1;
	param.local_name = broadcast_get_local_name();
#endif

#if FILTER_BROADCAST_NAME
	param.filter_by_broadcast_name = 1;
	param.broadcast_name = broadcast_get_broadcast_name();
#endif

#if FILTER_COMPANY_ID
	param.filter_by_company_id = 1;
	param.company_id = VS_ID;
#endif

#if FILTER_UUID16
	param.filter_by_uuid16 = 1;
	param.uuid16 = VS_ID;
#endif

#if FILTER_BROADCAST_ID
	param.filter_by_broadcast_id = 1;
	param.broadcast_id = broadcast_get_broadcast_id();
#endif

#if SCAN_FILTER_BY_USER
	param.scan_filter_cb = scan_filter_cb;
#endif

	bt_manager_bmr_register_ext_adv_rx_cb(bmr_vnd_ext_rx);

	bt_manager_bmr_start(&param);

	return 0;
}

int auracast_bmr_sink_init(void)
{
	if (p_bmr) {
		SYS_LOG_INF("sink already init");
		return 0;
	}

	p_bmr = app_mem_malloc(sizeof(struct auracast_bmr_app_t));
	if (!p_bmr) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
	memset(p_bmr, 0, sizeof(struct auracast_bmr_app_t));

	auracst_bmr_sink_start_scan();

	SYS_LOG_INF("auracast_bmr_sink_init");

	live_enter_tws_mode();

	return 0;
}

int auracast_bmr_sink_exit(void)
{
	if (p_bmr) {
		bt_manager_bmr_stop();
		app_mem_free(p_bmr);
		p_bmr = NULL;
		live_exit_tws_mode();
		SYS_LOG_INF("auracast_bmr_sink_exit");
	}

	return 0;
}

static void bmr_clean_broad_dev(void)
{
	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	struct bmr_broad_dev *dev,*tmp;

	SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&bmr->broad_dev_list, dev, tmp, node) {
		SYS_LOG_INF("hdl:0x%x\n", dev->handle);
		sys_slist_find_and_remove(&bmr->broad_dev_list, &dev->node);
		mem_free(dev);
	}
}

static void bmr_switch_to_btmusic(void)
{
	struct app_msg msg = { 0 };

	msg.type = MSG_SWITCH_APP;
	/* exit record paly */
	msg.value = BTPLAYER_MODE_BR_MUSIC;
	send_async_msg(APP_ID_BTPLAYER, &msg);
}

static int auracast_bmr_init(void)
{
	if (bt_manager_a2dp_get_status() == BT_MEDIA_STATUS_PLAYING) {
		bmr_switch_to_btmusic();
		return 0;
	}

	auracast_bmr_sink_init();

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_set_level(SOC_DVFS_LEVEL_FULL_PERFORMANCE, "auracast_bmr");
#endif

	SYS_LOG_INF("init ok\n");
	if (karaoke_media_get_mic_state()) {
		karaoke_media_set_mic_state(false);
	}
	if (karaoke_media_get_guitar_state()) {
		karaoke_media_set_guitar_state(false);
	}
	karaoke_player_pause();
	karaoke_player_resume(TWS_PAWR_ROLE_SECONDARY);
	auracast_bmr_init_playback();
	auracast_bmr_start_playback();
	return 0;
}

static int auracast_bmr_exit(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (!p_bmr) {
		goto exit;
	}

	auracast_bmr_stop_playback();
	auracast_bmr_exit_playback();
	karaoke_player_pause();

	bmr_clean_broad_dev();

	auracast_bmr_sink_exit();

	if (!ctx->auracast_mode) {
		karaoke_player_resume(TWS_PAWR_ROLE_NONE);
	}else{
		auracast_bms_source_init();
		karaoke_player_resume(TWS_PAWR_ROLE_PRIMARY);
	}

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_unset_level(SOC_DVFS_LEVEL_FULL_PERFORMANCE, "auracast_bmr");
#endif

	if (karaoke_media_get_mic_state()) {
		karaoke_media_set_mic_state(true);
	}
	if (karaoke_media_get_guitar_state()) {
		karaoke_media_set_guitar_state(true);
	}
exit:
	SYS_LOG_INF("exit ok\n");
	return 0;
}

struct auracast_bmr_app_t* auracast_bmr_get_app(void)
{
	return p_bmr;
}

static int auracast_bmr_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, cmd %d, value %d\n", msg->type, msg->cmd, msg->value);

	switch (msg->type) {
	case MSG_BT_EVENT:
		auracast_bmr_bt_event_proc(msg);
		break;
	case MSG_MEDIA_EVENT:
		auracast_bmr_media_event_proc(msg);
		break;
	default:
		break;
	}
	return 0;
}


static uint32_t auracast_bmr_get_state(void)
{
	u32_t play_state = BTPLAYER_STATE_PLAYING;

	struct auracast_bmr_app_t *bmr = auracast_bmr_get_app();
	if(bmr && bmr->player_paused){
		play_state = BTPLAYER_STATE_PAUSED;
	}

	return play_state;
}





BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_AURACAST_BMR, BTPLAYER_BMR_PRIORITY, auracast_bmr_init, auracast_bmr_exit, auracast_bmr_proc_msg, auracast_bmr_get_state);


