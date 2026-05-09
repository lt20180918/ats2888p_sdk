/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief le audio app event.
 */

#include "leaudio.h"
#include <acts_ringbuf.h>

struct dsp_share_cfg_s cis_dsp_share_cfg __in_section_unique(DSP_BT_SHARE_RAM);

void leaudio_set_share_info(bool enable, bool update)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (update) {
		if (leaudio->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("update\n");
		} else {
			return;
		}
	} else {
		if (leaudio->set_share_info_flag == 1 && enable) {
			SYS_LOG_INF("already\n");
			return;
		}
	}

	SYS_LOG_INF("enable %d", enable);
	memset(&cis_dsp_share_cfg, 0x0, sizeof(cis_dsp_share_cfg));
	cis_dsp_share_cfg.enable = enable;
	cis_dsp_share_cfg.share_type = DSP_PASSTHROUGH_CIS;
	cis_dsp_share_cfg.num_handles = 1;
	if (enable) {
		SYS_LOG_INF("cis_share_info %p,%p,%p,%p,%p", 
            leaudio->cis_share_info.recvbuf, 
            leaudio->cis_share_info.recv_report_buf,
            leaudio->cis_share_info.sendbuf,
			leaudio->cis_share_info.send_report_buf,
			leaudio->iso_trigger_info_buf);

		cis_dsp_share_cfg.iso_share_inf.recvbuf = (void *)mcu_to_btmcu_address((uint32_t)leaudio->cis_share_info.recvbuf, 0);
		cis_dsp_share_cfg.iso_share_inf.sendbuf = (void *)mcu_to_btmcu_address((uint32_t)leaudio->cis_share_info.sendbuf, 0);
#ifdef ENABLE_ANCHOR_POINT_INTR
		cis_dsp_share_cfg.iso_share_inf.recv_trigger_info = (void *)mcu_to_btmcu_address((uint32_t)leaudio->iso_trigger_info_buf, 0);
#else
		cis_dsp_share_cfg.iso_share_inf.recv_report_buf = (void *)mcu_to_btmcu_address((uint32_t)leaudio->cis_share_info.recv_report_buf, 0);
		cis_dsp_share_cfg.iso_share_inf.send_report_buf = (void *)mcu_to_btmcu_address((uint32_t)leaudio->cis_share_info.send_report_buf, 0);
#endif

        cis_dsp_share_cfg.iso_link_cfg[0].iso_handle = leaudio->sink_audio_handle;
		cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_size = MAX_RECV_PKT_SIZE;

		cis_dsp_share_cfg.iso_link_cfg[0].recv_rpt_size = 32;
		cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_size = 32;

#ifdef ENABLE_ANCHOR_POINT_INTR
		cis_dsp_share_cfg.iso_link_cfg[0].anchor_point_intr_enable = 1;
#else
		cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_intr_enable = 0;
		//if (!leaudio->playback_player_run && leaudio->capture_player_run) {
		//	cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_intr_enable = 1;
		//}
		cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable = 0;//1;
		
		cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_bypass = 0;
		cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_bypass = 0;
		if (leaudio->playback_player) {
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable = 1;
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_rpt_enable = 1;
		} else {
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable = 0;
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_rpt_enable = 0;
		}
		if (leaudio->capture_player)
			cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_rpt_enable = 1;
		else
			cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_rpt_enable = 0;

		SYS_LOG_INF("flag:%d,%d,%d,%d\n", 
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_intr_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].send_rpt_intr_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].recv_pkt_rpt_enable,
			cis_dsp_share_cfg.iso_link_cfg[0].send_pkt_rpt_enable);
#endif
	}

	bt_manager_set_media_share_info(0, (uint8_t *)&cis_dsp_share_cfg, sizeof(cis_dsp_share_cfg));

	if (enable)
		leaudio->set_share_info_flag = 1;
	else
		leaudio->set_share_info_flag = 0;
}

#if 0
static void leaudio_set_share_info_delay_play_proc(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	SYS_LOG_INF("exec");
	leaudio_set_share_info(true, false);
}
#endif

void leaudio_restore(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *source_chan = &leaudio->source_chan;
	struct bt_audio_chan *sink_chan = &leaudio->sink_chan;
	int source_state, sink_state;

	SYS_LOG_INF("source_chan->handle:%d, sink_chan->handle:%d",source_chan->handle, sink_chan->handle);

	/* released or disconnected */
	if (!source_chan->handle && !sink_chan->handle) {
		return;
	}

	source_state = bt_manager_umr_stream_state(source_chan->handle,
					source_chan->id);
	sink_state = bt_manager_umr_stream_state(sink_chan->handle,
					sink_chan->id);

	/* both channels are stopped */
	if (source_state < BT_AUDIO_STREAM_ENABLED &&
	    sink_state < BT_AUDIO_STREAM_ENABLED) {
		return;
	}

	SYS_LOG_INF("\n");

	leaudio_init_capture();
	leaudio_init_playback();

	leaudio_set_share_info(true, false);

	if (sink_state == BT_AUDIO_STREAM_ENABLED) {
		leaudio_start_playback();
		leaudio->bt_sink_enabled = 1;
		bt_manager_umr_stream_start(&sink_chan, 1);
	}

	if (source_state == BT_AUDIO_STREAM_STARTED) {
		leaudio_start_capture();
		leaudio->bt_source_started = 1;
	}

	if (sink_state == BT_AUDIO_STREAM_STARTED) {
		leaudio_start_playback();
	}
}

#if 0
static void leaudio_tx_start(uint16_t handle, uint8_t id, uint16_t audio_handle)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (leaudio->adc_to_bt_started) {
		return;
	}

	if (leaudio->bt_source_started) {
		SYS_LOG_INF("adc_to_bt_started");
		leaudio->adc_to_bt_started = 1;
	}
}

static void leaudio_rx_start(uint16_t handle, uint8_t id, uint16_t audio_handle)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();

	if (leaudio->bt_to_dac_started) {
		return;
	}

	if (leaudio->bt_sink_enabled) {
		SYS_LOG_INF("bt_to_dac_started");
		leaudio->bt_to_dac_started = 1;
	}
}
#endif

static int leaudio_handle_config_qos(struct bt_audio_qos_configured *qos)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *chan;
	int dir;
	
	dir = bt_manager_umr_stream_dir(qos->handle, qos->id);

	if (dir == BT_AUDIO_DIR_SINK) {
		chan = &leaudio->sink_chan;
		chan->handle = qos->handle;
		chan->id = qos->id;
	} else if (dir == BT_AUDIO_DIR_SOURCE) {
		chan = &leaudio->source_chan;
		chan->handle = qos->handle;
		chan->id = qos->id;
	}

	SYS_LOG_INF("handle: %d, id: %d, dir: %d\n", qos->handle,
		qos->id, dir);

	return 0;
}

static int leaudio_handle_enable(struct bt_audio_report *rep)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *source_chan = &leaudio->source_chan;
	struct bt_audio_chan *sink_chan = &leaudio->sink_chan;

	/* context switch : call or others/music */
	SYS_LOG_INF("contexts %d", rep->audio_contexts);
	if (rep->audio_contexts & BT_AUDIO_CONTEXT_CALL) {
		SYS_LOG_INF("le audio call");
		leaudio->current_scene = SCENE_LE_CALL;
	} else {
		SYS_LOG_INF("le audio music");
		leaudio->current_scene = SCENE_LE_MUSIC;
	}

	if ((rep->handle == sink_chan->handle) &&
		(rep->id == sink_chan->id)) {
		SYS_LOG_INF("sink\n");
		leaudio_init_playback();
		leaudio_init_capture();

		leaudio_set_share_info(true, false);

		/* start playback earlier */
		leaudio_start_playback();
		leaudio->bt_sink_enabled = 1;

		bt_manager_umr_stream_start(&sink_chan, 1);
		return 0;
	}

	if ((rep->handle == source_chan->handle) &&
		(rep->id == source_chan->id)) {
		SYS_LOG_INF("source\n");
		leaudio_init_capture();
		leaudio_init_playback();

		leaudio_set_share_info(true, false);

		return 0;
	}

	return -EINVAL;
}

static int leaudio_handle_start(struct bt_audio_report *rep)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *source_chan = &leaudio->source_chan;

	if ((rep->handle == source_chan->handle) &&
		(rep->id == source_chan->id)) {
		leaudio_start_capture();
		leaudio->bt_source_started = 1;
		return 0;
	}

	return 0;
}

static int leaudio_handle_stop(struct bt_audio_report *rep)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *source_chan = &leaudio->source_chan;
	struct bt_audio_chan *sink_chan = &leaudio->sink_chan;

	if ((rep->handle == sink_chan->handle) &&
		(rep->id == sink_chan->id)) {
		leaudio_stop_playback();
	}

	if ((rep->handle == source_chan->handle) &&
		(rep->id == source_chan->id)) {
		leaudio->bt_source_started = 0;
		leaudio_stop_capture();
		return 0;
	}

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		SYS_LOG_INF("back to le audio music");
		leaudio->current_scene = SCENE_LE_MUSIC;
	}

	return 0;
}

static int leaudio_handle_disable(struct bt_audio_report *rep)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *sink_chan = &leaudio->sink_chan;

	if ((rep->handle == sink_chan->handle) &&
		(rep->id == sink_chan->id)) {
		leaudio->bt_sink_enabled = 0;
		bt_manager_umr_stream_stop(&sink_chan, 1);
	}

	return 0;
}

static int leaudio_handle_release(struct bt_audio_report *rep)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *source_chan = &leaudio->source_chan;
	struct bt_audio_chan *sink_chan = &leaudio->sink_chan;

	if ((rep->handle == sink_chan->handle) &&
		(rep->id == sink_chan->id)) {
		leaudio->bt_sink_enabled = 0;
		leaudio_stop_playback();
	}

	if ((rep->handle == source_chan->handle) &&
		(rep->id == source_chan->id)) {
		leaudio->bt_source_started = 0;
		leaudio_stop_capture();
	}

	if ((!leaudio->playback_player || !leaudio->playback_player_run)
		&& (!leaudio->capture_player || !leaudio->capture_player_run)) {
		leaudio_set_share_info(false, false);
		leaudio_exit_playback();
		leaudio_exit_capture();
	}

	if (!leaudio->playback_player || !leaudio->playback_player_run) {
		SYS_LOG_INF("back to le audio music");
		leaudio->current_scene = SCENE_LE_MUSIC;
	}

	return 0;
}

static int leaudio_restore_state(struct bt_audio_chan *chan)
{
	struct bt_audio_chan_info info;
	struct bt_audio_report rep;
	int state;
	int ret;

	ret = bt_manager_umr_stream_info(chan, &info);
	if (ret < 0) {
		return ret;
	}
		
	state = bt_manager_umr_stream_state(chan->handle, chan->id);
	if (state < 0) {
		return ret;
	}

	switch (state) {
	case BT_AUDIO_STREAM_ENABLED:
		rep.handle = chan->handle;
		rep.id = chan->id;
		rep.audio_contexts = info.contexts;
		leaudio_handle_enable(&rep);
		break;
	case BT_AUDIO_STREAM_STARTED:
		rep.handle = chan->handle;
		rep.id = chan->id;
		rep.audio_contexts = info.contexts;
		/* FIXME: sink_chan no need to stream_start again! */
		leaudio_handle_enable(&rep);
		leaudio_handle_start(&rep);
		break;
	default:
		break;
	}

	return 0;
}

static int leaudio_handle_restore(struct bt_audio_chan_restore *res)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_audio_chan *chan;
	struct bt_audio_chan_info info;	
	uint8_t source, sink;
	uint8_t i;
	int dir;

	if (!res) {
		SYS_LOG_ERR("NULL");
		return -EINVAL;
	}

	/* NOTICE: should be 0/1/2 */
	if (res->count > 2) {
		SYS_LOG_WRN("count: %d", res->count);
	}

	SYS_LOG_INF("\n");

	leaudio->bt_source_started = 0;
	leaudio_stop_capture();

	leaudio->bt_sink_enabled = 0;
	leaudio_stop_playback();

	if ((!leaudio->playback_player || !leaudio->playback_player_run)
		&& (!leaudio->capture_player || !leaudio->capture_player_run)) {
		leaudio_set_share_info(false, false);
		leaudio_exit_playback();
		leaudio_exit_capture();
	}

	leaudio->adc_to_bt_started = 0;
	leaudio->bt_to_dac_started = 0;

	memset(&leaudio->source_chan, 0, sizeof(struct bt_audio_chan));
	memset(&leaudio->sink_chan, 0, sizeof(struct bt_audio_chan));

	source = sink = 0;

	for (i = 0; i < res->count; i++) {
		chan = &res->chans[i];

		dir = bt_manager_umr_stream_dir(chan->handle, chan->id);
		bt_manager_umr_stream_info(chan, &info);

		if (dir == BT_AUDIO_DIR_SINK) {
			sink = 1;
			leaudio->sink_chan.handle = chan->handle;
			leaudio->sink_chan.id = chan->id;
			leaudio->sink_audio_handle = info.audio_handle;
			SYS_LOG_INF("sink_audio_handle :%d", leaudio->sink_audio_handle );

		} else if (dir == BT_AUDIO_DIR_SOURCE) {
			source = 1;
			leaudio->source_chan.handle = chan->handle;
			leaudio->source_chan.id = chan->id;
			leaudio->source_audio_handle = info.audio_handle;
			SYS_LOG_INF("source_audio_handle :%d", leaudio->source_audio_handle );
			
		}

		SYS_LOG_INF("handle: %d, id: %d, dir: %d\n", chan->handle,
			chan->id, dir);
	}

	if (source == 1) {
		SYS_LOG_INF("source\n");
		leaudio_restore_state(&leaudio->source_chan);
	}

	if (sink == 1) {
		SYS_LOG_INF("sink\n");
		leaudio_restore_state(&leaudio->sink_chan);
	}

	SYS_LOG_INF("done\n");

	return 0;
}

static int leaudio_handle_switch(void)
{
	return bt_manager_umr_stream_restore();
}

static void leaudio_handle_connect(uint16_t *handle)
{
	uint8_t type;

	/*
	 * validity check
	 */
	type = bt_manager_audio_get_type(*handle);
	if (type != BT_TYPE_LE) {
		SYS_LOG_ERR("type: %d\n", type);
		return;
	}
}

static void leaudio_handle_disconnect(uint16_t *handle)
{
	struct leaudio_app_t *leaudio = leaudio_get_app();
	uint16_t le_handle;

	/*
	 * validity check: filter other connections
	 */
	if (leaudio->source_chan.handle != 0) {
		le_handle = leaudio->source_chan.handle;
	} else if (leaudio->sink_chan.handle != 0) {
		le_handle = leaudio->sink_chan.handle;
	} else {
		SYS_LOG_WRN("empty\n");
		return;
	}

	if (*handle != le_handle) {
		SYS_LOG_WRN("skip %d %d\n", *handle, le_handle);
		return;
	}

	leaudio->bt_source_started = 0;
	leaudio->adc_to_bt_started = 0;

	leaudio->bt_sink_enabled = 0;
	leaudio->bt_to_dac_started = 0;

	memset(&leaudio->source_chan, 0, sizeof(struct bt_audio_chan));
	memset(&leaudio->sink_chan, 0, sizeof(struct bt_audio_chan));
}

static int leaudio_handle_volume_mute(struct bt_volume_report *rep)
{
	SYS_LOG_INF("\n");

	//return audio_system_set_stream_mute(AUDIO_STREAM_LE_AUDIO_MUSIC, true);
	return 0;
}

static int leaudio_handle_volume_unmute(struct bt_volume_report *rep)
{
	SYS_LOG_INF("\n");

	//return audio_system_set_stream_mute(AUDIO_STREAM_LE_AUDIO_MUSIC, false);
	return 0;
}

static int leaudio_handle_mic_mute(struct bt_mic_report *rep)
{
	SYS_LOG_INF("\n");

	return audio_system_mute_microphone(1);
}

static int leaudio_handle_mic_unmute(struct bt_mic_report *rep)
{
	SYS_LOG_INF("\n");

	return audio_system_mute_microphone(0);
}

void leaudio_bt_event_proc(struct app_msg *msg)
{
	//struct leaudio_app_t *leaudio = leaudio_get_app();
	struct bt_manager_volume_report *rep = NULL;
	SYS_LOG_DBG("%d\n", msg->cmd);

	switch (msg->cmd) {
	case BT_CONNECTED:
		leaudio_handle_connect(msg->ptr);
		break;
	case BT_DISCONNECTED:
		leaudio_handle_disconnect(msg->ptr);
		break;
	case BT_UMR_CONFIG_QOS:
	{
		bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

		leaudio_handle_config_qos(msg->ptr);

		if (cfg_feature->sp_tws) {
			/* in order for dongle to choose a better synchronization playback timing point */
			//bt_manager_audio_notify_dongle_tws_peer_status();
		}
	}
		break;
	case BT_UMR_STREAM_ENABLE:
		leaudio_handle_enable(msg->ptr);
		break;
	case BT_UMR_STREAM_DISABLE:
		leaudio_handle_disable(msg->ptr);
		break;
	case BT_UMR_STREAM_START:
		leaudio_handle_start(msg->ptr);
		break;
	case BT_UMR_STREAM_STOP:
		leaudio_handle_stop(msg->ptr);
		break;
	case BT_UMR_STREAM_RELEASE:
		leaudio_handle_release(msg->ptr);
		break;
	case BT_UMR_STREAM_RESTORE:
		leaudio_handle_restore(msg->ptr);
		break;
	case BT_VOLUME_VALUE:
		rep = (struct bt_manager_volume_report *)msg->ptr;
		if (BT_AUDIO_STREAM_LE_CALL != rep->stream_source ||
			BT_AUDIO_STREAM_LE_MUSIC != rep->stream_source) {
				break;
			}
		
		leaudio_volume_set(rep->volume, false);
		break;
	case BT_VOLUME_MUTE:
		leaudio_handle_volume_mute(msg->ptr);
		break;
	case BT_VOLUME_UNMUTE:
		leaudio_handle_volume_unmute(msg->ptr);
		break;
	case BT_MIC_MUTE:
		leaudio_handle_mic_mute(msg->ptr);
		break;
	case BT_MIC_UNMUTE:
		leaudio_handle_mic_unmute(msg->ptr);
		break;

	case BT_AUDIO_SWITCH:
		leaudio_handle_switch();
		break;
#if 0
	case BT_REQ_RESTART_PLAY:
		leaudio_stop_capture();
		leaudio_stop_playback();

		if ((!leaudio->playback_player || !leaudio->playback_player_run)
			&& (!leaudio->capture_player || !leaudio->capture_player_run)) {
			leaudio_set_share_info(false, false);
			leaudio_exit_playback();
			leaudio_exit_capture();
		}

		leaudio_restore(NULL, NULL);
		break;
#endif
	default:
		break;
	}
}

#ifdef CONFIG_TOOL
#include <dsp_hal_system.h>
#include <acts_ringbuf.h>

void leaudio_process_sys_cmd(struct leaudio_app_t *leaudio)
{
	if (leaudio->aadt_session_set.system_cmd_session && acts_ringbuf_length(leaudio->aadt_session_set.system_cmd_session) > 0) {
		struct system_command recv_sys_cmd;
		if (acts_ringbuf_get(leaudio->aadt_session_set.system_cmd_session, &recv_sys_cmd, SYS_COMMAND_HEADER_SIZE) > 0) {
			printf("recv sys cmd:%d,size:%d\n", recv_sys_cmd.id, recv_sys_cmd.size);
			if (recv_sys_cmd.size > 0) {
				if (acts_ringbuf_get(leaudio->aadt_session_set.system_cmd_session, recv_sys_cmd.data, recv_sys_cmd.size) <= 0) {
					acts_ringbuf_drop_all(leaudio->aadt_session_set.system_cmd_session);
					return;
				}
			}
			switch (recv_sys_cmd.id) {
			case SYS_CMD_ID_VOL_SET_LEVEL:
				//if (recv_sys_cmd.lib_type == 0) /*only music valid*/
				{
					int level = recv_sys_cmd.data[0];
					if (level < 0) {
						printk("error:volume level < 0\n");
						break;
					}
					leaudio_volume_set(level, false);
				}
				break;

			case SYS_CMD_ID_VOL_SET_MAX:
				//if (recv_sys_cmd.lib_type == 0) /*only music valid*/
				{
					if (leaudio->playback_player) {
						int max_level = recv_sys_cmd.data[0];
						media_player_set_volume_max_level_playback(leaudio->playback_player, max_level);
					}
				}
				break;

			case SYS_CMD_ID_ADC_GAIN_SET_DB:
				if (recv_sys_cmd.lib_type == 1) /*only voice upstream valid*/
				{
					if (leaudio->capture_player) {
						int adc_gain = recv_sys_cmd.data[0];
						audio_system_set_microphone_volume(AUDIO_STREAM_LE_AUDIO_MUSIC, adc_gain);
					}
				}
				break;

			default:
				break;
			}
		}
	}
}
#endif
