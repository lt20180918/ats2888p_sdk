#ifndef __BTMGR_TWS_PAWR_H__
#define __BTMGR_TWS_PAWR_H__

enum TWS_SCAN_TYPE {
	TWS_SCAN_TYPE_DEFALT,
	TWS_SCAN_TYPE_SCAN_ONLY,
	TWS_SCAN_TYPE_SCAN_ADV,
};

enum TWS_ADV_TYPE {
	TWS_ADV_TYPE_DEFALT,
	TWS_ADV_TYPE_LOW_DUTY,
};



#define TWS_PAWR_START_SCAN_TIME		(6*1000)		/* 6s */
#define TWS_PAWR_START_ADV_TIME			(6*1000)		/* 6s */
#define TWS_PAWR_SCAN_REST_TIME			(50)		/* 50ms */
#define TWS_PAWR_ADV_REST_TIME			(50)		/* 50ms */


#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
#define TWS_PAWR_INTERVAL	  (24) // 30ms
#define TWS_PAWR_SUB_INTERVAL (6)  // 7.5ms
#define TWS_PAWR_RSP_DELAY	  (1)	// 1.25ms
#else
#define TWS_PAWR_INTERVAL	    40	// 50ms
#define TWS_PAWR_SUB_INTERVAL	16	// 20ms
#define TWS_PAWR_RSP_DELAY		9	// 11.25ms
#endif


enum BT_PAWR_VERSION_RECORD {
	PAWR_INTERNAL_VERSION_INVALID = 0x0000,
	PAWR_INTERNAL_VERSION_001	= (1 << 8 | 0x01), 
};

#define INTERNAL_SERIVCE_UUID   0xFAAF // Notice: Modification not allowed

#define INTERNAL_TWS_VER_BIS    PAWR_INTERNAL_VERSION_001 // Notice: Carefully modify

enum{
	PAWR_INTERNAL_CMD_TWS_VERSION =  1,
};


typedef struct{
	uint8_t tws_role;
	bt_addr_le_t tws_primary_addr;
	bt_addr_le_t tws_peer_addr;
}tws_pawr_info_t;



typedef struct{
	uint16_t scan_type :2;
	uint16_t adv_type :2;	
	uint16_t adv_status :1;
	uint16_t scan_status :1;
	uint16_t connected :1;
	uint16_t primary_addr_valid:1;
	uint16_t peer_addr_valid:1;

	uint32_t notify_feature;
	uint32_t filter_feature;

	union{
		struct {
			uint16_t req_search_unfilter_addr:1;
			uint16_t req_role_switch:1;
			uint16_t req_exit_tws:1;
			uint16_t req_reconnect_tws:1;
			uint16_t req_clear_pair_info:1;
			uint16_t req_deinit:1;
		};
		uint16_t user_request;
	};

	uint8_t switching_tws_role;

	tws_pawr_info_t tws_pawr_info;

	bt_manager_timer_id_t pawr_scan_restart_timer;
	bt_manager_timer_id_t pawr_adv_restart_timer;
	bt_manager_timer_id_t tws_event_timer;
	bt_manager_timer_id_t pair_duration_timer;

	bt_manager_timer_id_t reconnect_timer;
	
}tws_pawr_context_t;

tws_pawr_context_t* tws_pawr_get_context(void);


int tws_pawr_primary_vnd_data_handle(const uint8_t *buf, uint16_t len);
int tws_pawr_secondary_vnd_data_handle(const uint8_t *buf, uint16_t len);

int tws_pawr_ext_adv_send_packaged_data(bool internal_cmd, uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len);
int tws_pawr_ext_adv_send_unpackaged_data(char* cmd_data, uint8_t cmd_data_len);


int tws_pawr_send_internal_packaged_message(bool reply, uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len);
int tws_pawr_send_packaged_message(uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len);
int tws_pawr_protocol_sequence_reset(void);

int tws_pawr_send_unpackaged_message(char* cmd_data, uint8_t cmd_data_len);


int tws_pawr_init(void);
int tws_pawr_deinit(void);


int tws_pawr_proc(int event, void* extra, int extra_len);
int tws_pawr_event_callback(int event, void* extra, int extra_len);


#endif /*__BTMGR_TWS_PAWR_H__*/ 
