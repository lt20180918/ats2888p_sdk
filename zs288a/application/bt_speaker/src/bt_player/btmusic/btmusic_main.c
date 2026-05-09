/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt music app main.
 */

#include "btmusic.h"
#ifdef CONFIG_PROPERTY
#include "property_manager.h"
#endif
#include "bt_player.h"

static struct btmusic_app *p_btmusic_app;

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
static void btmusic_display_freqpoint_energy(struct thread_timer *ttimer,
					     void *expiry_fn_arg)
{
	media_freqpoint_energy_info_t temp_info;
	if (bt_music_a2dp_get_freqpoint_energy(&temp_info) == 0) {
		SYS_LOG_INF("fp energy:%x,%x,%x,%x,%x,%x,%x,%x,%x\n",
			    temp_info.values[0],
			    temp_info.values[1],
			    temp_info.values[2],
			    temp_info.values[3],
			    temp_info.values[4],
			    temp_info.values[5],
			    temp_info.values[6],
			    temp_info.values[7], temp_info.values[8]);
	}
}
#endif

void bt_music_delay_start(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	if (!p_btmusic_app || p_btmusic_app->player)
		return;

	bt_manager_a2dp_stream_restore();

	//fix music not play after enter btmusic;
	if(!p_btmusic_app->playing && auracast_bms_source_inited()){
		SYS_LOG_INF("notify music stop.\n");
		btplayer_auracast_bms_to_bmr();
	}
}

#ifdef CONFIG_TOOL
void _btmusic_sys_cmd_process_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	extern void btmusic_process_sys_cmd(struct btmusic_app *btmusic);
	btmusic_process_sys_cmd(p_btmusic_app);
}
#endif

static void btmusic_auracast_switch_handler(struct thread_timer *ttimer,
				   void *expiry_fn_arg){
	if (!p_btmusic_app) {
		return;
	}
	if(!p_btmusic_app->playing && auracast_bms_source_inited()){
		SYS_LOG_INF("notify music stop\n");
		btplayer_auracast_bms_to_bmr();
	}
}

static int _btmusic_init(void)
{
	int ret = 0;

	p_btmusic_app = app_mem_malloc(sizeof(struct btmusic_app));
	if (!p_btmusic_app) {
		SYS_LOG_ERR("malloc fail!\n");
		return -ENOMEM;
	}

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
	thread_timer_init(&p_btmusic_app->monitor_timer,
			  btmusic_display_freqpoint_energy, NULL);
	thread_timer_start(&p_btmusic_app->monitor_timer, 100, 100);
#endif

	thread_timer_init(&p_btmusic_app->play_timer, bt_music_delay_start,
			  NULL);
	thread_timer_start(&p_btmusic_app->play_timer, 800, 0);

#ifdef CONFIG_TOOL
	thread_timer_init(&p_btmusic_app->sys_cmd_process_timer, _btmusic_sys_cmd_process_handler, NULL);
	thread_timer_start(&p_btmusic_app->sys_cmd_process_timer, 200, 50);
#endif
	thread_timer_init(&p_btmusic_app->broadcast_switch_timer, btmusic_auracast_switch_handler, NULL);
	SYS_LOG_INF("init finished\n");

	/*****/
	//p_btmusic_app->playing = 1;
	/*****/
	return ret;
}

static int _btmusic_exit(void)
{
	btplayer_context_t *btplayer_ctx = btplayer_get_context();
	if (!p_btmusic_app || !btplayer_ctx)
		goto exit;

#ifdef CONFIG_BT_MUSIC_FREQPOINT_ENERGY_DEMO
	if (thread_timer_is_running(&p_btmusic_app->monitor_timer))
		thread_timer_stop(&p_btmusic_app->monitor_timer);
#endif

	if (thread_timer_is_running(&p_btmusic_app->play_timer))
		thread_timer_stop(&p_btmusic_app->play_timer);

#ifdef CONFIG_TOOL
	thread_timer_stop(&p_btmusic_app->sys_cmd_process_timer);
#endif

	p_btmusic_app->app_exiting = 1;
	int ret = bt_music_stop_play();

	if(0 == btplayer_ctx->poweroff_flag && 0 == ret){
		bt_manager_avrcp_pause();
	}

	if (thread_timer_is_running(&p_btmusic_app->broadcast_switch_timer))
		thread_timer_stop(&p_btmusic_app->broadcast_switch_timer);

	app_mem_free(p_btmusic_app);
	p_btmusic_app = NULL;

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

 exit:
	SYS_LOG_INF("exit finished\n");
	return 0;
}

static int btmusic_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, cmd %d, value %d\n", msg->type, msg->cmd, msg->value);
	SYS_LOG_INF("cur playing:%d\n",p_btmusic_app->playing);

	switch (msg->type) {
	case MSG_BT_EVENT:
		btmusic_bt_event_proc(msg);
		break;
		
	case MSG_MEDIA_EVENT:	
		btmusic_media_event_proc(msg);
		break;

	default:
		SYS_LOG_ERR("error: 0x%x!\n", msg->type);
		break;
	}
	return 0;
}

static uint32_t _btmusic_get_state(void)
{
	u32_t btmusic_state = BTPLAYER_STATE_PAUSED;
	
	btmusic_app_t *btmusic_context = btmusic_get_app();
	if(btmusic_context && btmusic_context->player){
		btmusic_state = BTPLAYER_STATE_PLAYING;
	}
	
	return btmusic_state;
}

struct btmusic_app *btmusic_get_app(void)
{
	return p_btmusic_app;
}

void btmusic_dump_app_data(void)
{
	print_buffer_lazy("btmusic", (void *)btmusic_get_app(),
					  sizeof(struct btmusic_app));
}

BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_BR_MUSIC, BTPLAYER_BR_MUSIC_PRIORITY, _btmusic_init, _btmusic_exit, btmusic_proc_msg, _btmusic_get_state);

