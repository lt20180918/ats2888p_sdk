
#ifndef _BT_MANAGER_AUTO_RECONNECT_H
#define _BT_MANAGER_AUTO_RECONNECT_H


#define BTMGR_AUTOCONN_NUM					(3)


#define BT_MAX_AUTOCONN_DEV				3
#define BT_TRY_AUTOCONN_DEV				2
#define BT_BASE_DEFAULT_RECONNECT_TRY	3
#define BT_BASE_STARTUP_RECONNECT_TRY	3
#define BT_BASE_TIMEOUT_RECONNECT_TRY	15
#define BT_TWS_SLAVE_DISCONNECT_RETRY	10
#define BT_BASE_RECONNECT_INTERVAL		60
#define BT_PROFILE_RECONNECT_TRY		3
#define BT_PROFILE_RECONNECT_INTERVAL	30
#define BT_RECONNECT_PHONE_TIMEOUT      50
#define BT_RECONNECT_TWS_TIMEOUT        50





#define TWS_CONNECT_TRY_TIMES                   (5)
#define AUTOCONN_START_TIME						(100)	/* 100ms */
#define AUTOCONN_GET_NAME_TIME					(200)	/* 200ms */
#define AUTOCONN_WAIT_IDLE                      (500)   /* 500ms */
#define AUTOCONN_MASTER_DELAY					(2000)	/* 1000ms */
#define AUTOCONN_DELAY_TIME_MASK				(5000)	/* 5000ms */
#define AUTOCONN_TWS_DELAY_MASK			        (1000)	/* 2000ms */
#define AUTOCONN_TWS_WAIT_ROLE                  (3000)  /* 3000ms */
#define AUTOCONN_TWS_SEARCH_MODE_TIMEOUT        (3000)  /* 3000ms */
#define MONITOR_A2DP_TIMES						(8)
#define MONITOR_AVRCP_TIMES						(6)
#define MONITOR_AVRCP_CONNECT_INTERVAL			(3)
#define MONITOR_PRIFILE_INTERVEL				(1000)	/* 1000ms */

#define BT_SUPERVISION_TIMEOUT					(8000)		/* 8000*0.625ms = 5000ms */

enum {
	AUTOCONN_STATE_IDLE,
	AUTOCONN_STATE_TWS_CONNECTING,
	AUTOCONN_STATE_PHONE_CONNECTING,
	AUTOCONN_STATE_BASE_CONNECTING,
	AUTOCONN_STATE_BASE_CONNECTED,
	AUTOCONN_STATE_PROFILE_CONNETING,
    AUTOCONN_STATE_POWER_OFF,
    AUTOCONN_STATE_TWS_ROLE_CONFIRM,
	AUTOCONN_STATE_END,
};

enum {
	AUTOCONN_PROFILE_IDLE,
	AUTOCONN_PROFILE_HFP_CONNECTING,
	AUTOCONN_PROFILE_A2DP_CONNECTING,
	AUTOCONN_PROFILE_AVRCP_CONNECTING,
	AUTOCONN_PROFILE_HID_CONNECTING,
	AUTOCONN_PROFILE_CONNECTING_MAX,
};

enum {
	AUTOCONN_RECONNECT_CLEAR_ALL,
	AUTOCONN_RECONNECT_CLEAR_PHONE,
	AUTOCONN_RECONNECT_CLEAR_TWS,
};

enum stop_auto_reconnect_mode_e {
	STOP_AUTO_RECONNECT_NONE    = 0x00,
	/** Just phone device*/
	STOP_AUTO_RECONNECT_PHONE   = 0x01,
	/** Just tws device*/
	STOP_AUTO_RECONNECT_TWS     = 0x02,
	/** all device */
	STOP_AUTO_RECONNECT_ALL     = 0x03,
	/** Just for addr device*/
	STOP_AUTO_RECONNECT_BY_ADDR = 0x04,

	SYNC_AUTO_RECONNECT_STATUS  = 0x08,

};



enum BT_MANAGER_PROFILE
{
    BT_MANAGER_PROFILE_HFP   = 0x01,  // HFP_CONNECTED
    BT_MANAGER_PROFILE_A2DP  = 0x02,  // A2DP_CONNECTED
    BT_MANAGER_PROFILE_AVRCP = 0x04,  // AVRCP_CONNECTED
	BT_MANAGER_PROFILE_HFP_FIRST = 0x08, // connect HFP first
    BT_MANAGER_PROFILE_TWS   = 0x20,  // TWS_CONNECTED
};


enum AUTO_RECONNECT_MODE
{
    AUTO_RECONNECT_BY_STARTUP       = (1 << 0),  // 开机启动自动回连
    AUTO_RECONNECT_BY_TIMEOUT       = (1 << 1),  // 超时断开自动回连
    AUTO_RECONNECT_CHECK_PROFILE    = (1 << 2),  // 远端主动连接后检查服务状态, 有服务没有连接时进行自动回连
    AUTO_RECONNECT_BY_MANUAL        = (1 << 3),  // 手动启动自动回连
    AUTO_RECONNECT_RESUME_PLAY      = (1 << 4),  // 回连成功后恢复播放
    AUTO_RECONNECT_TWS_RESTART_PAIR = (1 << 5),  // 重启回连组对
    AUTO_RECONNECT_TWS_AUTO_PAIR    = (1 << 6),  // 自动组对模式
    AUTO_RECONNECT_TWS_FAST_PAIR    = (1 << 7),  // 快速组对模式
    AUTO_RECONNECT_TWS_ROLE_SWITCH  = (1 << 8),  // 主从切换回连模式
};





typedef struct{
	bd_address_t addr;
	uint8_t addr_valid:1;
	uint8_t tws_role:3;
	uint8_t profile;
	uint8_t a2dp:1;
	uint8_t avrcp:1;
	uint8_t hfp:1;
	uint8_t hfp_first:1;
	uint8_t hid:1;
    uint8_t first_reconnect:1;
	uint8_t tws_mode;
	uint8_t base_try;
	uint8_t profile_try;
	
	uint8_t curr_connect_profile;
	uint8_t state;
    uint8_t reason_times;
	uint16_t base_interval;
	uint16_t profile_interval;
    uint8_t reconnect_phone_timeout;
    uint8_t reconnect_tws_timeout;
    uint8_t base_reconnect_times;
    uint8_t profile_reconnect_times;
    uint8_t last_reason;
    uint32_t last_begin_time;
}auto_reconnect_dev_info_t;


struct profile_conn_t {
	bd_address_t addr;
	uint8_t valid:1;
	uint8_t avrcp_times:4;
	uint8_t a2dp_times:4;
};



typedef struct{
	auto_reconnect_dev_info_t dev_info[BTMGR_AUTOCONN_NUM];
	bt_manager_timer_id_t auto_conn_timer;
	auto_reconnect_dev_info_t *curr_dev_info;
	uint8_t connecting_index:3;
	uint8_t auto_connect_running:1;
	uint8_t connect_is_pending:1;
	uint8_t clear_list_disconnecting:1;
	uint8_t clear_list_mode:3;

	/* Monitor connect profile, connect by phone */
	struct profile_conn_t monitor_conn[BTMGR_AUTOCONN_NUM];
	bt_manager_timer_id_t monitor_conn_timer;
	uint8_t monitor_timer_running:1;
	uint8_t curr_req_performance:1;
	uint8_t reconnect_req_high_performance:1;
	uint8_t reconnect_br_connect:1;
}auto_reconnect_context_t;



extern auto_reconnect_context_t  auto_reconnect_context;


static inline auto_reconnect_context_t* auto_reconnect_get_context(void)
{
    return &auto_reconnect_context;
}
int auto_reconnect_init(void);
int auto_reconnect_deinit(void);
void auto_reconnect_dump_info(void);

uint32_t auto_reconnect_phone_dev(bd_address_t* bd_addr, uint8_t profile, uint32_t mode);
void auto_reconnect_stop(int mode);
int auto_reconnect_clear_list(int mode);

void auto_reconnect_proc_link_event(uint8_t event, bd_address_t* bd_addr, uint8_t param);

bool auto_reconnect_is_runing(void);
bool auto_reconnect_is_phone_connecting(void);
void auto_reconnect_check_clear_list();

int32_t check_br_connectable_and_discoverable(uint8_t* return_connectable, 
	uint8_t* return_discoverable, uint8_t* return_scan_mode );

bool auto_reconnect_is_phone_first_reconnect(void);
bool auto_reconnect_is_pending(void);
bool auto_reconnect_on_acl_disconnected(bd_address_t* bd_addr, uint8_t reason);
void bt_manager_update_scan_mode(void);
void bt_manager_scan_set(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param);
void bt_manager_scan_update(bt_gap_scan_t scan);


#endif  // _BT_MANAGER_AUTO_RECONNECT_H


