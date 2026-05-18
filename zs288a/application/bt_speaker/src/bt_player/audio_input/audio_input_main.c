/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio_input app main.
 */

#include "audio_input.h"
//#include "app_config.h"    
#include <audio_hal.h>
#include <bt_player.h>
#include <audio_hal.h>


static struct audio_input_app_t *p_audio_input = NULL;

void audio_input_delay_resume(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	//printk("audio input timer\n");
	struct audio_input_app_t *audio_input = audio_input_get_app();
	if (audio_input->need_start_play) {
		audio_input_start_play();
		audio_input->need_start_play = 0;
	}
	if (audio_input->need_restart_play) {
		if (audio_input->player) {
			printk("restart audio input player\n");
			audio_input_stop_play();
			audio_input_start_play();
		}
		audio_input->need_restart_play = 0;
	}

#ifdef CONFIG_ATTACH_STREAM_TEST //only for local record test
	if (audio_input->attach_input_stream) {
		int len = stream_get_length(audio_input->attach_input_stream);
		if (len >= 64) {
			int32_t tem_buf[16];
			stream_read(audio_input->attach_input_stream, tem_buf, sizeof(tem_buf));
			printk("attach read:%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x\n",
				tem_buf[0],tem_buf[2],tem_buf[4],tem_buf[6],tem_buf[8],tem_buf[10],tem_buf[12],tem_buf[14]);
			len -= 64;
		}
		if (len > 0) {
			stream_flush(audio_input->attach_input_stream);
		}
	}
#endif
}

#ifdef CONFIG_TOOL
void _audio_input_sys_cmd_process_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct audio_input_app_t *audio_input = audio_input_get_app();
	extern void audio_input_process_sys_cmd(struct audio_input_app_t *audio_input);
	audio_input_process_sys_cmd(audio_input);
}
#endif

static void _audio_input_restore_play_state(btplayer_state_e init_play_state)
{
	if (init_play_state == BTPLAYER_STATE_PLAYING) {
		if (thread_timer_is_running(&p_audio_input->monitor_timer)) {
			thread_timer_stop(&p_audio_input->monitor_timer);
		}
		p_audio_input->need_start_play = 1;
		thread_timer_init(&p_audio_input->monitor_timer, audio_input_delay_resume, NULL);
		thread_timer_start(&p_audio_input->monitor_timer, 200, 50);

		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_START, NULL, 0);
	} else {
		bt_player_event_notify(BTPLAYER_EVENT_MEDIA_PAUSE, NULL, 0);
		if (auracast_bms_source_inited()) {
			btplayer_auracast_bms_to_bmr();
		}
	}
}

static int audio_input_i2srx_srd_callback(void *cb_data, uint32_t cmd, void *param)
{
	#define I2SGX_SRD_FS_CHANGE  (1 << 0)
	struct audio_input_app_t *audio_input = audio_input_get_app();
	if (I2SGX_SRD_FS_CHANGE == cmd) {
		uint8_t sample_rate_khz = *(uint8_t *)param;
		printk("i2s rx sr %d\n", sample_rate_khz);
		if (sample_rate_khz != audio_input->sample_rate_khz) {
			audio_input->sample_rate_khz = sample_rate_khz;
			printk("set restart audio input player\n");
			audio_input->need_restart_play = 1;
		}
	}
	return 0;
}

static int audio_input_spdif_srd_callback(void *cb_data, uint32_t cmd, void *param)
{
	#define SPDIFRX_SRD_FS_CHANGE  (1 << 0)
	struct audio_input_app_t *audio_input = audio_input_get_app();
	if (SPDIFRX_SRD_FS_CHANGE == cmd) {
		uint8_t sample_rate_khz = *(uint8_t *)param;
		printk("spdif rx sr %d\n", sample_rate_khz);
		if (sample_rate_khz != audio_input->sample_rate_khz) {
			audio_input->sample_rate_khz = sample_rate_khz;
			printk("set restart audio input player\n");
			audio_input->need_restart_play = 1;
    	}
	}
	return 0;
}

static void _audio_input_auracast_switch_handler(struct thread_timer *ttimer,
				   void *expiry_fn_arg){
	if (!p_audio_input) {
		return;
	}
	if(!p_audio_input->playing && auracast_bms_source_inited()){
		SYS_LOG_INF("notify linein music stop\n");
		btplayer_auracast_bms_to_bmr();
	}
}

static int _audio_input_init(void)
{
	if (p_audio_input)
		return 0;

	p_audio_input = app_mem_malloc(sizeof(struct audio_input_app_t));
	if (!p_audio_input) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
	
	memset(p_audio_input, 0, sizeof(struct audio_input_app_t));

#if 0
	p_audio_input->audio_input_mode = AUDIO_INPUT_MODE_SPDIF;
#endif

	p_audio_input->sample_rate_khz = SAMPLE_RATE_INPUT;

    if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_SPDIF) {
    	hal_ain_set_contrl_callback(AUDIO_CHANNEL_SPDIFRX, audio_input_spdif_srd_callback);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX, audio_input_i2srx_srd_callback);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX1) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX1, audio_input_i2srx_srd_callback);
    }

	_audio_input_restore_play_state(BTPLAYER_STATE_PLAYING); 

#ifdef CONFIG_TOOL
	thread_timer_init(&p_audio_input->sys_cmd_process_timer, _audio_input_sys_cmd_process_handler, NULL);
	thread_timer_start(&p_audio_input->sys_cmd_process_timer, 200, 50);
#endif
	thread_timer_init(&p_audio_input->broadcast_switch_timer, _audio_input_auracast_switch_handler, NULL);
	SYS_LOG_INF("ok\n");
	return 0;
}


static int _audio_input_exit(void)
{
	if (!p_audio_input)
		goto exit;

    if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_SPDIF) {
    	hal_ain_set_contrl_callback(AUDIO_CHANNEL_SPDIFRX, NULL);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX, NULL);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX1) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX1, NULL);
    }

	if (thread_timer_is_running(&p_audio_input->monitor_timer)){
		thread_timer_stop(&p_audio_input->monitor_timer);
	}

#ifdef CONFIG_TOOL
	thread_timer_stop(&p_audio_input->sys_cmd_process_timer);
#endif

	audio_input_stop_play();

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

	if (thread_timer_is_running(&p_audio_input->broadcast_switch_timer))
		thread_timer_stop(&p_audio_input->broadcast_switch_timer);

	app_mem_free(p_audio_input);

	p_audio_input = NULL;

exit:
	SYS_LOG_INF("exit finished\n");
	return 0;
}

static int _audio_input_proc_msg(struct app_msg *msg)
{
	SYS_LOG_INF("type %d, cmd %d, value %d\n", msg->type, msg->cmd, msg->value);

	switch (msg->type) {
		case MSG_MEDIA_EVENT:
			audio_input_media_event_proc(msg);
			break;

		case MSG_BT_EVENT:
			audio_input_bt_event_proc(msg);
			break;

		default:
			SYS_LOG_ERR("error: 0x%x!\n", msg->type);
			break;
		}

		return 0;
}


static uint32_t _audio_input_get_state(void)
{
	struct audio_input_app_t *audio_input_context = audio_input_get_app();
	u32_t audio_input_state = BTPLAYER_STATE_PAUSED;
	if(audio_input_context->playing)
		audio_input_state = BTPLAYER_STATE_PLAYING;

//	if(audio_input_context->karaoke_playing)
//		audio_input_state |= BTPLAYER_STATE_MIC_ON;
//	else
//		audio_input_state |= BTPLAYER_STATE_MIC_OFF;
		
	return audio_input_state;
}

struct audio_input_app_t *audio_input_get_app(void)
{
	return p_audio_input;
}


BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_LINE_IN, BTPLAYER_LINE_IN_PRIORITY, _audio_input_init, _audio_input_exit, _audio_input_proc_msg, _audio_input_get_state);


static int _audio_spdif_input_init(void)
{
	if (p_audio_input)
		return 0;

	p_audio_input = app_mem_malloc(sizeof(struct audio_input_app_t));
	if (!p_audio_input) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}
	
	memset(p_audio_input, 0, sizeof(struct audio_input_app_t));

#if 1
	p_audio_input->audio_input_mode = AUDIO_INPUT_MODE_SPDIF;
#endif

	p_audio_input->sample_rate_khz = SAMPLE_RATE_INPUT;

    if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_SPDIF) {
    	hal_ain_set_contrl_callback(AUDIO_CHANNEL_SPDIFRX, audio_input_spdif_srd_callback);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX, audio_input_i2srx_srd_callback);
    } else if(p_audio_input->audio_input_mode == AUDIO_INPUT_MODE_I2SRX1) {
        hal_ain_set_contrl_callback(AUDIO_CHANNEL_I2SRX1, audio_input_i2srx_srd_callback);
    }

	_audio_input_restore_play_state(BTPLAYER_STATE_PLAYING); 

#ifdef CONFIG_TOOL
	thread_timer_init(&p_audio_input->sys_cmd_process_timer, _audio_input_sys_cmd_process_handler, NULL);
	thread_timer_start(&p_audio_input->sys_cmd_process_timer, 200, 50);
#endif
	thread_timer_init(&p_audio_input->broadcast_switch_timer, _audio_input_auracast_switch_handler, NULL);
	SYS_LOG_INF("ok\n");
	return 0;
}

BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_SPDIF, BTPLAYER_SPDIF_PRIORITY, _audio_spdif_input_init, _audio_input_exit, _audio_input_proc_msg, _audio_input_get_state);

