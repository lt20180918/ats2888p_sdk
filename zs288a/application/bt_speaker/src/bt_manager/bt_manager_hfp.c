/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager a2dp profile.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"
#include <assert.h>

#include "btif_hfp.h"
enum {
	HFP_SIRI_STATE_DEACTIVE     = 0,
	HFP_SIRI_STATE_ACTIVE       = 1,
	HFP_SIRI_STATE_SEND_ACTIVE  = 2,	/* Send SIRI start command */
};

static bt_manager_hfp_ctx_t hfp_manager;

static int bt_manager_hfp_actived(bt_manager_dev_info_t * base_conn, uint8_t actived, uint8_t force);
static int bt_manager_hfp_set_state(bt_manager_dev_info_t *base_conn, uint8_t state);
static bt_status_t _bt_manager_hfp_adapter_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param);
bt_manager_dev_info_t * bt_manager_hfp_find_second_device(bt_manager_dev_info_t * base_conn);
static uint8_t bt_manager_hfp_is_alloc_sco();
void bt_manager_hfp_send_vendor_cmd(bt_manager_dev_info_t* dev);

void bt_manager_hfp_handle_vendor_cmd_rsp(bt_manager_dev_info_t* dev, char* cmd, char* value);

void bt_manager_hfp_handle_vendor_cmd_end(bt_manager_dev_info_t* dev);

bt_manager_hfp_ctx_t* bt_manager_get_hfp_context(void)
{
	return &hfp_manager;
}

static uint32_t _bt_manager_call_to_hfp_volume(uint32_t call_vol)
{
	uint32_t  hfp_vol = 0;
	if (call_vol == 0) {
		hfp_vol = 0;
	} else if (call_vol >= bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_CALL)) {
		hfp_vol = 0x0F;
	} else {
		hfp_vol = (call_vol * 0x10 / bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_CALL));
		if (hfp_vol == 0) {
			hfp_vol = 1;
		}
	}
	return hfp_vol;
}
static uint32_t _bt_manager_hfp_to_call_volume(uint32_t hfp_vol)
{
	uint32_t  call_vol = 0;
	if (hfp_vol == 0) {
		call_vol = 0;
	} else if (hfp_vol >= 0x0F) {
		call_vol = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_CALL);
	} else {
		call_vol = (hfp_vol + 1) * bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_CALL) / 0x10;

		if (call_vol == 0) {
	        call_vol = 1;
		}
	}
	return call_vol;
}

static void bt_manager_hfp_status_changed(bt_manager_dev_info_t* dev_info)
{
	if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
	{
		return;
	}
	bt_manager_timer_stop(dev_info->sco_disconnect_delay_timer);

	if (dev_info->sco_connected)
	{
		bt_manager_timer_restart(dev_info->sco_disconnect_delay_timer, 3000,0);
	}
}

void bt_manager_hfp_sco_disconnect_proc(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_dev_info_t *dev_info = (bt_manager_dev_info_t*)param;

    if (!dev_info){
        return;
    }

	bt_manager_timer_stop(dev_info->sco_disconnect_delay_timer);

    if (dev_info->hfp_status > BT_CALL_STATUS_NONE)
    {
        return;
    }

    if (!dev_info->sco_connected)
    {
        SYS_LOG_INF("0x%x sco disconnect", dev_info->hdl);
        return;
    }

    SYS_LOG_ERR("0x%x", dev_info->hdl);
    bt_manager_hfp_disconnect_sco(dev_info->hdl);
}

int bt_manager_hfp_set_hfp_status(uint16_t handle, uint32_t status)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(handle);

	if (!dev_info){
		return 0;
	}
	SYS_LOG_INF("hfp %d --> %d", dev_info->hfp_status,status);

	uint8_t hfp_last_status = dev_info->hfp_status;
	dev_info->hfp_status = status;

	if (hfp_last_status >= BT_CALL_STATUS_INCOMING &&
		status <= BT_CALL_STATUS_NONE)
	{
		/* 通话结束后如果 SCO 一段时间还未断开时, 小机再主动断开?
		 */
		bt_manager_hfp_status_changed(dev_info);
	}
	return 0;
}


int bt_manager_hfp_set_3way_status(uint16_t handle, uint32_t status)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(handle);

	if (!dev_info){
		return 0;
	}
	int last_3way_status = dev_info->hfp_3way_status;

	dev_info->hfp_3way_status = THREE_WAY_HOLD_EXIST;
	
	SYS_LOG_INF("hfp %d, 3way %d --> %d", dev_info->hfp_status, last_3way_status, dev_info->hfp_3way_status);

	return 0;
}


int bt_manager_hfp_set_siri_status(uint16_t handle, uint32_t status)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(handle);

	if (!dev_info){
		return 0;
	}
	SYS_LOG_INF("hfp siri %d --> %d", dev_info->hfp_siri_status,status);
	
	dev_info->hfp_siri_status = status;
	return 0;
}

int bt_manager_hfp_is_exist_3way(void)
{
    bt_manager_dev_info_t*  dev_info;

    dev_info = bt_manager_get_hfp_active_dev();

    if (dev_info == NULL)
    {
        return 0;
    }

    if (dev_info->hfp_status >= BT_CALL_STATUS_INCOMING)
    {
        bt_manager_dev_info_t*  another;
 
        if (dev_info->hfp_3way_status >= THREE_WAY_NEW_CALL_IN)
        {
            return 1;
        }

        another = bt_manager_get_hfp_second_dev();

        if (another != NULL &&
            another->hfp_status >= BT_CALL_STATUS_INCOMING)
        {
            return 2;
        }
    }

    return 0;
}




uint8_t string_to_num(uint8_t c){
	if(c >= '0' && c <= '9'){
		return c - '0';
	}else
		return 0;
}

//format like "20/11/30, 18:58:09"
//https://m2msupport.net/m2msupport/atcclk-clock/
int bt_hfp_set_time(uint8_t *time)
{
	uint8_t*tmp_str = strchr(time, '\"');
	if (tmp_str){
		tmp_str ++;  // remove double quotes
	}else{
		tmp_str = time;
	}

	struct bt_manager_rtc_report tm;
	tm.tm_year = 2000 + string_to_num(tmp_str[0])*10 + string_to_num(tmp_str[1]);
	tm.tm_mon = string_to_num(tmp_str[3])*10 + string_to_num(tmp_str[4]);
	tm.tm_mday = string_to_num(tmp_str[6])*10 + string_to_num(tmp_str[7]);

	if(tmp_str[9] == ' '){
		tm.tm_hour = string_to_num(tmp_str[10])*10 + string_to_num(tmp_str[11]);
		tm.tm_min = string_to_num(tmp_str[13])*10 + string_to_num(tmp_str[14]);
		tm.tm_sec = string_to_num(tmp_str[16])*10 + string_to_num(tmp_str[17]);
	}else if(tmp_str[9] >= '0' && tmp_str[9] <= '9'){
		tm.tm_hour = string_to_num(tmp_str[9])*10 + string_to_num(tmp_str[10]);
		tm.tm_min = string_to_num(tmp_str[12])*10 + string_to_num(tmp_str[13]);
		tm.tm_sec = string_to_num(tmp_str[15])*10 + string_to_num(tmp_str[16]);
	}

	SYS_LOG_INF("year %d mon %d dat %d hour %d min %d sec %d \n",
				 tm.tm_year, tm.tm_mon, tm.tm_mday,
				 tm.tm_hour,tm.tm_min,tm.tm_sec);

	int ret = bt_manager_aal_set_time(&tm);
	if (ret) {
		SYS_LOG_ERR("set time error ret=%d\n", ret);
		return -1;
	}
	return 0;
}


static int _bt_manager_hfp_stream_fake(uint16_t hdl, bool enable)
{
	struct bt_audio_report audio_rep;
	audio_rep.handle = hdl;
	audio_rep.id = BT_AUDIO_ENDPOINT_CALL;
	if (enable){
		audio_rep.audio_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL;
	}else{
		audio_rep.audio_contexts = 0;
	}
 	bt_manager_audio_stream_fake((void*)&audio_rep, sizeof(struct bt_audio_report));

	return 0;
}

static void _bt_manager_hfp_vr_handle(bt_manager_dev_info_t* dev_info, uint8_t state)
{
	struct bt_call_report rep;
	rep.handle = dev_info->hdl;
	rep.index = 1;
	SYS_LOG_INF("hfp siri state %d\n", state);
	if (state == HFP_SIRI_STATE_ACTIVE) {
		bt_manager_hfp_set_siri_status(dev_info->hdl, SIRI_RUNNING_STATE);
		bt_manager_event_notify(BT_CALL_SIRI_START, NULL, 0);
	} else if (state == HFP_SIRI_STATE_SEND_ACTIVE) {
		bt_manager_hfp_set_siri_status(dev_info->hdl, SIRI_START_STATE);
		/* start siri cmd send OK,just play tts */
		bt_manager_event_notify(BT_CALL_SIRI_START, NULL, 0);
	} else if (state == HFP_SIRI_STATE_DEACTIVE) {
		bt_manager_hfp_set_siri_status(dev_info->hdl, SIRI_INIT_STATE);
		bt_manager_event_notify(BT_CALL_SIRI_STOP, NULL, 0);
		bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));
	}

	if (dev_info->hfp_siri_status == SIRI_RUNNING_STATE){
		bt_manager_hfp_set_hfp_status(dev_info->hdl, BT_CALL_STATUS_SIRI);
		bt_manager_call_event(BTEV_CALL_SIRI_MODE, (void*)&rep, sizeof(struct bt_call_report));
	} else if (dev_info->hfp_siri_status == SIRI_INIT_STATE) {
		if (dev_info->hfp_status == BT_CALL_STATUS_SIRI){
			bt_manager_hfp_set_hfp_status(dev_info->hdl, BT_CALL_STATUS_NONE);
		}
	}
}



static int _bt_manager_hfp_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param)
{
	int ret = 0;
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	struct bt_call_report rep;
	struct bt_audio_report audio_rep;
	
	if (dev_info == NULL) {
		SYS_LOG_ERR("WARN!");
		return ret;
	}

	if(event != BTSRV_HFP_EVT_AUDIO_DATA_IND){
	    SYS_LOG_INF("hdl: 0x%x event: %s",dev_info->hdl,bt_manager_hfp_evt2str(event));
	}

	switch (event) {
	case BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND:
	{
		btsrv_hfp_evt_call_status_change_ind_t* call_status = (btsrv_hfp_evt_call_status_change_ind_t*)param;
		switch (call_status->call_status) {
		case BTSRV_HFP_CALL_STATUS_INCOMING:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_sync_origin_vol(hdl);
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_INCOMING);
			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_INCOMING, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_OUTGOING:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_sync_origin_vol(hdl);
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_OUTGOING);

			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_DIALING, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_ALERTED:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_sync_origin_vol(hdl);
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_OUTGOING);
			dev_info->hfp_only_sco = 0;
			bt_manager_call_event(BTEV_CALL_ALERTING, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_ACTIVE:
		{
			rep.handle = hdl;
			rep.index = 1;
			if (dev_info->hfp_state == BT_MANAGER_HFP_STATE_CALL_3WAYIN) {
				bt_manager_hfp_set_3way_status(hdl, THREE_WAY_HOLD_NOT_EXIST);
			}
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_ONGOING);
			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_ACTIVE, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}

		case BTSRV_HFP_CALL_STATUS_3WC_INCOMING:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_set_3way_status(hdl, THREE_WAY_NEW_CALL_IN);
			bt_manager_hfp_sync_origin_vol(hdl);
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_3WAYIN);
			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_3WAYIN, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_MULTIPARTY:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_set_3way_status(hdl, THREE_WAY_HOLD_EXIST);
			bt_manager_hfp_sync_origin_vol(hdl);
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_3WAYHOLD);
			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_3WAYHOLD, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_3WC_OUTGOING:
		{
			rep.handle = hdl;
			rep.index = 1;	
			bt_manager_hfp_sync_origin_vol(hdl);	
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_3WAYOUT);
			dev_info->hfp_only_sco = 0;
			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_call_event(BTEV_CALL_3WAYOUT, (void*)&rep, sizeof(struct bt_call_report));
			break;
		}
		case BTSRV_HFP_CALL_STATUS_IDLE:
		{
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);
			bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));

			_bt_manager_hfp_stream_fake(hdl, false);
			break;
		}
		default:
			break;
		}
		break;
	}
	case BTSRV_HFP_EVT_AUDIO_CONNECT_IND:
	{
		btsrv_hfp_evt_audio_connect_ind_t* ind = (btsrv_hfp_evt_audio_connect_ind_t*)param;
		if (ind->status != BT_STATUS_SUCCESS) {
			return -1;
		}
		uint8_t hfp_codec_id = ind->codec.codec;
		uint8_t hfp_sample_rate = ind->codec.sampling_rate;
		SYS_LOG_INF("codec_id %d sample_rate %d\n", hfp_codec_id, hfp_sample_rate);
		bt_manager_sco_set_codec_info(hdl, hfp_codec_id,hfp_sample_rate);
		bt_manager_hfp_sync_origin_vol(hdl);

		audio_rep.handle = hdl;
		audio_rep.id = BT_AUDIO_ENDPOINT_CALL;
		audio_rep.audio_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL;
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_ENABLE,(void*)&audio_rep, sizeof(struct bt_audio_report));
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_START,(void*)&audio_rep, sizeof(struct bt_audio_report));
		bt_manager_check_visual_mode();
		break;
	}
	case BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND:
	{
		audio_rep.handle = hdl;
		audio_rep.id = BT_AUDIO_ENDPOINT_CALL;
		audio_rep.audio_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL;
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP,(void*)&audio_rep, sizeof(struct bt_audio_report));
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_RELEASE,(void*)&audio_rep, sizeof(struct bt_audio_report));
		/**hfp_manager.only_sco == 0 means sco disconnect by switch sound source, not exit btcall app */
		if (dev_info->hfp_only_sco && (bt_manager_get_current_audio_stream() == BT_AUDIO_STREAM_BR_CALL)) {
			dev_info->hfp_only_sco = 0;

			if (dev_info->hfp_siri_status == SIRI_INIT_STATE){
				rep.handle = hdl;
				rep.index = 1;
				bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));
			}
			_bt_manager_hfp_stream_fake(hdl, false);
		}

		if (dev_info->hfp_siri_status != SIRI_INIT_STATE) {
			SYS_LOG_INF("hfp state:%d", dev_info->hfp_status);
			if (dev_info->hfp_status == BT_CALL_STATUS_SIRI){
				bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);
				rep.handle = hdl;
				rep.index = 1;
				bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));
			}
			bt_manager_hfp_set_siri_status(hdl, SIRI_INIT_STATE);
		}
		bt_manager_check_visual_mode();
		break;
	}
	default:
		break;
	}

	return ret;
}




int bt_manager_hfp_profile_start(void)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	btsrv_hfp_init_t init_param = {0};
	if (cfg_feature->sp_hfp_codec_negotiation) {
		init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_CODEC_NEGOIATION;
	}

	if (cfg_feature->sp_hfp_siri) {
		init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_RECOGNITION;
	}

	if (cfg_feature->sp_hfp_3way_call) {
		init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_THREEWAY_CALL;
	}

	if (cfg_feature->sp_hfp_vol_syn) {
		init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_VOLUME_CONTROL;
	}

	if (cfg_feature->sp_hfp_enable_nrec) {
		init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_ECNR;
	}

	init_param.codec_mask = BTSRV_HFP_CODEC_MASK_MSBC;

	return btif_hfp_start(&init_param, _bt_manager_hfp_adapter_callback);
}

int bt_manager_hfp_profile_stop(void)
{
	return btif_hfp_stop();
}

int bt_manager_hfp_get_time(void)
{
	bt_manager_dev_info_t* dev =  bt_manager_get_hfp_active_dev();
	if (!dev){
		SYS_LOG_INF("dev null");
		return 0;
	}
	
	return btif_hfp_send_vendor_cmd(dev->hdl, BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK | BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE,
						"AT+CCLK?", "CCLK");
}

int bt_manager_allow_sco_connect(bool allowed)
{
	hfp_manager.allow_sco = allowed ? 1 : 0;
	return 0;
}

int bt_manager_hfp_sync_vol_to_remote_by_addr(uint16_t hdl, uint32_t call_vol)
{
    uint32_t  hfp_vol;
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info;
	
    if (hdl)
	{
        dev_info = bt_manager_get_dev_info(hdl);
    }
	else
	{
        dev_info = bt_manager_get_hfp_active_dev();
    }

    if ((!dev_info) ||
		(dev_info->is_tws) ||
		(btif_tws_get_dev_role() == BTSRV_TWS_SLAVE))
    {
        return 0;
    }

    if (!dev_info->hfp_connected)
    {
        SYS_LOG_INF("dev no hf_connected\n");
        return 0;
    }

    if (cfg->hfp_origin_volume_sync_to_remote &&
		bt_manager_timer_is_running(dev_info->hfp_vol_to_remote_timer))
    {
        SYS_LOG_INF("hfp vol to remote pending\n");
        return 0;
    }

    if (call_vol <= bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_BR_CALL))
    {
        dev_info->bt_call_vol = call_vol;
    }
    else
    {
        dev_info->bt_call_vol = bt_manager_aal_get_volume(BT_AUDIO_STREAM_BR_CALL);
    }
	
    hfp_vol = _bt_manager_call_to_hfp_volume(call_vol);
    if (dev_info->hfp_remote_vol == hfp_vol)
    {
        return 0;
    }

    SYS_LOG_INF("hdl:0x%x,call_vol:%d, hfp_vol:%d",dev_info->hdl,call_vol,hfp_vol);
    dev_info->hfp_remote_vol = hfp_vol;
    bt_manager_save_dev_volume();
    return bt_manager_hfp_volume_control(1, (uint8_t)hfp_vol);
}

int bt_manager_hfp_sync_vol_to_remote(uint32_t call_vol)
{
	bt_manager_update_system_volume(BT_AUDIO_STREAM_BR_CALL, call_vol);
	return bt_manager_hfp_sync_vol_to_remote_by_addr(0, call_vol);
}


void bt_manager_hfp_sync_vol_to_local(uint16_t hdl, uint8_t call_vol)
{
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
    uint8_t  hfp_vol;
    bt_manager_dev_info_t * hfp_active_dev = bt_manager_get_hfp_active_dev();
    bool notify_app = true;

    if ((!dev_info) ||
		(dev_info->is_tws) ||
		(btif_tws_get_dev_role() == BTSRV_TWS_SLAVE))
    {
        return;
    }

    hfp_vol = (uint8_t)_bt_manager_call_to_hfp_volume(call_vol);
    dev_info->hfp_remote_vol = hfp_vol;
	
    if (cfg->hfp_origin_volume_sync_to_remote &&
		bt_manager_timer_is_running(dev_info->hfp_vol_to_remote_timer))
    {
        SYS_LOG_INF("hfp vol to remote pending\n");
        return;
    }

    dev_info->bt_call_vol = call_vol;
    bt_manager_save_dev_volume();	
    SYS_LOG_INF("call_vol:%d, hfp_vol:%d",call_vol,hfp_vol);

    /* no current HFP active device
     */
    if (hfp_active_dev && dev_info->hdl != hfp_active_dev->hdl)
    {
		SYS_LOG_INF("no active hfp dev\n");
        notify_app = false;
    }

    bt_manager_sync_volume_from_phone(&dev_info->addr, false, call_vol, false, notify_app);
}

void bt_manager_hfp_sync_origin_vol(uint16_t hdl)
{
    bt_manager_sync_ctrl_config_t * cfg =  bt_manager_get_sync_ctrl_config();
    bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);

    if ((!dev_info) || 
		(dev_info->is_tws) || 
		(btif_tws_get_dev_role() == BTSRV_TWS_SLAVE))
    {
        return;
    }

    if (cfg->hfp_origin_volume_sync_to_remote  == 0)
    {
        return;
    }
	SYS_LOG_INF("hdl:0x%x, bt_call_vol:%d\n",hdl, dev_info->bt_call_vol);
	
	bt_manager_timer_restart(dev_info->hfp_vol_to_remote_timer, cfg->hfp_origin_volume_sync_delay_ms,0);
}

void bt_manager_hfp_sync_origin_vol_proc(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_dev_info_t *dev_info = (bt_manager_dev_info_t*)param;

	if (!dev_info)
		return;

	SYS_LOG_INF("dev_info->hdl:0x%x,%d \n",dev_info->hdl,dev_info->bt_call_vol);

    bt_manager_hfp_sync_vol_to_remote_by_addr(dev_info->hdl, dev_info->bt_call_vol);
}


int bt_manager_hfp_init(void)
{
	memset(&hfp_manager, 0, sizeof(struct bt_manager_hfp_info_t));
	hfp_manager.allow_sco = 1;
	return 0;
}


/********************************************HFP Active device Manage*************************************/
typedef enum {
	BTSRV_SCO_STATE_INIT,
	BTSRV_SCO_STATE_PHONE,
	BTSRV_SCO_STATE_HFP,
	BTSRV_SCO_STATE_DISCONNECT,
} btsrv_sco_state;



static void bt_manager_hfp_call_status_cb(bt_manager_dev_info_t* conn, btsrv_hfp_evt_t event, void* param)
{
	bt_manager_dev_info_t *second_conn = bt_manager_hfp_find_second_device(conn);
	int other_dev_state = -1;
	bt_manager_dev_info_t *other_conn;
	uint8_t state = conn->hfp_state;

	if (!second_conn) {
		if (state == BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) {
			_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_AUDIO_CONNECT_IND, param);
		}
		_bt_manager_hfp_callback(conn->hdl, event, param);
	} else {
		if (conn == second_conn){
			other_conn = bt_manager_get_hfp_active_dev();
			if (!other_conn){
				SYS_LOG_INF("other_conn null");
				return;
			}
		}else{
			other_conn = second_conn;
		}
		other_dev_state = other_conn->hfp_state;
		btsrv_hfp_evt_call_status_change_ind_t call_chg_ind;

		switch (state) {
		case BT_MANAGER_HFP_STATE_INIT:
		case BT_MANAGER_HFP_STATE_LINKED:
			switch (other_dev_state) {
			case BT_MANAGER_HFP_STATE_INIT:
			case BT_MANAGER_HFP_STATE_LINKED:
				_bt_manager_hfp_callback(conn->hdl, event, param);
				break;
			case BT_MANAGER_HFP_STATE_CALL_INCOMING:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_INCOMING;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_OUTGOING;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_ALERTED:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_ALERTED;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_ONGOING:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_ACTIVE;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_SCO_ESTABLISHED:
			{
				btsrv_hfp_evt_audio_connect_ind_t audio_conn_ind;
				audio_conn_ind.codec.codec = other_conn->hfp_codec_id;
				audio_conn_ind.codec.sampling_rate = other_conn->hfp_sample_rate;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_AUDIO_CONNECT_IND, &audio_conn_ind);
			}
				break;
			case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
				_bt_manager_hfp_callback(other_conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			default:
				break;
			}
			break;
		case BT_MANAGER_HFP_STATE_CALL_INCOMING:
		case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
		case BT_MANAGER_HFP_STATE_CALL_ALERTED:
		{
			btsrv_hfp_evt_call_status_change_ind_t call_chg_ind;
			switch (other_dev_state) {
			case BT_MANAGER_HFP_STATE_INIT:
			case BT_MANAGER_HFP_STATE_LINKED:
				_bt_manager_hfp_callback(conn->hdl, event, param);
				break;
			case BT_MANAGER_HFP_STATE_CALL_INCOMING:
			case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
			case BT_MANAGER_HFP_STATE_CALL_ALERTED:
			case BT_MANAGER_HFP_STATE_CALL_ONGOING:
			case BT_MANAGER_HFP_STATE_SCO_ESTABLISHED: /* to do */
				if (state == BT_MANAGER_HFP_STATE_CALL_OUTCOMING || state == BT_MANAGER_HFP_STATE_CALL_ALERTED){
					call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_OUTGOING;
					_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				}
				else{
					call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
					_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				}
				break;
			case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			default:
				break;
			}
		}
			break;
		case BT_MANAGER_HFP_STATE_CALL_ONGOING:
		{
			btsrv_hfp_evt_call_status_change_ind_t call_chg_ind;
			switch (other_dev_state) {
			case BT_MANAGER_HFP_STATE_INIT:
			case BT_MANAGER_HFP_STATE_LINKED:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_ACTIVE;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_INCOMING:
			case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
			case BT_MANAGER_HFP_STATE_CALL_ALERTED:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_ONGOING:
			case BT_MANAGER_HFP_STATE_SCO_ESTABLISHED:	/* to do */

			case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND,&call_chg_ind);
				break;
			case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
				call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
				_bt_manager_hfp_callback(conn->hdl, BT_MANAGER_HFP_STATE_CALL_3WAYIN, &call_chg_ind);
				break;
			default:
				break;
			}
			break;
		}
		case BT_MANAGER_HFP_STATE_SCO_ESTABLISHED:
			if (conn != second_conn) {
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_AUDIO_CONNECT_IND, param);
			}
			break;
		case BT_MANAGER_HFP_STATE_SCO_RELEASED:	
			if (conn != second_conn) {
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND, param);
			}
			break;
		case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
		{
			btsrv_hfp_evt_call_status_change_ind_t call_chg_ind;
			call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_3WC_INCOMING;
			_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
		}
		case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
		{
			btsrv_hfp_evt_call_status_change_ind_t call_chg_ind;
			call_chg_ind.call_status = BTSRV_HFP_CALL_STATUS_MULTIPARTY;
			_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND, &call_chg_ind);
		}
			break;
		default:
			break;
		}

	}

	SYS_LOG_INF("event %d dev state %d second dev state %d\n", event, state, other_dev_state);
}



static bt_status_t _bt_manager_hfp_adapter_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param)
{
	int ret = 0;
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(hdl);
	struct bt_call_report rep;
	
	if (dev_info == NULL) {
		SYS_LOG_ERR("WARN! 0x%x event: %s ",hdl, bt_manager_hfp_evt2str(event));
		return ret;
	}

	if(event != BTSRV_HFP_EVT_AUDIO_DATA_IND){
	    SYS_LOG_INF("hdl: 0x%x event: %s",dev_info->hdl,bt_manager_hfp_evt2str(event));
	}

	switch (event) {
	case BTSRV_HFP_EVT_CONNECT_CFM:
	{
		btsrv_hfp_evt_connect_cfm_t* conn_cfm = (btsrv_hfp_evt_connect_cfm_t*)param;
		if (BT_STATUS_SUCCESS != conn_cfm->status) {
			break;
		}
		bt_manager_hfp_set_state(dev_info, BT_MANAGER_HFP_STATE_LINKED);
		dev_info->hfp_remote_vol = BT_MANAGER_INVALID_VOLUME;
		dev_info->hfp_connected = 1;
		btif_hfp_disable_nrec(hdl);
		if (btif_tws_get_dev_role() != BTSRV_TWS_SLAVE) {
			bt_manager_hfp_send_vendor_cmd(dev_info);
		}

		//to do :get dev num which connect hfp
		if (bt_manager_get_connected_dev_num() == 1) {
			bt_manager_event_notify(BT_HFP_CONNECTED, (void*)&hdl, sizeof(hdl));
		}
		bt_manager_paired_info_update();

		bt_manager_aal_request_high_preformance();
		bt_manager_notify_connected(dev_info);
		auto_reconnect_proc_link_event(BT_LINK_EV_HFP_CONNECTED, &dev_info->addr, 0);
		break;
	}
	case BTSRV_HFP_EVT_PHONE_NUMBER_IND:
	{
		bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
		if (dev_info != active_dev) {
			return 0;
		}

		dev_info->hfp_notify_phone_num = 1;
		rep.handle = hdl;
		rep.index = 1;
		rep.uri = param;
		bt_manager_call_event(BTEV_CALL_RING_STATR_EVENT,(void*)&rep,sizeof(rep));
		SYS_LOG_INF("hfp phone num %s \n", param);
		break;
	}
	case BTSRV_HFP_EVT_DISCONNECT_IND:
	{
		bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
		if (active_dev == dev_info) {
			rep.handle = hdl;
			rep.index = 1;
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_NONE);
			bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));
			_bt_manager_hfp_stream_fake(hdl, false);
		}

	    if (dev_info->hfp_connected) {
			bt_manager_timer_restart(dev_info->profile_disconnected_delay_timer, 2000, 0);
        }
		if (bt_manager_get_connected_dev_num() == 1) {
			bt_manager_event_notify(BT_HFP_DISCONNECTED, (void*)&hdl, sizeof(hdl));
		}
		dev_info->hfp_connected = 0;

		bt_manager_hfp_set_state(dev_info, BT_MANAGER_HFP_STATE_INIT);
		bt_manager_hfp_call_status_cb(dev_info, BTSRV_HFP_EVT_DISCONNECT_IND, BT_MANAGER_HFP_STATE_INIT);
		bt_manager_paired_info_update();
		auto_reconnect_proc_link_event(BT_LINK_EV_HFP_DISCONNECTED, &dev_info->addr, 0);
		break;
	}
	case BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND:
	{
		btsrv_hfp_evt_call_status_change_ind_t* call_status = (btsrv_hfp_evt_call_status_change_ind_t*)param;
		if (dev_info->hfp_status == BTSRV_HFP_CALL_STATUS_INCOMING && dev_info->hfp_notify_phone_num &&
			call_status->call_status != BTSRV_HFP_CALL_STATUS_INCOMING) {
			rep.handle = hdl;
			rep.index = 1;
			rep.uri = param;
			bt_manager_call_event(BTEV_CALL_RING_STOP_EVENT,(void*)&rep,sizeof(rep));
		}

		uint8_t state = BT_MANAGER_HFP_STATE_INIT;
		switch (call_status->call_status) {
			case BTSRV_HFP_CALL_STATUS_IDLE:
			{
				state = BT_MANAGER_HFP_STATE_LINKED;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_INCOMING:
			{
				state = BT_MANAGER_HFP_STATE_CALL_INCOMING;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_INCOMING_HOLD:
			{
				state = BT_MANAGER_HFP_STATE_CALL_HELD;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_OUTGOING:
			{
				state = BT_MANAGER_HFP_STATE_CALL_OUTCOMING;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_ALERTED:
			{
				bt_manager_hfp_set_state(dev_info, BT_MANAGER_HFP_STATE_CALL_ALERTED);
				bt_manager_hfp_call_status_cb(dev_info, event, param);
			}
			case BTSRV_HFP_CALL_STATUS_ACTIVE:
			{
				state = BT_MANAGER_HFP_STATE_CALL_ONGOING;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_3WC_INCOMING:
			{
				state = BT_MANAGER_HFP_STATE_CALL_3WAYIN;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_3WC_OUTGOING:
			{
				state = BT_MANAGER_HFP_STATE_CALL_3WAYIN;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_3WC_HOLD_ACTIVE:
			{
				state = BT_MANAGER_HFP_STATE_CALL_MULTIPARTY_HELD;
				break;
			}
			case BTSRV_HFP_CALL_STATUS_MULTIPARTY:
			{
				state = BT_MANAGER_HFP_STATE_CALL_MULTIPARTY;
				break;
			}
			default:
				break;
		}
		bt_manager_hfp_set_state(dev_info, state);
		bt_manager_hfp_call_status_cb(dev_info, event, param);
		break;
	}
#if 0
	case BTSRV_HFP_SCO:
	{
		if (hfp_manager.allow_sco) {
			dev_info->hfp_only_sco = 1;

			_bt_manager_hfp_stream_fake(hdl, true);
			bt_manager_update_phone_volume(hdl,0);
		}

		rep.handle = hdl;
		rep.index = 1;

		if (dev_info->hfp_siri_status == SIRI_START_STATE) {
			bt_manager_hfp_set_siri_status(hdl, SIRI_RUNNING_STATE);
            bt_manager_call_event(BTEV_CALL_SIRI_MODE, (void*)&rep, sizeof(struct bt_call_report));
		}

		if (dev_info->hfp_siri_status == SIRI_RUNNING_STATE) {
			bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_SIRI);
			bt_manager_call_event(BTEV_CALL_SIRI_MODE, (void*)&rep, sizeof(struct bt_call_report));
		}

		if (dev_info->hfp_siri_status == SIRI_INIT_STATE) {
			if (dev_info->hfp_status == BT_CALL_STATUS_NONE){
				SYS_LOG_INF("hfp Calling,  but no CIEV\n");
				bt_manager_hfp_set_hfp_status(hdl, BT_CALL_STATUS_ONGOING);
				bt_manager_call_event(BTEV_CALL_ACTIVE, (void*)&rep, sizeof(struct bt_call_report));
			}
		}
		break;
	}
#endif
	case BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_IND:
	{
		btsrv_hfp_evt_sync_speaker_gain_ind_t* speaker_volume = (btsrv_hfp_evt_sync_speaker_gain_ind_t*)param;
		bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
		if(!cfg_feature->sp_hfp_vol_syn){
			break;
		}
		uint32_t volume = speaker_volume->speaker_gain;

		SYS_LOG_INF("hfp volume change %d\n", volume);
		uint32_t pass_time = os_uptime_get_32() - dev_info->hfp_sco_connect_time;
		/* some phone may send volume sync event after sco connect. */
		/* we must drop these event to avoid volume conflict */
		/* To Do: do we have better solution?? */
		if ((dev_info->hfp_sco_connect_time && (pass_time < 500))
			|| (bt_manager_get_current_audio_stream() != BT_AUDIO_STREAM_BR_CALL)) {
			SYS_LOG_INF("drop volume sync event from phone\n");
			return ret;
		}
		uint32_t call_vol = _bt_manager_hfp_to_call_volume(volume);
		bt_manager_hfp_sync_vol_to_local(hdl, call_vol);
		break;
	}

	case BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM:
	{
		bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
		if (dev_info != active_dev) {
			return 0;
		}

		btsrv_hfp_evt_enable_voice_recognition_cfm_t* vr_cfm = (btsrv_hfp_evt_enable_voice_recognition_cfm_t*)param;
		if (vr_cfm->enable) {
			_bt_manager_hfp_vr_handle(dev_info, HFP_SIRI_STATE_ACTIVE);
		} else {
			_bt_manager_hfp_vr_handle(dev_info, HFP_SIRI_STATE_DEACTIVE);
		}
		break;
	}
	case BTSRV_HFP_EVT_VOICE_RECOGNITION_IND:
	{
		bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
		if (dev_info != active_dev) {
			return 0;
		}

		btsrv_hfp_evt_voice_recognition_ind_t* vr_ind = (btsrv_hfp_evt_voice_recognition_ind_t*)param;
		if (vr_ind->enable) {
			_bt_manager_hfp_vr_handle(dev_info, HFP_SIRI_STATE_ACTIVE);
		} else {
			_bt_manager_hfp_vr_handle(dev_info, HFP_SIRI_STATE_DEACTIVE);
		}
		break;
	}
	case BTSRV_HFP_EVT_AUDIO_CONNECT_REQUEST_IND:
	{
		return BT_STATUS_SUCCESS;
	}

	case BTSRV_HFP_EVT_AUDIO_CONNECT_IND:
	{
		btsrv_hfp_evt_audio_connect_ind_t* ind = (btsrv_hfp_evt_audio_connect_ind_t*)param;
		if (ind->status != BT_STATUS_SUCCESS) {
			return -1;
		}

		dev_info->sco_connected = 1;
		dev_info->hfp_sco_connect_time = os_uptime_get_32();
		bt_manager_sco_set_codec_info(hdl, ind->codec.codec,ind->codec.sampling_rate);

		bt_manager_hfp_set_state(dev_info, BT_MANAGER_HFP_STATE_SCO_ESTABLISHED);
		bt_manager_hfp_call_status_cb(dev_info, event, param);

		if (!bt_manager_hfp_is_alloc_sco()) {
			return btif_hfp_audio_disconnect(hdl);
		}

		bt_manager_dev_info_t* active_hfp_dev = bt_manager_get_hfp_active_dev();
		if (!active_hfp_dev){
			SYS_LOG_INF("active_hfp_dev null");
			break;
		}
		
		if (active_hfp_dev->hdl != hdl) {
			return btif_hfp_audio_disconnect(hdl);
		}

		break;
	}
	case BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND:
	{
		btsrv_hfp_evt_audio_disconnect_ind_t* ind = (btsrv_hfp_evt_audio_disconnect_ind_t*)param;
		if (ind->status != BT_STATUS_SUCCESS) {
			return -1;
		}

		dev_info->sco_connected = 0;
		dev_info->hfp_sco_connect_time = 0;
		bt_manager_hfp_set_state(dev_info, BT_MANAGER_HFP_STATE_SCO_RELEASED);
		bt_manager_hfp_call_status_cb(dev_info, event, param);
		break;
	}

	case BTSRV_HFP_EVT_AUDIO_DATA_IND:
		bt_manager_sco_callback(hdl, event, param);
		break;
	case BTSRV_HFP_EVT_VENDOR_CMD_CFM:
	{
		btsrv_hfp_evt_vendor_cmd_cfm_t* cmd_cfm = (btsrv_hfp_evt_vendor_cmd_cfm_t*)param;
		SYS_LOG_INF("CMD: %s, s: %d", cmd_cfm->cmd, cmd_cfm->status);

		bt_manager_hfp_handle_vendor_cmd_end(dev_info);
		break;
	}
	case BTSRV_HFP_EVT_VENDOR_CMD_RSP_IND:
	{
		btsrv_hfp_evt_vendor_cmd_rsp_ind* rsp = (btsrv_hfp_evt_vendor_cmd_rsp_ind*)param;
		bt_manager_hfp_handle_vendor_cmd_rsp(dev_info, rsp->rsp_perfix, rsp->value);
		break;
	}
	default:
		break;
	}

	return ret;
}




static uint8_t bt_manager_hfp_is_alloc_sco()
{
	return hfp_manager.allow_sco;
}

bt_manager_dev_info_t * bt_manager_hfp_find_device(bt_manager_dev_info_t * base_conn)
{
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].acl_connected && (&bt_manager->dev[i] == base_conn)) {
			return base_conn;
		}
	}
	return NULL;
}

bt_manager_dev_info_t * bt_manager_hfp_find_second_device(bt_manager_dev_info_t * base_conn)
{
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].acl_connected && (&bt_manager->dev[i] != base_conn)) {
			return &bt_manager->dev[i];
		}
	}
	return NULL;
}


static void bt_manager_soc_hfp_active_dev_change(bt_manager_dev_info_t *conn, bt_manager_dev_info_t *last_conn)
{
	if (last_conn) {
		/* Disconnect non-active phone sco */
		btif_hfp_audio_disconnect(last_conn->hdl);
	}
}



static int bt_manager_hfp_set_state(bt_manager_dev_info_t *base_conn, uint8_t state)
{
	bt_manager_dev_info_t *dev;
	int old_state;

	dev = bt_manager_hfp_find_device(base_conn);
	if (dev == NULL) {
		SYS_LOG_WRN("not connected??\n");
		return -ENODEV;
	}

	old_state = dev->hfp_state;
	dev->hfp_state = state;
	SYS_LOG_INF("hdl: %x HFP State: %d", dev->hdl,dev->hfp_state);
	if (state != old_state){
		base_conn->hfp_stack_status = state;
	}

	if ((old_state < BT_MANAGER_HFP_STATE_CALL_INCOMING || old_state > BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) &&
		(state >= BT_MANAGER_HFP_STATE_CALL_INCOMING && state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED))
		bt_manager_hfp_actived(base_conn, 1, 0);
	else if ((state < BT_MANAGER_HFP_STATE_CALL_INCOMING || state > BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) &&
		(old_state >= BT_MANAGER_HFP_STATE_CALL_INCOMING && old_state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED))
		bt_manager_hfp_actived(base_conn, 0, 0);
	return 0;
}


static int bt_manager_hfp_active_dev_change(bt_manager_dev_info_t *conn, bt_manager_dev_info_t *last_conn)
{
	if (conn == bt_manager_get_hfp_active_dev()) {
#ifdef CONFIG_SUPPORT_TWS
		if(btsrv_rdm_get_dev_role() == BTSRV_TWS_MASTER){
			btsrv_tws_hfp_stop_call();
		}
#endif
		{
			struct bt_audio_report audio_rep;
			_bt_manager_hfp_stream_fake(conn->hdl, false);
			audio_rep.handle = conn->hdl;
			audio_rep.id = BT_AUDIO_ENDPOINT_CALL;
			audio_rep.audio_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL;
			bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP,(void*)&audio_rep, sizeof(struct bt_audio_report));
			bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_RELEASE,(void*)&audio_rep, sizeof(struct bt_audio_report));
		}
		int state = conn->hfp_state;
		int sco_state = conn->sco_state;

		if (!bt_manager_get_hfp_active_dev()) {
			if ((state >= BT_MANAGER_HFP_STATE_CALL_ONGOING && state <= BT_MANAGER_HFP_STATE_CALL_MULTIPARTY) ||
				(state >= BT_MANAGER_HFP_STATE_CALL_INCOMING &&  state <= BT_MANAGER_HFP_STATE_CALL_ALERTED &&
				sco_state == BTSRV_SCO_STATE_PHONE))
				if (bt_manager_hfp_is_alloc_sco()) {
					btif_hfp_audio_transfer(conn->hdl, BTSRV_HFP_AUDIO_TRANSFER_TO_HFP);
				}
		}else{
			bt_manager_soc_hfp_active_dev_change(conn, last_conn);

			if (sco_state != BTSRV_SCO_STATE_DISCONNECT) {
				btsrv_hfp_evt_audio_connect_ind_t audio_conn;
				audio_conn.codec.codec = conn->hfp_codec_id;
				audio_conn.codec.sampling_rate = conn->hfp_sample_rate;
				audio_conn.status = BT_STATUS_SUCCESS;
				_bt_manager_hfp_callback(conn->hdl, BTSRV_HFP_EVT_AUDIO_CONNECT_IND, &audio_conn);


#ifdef CONFIG_TWS
				struct bt_conn * sco_con = btsrv_rdm_get_sco_by_base_conn(conn);
				uint16_t sco_hdl = hostif_bt_conn_get_handle(sco_con) ;

				if ((btsrv_rdm_get_dev_role() == BTSRV_TWS_MASTER) &&
					btsrv_tws_snoop_conn_is_connected_by_hdl(sco_hdl,BT_CONN_TYPE_SCO))
				{
					SYS_LOG_INF("master Snoop is connected hdl 0x%x", sco_hdl);
					btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_HFP, BTSRV_SCO_CONNECTED);
				}
#endif
			}
		}
		bt_manager_dev_info_t *second_conn = bt_manager_get_hfp_second_dev();
		if(second_conn && second_conn->hfp_notify_phone_num){
			struct bt_call_report rep;
			rep.handle = second_conn->hdl;
			rep.index = 1;
			rep.uri = NULL;
			bt_manager_call_event(BTEV_CALL_RING_STOP_EVENT,(void*)&rep,sizeof(rep));
			SYS_LOG_INF("hfp phone stop\n");
			second_conn->hfp_notify_phone_num = 0;
		}
	}

	return 0;
}


static int bt_manager_hfp_actived(bt_manager_dev_info_t * base_conn, uint8_t actived, uint8_t force)
{
	bt_manager_dev_info_t *dev = NULL;
	bt_manager_dev_info_t *others;

	SYS_LOG_INF("base_conn: %p actived %d\n", base_conn, actived);
	/* active state may update during connect  */
	dev = bt_manager_hfp_find_device(base_conn);
	if (dev == NULL) {
		SYS_LOG_WRN("Not phone or not connected");
		return -ENODEV;
	} else {
		SYS_LOG_INF("Hfp active hdl 0x%x actived %d", dev->hdl, actived);
	}

	others = bt_manager_hfp_find_second_device(base_conn);
	if (!others) {
		if (actived) {
			dev->hfp_active_state = BT_HFP_DEV_ACTIVED;
		} else {
			dev->hfp_active_state = BT_HFP_DEV_DEACTIVE;
		}
#ifdef CONFIG_TWS
		btsrv_tws_sync_info_type(dev->base_conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_JUST_SNOOP_SYNC_INFO);
#endif
		return 0;
	}

	SYS_LOG_INF("dev 0x%x hfp_active_state %d state %d", dev->hdl, dev->hfp_active_state, dev->hfp_state);
	SYS_LOG_INF("others 0x%x hfp_active_state %d state %d", others->hdl, others->hfp_active_state, others->hfp_state);

	/* double phone
	 * improve: we can call back to upper layer with dev active state,
	 * upper layer decide how change active state.
	 */

	if (actived) {
		if ((dev->hfp_state >= BT_MANAGER_HFP_STATE_CALL_INCOMING
			&& dev->hfp_state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) || force){
			if (others->hfp_active_state == BT_HFP_DEV_ACTIVED && (others->hfp_state >= BT_MANAGER_HFP_STATE_CALL_INCOMING
				&& others->hfp_state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) && !force) {
				dev->hfp_active_state = BT_HFP_DEV_ACTIVE_PENDING;
			} else {
				if (dev->hfp_active_state != BT_HFP_DEV_ACTIVED) {
					dev->hfp_active_state = BT_HFP_DEV_ACTIVED;
					if (others->hfp_state >= BT_MANAGER_HFP_STATE_CALL_INCOMING
						&& others->hfp_state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED) {
						others->hfp_active_state = BT_HFP_DEV_ACTIVE_PENDING;
					} else {
						others->hfp_active_state = BT_HFP_DEV_DEACTIVE;
					}
					if (others->hfp_state >= BT_MANAGER_HFP_STATE_CALL_INCOMING &&
						others->hfp_state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED){
						bt_manager_hfp_active_dev_change(dev, others);
					}
				}
			}
		}
	} else {
		if (others->hfp_active_state == BT_HFP_DEV_ACTIVED) {
			dev->hfp_active_state = BT_HFP_DEV_DEACTIVE;
		} else if (others->hfp_active_state == BT_HFP_DEV_ACTIVE_PENDING) {
			others->hfp_active_state = BT_HFP_DEV_ACTIVED;
			dev->hfp_active_state = BT_HFP_DEV_DEACTIVE;
			bt_manager_hfp_active_dev_change(dev, others);
		} else {
			if (dev->hfp_state != BT_MANAGER_HFP_STATE_INIT)
				dev->hfp_active_state = BT_HFP_DEV_ACTIVE_PENDING;
			else
				dev->hfp_active_state = BT_HFP_DEV_DEACTIVE;
		}
	}
#ifdef CONFIG_TWS
	btsrv_tws_sync_info_type(dev->base_conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_JUST_SNOOP_SYNC_INFO);
	btsrv_tws_sync_info_type(others->base_conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_JUST_SNOOP_SYNC_INFO);
	btsrv_event_notify(MSG_BTSRV_TWS, MSG_BTSRV_TWS_PHONE_ACTIVE_CHANGE, NULL);
#endif

	return 0;
}


int bt_manager_hfp_hf_switch_sound_source(void)
{
	bt_manager_dev_info_t *sco_conn = bt_manager_get_hfp_active_dev();
	bt_manager_dev_info_t *br_conn = bt_manager_get_hfp_active_dev();
	bt_manager_dev_info_t *second_conn = bt_manager_get_hfp_second_dev();
	int state;
	if(second_conn)
		state = second_conn->hfp_state;

	if (!br_conn)
		return -ESRCH;

	if (sco_conn) {
		if (second_conn && (state >= BT_MANAGER_HFP_STATE_CALL_INCOMING
			&& state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED)){
			bt_manager_hfp_actived(second_conn, 1, 1);
		}

		btif_hfp_audio_disconnect(sco_conn->hdl);
	} else {
		if (second_conn && (state >= BT_MANAGER_HFP_STATE_CALL_INCOMING
			&& state <= BT_MANAGER_HFP_STATE_SCO_ESTABLISHED)){
			bt_manager_hfp_actived(second_conn, 1, 1);
			return 0;
		}
		/* phone which has ring tone will creat sco buring incoming
		 * so we don't creat sco during incoming except for BTSRV_SCO_STATE_PHONE state
		 * this state means sco has been created before.
		 */
		int sco_state = br_conn->sco_state;
		int state = br_conn->hfp_state;

		if ((state >= BT_MANAGER_HFP_STATE_CALL_ONGOING && state <= BT_MANAGER_HFP_STATE_CALL_MULTIPARTY) ||
			(state >= BT_MANAGER_HFP_STATE_CALL_INCOMING &&  state <= BT_MANAGER_HFP_STATE_CALL_ALERTED &&
			sco_state == BTSRV_SCO_STATE_PHONE)) {
			if (bt_manager_hfp_is_alloc_sco()){
				btif_hfp_audio_transfer(br_conn->hdl, BTSRV_HFP_AUDIO_TRANSFER_TO_HFP);
			}
		}
	}

	return 0;
}

int bt_manager_hfp_hf_switch_active_dev(uint16_t handle)
{
	bt_manager_dev_info_t *actived_conn = bt_manager_get_hfp_active_dev();
	if (!actived_conn || !handle){
		return -1;
	}

	if (handle == actived_conn->hdl){
		SYS_LOG_WRN("phone: 0x%x actived", handle);
		return 0;
	}

	bt_manager_dev_info_t *second_conn = bt_manager_get_dev_info(handle);
	if (!second_conn)
		return -ESRCH;

	bt_manager_hfp_actived(second_conn, 1, 1);

	return 0;
}


int bt_manager_hfp_switch_sound_source(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();
	if (!dev)
		return -1;

	if (!bt_manager_hfp_check_atcmd_time(dev->hdl)) {
		return -1;
	}

	return bt_manager_hfp_hf_switch_sound_source();
}

int bt_manager_hfp_get_call_state(uint8_t active_call)
{
	bt_manager_dev_info_t *conn;

	if (active_call) {
		conn = bt_manager_get_hfp_active_dev();
	} else {
		conn = bt_manager_get_hfp_second_dev();
	}

	if (conn) {
		return conn->hfp_state;
	} else {
		return BT_MANAGER_HFP_STATE_INIT;
	}
}




