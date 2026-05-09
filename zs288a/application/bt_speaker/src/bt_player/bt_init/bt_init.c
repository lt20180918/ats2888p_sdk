/*
* Copyright (c) 2023 Actions Semiconductor Co., Ltd
*
* SPDX-License-Identifier: Apache-2.0
*/

#include <zephyr/logging/log.h>
#include <mem_manager.h>
#include <app_manager.h>
#include <srv_manager.h>
#include <msg_manager.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <tts_manager.h>
#include <media_type.h>
#include "bt_player_private.h"

#include "app_defines.h"
#include "ui_event.h"
#ifdef CONFIG_PROPERTY
#include <property_manager.h>
#endif

#include "app_tws.h"


extern int bt_audio_switch_handle(struct bt_manager_stream_report* rep);
extern void bt_tws_msg_process(struct bt_manager_tws_report* tws_msg);
extern void tws_reconnect_process(void);

void bt_manager_post_init_process(void)
{
	app_tws_pawr_init();

#ifdef CONFIG_BT_HFP_HF
	bt_manager_allow_sco_connect(false);
#endif

	bt_manager_br_start_reconnect();		//开机重连

	bt_le_audio_init(); 
	tws_reconnect_process();
#ifdef CONFIG_BT_BLE
	bt_manager_ble_init();
	sys_ble_advertise_init();				/*ble_advertisement_initilization*/
#endif
}

int bt_event_callback(uint8_t event, uint8_t* extra, uint32_t extra_len)
{
	if (BT_TWS_RAW_DATA != event){
		SYS_LOG_INF("Event:%d", event);
	}
	
	switch(event)
	{
		case BT_READY:
			send_msg_to_btplayer(MSG_BT_READY, event, NULL, 0);
			break;
	
		case BT_AUDIO_SWITCH:
			bt_audio_switch_handle((struct bt_manager_stream_report*)extra);
			break;

		case BT_CONNECTED:
		{
			bt_player_event_notify(BTPLAYER_EVENT_BT_CONNECT, NULL, 0);
			send_msg_to_btplayer(MSG_BT_EVENT, event, extra, extra_len);
			break;
		}

		case BT_DISCONNECTED:
		{
			//struct bt_manager_discon_report* rep = (struct bt_manager_discon_report*)extra;

			bt_player_event_notify(BTPLAYER_EVENT_BT_DISCONNECT, NULL, 0);

			send_msg_to_btplayer(MSG_BT_EVENT, event, extra, extra_len);
			break;
		}

		case BT_TWS_EVENT:	/*tws message*/
		{
			app_tws_pawr_report_process((struct bt_manager_tws_report* )extra);		
			bt_tws_msg_process((struct bt_manager_tws_report* )extra);
			break;
		}
			
		case BT_TWS_RAW_DATA:	/*tws RAW DATA*/
		{
			app_tws_pawr_raw_data_receive_process(extra, extra_len);
			break;
		}		
		case BT_TWS_CONNECTED:
		{
			app_tws_pawr_connected();
			break;
		}
		case BT_TWS_DISCONNECTED:
		{
			app_tws_pawr_disconnected();
			break;
		}

		case BT_MEDIA_UPDATE_ID3_INFO: //53
		{
			struct bt_manager_media_id3_info* info = (struct bt_manager_media_id3_info *)extra;
			SYS_LOG_INF("show ID3 INFO:hdl 0x%x, total %d\n", info->handle, info->num_of_item);
			int i;
			for(i = 0; i < info->num_of_item; i++){
				if (info->item[i].len && info->item[i].data){
					SYS_LOG_INF("id %d len %d, %s", info->item[i].id, info->item[i].len , info->item[i].data);
				}
			}
			break;
		}

		default:
			send_msg_to_btplayer(MSG_BT_EVENT, event, extra, extra_len);
			break;
	}

	return 0;
}


