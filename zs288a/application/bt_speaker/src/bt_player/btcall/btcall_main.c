/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt call main.
 */

#include "btcall.h"


static struct btcall_app_t *p_btcall_app;
int64_t btcall_exit_time = 0;

#ifdef CONFIG_TOOL
void _btcall_sys_cmd_process_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct btcall_app_t *btcall = btcall_get_app();
	extern void btcall_process_sys_cmd(struct btcall_app_t *btcall);
	btcall_process_sys_cmd(btcall);
}
#endif

static int _btcall_init(void)
{
	int ret = 0;

	if(bt_manager_hfp_get_status() == BT_CALL_STATUS_NONE) {
		SYS_LOG_WRN("not in calling.");
		btplayer_set_mode(BTPLAYER_LAST_MODE);
		return 0;
	}

	p_btcall_app = app_mem_malloc(sizeof(struct btcall_app_t));
	if (!p_btcall_app) {
	    SYS_LOG_ERR("malloc fail!\n");
		ret = -ENOMEM;
		return ret;
	}
	sys_wakelock_lock(STANDBY_NORMAL);
	SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	audio_system_set_stream_volume(AUDIO_STREAM_VOICE, audio_system_get_stream_volume(AUDIO_STREAM_VOICE));	

#ifdef CONFIG_TOOL
	thread_timer_init(&p_btcall_app->sys_cmd_process_timer, _btcall_sys_cmd_process_handler, NULL);
	thread_timer_start(&p_btcall_app->sys_cmd_process_timer, 200, 50);
#endif

	SYS_LOG_INF("finished\n");
	return ret;
}

static int _btcall_exit(void)
{
	if (!p_btcall_app)
		goto exit;

	p_btcall_app->app_exiting 	= 1;

    thread_timer_stop(&p_btcall_app->sco_check_timer);
#ifdef CONFIG_TOOL
    thread_timer_stop(&p_btcall_app->sys_cmd_process_timer);
#endif

	btcall_stop_play();

    app_mem_free(p_btcall_app);
	p_btcall_app = NULL;
    btcall_exit_time = os_uptime_get();

	bt_player_event_notify(BTPLAYER_EVENT_CALL_RING_STOP, NULL, 0);
	sys_wakelock_unlock(STANDBY_NORMAL);
	SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
exit:
	SYS_LOG_INF(" finished \n");
	return 0;
}


static int btcall_proc_msg(struct app_msg *msg)
{
	uint32_t start_time, cost_time;

	start_time = k_cycle_get_32();
	SYS_LOG_INF("btcall. msg->type: %d, msg->cmd: %d\n",msg->type, msg->cmd);
	switch (msg->type) {
		case MSG_BT_EVENT:
		    btcall_bt_event_proc(msg);
			break;
		
		case MSG_MEDIA_EVENT:  //11
			btcall_media_event_proc(msg);
			break;
			
		default:
			SYS_LOG_DBG("error: 0x%x \n", msg->type);
			break;
	}
				
	cost_time = k_cyc_to_us_floor32(k_cycle_get_32() - start_time) ;
	if (cost_time > 5000) {
		printk("xxxx:(%s) msg.type:%d run %d us\n",__func__, msg->type, cost_time);
	}
	return 0;
}

typedef struct state_map
{
	u32_t bt_manager_call_state;
	u32_t main_ui_state;
}state_map_t;

static const state_map_t btcall_state_map[] = {
		{BT_CALL_STATUS_NONE, BTPLAYER_STATE_CALL_NONE},
		{BT_CALL_STATUS_INCOMING, BTPLAYER_STATE_CALL_INCOMING},
		{BT_CALL_STATUS_OUTGOING, BTPLAYER_STATE_CALL_OUTGOING},
		{BT_CALL_STATUS_ONGOING, BTPLAYER_STATE_CALL_ONGOING},
		{BT_CALL_STATUS_3WAYOUT, BTPLAYER_STATE_CALL_3WAYOUT},
		{BT_CALL_STATUS_3WAYHOLD, BTPLAYER_STATE_CALL_3WAYHOLD},
		{BT_CALL_STATUS_3WAYIN, BTPLAYER_STATE_CALL_3WAYIN},
		{BT_CALL_STATUS_SIRI, BTPLAYER_STATE_CALL_SIRI},
		{0xffffffff, 0},
};

static uint32_t _btcall_get_state(void)
{
	u32_t bt_manager_call_state = bt_manager_hfp_get_status();
	u32_t bt_call_state = 0;
	u32_t dev_type = 0;

	int index = 0;
	while(btcall_state_map[index].bt_manager_call_state != 0xffffffff)
	{
		if(btcall_state_map[index].bt_manager_call_state & bt_manager_call_state)
			bt_call_state |= btcall_state_map[index].main_ui_state;
		
		index++;
	}

	bt_call_state = (dev_type << 28) | bt_call_state;
	
	return bt_call_state;
}


struct btcall_app_t *btcall_get_app(void)
{
	return p_btcall_app;
}


BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_BR_CALL, BTPLAYER_BR_CALL_PRIORITY, _btcall_init, _btcall_exit, btcall_proc_msg, _btcall_get_state);


