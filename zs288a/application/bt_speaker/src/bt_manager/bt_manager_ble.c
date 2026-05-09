/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt ble manager.
 */
#define SYS_LOG_DOMAIN "btmgr_ble"

#include "bt_manager_internal.h"
#include "bt_manager_mem.h"
#include "btif_le_adv.h"
#include "bt_gap.h"

/* TODO: New only support one ble connection */
#define BLE_ADV_WITH_SET_NAME			0
#define BLE_ADV_DATA_MAX_LEN			31
#define BLE_ADV_MAX_ARRAY_SIZE			4

#define BLE_CONNECT_INTERVAL_CHECK		(5000)		/* 5s */
#define BLE_CONNECT_DELAY_UPDATE_PARAM	(4000)
#define BLE_UPDATE_PARAM_FINISH_TIME	(4000)
#define BLE_DELAY_UPDATE_PARAM_TIME		(50)
#define BLE_DEFAULT_IDLE_INTERVAL		(80)		/* 80*1.25 = 100ms */
#define BLE_TRANSFER_INTERVAL			(12)		/* 12*1.25 = 15ms */
#define BLE_SWITCH_DISCONNECT_REASON	(120)		/* 0x78 */
#define BLE_SWITCH_CHECK_TIMEOUT		(200)		/* 200ms */
#define BLE_DELAY_EXCHANGE_MTU_TIME		(200)		/* 200ms */
#define BLE_CHECK_IS_LEA_DEVICE_TIME	(4000)

#define BLE_CONN_NOINIT_INTERVAL         (0xFF)
#define BLE_UPDATE_PARAM_ERR_MAX         (3)


enum {
	PARAM_UPDATE_EXCHANGE_MTU,
	PARAM_UPDATE_IDLE_STATE,
	PARAM_UPDATE_WAITO_UPDATE_STATE,
	PARAM_UPDATE_RUNING,
};

#ifndef CONFIG_BT_BLE_APP_UPDATE_PARAM
enum {
	BLE_PHONE_TYPE_ANDROID,
	BLE_PHONE_TYPE_IOS,
    BLE_PHONE_TYPE_MAX,
};

enum {
	BLE_CONN_SPEED_FAST,
    BLE_CONN_SPEED_BUSY,
	BLE_CONN_SPEED_IDLE,
    BLE_CONN_SPEED_MAX,
};

/*
 * Connect interval:
 *     Range: 0x0006 to 0x0C80
 *     Time = N * 1.25 ms
 *     Time Range: 7.5 ms to 4 s.
 * Latency: Range: 0x0000 to 0x01F3
 * Supervision_Timeout:
 *     Range: 0x000A to 0x0C80
 *     Time = N * 10 ms
 *     Time Range: 100 ms to 32 s
*/
const struct bt_le_conn_param le_conn_param[BLE_PHONE_TYPE_MAX][BLE_CONN_SPEED_MAX] = {
    {
        {6,15,0,600},
        {36,72,0,600},
        {32,48,4,600},
    },
    {
        {12,28,0,600},
        {36,72,0,600},
        {32,48,4,600},
    },
};
#endif


static OS_MUTEX_DEFINE(ble_mgr_lock);
static os_sem ble_ind_sem __IN_BT_SECTION;
static struct bt_gatt_indicate_params ble_ind_params __IN_BT_SECTION;
static sys_slist_t ble_list __IN_BT_SECTION;
static ble_scan_result_cb le_scan_result_cb = NULL;
static struct bt_data global_ad[BLE_ADV_MAX_ARRAY_SIZE], global_sd[BLE_ADV_MAX_ARRAY_SIZE];
static struct bt_le_adv_param global_param;


struct ble_conn{
	struct bt_conn *conn;
	uint16_t handle;
	uint8_t* addr;
	u32_t connected_time;
	u32_t flag_num;	

	bt_manager_osal_work_delayable_t ble_delay_work;	
	uint8_t is_lea:1;
	uint8_t update_work_state:4;
	uint16_t conn_rxtx_cnt;	

	uint8_t ble_conn_speed;
	uint8_t ble_conn_param_update_err;
	struct bt_le_conn_param le_conn_param;
	
	sys_snode_t node;
};

struct ble_mgr_info {
	sys_slist_t conn_list;	/* list of struct ble_conn */

	uint8_t br_a2dp_runing:1;
	uint8_t br_hfp_runing:1;
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_scan_handle_t scan_handle;
	uint8_t adv_enable;

	bt_manager_osal_work_delayable_t delay_work;	

	struct ble_advertising_params_t adv_params;
	uint8_t ad_data[BLE_ADV_DATA_MAX_LEN];
	uint8_t sd_data[BLE_ADV_DATA_MAX_LEN];

	/* For le switch */
	void *sync_info;

};

static struct ble_mgr_info ble_info;
static struct ble_mgr_info*  pble_info = NULL;

static void ble_delay_work_handler(struct k_work *work);

static int ble_is_connected(void)
{
	struct ble_conn *ble_conn;
	int num = 0;

	if (!pble_info)
		return 0;
	
	os_sched_lock();
	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
		num++;
	}
	os_sched_unlock();
	return num;
}


static struct ble_conn *find_ble_conn_by_conn(struct bt_conn *conn)
{
	struct ble_conn *ble_conn;

	if (!pble_info)
		return NULL;

	if (!conn)
		return NULL;
	
	os_sched_lock();
	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
		if (ble_conn->conn == conn){
			os_sched_unlock();			
			return ble_conn;
		}
	}
	os_sched_unlock();
	
	return NULL;
}


static struct ble_conn *find_ble_conn_by_addr(bt_addr_t* addr)
{
	struct ble_conn *ble_conn;

	if (!pble_info)
		return NULL;

	if (!addr)
		return NULL;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
		if (addr && !memcmp((char*)addr->val, (char*)ble_conn->addr, 6)){
			os_sched_unlock();			
			return ble_conn;
		}	
	}
	os_sched_unlock();
	
	return NULL;
}


static struct ble_conn* new_ble_conn(struct bt_conn* conn)
{
	struct ble_conn *ble_conn;
	struct bt_conn_info info;
	static uint32_t index = 0;

	if (!pble_info)
		return NULL;	

	ble_conn = mem_malloc(sizeof(struct ble_conn));
	if (!ble_conn) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}
	memset(ble_conn, 0, sizeof(struct ble_conn));
	ble_conn->conn = hostif_bt_conn_ref(conn);
	ble_conn->handle= hostif_bt_conn_get_handle(conn);

	hostif_bt_conn_get_info(conn, &info);
	ble_conn->addr = (uint8_t*)info.le.dst->a.val;

	SYS_LOG_INF("MAC %02x:%02x:%02x:%02x:%02x:%02x", ble_conn->addr[5], ble_conn->addr[4], 
		ble_conn->addr[3], ble_conn->addr[2], ble_conn->addr[1], ble_conn->addr[0]);

	ble_conn->connected_time = os_uptime_get_32();
	ble_conn->flag_num = index++;

	ble_conn->ble_conn_speed = BLE_CONN_NOINIT_INTERVAL;
	ble_conn->ble_conn_param_update_err = 0;

	SYS_LOG_INF("le_conn_param: inv %d lat %d timeout %d",
			info.le.interval, info.le.latency, info.le.timeout);
	
	ble_conn->le_conn_param.interval_min = info.le.interval;
	ble_conn->le_conn_param.interval_max = info.le.interval;
	ble_conn->le_conn_param.latency = info.le.latency;
	ble_conn->le_conn_param.timeout = info.le.timeout;	

	bt_manager_osal_delayed_work_init(&ble_conn->ble_delay_work, ble_delay_work_handler);

	os_sched_lock();
	sys_slist_append(&pble_info->conn_list, &ble_conn->node);
	os_sched_unlock();

	bt_manager_osal_delayed_work_submit(&pble_info->delay_work, BLE_CHECK_IS_LEA_DEVICE_TIME);

	return ble_conn;
}


static int delete_ble_conn(struct bt_conn* conn)
{
	struct ble_conn *ble_conn;

	if (!pble_info)
		return 0;

	ble_conn = find_ble_conn_by_conn(conn);
	if (!ble_conn) {
		SYS_LOG_ERR("not found");
		return -ENODEV;
	}

	bt_manager_osal_delayed_work_cancel(&ble_conn->ble_delay_work);

	os_sched_lock();

	hostif_bt_conn_unref(ble_conn->conn);

	sys_slist_find_and_remove(&ble_info.conn_list, &ble_conn->node);

	mem_free(ble_conn);

	os_sched_unlock();

	return 0;
}


static int ble_leaudio_device_callback(uint16_t handle, uint8_t is_lea)
{
	struct ble_conn *ble_conn;

	if (!pble_info)
		return 0;

	
	os_sched_lock();
	SYS_SLIST_FOR_EACH_CONTAINER(&ble_info.conn_list, ble_conn, node) {
		if (ble_conn->handle == handle){
			ble_conn->is_lea = is_lea?1:0;
			os_sched_unlock();			
			return 0;
		}
	}
	os_sched_unlock();
	
	return 1;
}



static uint8_t ble_format_adv_data(struct bt_data *ad, uint8_t *ad_data)
{
	uint8_t ad_len = 0;
	uint8_t i, pos = 0;

	for (i = 0; i < BLE_ADV_MAX_ARRAY_SIZE; i++) {
		if (ad_data[pos] == 0) {
			break;
		}

		if ((pos + ad_data[pos] + 1) > BLE_ADV_DATA_MAX_LEN) {
			break;
		}

		//SYS_LOG_INF("%d %d %d\n", ad_len,pos, ad_data[pos]);
		//SYS_LOG_INF("%d %d\n", pos, ad_data[pos+1]);
		//SYS_LOG_INF("%d %d\n", pos, ad_data[pos+2]);

		ad[ad_len].data_len = ad_data[pos] - 1;
		ad[ad_len].type = ad_data[pos + 1];
		ad[ad_len].data = &ad_data[pos + 2];
		ad_len++;

		pos += (ad_data[pos] + 1);
	}

	return ad_len;
}

static bool ble_ad_has_name(struct bt_data *ad, uint8_t ad_len)
{
	uint8_t i;

	for (i = 0; i < ad_len; i++) {
		if (ad[i].type == BT_DATA_NAME_COMPLETE ||
		    ad[i].type == BT_DATA_NAME_SHORTENED) {
			return true;
		}
	}

	return false;
}

static bt_status_t ble_adv_event_callback(btsrv_le_adv_handle_t handle, btsrv_le_adv_event_t evt, void *param)
{
	if (!pble_info || pble_info->adv_handle != handle) {
		return BT_STATUS_SUCCESS;
	}

	switch(evt) {
		case BTSRV_LE_ADV_EVT_START_IND:
		{
			btsrv_le_adv_evt_start_ind_t *ind = (btsrv_le_adv_evt_start_ind_t *)param;
			if (BT_STATUS_SUCCESS == ind->status
				|| BT_STATUS_INVALID_STATE == ind->status) {
				pble_info->adv_enable = 1;
			}
			SYS_LOG_INF("Advertising started,status:%d", ind->status);
			break;
		}

		case BTSRV_LE_ADV_EVT_STOP_IND:
		{
			btsrv_le_adv_evt_stop_ind_t *ind = (btsrv_le_adv_evt_stop_ind_t *)param;
			if (BT_STATUS_SUCCESS == ind->status
				|| BT_STATUS_INVALID_STATE == ind->status) {
				pble_info->adv_enable = 0;
			}
			SYS_LOG_INF("Advertising stopped,status:%d", ind->status);
			break;
		}

		case BTSRV_LE_ADV_EVT_DELETE_IND:
		{
			btsrv_le_adv_evt_delete_ind_t *ind = (btsrv_le_adv_evt_delete_ind_t *)param;
			if (BT_STATUS_SUCCESS == ind->status) {
				pble_info->adv_enable = 0;
				pble_info->adv_handle = BTSRV_LE_ADV_INVALID_HANDLE;
			}
			SYS_LOG_INF("Advertising deleted,status:%d", ind->status);
			break;
		}

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

static void ble_advertise(void)
{
	size_t ad_len, sd_len;
	bt_status_t err;
	bt_le_ad_data_t adv_data;
	btsrv_le_adv_start_pararm_t param = {0};

	if (!pble_info)
		return;

	ad_len = ble_format_adv_data((struct bt_data *)global_ad, pble_info->ad_data);
	sd_len = ble_format_adv_data((struct bt_data *)global_sd, pble_info->sd_data);

	memset(&global_param, 0, sizeof(global_param));
	global_param.id = BT_ID_DEFAULT;
	global_param.interval_min = ble_info.adv_params.advertising_interval_min;
	global_param.interval_max = ble_info.adv_params.advertising_interval_max;
	if (ble_ad_has_name((struct bt_data *)global_ad, ad_len) || ble_ad_has_name((struct bt_data *)global_sd, sd_len)) {
		global_param.options = (BT_LE_ADV_OPT_CONNECTABLE);
	} else {
		global_param.options = (BT_LE_ADV_OPT_CONNECTABLE | BT_LE_ADV_OPT_USE_NAME);
	}

	if (pble_info->adv_handle == BTSRV_LE_ADV_INVALID_HANDLE) {
		pble_info->adv_handle = btif_le_adv_create(&global_param, ble_adv_event_callback);
		if (pble_info->adv_handle == BTSRV_LE_ADV_INVALID_HANDLE) {
			SYS_LOG_ERR("Failed to create adv");
			return;
		}
	}

	if (ad_len) {
		adv_data.count = ad_len;
		adv_data.data = global_ad;
		err = btif_le_adv_set_adv_data(pble_info->adv_handle, &adv_data);
		if (err) {
			SYS_LOG_ERR("Failed to set ad data:%d", err);
			return;
		}
	}

	if (sd_len) {
		adv_data.count = sd_len;
		adv_data.data = global_sd;
		err = btif_le_adv_set_scan_rsp_data(pble_info->adv_handle, &adv_data);
		if (err) {
			SYS_LOG_ERR("Failed to set sd data:%d", err);
			return;
		}
	}

	if (!pble_info->adv_enable) {
		err = btif_le_adv_start(pble_info->adv_handle, &param);
		if (err) {
			SYS_LOG_ERR("Failed to start:%d", err);
		}
	}
}

static void exchange_func(struct bt_conn *conn, uint8_t err,
			  struct bt_gatt_exchange_params *params)
{
	SYS_LOG_INF("conn:%p, Exchange %s\n", conn, err == 0 ? "successful" : "failed");
}

static struct bt_gatt_exchange_params exchange_params = {
	.func = exchange_func,
};

static int bt_manager_set_ble_connection_param(struct bt_conn * ble_conn, uint8_t speed_mode)
{
    uint8_t phone_type = 0;//ble_info.ios_phone;

	if (!ble_conn) {
		return -EIO;
	}

    if(speed_mode >= BLE_CONN_SPEED_MAX){
        return -EINVAL;
    }

	hostif_bt_conn_le_param_update(ble_conn, &le_conn_param[phone_type][speed_mode]);

	SYS_LOG_INF("phone:%d ble_conn_speed %d",phone_type,speed_mode);
	
    return 0;
}


static void ble_delay_work_handler(struct k_work *work)
{
	struct ble_conn * ble_conn = CONTAINER_OF((bt_manager_osal_work_delayable_t *)work, struct ble_conn, ble_delay_work);
	uint16_t conn_rxtx_cnt;
	uint8_t conn_busy = 0;
    uint8_t req_conn_speed;

	if (!pble_info)
		return;

	if (ble_conn && ble_conn->conn) {

		if (ble_conn->update_work_state == PARAM_UPDATE_EXCHANGE_MTU) {
			if (exchange_params.func && !ble_conn->is_lea) {
				hostif_bt_gatt_exchange_mtu(ble_conn->conn, &exchange_params);
			}

			ble_conn->conn_rxtx_cnt = 0;
			ble_conn->update_work_state = PARAM_UPDATE_WAITO_UPDATE_STATE;
			bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_CONNECT_DELAY_UPDATE_PARAM);
			return;
		}

		if (ble_conn->update_work_state == PARAM_UPDATE_RUNING) {
			ble_conn->update_work_state = PARAM_UPDATE_IDLE_STATE;
			ble_conn->conn_rxtx_cnt = hostif_bt_conn_get_rxtx_cnt(ble_conn->conn);
			bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_CONNECT_INTERVAL_CHECK);
			return;
		}

		if ((ble_conn->update_work_state == PARAM_UPDATE_IDLE_STATE) 
			|| (ble_conn->update_work_state == PARAM_UPDATE_WAITO_UPDATE_STATE)){
			conn_rxtx_cnt = hostif_bt_conn_get_rxtx_cnt(ble_conn->conn);
			if (ble_conn->conn_rxtx_cnt != conn_rxtx_cnt) {
				ble_conn->conn_rxtx_cnt = conn_rxtx_cnt;
				conn_busy = 1;
			}
		}

		if (ble_info.br_a2dp_runing || ble_info.br_hfp_runing) {
            if(conn_busy){
				if(ble_conn->ble_conn_speed == BLE_CONN_SPEED_FAST){
				    req_conn_speed = BLE_CONN_SPEED_BUSY;
				}
				else{
				    req_conn_speed = ble_conn->ble_conn_speed;
				}
            }
            else{
                req_conn_speed = BLE_CONN_SPEED_IDLE;
            }
		} else if (conn_busy) {
            req_conn_speed = BLE_CONN_SPEED_FAST;

		} else {
            req_conn_speed = BLE_CONN_SPEED_IDLE;
		}
		//SYS_LOG_INF("req_conn_speed:%d, ble_conn_speed:%d",req_conn_speed,ble_conn->ble_conn_speed);
		if (req_conn_speed == ble_conn->ble_conn_speed) {
			ble_conn->update_work_state = PARAM_UPDATE_IDLE_STATE;
			ble_conn->conn_rxtx_cnt = hostif_bt_conn_get_rxtx_cnt(ble_conn->conn);
			bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_CONNECT_INTERVAL_CHECK);
			return;
		}

		if (!ble_conn->is_lea){		
        	bt_manager_set_ble_connection_param(ble_conn->conn, req_conn_speed);			
		}
		
		ble_conn->update_work_state = PARAM_UPDATE_RUNING;
		bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_UPDATE_PARAM_FINISH_TIME);
	}

}

static void ble_check_update_param(struct ble_conn * ble_conn)
{
	if (ble_conn->update_work_state == PARAM_UPDATE_IDLE_STATE) {
		ble_conn->update_work_state = PARAM_UPDATE_WAITO_UPDATE_STATE;
		bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_DELAY_UPDATE_PARAM_TIME);
	} else if (ble_conn->update_work_state == PARAM_UPDATE_RUNING) {
		ble_conn->update_work_state = PARAM_UPDATE_WAITO_UPDATE_STATE;
		bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_UPDATE_PARAM_FINISH_TIME);
	} else {
		/* Already in PARAM_UPDATE_WAITO_UPDATE_STATE */
	}
}

static void ble_send_data_check_interval(struct ble_conn * ble_conn)
{
	if (!pble_info)
		return;

	if (!ble_conn)
		return;
	
	if ((ble_conn->ble_conn_speed != BLE_CONN_SPEED_FAST) &&
		!ble_info.br_a2dp_runing && !ble_info.br_hfp_runing) {
		ble_check_update_param(ble_conn);
	}
}

static void ble_check_device_delay_work_handler(struct k_work *work)
{
	struct ble_conn *ble_conn;	
	struct ble_conn *ble_conn1 = NULL;
	struct ble_conn *ble_conn2 = NULL;
	int num = 0;

	if (!pble_info)
		return;

	if (ble_is_connected() != 2){
		return;
	}

	os_sched_lock();
	SYS_SLIST_FOR_EACH_CONTAINER(&ble_info.conn_list, ble_conn, node) {
		if (num == 0)
			ble_conn1 = ble_conn;
		else
			ble_conn2 = ble_conn;
		num++;
	}
	os_sched_unlock();

	if (!ble_conn1 || !ble_conn2){
		return;
	}

	if (ble_conn1->is_lea || ble_conn2->is_lea){
		return;
	}

	if (ble_conn1->flag_num <  ble_conn2->flag_num){
		bt_manager_ble_disconnect((bt_addr_t*)ble_conn2->addr);
	}else{
		bt_manager_ble_disconnect((bt_addr_t*)ble_conn1->addr);
	}
}

static void notify_ble_connected(uint8_t *mac, uint8_t connected)
{
	struct ble_reg_manager *le_mgr;

	os_mutex_lock(&ble_mgr_lock, OS_FOREVER);

	SYS_SLIST_FOR_EACH_CONTAINER(&ble_list, le_mgr, node) {
		if (le_mgr->link_cb) {
			le_mgr->link_cb(mac, connected);
		}
	}

	os_mutex_unlock(&ble_mgr_lock);
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	struct bt_conn_info info;
	struct ble_conn *ble_conn;	

	if (!pble_info)
		return;

	if ((hostif_bt_conn_get_info(conn, &info) < 0) || (info.type != BT_CONN_TYPE_LE)) {
		return;
	}

	ble_conn = find_ble_conn_by_conn(conn);

	if (!ble_conn) {
		ble_conn =  new_ble_conn(conn);
		if (!ble_conn){
			return;
		}
		notify_ble_connected(ble_conn->addr, true);

		ble_conn->conn_rxtx_cnt = 0;
		ble_conn->update_work_state = PARAM_UPDATE_EXCHANGE_MTU;
		bt_manager_osal_delayed_work_submit(&ble_conn->ble_delay_work, BLE_DELAY_EXCHANGE_MTU_TIME);
	} else {
		SYS_LOG_ERR("Already connected");
	}
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	struct bt_conn_info info;
	struct ble_conn *ble_conn;	

	if ((hostif_bt_conn_get_info(conn, &info) < 0) || (info.type != BT_CONN_TYPE_LE)) {
		return;
	}

	ble_conn = find_ble_conn_by_conn(conn);

	if (ble_conn) {
		SYS_LOG_INF("MAC %02x:%02x:%02x:%02x:%02x:%02x", ble_conn->addr[5], ble_conn->addr[4], 
			ble_conn->addr[3], ble_conn->addr[2], ble_conn->addr[1], ble_conn->addr[0]);

		notify_ble_connected(ble_conn->addr, false);
		delete_ble_conn(conn);
		os_sem_give(&ble_ind_sem);

	} else {
		SYS_LOG_ERR("Error conn %p(%p)", ble_conn, conn);
	}
}

static bool le_param_req(struct bt_conn *conn, struct bt_le_conn_param *param)
{
	SYS_LOG_INF("int (0x%04x, 0x%04x) lat %d to %d", param->interval_min,
		param->interval_max, param->latency, param->timeout);

	return true;
}

static void le_param_updated(struct bt_conn *conn, uint16_t interval,
			     uint16_t latency, uint16_t timeout,uint8_t status)
{
	struct bt_conn_info info;
	struct ble_conn *ble_conn;	

	if ((hostif_bt_conn_get_info(conn, &info) < 0) || (info.type != BT_CONN_TYPE_LE) || (info.role != BT_HCI_ROLE_SLAVE)) {
		return;
	}
	ble_conn = find_ble_conn_by_conn(conn);

	if (!ble_conn){
		return;
	}

	ble_conn->le_conn_param.interval_min = interval;
	ble_conn->le_conn_param.interval_max = interval;
	ble_conn->le_conn_param.latency = latency;
	ble_conn->le_conn_param.timeout = timeout;
	SYS_LOG_INF("status %d inv %d lat %d to %d", status, interval, latency, timeout);

#ifndef CONFIG_BT_BLE_APP_UPDATE_PARAM
	uint16_t inv = interval;
	uint16_t lat = latency;

	if (status) {
		SYS_LOG_ERR("status:%d count:%d",status,ble_conn->ble_conn_param_update_err);
		ble_conn->ble_conn_param_update_err++;
		if (ble_conn->ble_conn_param_update_err >= BLE_UPDATE_PARAM_ERR_MAX) {
			os_delayed_work_cancel(&ble_conn->ble_delay_work);
		}
		return;
	}

	ble_conn->ble_conn_param_update_err = 0;

	if (lat) {
		do{
			inv += interval;
			lat--;
		}while(lat);
	}

	if (inv <= le_conn_param[0][BLE_CONN_SPEED_FAST].interval_max) {
		ble_conn->ble_conn_speed = BLE_CONN_SPEED_FAST;
	} else if (inv <= le_conn_param[0][BLE_CONN_SPEED_BUSY].interval_max) {
		ble_conn->ble_conn_speed = BLE_CONN_SPEED_BUSY;
	} else {
		ble_conn->ble_conn_speed = BLE_CONN_SPEED_IDLE;
	}

	SYS_LOG_INF("ble_conn_speed %d", ble_conn->ble_conn_speed);
#endif

	
}

static struct bt_conn_cb conn_callbacks = {
	.connected = connected,
	.disconnected = disconnected,
	.le_param_req = le_param_req,
	.le_param_updated = le_param_updated,
};

static int ble_notify_data(struct bt_conn *conn, struct bt_gatt_attr *attr, uint8_t *data, uint16_t len)
{
	int ret;

	ret = hostif_bt_gatt_notify(conn, attr, data, len);
	if (ret < 0) {
		return ret;
	} else {
		return (int)len;
	}
}

static void ble_indicate_cb(struct bt_conn *conn, struct bt_gatt_indicate_params *attr,
			  uint8_t err)
{
	os_sem_give(&ble_ind_sem);
}

static int ble_indicate_data(struct bt_conn *conn, struct bt_gatt_attr *attr, uint8_t *data, uint16_t len)
{
	int ret;

	if (os_sem_take(&ble_ind_sem, OS_NO_WAIT) < 0) {
		return -EBUSY;
	}

	if (!conn) {
		return -EIO;
	}

	ble_ind_params.attr = attr;
	ble_ind_params.func = ble_indicate_cb;
	ble_ind_params.len = len;
	ble_ind_params.data = data;

	ret = hostif_bt_gatt_indicate(conn, &ble_ind_params);
	if (ret < 0) {
		return ret;
	} else {
		return (int)len;
	}
}

uint16_t bt_manager_ble_get_mtu(bt_addr_t* addr)
{
	struct ble_conn *ble_conn;	
	if (!pble_info)
		return 0;

	if (addr){
		ble_conn = find_ble_conn_by_addr(addr);
		return ble_conn ? hostif_bt_gatt_get_mtu(ble_conn->conn) : 0;

	}

	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
		return hostif_bt_gatt_get_mtu(ble_conn->conn);
	}
	
	return 0;
}

int bt_manager_ble_send_data(bt_addr_t* addr, struct bt_gatt_attr *chrc_attr,
					struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len)
{
	struct bt_gatt_chrc *chrc = (struct bt_gatt_chrc *)(chrc_attr->user_data);
	struct ble_conn *ble_conn;	
	ble_conn = find_ble_conn_by_addr(addr);

	if (!ble_conn) {
		return -EIO;
	}

	if (1 != bt_manager_ble_ready_send_data(addr)) {
		return -EBUSY;
	}

	if (len > (bt_manager_ble_get_mtu(addr) - 3)) {
		return -EFBIG;
	}

	ble_send_data_check_interval(ble_conn);

	if (chrc->properties & BT_GATT_CHRC_NOTIFY) {
		return ble_notify_data(ble_conn->conn, des_attr, data, len);
	} else if (chrc->properties & BT_GATT_CHRC_INDICATE) {
		return ble_indicate_data(ble_conn->conn, des_attr, data, len);
	}

	/* Wait TODO */
	/* return ble_write_data(attr, data, len) */
	SYS_LOG_WRN("Wait todo");
	return -EIO;
}

void bt_manager_ble_disconnect(bt_addr_t* addr)
{
	int err;
	struct ble_conn *ble_conn;	

	if (!pble_info)
		return;
	
	if (!addr) {
		SYS_SLIST_FOR_EACH_CONTAINER(&ble_info.conn_list, ble_conn, node) {
			err = hostif_bt_conn_disconnect(ble_conn->conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
			if (err) {
				SYS_LOG_INF("Disconnection failed (err %d)", err);
			}
		}	
		return;
	}
	
	ble_conn = find_ble_conn_by_addr(addr);

	if (!ble_conn) {
		return;
	}

	err = hostif_bt_conn_disconnect(ble_conn->conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
	if (err) {
		SYS_LOG_INF("Disconnection failed (err %d)", err);
	}
}

void bt_manager_ble_service_reg(struct ble_reg_manager *ble_mgr)
{
	os_mutex_lock(&ble_mgr_lock, OS_FOREVER);

	sys_slist_append(&ble_list, &ble_mgr->node);
	hostif_bt_gatt_service_register(&ble_mgr->gatt_svc);

	os_mutex_unlock(&ble_mgr_lock);
}



int bt_manager_ble_init(void)
{
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();

	if (pble_info){
		return 0;
	}
	
	pble_info = &ble_info;
	memset(&ble_info, 0, sizeof(ble_info));

	ble_info.adv_params.advertising_interval_min = BT_GAP_ADV_FAST_INT_MIN_2;
	ble_info.adv_params.advertising_interval_max = BT_GAP_ADV_FAST_INT_MAX_2;

	ble_info.ad_data[0] = 2;	/* Len */
	ble_info.ad_data[1] = BT_DATA_FLAGS;	/* Type */
	if (cfg_base->ble_address_type) {
		ble_info.ad_data[2] = (BT_LE_AD_GENERAL);
	} else {
		/* 0: Public address, set BT_LE_AD_NO_BREDR, or trigger connect le will connect br */
		ble_info.ad_data[2] = (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR);
	}

	ble_info.adv_handle = BTSRV_LE_ADV_INVALID_HANDLE;

#if BLE_ADV_WITH_SET_NAME
	ble_info.ad_data[3] = strlen("lark_le") + 1;
	ble_info.ad_data[4] = BT_DATA_NAME_COMPLETE;
	memcpy(&ble_info.ad_data[5], "lark_le", strlen("lark_le"));
#endif

	sys_slist_init(&ble_list);
	os_sem_init(&ble_ind_sem, 1, 1);

	hostif_bt_conn_cb_register(&conn_callbacks);
	bt_manager_audio_leaudio_dev_cb_register(ble_leaudio_device_callback);

	bt_manager_osal_delayed_work_init(&ble_info.delay_work, ble_check_device_delay_work_handler);

	return 0;
}

void bt_manager_ble_deinit(void)
{
	uint32_t time_out = 0;

	if (!pble_info)
		return;
		
	btif_le_adv_delete(pble_info->adv_handle);

	if (ble_is_connected()) {
		bt_manager_ble_disconnect(NULL);
		while (ble_is_connected() && time_out++ < 500) {
			os_sleep(10);
		}
	}

	bt_manager_osal_delayed_work_cancel(&pble_info->delay_work);

	hostif_bt_conn_cb_unregister(&conn_callbacks);
	pble_info = NULL;

	SYS_LOG_INF("\n");
}

void bt_manager_ble_a2dp_play_notify(bool play)
{
	struct ble_conn *ble_conn;	

	if (!pble_info)
		return;

	pble_info->br_a2dp_runing = (play) ? 1 : 0;

	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
		ble_check_update_param(ble_conn);
	}	
	
}

void bt_manager_ble_hfp_play_notify(bool play)
{
	struct ble_conn *ble_conn;	

	if (!pble_info)
		return;

	pble_info->br_hfp_runing = (play) ? 1 : 0;

	SYS_SLIST_FOR_EACH_CONTAINER(&ble_info.conn_list, ble_conn, node) {
		ble_check_update_param(ble_conn);
	}
}

int bt_manager_ble_is_connected(void)
{
	if (!pble_info)
		return 0;

	//return ble_is_connected() ? 1 : 0;
	return ble_is_connected();
}

int bt_manager_ble_set_adv_params(struct ble_advertising_params_t *params)
{
	if (!pble_info)
		return 0;

	SYS_LOG_INF("Le adv params 0x%x 0x%x", params->advertising_interval_min, params->advertising_interval_max);
	memcpy(&pble_info->adv_params, params, sizeof(struct ble_advertising_params_t));
	return 0;
}




int bt_manager_ble_set_adv_data(uint8_t *ad_data, uint8_t ad_data_len, uint8_t *sd_data, uint8_t sd_data_len)
{
	if (!pble_info)
		return 0;
	
	if (ad_data && ad_data_len <= BLE_ADV_DATA_MAX_LEN) {
		memset(pble_info->ad_data, 0, BLE_ADV_DATA_MAX_LEN);
		memcpy(pble_info->ad_data, ad_data, ad_data_len);
	}

	if (0 == sd_data_len)
	{
		memset(pble_info->sd_data, 0, BLE_ADV_DATA_MAX_LEN);
	}

	
	if (sd_data && sd_data_len <= BLE_ADV_DATA_MAX_LEN) {
		memset(pble_info->sd_data, 0, BLE_ADV_DATA_MAX_LEN);
		memcpy(pble_info->sd_data, sd_data, sd_data_len);
	}

	return 0;
}

int bt_manager_ble_set_adv_enable(uint8_t enable)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (!pble_info)
		return 0;

	if (enable) {
		ble_advertise();
	} else {
		ret = btif_le_adv_stop(pble_info->adv_handle);
		if (ret) {
			SYS_LOG_ERR("stop failed:%d", ret);
		}
	}

	return 0;
}


bt_status_t bt_le_scan_result_cb(btsrv_le_scan_event_t evt, void *param)
{
	if (le_scan_result_cb) {
		return le_scan_result_cb(evt, param);
	}
	return BT_STATUS_SUCCESS;
}

int bt_manager_ble_start_scan(uint8_t scan_type, uint32_t options,
										uint16_t interval_ms, uint16_t window_ms, ble_scan_result_cb cb)
{
	struct bt_le_scan_param param;
	uint32_t val;

	if (!pble_info) {
		return -ENOTSUP;
	}

	le_scan_result_cb = cb;
	memset(&param, 0, sizeof(param));
	param.type = scan_type;
	param.options = options;
	val = interval_ms;
	param.interval = (uint16_t)(val * 1000 / 625);
	val = window_ms;
	param.window = (uint16_t)(val * 1000 / 625);

	pble_info->scan_handle = btif_le_scan_start(&param, bt_le_scan_result_cb);
	if (pble_info->scan_handle == BTSRV_LE_SCAN_INVALID_HANDLE) {
		return -EINVAL;
	}
	return 0;
}

int bt_manager_ble_stop_scan(void)
{
	if (pble_info->scan_handle != BTSRV_LE_SCAN_INVALID_HANDLE){
		btif_le_scan_stop(pble_info->scan_handle);
		pble_info->scan_handle = BTSRV_LE_SCAN_INVALID_HANDLE;
	}

	le_scan_result_cb = NULL;
	return 0;
}

int bt_manager_ble_add_whitelist(uint8_t addr_type, uint8_t *addr)
{
	bt_addr_le_t addr_le;

	addr_le.type = addr_type;
	hostif_bt_addr_copy(&addr_le.a, (const bt_addr_t *)addr);

	return hostif_bt_le_whitelist_add(&addr_le);
}

int bt_manager_ble_remove_whitelist(uint8_t addr_type, uint8_t *addr)
{
	bt_addr_le_t addr_le;

	addr_le.type = addr_type;
	hostif_bt_addr_copy(&addr_le.a, (const bt_addr_t *)addr);

	return hostif_bt_le_whitelist_rem(&addr_le);
}

int bt_manager_ble_clear_whitelist(void)
{
	return hostif_bt_le_whitelist_clear();
}

int bt_manager_ble_ready_send_data(bt_addr_t* addr)
{
	struct ble_conn *ble_conn;	
	ble_conn = find_ble_conn_by_addr(addr);
	
	if (!ble_conn) {
		return 0;
	}

	return hostif_bt_le_conn_ready_send_data(ble_conn->conn);
}

int bt_manager_get_ble_wake_lock(void)
{
	struct ble_conn *ble_conn;	
	int wake_lock = 0;

	if (!pble_info)
		return 0;	

	SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {

		if (ble_conn->ble_conn_speed != BLE_CONN_SPEED_IDLE && !ble_conn->is_lea)
			wake_lock++;
	}

	return wake_lock;
}



int bt_manager_ble_get_addr(struct bt_conn *conn, bt_addr_t* addr)
{
	struct bt_conn_info info;

	if (!conn || !addr)
		return -1;	

	if (hostif_bt_conn_get_info(conn, &info) == 0){
		memcpy(addr, &(info.le.dst->a),sizeof(bt_addr_t));
		return 0;		
	}
	return -1;	
}


void bt_manager_ble_dump_info(void)
{
	if (!pble_info) {
		printk("BLE not init \n");
		return;
	}

	struct ble_conn *ble_conn;

	printk("Ble info wake_lock 0x%x\n", bt_manager_get_ble_wake_lock());

	printk("\t Ble %s\n", ble_is_connected() ? "connected" : "disconnected");

	printk("\t App enable adv %d\n", pble_info->adv_enable);

	if (ble_is_connected()){
		SYS_SLIST_FOR_EACH_CONTAINER(&pble_info->conn_list, ble_conn, node) {
			if (ble_conn){
				printk("\t Ble connected MAC: %02x:%02x:%02x:%02x:%02x:%02x\n",
					ble_conn->addr[5], ble_conn->addr[4],
					ble_conn->addr[3], ble_conn->addr[2],
					ble_conn->addr[1], ble_conn->addr[0]);
				printk("\t inv %d lat %d to %d\n", ble_conn->le_conn_param.interval_min,
					ble_conn->le_conn_param.latency, ble_conn->le_conn_param.timeout);
			}
		}
	}else{
		if (pble_info->adv_enable){
			printk("\t Advertising interval [%d %d]\n", pble_info->adv_params.advertising_interval_min,
				pble_info->adv_params.advertising_interval_max);
		}else{
			printk("\t Advertising disable\n");
		}
	}
}


