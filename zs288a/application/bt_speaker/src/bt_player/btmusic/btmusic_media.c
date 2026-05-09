/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt music media.
 */
#include "btmusic.h"
#include "media_mem.h"
#include <ringbuff_stream.h>
#include <dsp_hal.h>

uint8_t tool_aadt_connected = 0;

static void _bt_music_play_event_callback(u32_t event, void *data, u32_t len, void *user_data)
{
	SYS_LOG_INF("event %d\n", event);
	switch (event) {
	case PLAYBACK_EVENT_STOP_ERROR:
        if(tool_aadt_connected) {
            break;
        }
        send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);
		break;
	default:
		break;
	}
}

static io_stream_t _bt_music_a2dp_create_inputstream(void)
{
	int ret = 0;
	io_stream_t input_stream =
	    ringbuff_stream_create_ext(media_mem_get_cache_pool
				       (INPUT_PLAYBACK, AUDIO_STREAM_MUSIC),
				       media_mem_get_cache_pool_size
				       (INPUT_PLAYBACK, AUDIO_STREAM_MUSIC));

	if (!input_stream) {
		goto exit;
	}

	ret =
	    stream_open(input_stream,
			MODE_IN_OUT | MODE_READ_BLOCK | MODE_BLOCK_TIMEOUT);
	if (ret) {
		stream_destroy(input_stream);
		input_stream = NULL;
		goto exit;
	}

 exit:
	SYS_LOG_INF(" %p\n", input_stream);
	return input_stream;
}

int bt_music_start_play(void)
{
	media_init_param_t init_param;
    media_playback_param_t playback;
	io_stream_t input_stream = NULL;
	btmusic_app_t *btmusic = btmusic_get_app();
	//btplayer_context_t *ctx = btplayer_get_context();
#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
	media_freqpoint_energy_info_t freqpoint_energy_info;
#endif
	struct bt_audio_chan *chan = &btmusic->sink_chan;

	if (!btmusic)
		return -EINVAL;

	if (thread_timer_is_running(&btmusic->broadcast_switch_timer))
		thread_timer_stop(&btmusic->broadcast_switch_timer);

	if (auracast_bmr_sink_inited()) {
		//notify music start
		SYS_LOG_INF("notify music start\n");
		btplayer_auracast_bmr_to_bms();
		return 0;
	}

	if (btmusic->player) {
		if (btmusic->sink_stream) {
			SYS_LOG_INF("already open\n");
			return 0;
		}
		media_player_stop(btmusic->player);
		media_player_close(btmusic->player);
		os_sleep(200);
	}
	
	memset(&init_param, 0, sizeof(init_param));
    memset(&playback, 0, sizeof(playback));
    init_param.playback = &playback;
	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_MUSIC;
	init_param.event_notify_handle = _bt_music_play_event_callback;
	// init_param.support_tws = 1;
	init_param.dumpable = 1;


	//audio_system_set_output_sample_rate(48);
	//audio_system_set_output_sample_rate(chan_info.sample);

	playback.format = audio_codec_type_2_media_type(bt_manager_a2dp_get_format());
	input_stream = _bt_music_a2dp_create_inputstream();
	playback.sample_rate = bt_manager_a2dp_get_sample_rate();
	playback.input_stream = input_stream;
	playback.output_stream = NULL;
	playback.sample_bits = 32;

	if (audio_policy_get_out_audio_mode(init_param.stream_type) ==
	    AUDIO_MODE_STEREO) {
		playback.channels = 2;
	} else {
		playback.channels = 1;
	}

	btmusic->sink_stream = input_stream;

	//bt_manager_avrcp_sync_vol_to_remote(audio_system_get_stream_volume(AUDIO_STREAM_MUSIC));

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	btmusic->set_dvfs_level = SOC_DVFS_LEVEL_SINGLE_MUSIC;
#ifndef CONFIG_MUSIC_EFFECT
	btmusic->set_dvfs_level = SOC_DVFS_LEVEL_IDLE;
#endif
	btmusic->set_dvfs_level = SOC_DVFS_LEVEL_FULL_PERFORMANCE;
	soc_dvfs_set_level(btmusic->set_dvfs_level, APP_ID_BTMUSIC);
#endif

#ifdef CONFIG_MUSIC_EFFECT
	//init_param.music_effect_enable = 1;
	//memcpy(init_param.music_effect_name, "music.bin", sizeof("music.bin"));
#endif
	app_tws_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	broadcast_set_effect_type(MEDIA_EFFECT_SUB_TYPE_MUSIC);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_MUSIC), 1));

	btmusic->player = media_player_open(&init_param);
	if (!btmusic->player) {
		goto err_exit;
	}

	btmusic->media_opened = 1;
	bt_manager_br_sink_stream_set(chan, input_stream);
	media_player_fade_in(btmusic->player, 60);

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
	memset(&freqpoint_energy_info, 0x0, sizeof(freqpoint_energy_info));
	freqpoint_energy_info.num_points = 9;
	freqpoint_energy_info.values[0] = 64;
	freqpoint_energy_info.values[1] = 125;
	freqpoint_energy_info.values[2] = 250;
	freqpoint_energy_info.values[3] = 500;
	freqpoint_energy_info.values[4] = 1000;
	freqpoint_energy_info.values[5] = 2000;
	freqpoint_energy_info.values[6] = 4000;
	freqpoint_energy_info.values[7] = 8000;
	freqpoint_energy_info.values[8] = 16000;
	media_player_set_freqpoint_energy(btmusic->player,
					  &freqpoint_energy_info);
#endif

	//media_tool_init(&btmusic->aadt_session_set, btmusic->player, AUDIO_STREAM_MUSIC);

	SYS_LOG_INF(" %p\n", btmusic->player);
	media_player_play(btmusic->player);
	btmusic->playing = 1;

	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);	

	return 0;

 err_exit:
	if (input_stream) {
		stream_close(input_stream);
		stream_destroy(input_stream);
	}
#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	if (btmusic->set_dvfs_level) {
		soc_dvfs_unset_level(btmusic->set_dvfs_level, APP_ID_BTMUSIC);
		btmusic->set_dvfs_level = 0;
	}
#endif

	SYS_LOG_ERR("open failed\n");
	return -EINVAL;

}


int bt_music_handle_start(struct bt_audio_report *rep)
{
	return bt_music_start_play();
}

int bt_music_stop_play(void)
{
	btmusic_app_t *btmusic = btmusic_get_app();
	//btplayer_context_t *ctx = btplayer_get_context();

	if (!btmusic || !btmusic->media_opened)
		return -ENODEV;

	if (!btmusic->player)
		return -ENODEV;

    int fade_time = 60;
    if(btmusic->app_exiting) {
        fade_time = 10;
    }

	media_player_fade_out(btmusic->player, fade_time);

	/** reserve time to fade out*/
	os_sleep(fade_time + 30);

	bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);

	bt_manager_br_sink_stream_set(&btmusic->sink_chan, NULL);

	if (btmusic->sink_stream) {
		stream_close(btmusic->sink_stream);
	}

	media_player_stop(btmusic->player);

	media_player_close(btmusic->player);

	btmusic->media_opened = 0;

	btmusic->player = NULL;

	btmusic->playing = 0;

	if (btmusic->sink_stream) {
		stream_destroy(btmusic->sink_stream);
		btmusic->sink_stream = NULL;
	}

	//media_tool_exit(&btmusic->aadt_session_set);

	SYS_LOG_INF("%p ok\n", btmusic->player);

	btmusic->player = NULL;
	memset(&btmusic->sink_chan, 0, sizeof(struct bt_audio_chan));

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	if (btmusic->set_dvfs_level) {
		soc_dvfs_unset_level(btmusic->set_dvfs_level, APP_ID_BTMUSIC);
		btmusic->set_dvfs_level = 0;
	}
#endif
	if (auracast_bms_source_inited()) {
		thread_timer_start(&btmusic->broadcast_switch_timer, 5000, 0);
	}

	return 0;
}

int bt_music_handle_stop(struct bt_audio_report *rep)
{
	bt_music_stop_play();

	return 0;
}

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
int bt_music_a2dp_get_freqpoint_energy(media_freqpoint_energy_info_t * info)
{
	struct btmusic_app *btmusic = btmusic_get_app();

	if (!btmusic || !btmusic->media_opened)
		return -1;

	if (!btmusic->player)
		return -1;

	return media_player_get_freqpoint_energy(btmusic->player, info);
}
#endif

int btmusic_set_volume(int volume, bool set_to_bt)
{
	int vol = volume;

	u8_t max = audio_policy_get_max_volume(AUDIO_STREAM_MUSIC);

	if (volume > max) {		/*手机不触发最大最小音量提示音*/
		vol = max;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	} else if(volume < 0) {
		vol = 0;
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
	}

	SYS_LOG_INF("vol=%d/%d, sync=%d\n", vol, max, vol);
	vol = system_volume_set(AUDIO_STREAM_MUSIC, vol, false);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_MUSIC), 1));

	if(set_to_bt)
		bt_manager_avrcp_sync_vol_to_remote(vol);

	return 0;
}

int btmusic_handle_volume(bool up)
{
	u8_t max = audio_policy_get_max_volume(AUDIO_STREAM_MUSIC);
	int old_volume = system_volume_get(AUDIO_STREAM_MUSIC);
	int new_volume = old_volume;
	int notify_flag = 0;
	
	if(up) 
	{
		new_volume += 1; 
		if(new_volume > max){
			new_volume = max;
			notify_flag = 2;
		}
	}
	else
	{
		new_volume -= 1; 
		if(new_volume < 0){
			new_volume = 0;
			notify_flag = 1;
		}
	}
	
	system_volume_set(AUDIO_STREAM_MUSIC, new_volume, false);
	app_tws_pawr_send_volume(padv_volume_map(system_volume_get(AUDIO_STREAM_MUSIC), 1));
	bt_manager_avrcp_sync_vol_to_remote(new_volume);

	if(1 == notify_flag)
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MIN, NULL, 0);
	else if(2 == notify_flag)
		bt_player_event_notify(BTPLAYER_EVENT_VOLUME_MAX, NULL, 0);
	
	return 0;
}

