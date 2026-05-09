/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "tws_bmr.h"
#include "broadcast.h"
#include "live.h"

static struct tws_bmr_app_t *p_bmr = NULL;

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

int bmr_sink_init(void)
{
	struct bt_manager_bmr_create_param param = {0};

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
	param.broadcast_name = broadcast_get_tws_broadcast_name();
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

	bt_manager_bmr_register_ext_adv_rx_cb(bmr_vnd_ext_rx);

	return bt_manager_bmr_start(&param);
}

static int bmr_sink_exit(void)
{
	bt_manager_bmr_stop();

	return 0;
}

static void bmr_clean_broad_dev(void)
{
	struct tws_bmr_app_t *bmr = tws_bmr_get_app();
	struct bmr_broad_dev *dev,*tmp;

	SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&bmr->broad_dev_list, dev, tmp, node) {
		SYS_LOG_INF("hdl:0x%x\n",dev->handle);
		sys_slist_find_and_remove(&bmr->broad_dev_list, &dev->node);
		mem_free(dev);
	}
}

static int _bmr_init(void)
{
	if (p_bmr) {
		return 0;
	}

	p_bmr = app_mem_malloc(sizeof(struct tws_bmr_app_t));
	if (!p_bmr) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
	memset(p_bmr, 0, sizeof(struct tws_bmr_app_t));
	
	live_enter_tws_mode();

	bmr_sink_init();

	bt_manager_br_disconnect_all_phones();

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_set_level(SOC_DVFS_LEVEL_FULL_PERFORMANCE, "bmr");
#endif
	karaoke_player_pause();
	karaoke_player_resume(TWS_PAWR_ROLE_SECONDARY);
	p_bmr->effect_type = app_tws_get_effect_type();

	SYS_LOG_INF("tws bmr init ok\n");
	return 0;
}

static int _bmr_exit(void)
{
	if (!p_bmr) {
		goto exit;
	}

	tws_bmr_stop_playback();
	tws_bmr_exit_playback();
	karaoke_player_pause();
	karaoke_player_resume(TWS_PAWR_ROLE_NONE);

	bmr_sink_exit();

	bmr_clean_broad_dev();
	app_mem_free(p_bmr);
	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);

	p_bmr = NULL;

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_unset_level(SOC_DVFS_LEVEL_FULL_PERFORMANCE, "bmr");
#endif

exit:
	live_exit_tws_mode();
	SYS_LOG_INF("tws bmr exit ok\n");
	return 0;
}

struct tws_bmr_app_t *tws_bmr_get_app(void)
{
	return p_bmr;
}

static int _bmr_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, cmd %d, value %d\n", msg->type, msg->cmd, msg->value);

	switch (msg->type) {
	case MSG_BT_EVENT:
		tws_bmr_bt_event_proc(msg);
		break;
	case MSG_MEDIA_EVENT:
		tws_bmr_media_event_proc(msg);
		break;
	default:
		break;
	}
	return 0;
}


static uint32_t _bmr_get_state(void)
{
	return 0;
}



BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_TWS_BMR, BTPLAYER_BMR_PRIORITY, _bmr_init, _bmr_exit, _bmr_proc_msg, _bmr_get_state);


