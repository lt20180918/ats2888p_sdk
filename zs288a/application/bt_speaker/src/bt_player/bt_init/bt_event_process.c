#define SYS_LOG_DOMAIN "bt aal impl"

#include <os_common_api.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <bt_player.h>
#include "app_defines.h"
#include <app_manager.h>
#include <power_manager.h>
#include <audio_policy.h>
#include <audio_system.h>
#include <volume_manager.h>
#include "bt_player_private.h"

static btplayer_mode_e _map_stream_type_to_mode(bt_audio_stream_e stream)
{
	switch(stream)
	{
		case BT_AUDIO_STREAM_NONE:
			return BTPLAYER_MODE_NONE;
		case BT_AUDIO_STREAM_BR_CALL:
			return BTPLAYER_MODE_BR_CALL;
		case BT_AUDIO_STREAM_BR_MUSIC:
			return BTPLAYER_MODE_BR_MUSIC;
		case BT_AUDIO_STREAM_LE_CALL:
		case BT_AUDIO_STREAM_LE_MUSIC:
		case BT_AUDIO_STREAM_LE_TWS:
			return BTPLAYER_MODE_LE_AUDIO;
		default:
			SYS_LOG_WRN("wrong stream type\n");
			return BTPLAYER_MODE_NONE;
	}
}

int bt_audio_switch_handle(struct bt_manager_stream_report* rep)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if(rep->handle && BT_AUDIO_STREAM_NONE == rep->stream){
		SYS_LOG_INF("phone paused, no react\n");
		return 0;
	}
	if(BT_AUDIO_STREAM_BR_CALL == rep->stream) {
		SYS_LOG_INF("drop btcall event\n");
	}

	/*no handle indicates that bt disconnected*/
	bt_audio_stream_e new_stream = (0 == rep->handle)? BT_AUDIO_STREAM_NONE : rep->stream;
	SYS_LOG_INF("rep->handle: %d\n", rep->handle);
	
	if(BT_AUDIO_STREAM_BR_CALL == new_stream) {
		/*do not support bt_call*/
		SYS_LOG_INF("bt_call not supported\n");
		return 0;
	}
	
	btplayer_mode_e new_bt_mode = _map_stream_type_to_mode(new_stream);
	
	SYS_LOG_INF("mode: last %d, cur %d, new %d", ctx->last_mode, ctx->cur_mode, new_bt_mode);

	if(BTPLAYER_MODE_BR_MUSIC == new_bt_mode && BTPLAYER_MODE_BR_MUSIC == btplayer_get_mode())
	{
		bt_player_event_notify(BTPLAYER_EVENT_PHONE_SWITCH, &rep->handle, sizeof(rep->handle));
	}
	else
	{
		bt_player_event_notify(BTPLAYER_EVENT_NEW_MODE_IN, &new_bt_mode, sizeof(btplayer_mode_e));
	}

    return 0;
}

void bt_tws_msg_process(struct bt_manager_tws_report* tws_msg)
{
	btplayer_context_t *ctx = btplayer_get_context();
	if(BTPLAYER_STATUS_INITED != ctx->state_flag){
		SYS_LOG_ERR("btplayer not init\n");
		return;
	}

	os_mutex_lock(&ctx->tws_msg_mutex, OS_FOREVER);

	/*sync receive*/
	if(ctx->tws_msg_buffer)
	{
		memcpy(ctx->tws_msg_buffer, tws_msg, sizeof(struct bt_manager_tws_report));
		ctx->tws_msg_buffer = NULL;

		os_sem_give(&ctx->tws_msg_sem);
	}
	/*async receive*/
	else if(ctx->tws_msg_cb)
	{
		ctx->tws_msg_cb(tws_msg);
		ctx->tws_msg_cb = NULL;
	}
	else{
		bt_player_event_notify(BTPLAYER_EVENT_TWS_MESSAGE, (void*)tws_msg, sizeof(struct bt_manager_tws_report));
	}

	os_mutex_unlock(&ctx->tws_msg_mutex);
}

int bt_request_high_preformance(void)
{
#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_set_level(SOC_DVFS_LEVEL_BR_FULL_PERFORMANCE, "btmanager");
#endif	
	return 0;
}


int bt_release_high_preformance(void)
{
#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_unset_level(SOC_DVFS_LEVEL_BR_FULL_PERFORMANCE, "btmanager");
#endif	
	return 0;
}


