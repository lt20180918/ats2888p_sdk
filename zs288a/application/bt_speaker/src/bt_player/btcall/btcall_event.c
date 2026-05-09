/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt call status
 */
#include <msg_manager.h>
#include <thread_timer.h>
#include <media_player.h>
#include <audio_system.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stream.h>
#include "btcall.h"

#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#endif

#ifdef CONFIG_NV_APP
void nv_va_stop_session(void);
#endif

//extern uint16_t active_phone_handle;

static void _bt_call_hfp_disconnected(void)
{
	SYS_LOG_INF(" enter\n");
}

static void _bt_call_sco_connected(io_stream_t upload_stream)
{
	struct btcall_app_t *btcall = btcall_get_app();

	btcall->mic_mute = false;
	btcall->upload_stream = upload_stream;
	btcall->upload_stream_outer = upload_stream ? 1 : 0;
	btcall_start_play();
}

static void _bt_call_sco_disconnected(void)
{
	btcall_stop_play();
}


void btcall_bt_event_proc(struct app_msg *msg)
{
	struct btcall_app_t *btcall = btcall_get_app();
	struct bt_call_report *call_rep;
	struct bt_audio_report* rep;
	
	
	switch (msg->cmd) 
	{
//      case BT_TWS_CONNECTED:
//      {
//          //active_phone_handle = 0;
//          break;
//      }
        
		case BT_CALL_RING_STATR_EVENT:
		{
			call_rep = (struct bt_call_report *)(msg->ptr);		
			memset(btcall->ring_phone_num, 0, sizeof(btcall->ring_phone_num));
			strncpy(btcall->ring_phone_num, (uint8_t *)(call_rep + 1), strlen((uint8_t *)(call_rep + 1)));
			SYS_LOG_INF("ring_phone_num[%d]: %s",strlen((uint8_t *)(call_rep + 1)), btcall->ring_phone_num);
			bt_player_event_notify(BTPLAYER_EVENT_CALL_RING_START, btcall->ring_phone_num, strlen((uint8_t *)(call_rep + 1)));
			
			break;
		}
			
		case BT_CALL_RING_STOP_EVENT:
		{
			if((btcall->sco_established) //&& 
			//(btcall->incoming_config.BT_Call_Ring_Mode==BT_CALL_RING_MODE_LOCAL)
			)
			{
				SYS_LOG_INF("restart play.");
				btcall_stop_play();
				btcall_start_play();
			}
			bt_player_event_notify(BTPLAYER_EVENT_CALL_RING_STOP, NULL, 0);
			break;
		}
		case BT_CALL_DIALING:
		{
			//ui_event_notify(UI_EVENT_BT_CALL_OUTGOING, NULL, false);
		
			break;
		}
		case BT_CALL_INCOMING:
		{
			bt_player_event_notify(BTPLAYER_EVENT_CALL_INCOMING,NULL, 0);
		
			break;
		}
		case BT_CALL_ACTIVE:
		{	
			if(btcall->player != NULL)
			{
				media_player_set_hfp_connected(btcall->player, true);
			}
			break;
		}

		case BT_CALL_3WAYIN:
		{
			bt_player_event_notify(BTPLAYER_EVENT_CALL_3WAYIN, NULL, 0);
			break;
		}
		
		case BT_CALL_SIRI_MODE:
		{
			SYS_LOG_INF("siri_mode %d\n", btcall->siri_mode);
			break;
		}
		
		case BT_CALL_ENDED:
		{
			break;
		}

		case BT_HFP_DISCONNECTED:
		{
		    btcall->need_resume_play = 0;
			_bt_call_hfp_disconnected();
			break;
		}

		case BT_VOLUME_VALUE:
		{
			struct bt_manager_volume_report *rep =
				(struct bt_manager_volume_report *)msg->ptr;
	
			if (BT_AUDIO_STREAM_BR_CALL != rep->stream_source) {
				break;
			}
			btcall_volume_set(rep->volume, false);
			break;
		}	

		case BT_BR_STREAM_START:
		{
			io_stream_t upload_stream = NULL;
			rep = (struct bt_audio_report*)msg->ptr;
			
			if(rep->audio_contexts != BT_AUDIO_CONTEXT_ASQT_TEST
				&& rep->audio_contexts != BT_AUDIO_CONTEXT_CONVERSATIONAL){
				break;
			}
			btcall_handle_enable(msg->ptr);
		
			if(rep->audio_contexts == BT_AUDIO_CONTEXT_ASQT_TEST){
				struct hfp_msg_data {
					struct bt_audio_report audio_rep;
					io_stream_t zero_stream;
				};
				struct hfp_msg_data* param = (struct hfp_msg_data*)msg->ptr;
				upload_stream = param->zero_stream;
			}

			btcall->sco_established = 1;

			_bt_call_sco_connected(upload_stream);
			break;
		}
		
		case BT_BR_STREAM_STOP:
		{
			rep = (struct bt_audio_report*)msg->ptr;
			if(rep->audio_contexts != BT_AUDIO_CONTEXT_ASQT_TEST
				&& rep->audio_contexts != BT_AUDIO_CONTEXT_CONVERSATIONAL){
				break;
			}		
		    _bt_call_sco_disconnected();
			btcall->sco_established = 0;

		#ifdef CONFIG_NV_APP
			nv_va_stop_session();
		#endif
			break;
		}

		default:
			break;
	}
	
}

#ifdef CONFIG_TOOL
#include <dsp_hal_system.h>
#include <acts_ringbuf.h>

void btcall_process_sys_cmd(struct btcall_app_t *btcall)
{
	if (btcall->aadt_session_set.system_cmd_session && acts_ringbuf_length(btcall->aadt_session_set.system_cmd_session) > 0) {
		struct system_command recv_sys_cmd;
		if (acts_ringbuf_get(btcall->aadt_session_set.system_cmd_session, &recv_sys_cmd, SYS_COMMAND_HEADER_SIZE) > 0) {
			printf("recv sys cmd:%d,size:%d\n", recv_sys_cmd.id, recv_sys_cmd.size);
			if (recv_sys_cmd.size > 0) {
				if (acts_ringbuf_get(btcall->aadt_session_set.system_cmd_session, recv_sys_cmd.data, recv_sys_cmd.size) <= 0) {
					acts_ringbuf_drop_all(btcall->aadt_session_set.system_cmd_session);
					return;
				}
			}
			switch (recv_sys_cmd.id) {
			case SYS_CMD_ID_VOL_SET_LEVEL:
				//if (recv_sys_cmd.lib_type == 2) /*only voice downstream valid*/
				{
					int level = recv_sys_cmd.data[0];
					if (level < 0) {
						printk("error:volume level < 0\n");
						break;
					}
					btcall_volume_set(level, false);
				}
				break;

			case SYS_CMD_ID_VOL_SET_MAX:
				//if (recv_sys_cmd.lib_type == 2) /*only voice downstream valid*/
				{
					if (btcall->player) {
						int max_level = recv_sys_cmd.data[0];
						media_player_set_volume_max_level_playback(btcall->player, max_level);
					}
				}
				break;

			case SYS_CMD_ID_ADC_GAIN_SET_DB:
				if (recv_sys_cmd.lib_type == 1) /*only voice upstream valid*/
				{
					if (btcall->player) {
						int adc_gain = recv_sys_cmd.data[0];
						audio_system_set_microphone_volume(AUDIO_STREAM_VOICE, adc_gain);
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
