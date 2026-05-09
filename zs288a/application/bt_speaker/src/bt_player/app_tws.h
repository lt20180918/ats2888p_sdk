/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _APP_TWS_H_
#define _APP_TWS_H_


enum TWS_MODE {
	TWS_MODE_NONE = 0,
	TWS_MODE_BIS = 1,
	TWS_MODE_SNOOP = 2,
};

enum BT_PAWR_VERSION_RECORD {
	BT_PAWR_VERSION_INVALID = 0x0000,
	BT_PAWR_VERSION_001	= (TWS_MODE_BIS << 8 | 0x01), 
	BT_PAWR_VERSION_002	= (TWS_MODE_BIS << 8 | 0x02), 
	BT_PAWR_VERSION_003	= (TWS_MODE_SNOOP << 8 | 0x01), 
};

#define APP_TWS_MODE(ver) (ver>>8)

#define SERIVCE_UUID	0xFDDF // Notice: Modification not allowed


#define TWS_LOCAL_VER BT_PAWR_VERSION_002 // Notice: Carefully modify

#define TWS_VER_BIS BT_PAWR_VERSION_002 // Notice: Carefully modify


#define MIC_PRO_BIT  		(0)
#define VOCAL_REMOVE_BIT	(1<<0)

/*type of Party series private data*/
#define PAWR_DT_LIGHT 1
#define PAWR_DT_VOLUME 2
#define PAWR_DT_KEY 3
#define PAWR_DT_CMD 4
#define PAWR_DT_CMD_REPLY 5
#define PAWR_DT_MEDIA_VERSION 6
#define PAWR_DT_TWS_VERSION 0x0F
#define PAWR_DT_EXTEND_CMD 7
#define PAWR_DT_EFFECT_TYPE 8
#define PAWR_DT_MIC_EFFECT 9


//PAWR_DT_CMD
#define PAWR_CMD_ENTER_SNOOP_TWS	1
#define PAWR_CMD_ENTER_BIS_TWS		2
#define PAWR_CMD_EXIT_TWS		3
#define PAWR_CMD_POWER_OFF 		4
#define PAWR_CMD_EFFECT_TYPE	5
#define PAWR_CMD_STOP_BIS_ADV	6


#define SEND_BUF_LEN 30

typedef struct{
	uint8_t  seq_num;
	uint8_t  cmd_id;
	uint8_t  cmd_len;
	uint8_t  cmd_data[0];	
}__attribute__((packed))
ext_cmd_payload_t;


int app_tws_pawr_init(void);
int app_tws_pawr_deinit(void);
int app_tws_pawr_connected(void);
int app_tws_pawr_disconnected(void);
int app_tws_pawr_report_process(struct bt_manager_tws_report* tws_event);
int app_tws_pawr_raw_data_receive_process(uint8_t* buf, uint8_t len);

int app_tws_pawr_send_dt_cmd(uint8_t cmd);
int pawr_send_ext_cmd(uint8_t msg_cmd, uint8_t* payload, int payload_len);
int app_tws_pawr_send_dt_key_event(uint32_t key_event);
int app_tws_pawr_send_volume(uint8_t vol100);
void app_tws_set_effect_type(uint8_t type);
uint8_t app_tws_get_effect_type(void);
void app_tws_set_mic_effect(uint8_t type, bool enable);
int app_tws_pawr_send_mic_effect(void);

void app_tws_pawr_raw_data_send_process(uint8_t msg_cmd, uint8_t* payload, int payload_len);



#endif

