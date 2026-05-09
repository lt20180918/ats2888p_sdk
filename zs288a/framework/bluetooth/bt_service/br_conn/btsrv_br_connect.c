/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt connect/disconnect service
 */
#include "btsrv_inner.h"
#include "bt_property.h"
#include "btsrv_br_connect_internal.h"
#include "btsrv_br_scan.h"
#include "btsrv_br_inquiry.h"
#include "btsrv_br_sniff.h"
#include "btsrv_base.h"
#include "btsrv_avrcp.h"
#include "btsrv_br_conn.h"
#include "bt_memory.h"
#include "btsrv_timer.h"
#include "btsrv_hfp.h"

#define BT_SUPERVISION_TIMEOUT					(8000)		/* 8000*0.625ms = 5000ms */
#define BTSRV_BR_CONN_MAX  3
#define BTSRV_BR_CONN_WAIT_DISCONNECT_INTERVAL		(100)	/* 100ms */

#define BTSRV_TIMER_INTERVAL			(1000)	/* 1s */
#define BTSRV_IDLE_TIMEOUT				(1000*10)	/* 10s */


enum {
	AUTOCONN_RECONNECT_CLEAR_ALL,
	AUTOCONN_RECONNECT_CLEAR_PHONE,
	AUTOCONN_RECONNECT_CLEAR_TWS,
};

typedef enum {
	BTSRV_BR_CONN_STATE_IDLE = 0,
	BTSRV_BR_CONN_STATE_CONNECTING_TO,
	BTSRV_BR_CONN_STATE_CONNECTING_INCOMING,
	BTSRV_BR_CONN_STATE_CONNECTED,
	BTSRV_BR_CONN_STATE_ENCRYPTED,
	BTSRV_BR_CONN_STATE_DISCONNECTING,
} btsrv_br_conn_state_t;

typedef enum {
	BTSRV_BR_CONN_FLAG_LINKKEY_MISS       = 0x01,
	BTSRV_BR_CONN_FLAG_ENCRIPETED         = 0x02,
	BTSRV_BR_CONN_FLAG_WAIT_DISCONNECT    = 0x04,
} btsrv_br_conn_flag_t;

typedef enum {
	BTSRV_BR_CONN_LINK_POLICY_ROLE_SWITCH = 0x01,
	BTSRV_BR_CONN_LINK_POLICY_HOLD_MODE   = 0x02,
	BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE  = 0x04,
} btsrv_br_conn_link_policy_t;

#define BTSRV_BR_CONN_SET_PROFILE_CONNECTED(state, id) (\
	(state) |= (0x01 << (id)))

#define BTSRV_BR_CONN_SET_PROFILE_DISCONNECTED(state, id) (\
	(state) &= ~(0x01 << (id)))

#define BTSRV_BR_CONN_IS_PROFILE_CONNECTED(state, id) (\
	(state) & (0x01 << (id)) ? true : false)

typedef struct {
	btsrv_br_conn_state_t state;
	bt_gap_role_t role;
	uint8_t link_policy;
	uint8_t flag_mask;
	uint16_t acl_handle;
	uint32_t profile_state;
	struct bt_conn* conn;
	bt_addr_t addr;
	uint8_t dev_name[CONFIG_MAX_BT_NAME_LEN + 1];
	btsrv_br_conn_sniff_t sniff;
} btsrv_br_conn_t;


typedef struct {
	bool running;
	uint8_t connect_is_pending:1;
	uint8_t link_idle:1;
	uint8_t connected_num;
	bt_timer_handle_t wait_disconnect_timer;
	bt_timer_handle_t idle_check_timer;
	btsrv_br_evt_callback cb;
	btsrv_br_conn_init_t param;
	btsrv_br_conn_t conns[BTSRV_BR_CONN_MAX];
} btsrv_br_conn_context_t;

typedef struct {
	int status;
	bt_addr_t addr;
	struct bt_conn* conn;
	union {
		bt_gap_role_t role;
		uint16_t handle;
		uint32_t value;
	};
} btsrv_br_conn_stack_data_t;

struct btsrv_conn_call_info {
	uint8_t call_busy:1;
	uint8_t sniff_active:1;
	uint32_t conn_rxtx_cnt;
};

typedef struct {
	uint8_t role;
	bt_addr_t addr;
	uint8_t name[CONFIG_MAX_BT_NAME_LEN + 1];
}btsrv_adapter_read_name_finish_t;


static btsrv_br_conn_context_t *p_connect;
static btsrv_br_conn_context_t s_btsrv_connect_ctx;

static btsrv_br_conn_t* btsrv_br_conn_malloc(bt_addr_t *addr)
{
	static bt_addr_t invalid_addr = {0};
	uint8_t idle_conn = BTSRV_BR_CONN_MAX;

	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		if (0 == bt_mem_cmp(&s_btsrv_connect_ctx.conns[i].addr, addr, sizeof(bt_addr_t))) {
			BT_LOG_WRN("Conn exist");
			return &s_btsrv_connect_ctx.conns[i];
		} else if (0 == bt_mem_cmp(&s_btsrv_connect_ctx.conns[i].addr, &invalid_addr, sizeof(bt_addr_t)) &&
			idle_conn == BTSRV_BR_CONN_MAX) {
			idle_conn = i;
		}
	}
	if (idle_conn != BTSRV_BR_CONN_MAX) {
		bt_mem_set(&s_btsrv_connect_ctx.conns[idle_conn], 0, sizeof(btsrv_br_conn_t));
		bt_mem_cpy(&s_btsrv_connect_ctx.conns[idle_conn].addr, addr, sizeof(bt_addr_t));
		if (s_btsrv_connect_ctx.param.feature & BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF) {
			s_btsrv_connect_ctx.conns[idle_conn].link_policy |= BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE;
		}
		if (s_btsrv_connect_ctx.param.feature & BTSRV_BR_CONN_FEATURE_SWITCH_ROLE) {
			s_btsrv_connect_ctx.conns[idle_conn].link_policy |= BTSRV_BR_CONN_LINK_POLICY_ROLE_SWITCH;
		}
		return &s_btsrv_connect_ctx.conns[idle_conn];
	}
	return NULL;
}

static btsrv_br_conn_t* btsrv_br_conn_find(struct bt_conn* conn)
{
	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		if (s_btsrv_connect_ctx.conns[i].conn == conn) {
			return &s_btsrv_connect_ctx.conns[i];
		}
	}
	return NULL;
}

static btsrv_br_conn_t* btsrv_br_conn_find_by_handle(uint16_t acl_handle)
{
	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		if (s_btsrv_connect_ctx.conns[i].acl_handle == acl_handle) {
			return &s_btsrv_connect_ctx.conns[i];
		}
	}
	return NULL;
}

static btsrv_br_conn_t* btsrv_br_conn_find_by_addr(bt_addr_t* addr)
{
	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		if (0 == bt_mem_cmp(&s_btsrv_connect_ctx.conns[i].addr, addr, sizeof(bt_addr_t))) {
			return &s_btsrv_connect_ctx.conns[i];
		}
	}
	return NULL;
}


static void btsrv_br_conn_free(btsrv_br_conn_t* acl_conn)
{
	if (!acl_conn) {
		BT_LOG_ERR("Invalid param");
		return;
	}
	bt_mem_set(acl_conn, 0, sizeof(btsrv_br_conn_t));
}

bt_status_t btsrv_br_conn_notify_evt(btsrv_br_conn_evt_t evt, void* param)
{
	if (s_btsrv_connect_ctx.cb) {
		return s_btsrv_connect_ctx.cb(evt, param);
	}
	return BT_STATUS_SUCCESS;
}

static bool _btsrv_br_conn_connect_req_cb(bt_addr_t *peer)
{
	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return false;
	}

	btsrv_br_conn_t* acl_conn = btsrv_br_conn_find_by_addr(peer);
	if (acl_conn && acl_conn->state == BTSRV_BR_CONN_STATE_CONNECTING_TO) {
		return true;
	}

	btsrv_br_conn_evt_connect_req_ind_t req_ind = {0};
	req_ind.addr = peer;

	if (BT_STATUS_SUCCESS ==  btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_REQ_IND, &req_ind)) {
		acl_conn = btsrv_br_conn_malloc(peer);
		if (!acl_conn) {
			BT_LOG_ERR("OOM, Reject");
			return false;
		}
		acl_conn->state = BTSRV_BR_CONN_STATE_CONNECTING_INCOMING;
		acl_conn->role = BT_GAP_ROLE_PERIPHERAL;
		return true;
	} else {
		return false;
	}
}

static void _btsrv_br_conn_connected_cb(struct bt_conn *conn, uint8_t err)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;
	uint8_t type;

	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}
	if (!conn) {
		return;
	}

	type = hostif_bt_conn_get_type(conn);
	if (type != BT_CONN_TYPE_BR && type != BT_CONN_TYPE_BR_SNOOP) {
		return;
	}

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("connected_cb %s hdl 0x%x err 0x%x", addr_str, hostif_bt_conn_get_handle(conn), err);

	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	bt_mem_cpy(&msg->addr, bt_addr, sizeof(bt_addr_t));
	msg->status = err;
	msg->conn = conn;
	if (!err) {
		/* In MSG_BTSRV_CONNECTED req high performance is too late,
		 * request in stack rx thread, can't block in callback.
		 * and do release after process MSG_BTSRV_CONNECTED message.
		 */
		btsrv_base_set_system_performance(true);
		/* ref for bt servcie process MSG_BTSRV_CONNECTED,
		 * need unref conn after process MSG_BTSRV_CONNECTED.
		 */
		hostif_bt_conn_ref(conn);

		/* No metter phone/tws/snoop acl link, all can set hfp 1st sync, set as early as possible. */
		btsrv_tws_hfp_set_1st_sync(conn);
	}
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_CONNECTED, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void _btsrv_br_conn_disconnected_cb(struct bt_conn *conn, uint8_t reason)
{
	uint8_t type;
	bt_addr_t *bt_addr = NULL;

	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}
	if (!conn) {
		return;
	}

	type = hostif_bt_conn_get_type(conn);
	if (type != BT_CONN_TYPE_BR && type != BT_CONN_TYPE_BR_SNOOP) {
		return;
	}
	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	BT_LOG_INF("disconnected_cb hdl 0x%x reason 0x%x", hostif_bt_conn_get_handle(conn), reason);
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	bt_mem_cpy(&msg->addr, bt_addr, sizeof(bt_addr_t));
	msg->status = reason;
	msg->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_DISCONNECTED, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));
}


static void _btsrv_br_conn_remote_linkkey_miss_cb(bt_addr_t *peer)
{
	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}

	if (!peer) {
		return;
	}

	char addr[BT_ADDR_STR_LEN];

	hostif_bt_addr_to_str((const bt_addr_t *)peer, addr, BT_ADDR_STR_LEN);
	BT_LOG_INF("remote %s linkkey miss", addr);

	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	bt_mem_cpy(&msg->addr, peer, sizeof(bt_addr_t));
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_REMOTE_LINKKEY_MISS, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void _btsrv_br_conn_txrx_cnts_cb(struct bt_conn *conn)
{
	//uint8_t type;
	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}

	if (!conn) {
		return;
	}
}

#if defined(CONFIG_BT_SMP) || defined(CONFIG_BT_BREDR)
static void _btsrv_br_conn_identity_resolved_cb(struct bt_conn *conn, const bt_addr_le_t *rpa,
			      const bt_addr_le_t *identity)
{
	char addr_identity[BT_ADDR_LE_STR_LEN];
	char addr_rpa[BT_ADDR_LE_STR_LEN];

	hostif_bt_addr_le_to_str(identity, addr_identity, sizeof(addr_identity));
	hostif_bt_addr_le_to_str(rpa, addr_rpa, sizeof(addr_rpa));

	BT_LOG_INF("resolved_cb %s -> %s", addr_rpa, addr_identity);
}

static void _btsrv_br_conn_security_changed_cb(struct bt_conn *conn, bt_security_t level,
				 enum bt_security_err err)
{
	char addr[BT_ADDR_STR_LEN];

	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}
	if (!conn || hostif_bt_conn_get_type(conn) != BT_CONN_TYPE_BR) {
		return;
	}

	hostif_bt_addr_to_str((const bt_addr_t *)GET_CONN_BT_ADDR(conn), addr, BT_ADDR_STR_LEN);
	BT_LOG_INF("addr:%s l:%d e:%d", addr, level, err);

	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	msg->status = err;
	msg->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_SECURITY_CHANGED, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void _btsrv_br_conn_role_change_cb(struct bt_conn *conn, uint8_t role)
{
	char addr[BT_ADDR_STR_LEN];

	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}
	if (!conn || hostif_bt_conn_get_type(conn) != BT_CONN_TYPE_BR) {
		return;
	}

	hostif_bt_addr_to_str((const bt_addr_t *)GET_CONN_BT_ADDR(conn), addr, BT_ADDR_STR_LEN);
	BT_LOG_INF("role_change_cb %s %d", addr, role);

	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	msg->conn = conn;
	msg->role = role;

	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ROLE_CHANGE, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));

}

void _btsrv_br_conn_mode_change_cb(struct bt_conn *conn, uint8_t mode, uint16_t interval)
{

	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("adapter stopped");
		return;
	}
	if (!conn || hostif_bt_conn_get_type(conn) != BT_CONN_TYPE_BR) {
		return;
	}

	BT_LOG_INF("mode change hdl 0x%x mode %d interval %d", hostif_bt_conn_get_handle(conn), mode, interval);

	struct btsrv_mode_change_param* msg = (struct btsrv_mode_change_param*)btsrv_message_alloc(sizeof(struct btsrv_mode_change_param));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	msg->conn = conn;
	msg->interval = interval;
	msg->mode = mode;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_MODE_CHANGE, (uint8_t*)msg, sizeof(struct btsrv_mode_change_param));
}
#endif

static void _btsrv_act_fix_cid_data_cb(struct bt_conn *conn, uint16_t cid, uint8_t *data, uint16_t len)
{
	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("stopped");
		return;
	}
	btsrv_tws_process_act_fix_cid_data(conn, cid, data, len);
}

static bool _btsrv_br_sco_conn_req(bt_addr_t *peer)
{
	if (!s_btsrv_connect_ctx.running){
		BT_LOG_INF("stopped");
		return false;
	}

	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		if (memcmp(&s_btsrv_connect_ctx.conns[i].addr, peer, sizeof(bt_addr_t)) == 0) {
			return btsrv_sco_connect_req(s_btsrv_connect_ctx.conns[i].conn);

		}
	}
	return false;
}

static struct bt_conn_cb s_conn_callbacks = {
	.connect_req = _btsrv_br_conn_connect_req_cb,
	.sco_connect_req = _btsrv_br_sco_conn_req,
	.connected = _btsrv_br_conn_connected_cb,
	.disconnected = _btsrv_br_conn_disconnected_cb,
	.remote_linkkey_miss = _btsrv_br_conn_remote_linkkey_miss_cb,
	.txrx_cnts_updated = _btsrv_br_conn_txrx_cnts_cb,
#if defined(CONFIG_BT_SMP) || defined(CONFIG_BT_BREDR)
	.identity_resolved = _btsrv_br_conn_identity_resolved_cb,
	.security_changed = _btsrv_br_conn_security_changed_cb,
	.role_change = _btsrv_br_conn_role_change_cb,
	.mode_change = _btsrv_br_conn_mode_change_cb,
#endif
	.rx_act_fix_cid_data = _btsrv_act_fix_cid_data_cb,
};

static void btsrv_proc_link_change(uint8_t *mac, btsrv_br_conn_profile_id_t id, btsrv_br_conn_profile_state_t state)
{
	BT_LOG_INF("id:%d, state: %d   %x:%x:%x:%x:%x:%x", id, state,
		mac[5],mac[4],mac[3],
		mac[2],mac[1],mac[0]);

	switch (state) {
	case BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED:
		if (id > BTSRV_BR_CONN_PROFILE_ID_AVRCP) {
			btsrv_rdm_remove_dev(mac);
		}
		break;
	default:
		break;
	}
}

bool btsrv_connect_is_pending(void)
{
    return (p_connect != NULL) ? s_btsrv_connect_ctx.connect_is_pending : false;
}


void btsrv_br_conn_notify_profile_event(struct             bt_conn* conn, btsrv_br_conn_profile_id_t id, btsrv_br_conn_profile_state_t state)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	btsrv_sniff_update_idle_time(br_conn->conn);
	btsrv_proc_link_change(br_conn->addr.val, id, state);
}

static void btsrv_connect_security_changed(struct bt_conn *base_conn, int status)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(base_conn);
	if (!br_conn) {
		BT_LOG_ERR("NO This Conn");
		return;
	}
	if (btsrv_rdm_get_tws_role(base_conn) == BTSRV_TWS_NONE &&
		br_conn->state != BTSRV_BR_CONN_STATE_ENCRYPTED) {
		br_conn->state = BTSRV_BR_CONN_STATE_ENCRYPTED;

#ifdef CONFIG_SUPPORT_TWS
		//btsrv_event_notify(MSG_BTSRV_TWS, MSG_BTSRV_SECURITY_CHANGED, base_conn);
#endif
		btsrv_br_conn_evt_security_changed_ind_t sec_chg_ind;
		sec_chg_ind.acl_handle = br_conn->acl_handle;
		sec_chg_ind.status = status;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SECURITY_CHANGED_IND, &sec_chg_ind);
		btsrv_sniff_update_idle_time(base_conn);
	}
}

/* Be careful, it can work well when connect avrcp conflict with phone ??? */
void btsrv_connect_quick_connect_avrcp(struct bt_conn *base_conn)
{
	//bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	if (btsrv_avrcp_is_connected(base_conn)) {
		return;
	}

#if 0
	for (i = 0; i < BTSRV_SAVE_AUTOCONN_NUM; i++) {
		if (s_btsrv_connect_ctx.auto_conn[i].addr_valid &&
			!bt_mem_cmp(s_btsrv_connect_ctx.auto_conn[i].addr.val, addr->val, sizeof(bt_addr_t))) {
			/* Reconnect device, reconnect will process avrcp connect */
			return;
		}
	}
#endif
	BT_LOG_INF("quick connect avrcp\n");
	btsrv_avrcp_connect(base_conn);
}

static int btsrv_connect_a2dp_connected(struct bt_conn *base_conn)
{
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_A2DP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);

	/* Sync info after set a2dp connected */
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_A2DP, BTSRV_A2DP_NONE_EV);

	/* Same phone not connect avrcp when close/open bluetooth media */
	if (btsrv_rdm_get_tws_role(base_conn) == BTSRV_TWS_NONE) {
		//btsrv_connect_quick_connect_avrcp(base_conn);
		//btsrv_add_monitor(base_conn);
	}
	return 0;
}

static int btsrv_connect_a2dp_disconnected(struct bt_conn *base_conn)
{ 
	/* Sync info before rdm_remove_dev */
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_A2DP, BTSRV_A2DP_NONE_EV);

	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_A2DP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static int btsrv_connect_avrcp_connected(struct bt_conn *base_conn)
{
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_AVRCP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);

	/* Sync info after set avrcp connected */
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_AVRCP, BTSRV_AVRCP_NONE_EV);
	return 0;
}

static int btsrv_connect_avrcp_disconnected(struct bt_conn *base_conn)
{
	/* Sync info before rdm_remove_dev */
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_AVRCP, BTSRV_AVRCP_NONE_EV);

	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_AVRCP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);

	return 0;
}

static int btsrv_connect_hfp_connected(struct bt_conn *base_conn, uint32_t cmd)
{
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_HFP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_NONE_EV);

	return 0;
}

static int btsrv_connect_hfp_disconnected(struct bt_conn *base_conn, uint32_t cmd)
{
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_HFP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	btsrv_tws_sync_info_type(base_conn, BTSRV_SYNC_TYPE_HFP, BTSRV_HFP_NONE_EV);
	return 0;
}

static int btsrv_connect_spp_connected(struct bt_conn *base_conn)
{
	btsrv_rdm_set_spp_connected(base_conn, true);
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_SPP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	return 0;
}

static int btsrv_connect_spp_disconnected(struct bt_conn *base_conn)
{
	btsrv_rdm_set_spp_connected(base_conn, false);
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_SPP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static int btsrv_connect_pbap_connected(struct bt_conn *base_conn)
{
	bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	btsrv_rdm_set_pbap_connected(base_conn, true);
	btsrv_proc_link_change(addr->val, BTSRV_BR_CONN_PROFILE_ID_PBAPC, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	return 0;
}

static int btsrv_connect_pbap_disconnected(struct bt_conn *base_conn)
{
	bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	btsrv_rdm_set_pbap_connected(base_conn, false);
	btsrv_proc_link_change(addr->val, BTSRV_BR_CONN_PROFILE_ID_PBAPC, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static int btsrv_connect_map_connected(struct bt_conn *base_conn)
{
	bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	btsrv_rdm_set_map_connected(base_conn, true);
	btsrv_proc_link_change(addr->val, BTSRV_BR_CONN_PROFILE_ID_MAPC, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	return 0;
}

static int btsrv_connect_map_disconnected(struct bt_conn *base_conn)
{
	bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	btsrv_rdm_set_map_connected(base_conn, false);
	btsrv_proc_link_change(addr->val, BTSRV_BR_CONN_PROFILE_ID_MAPC, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static int btsrv_connect_hid_connected(struct bt_conn *base_conn)
{
	btsrv_rdm_set_hid_connected(base_conn, true);
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_HID, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);
	return 0;
}

static int btsrv_connect_hid_disconnected(struct bt_conn *base_conn)
{
	btsrv_rdm_set_hid_connected(base_conn, false);
	btsrv_br_conn_notify_profile_event(base_conn, BTSRV_BR_CONN_PROFILE_ID_HID, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
	return 0;
}

static void btsrv_controler_role_discovery(btsrv_br_conn_t* br_conn)
{
	uint8_t role;

	if (btsrv_is_snoop_conn(br_conn->conn)) {
		return;
	}

	if (hostif_bt_conn_role_discovery(br_conn->conn, &role)) {
		BT_LOG_ERR("Failed to discovery role");
		return;
	}
	br_conn->role = role;

	if (role == BT_GAP_ROLE_CENTRAL) {
		hostif_bt_conn_set_supervision_timeout(br_conn->conn, s_btsrv_connect_ctx.param.connection_timeout);
	}

	btsrv_br_conn_evt_role_change_ind_t role_chg_ind = {0};
	role_chg_ind.acl_handle = br_conn->acl_handle;
	role_chg_ind.role = role;
	role_chg_ind.status = BT_STATUS_SUCCESS;
	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND, &role_chg_ind);
}

void btsrv_br_conn_switch_role(uint16_t acl_handle, bt_gap_role_t role)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(acl_handle);
	uint8_t dev_exp_role;

	if (br_conn == NULL) {
		return;
	}

	dev_exp_role = (role == BT_GAP_ROLE_CENTRAL) ? BT_GAP_ROLE_PERIPHERAL : BT_GAP_ROLE_CENTRAL;

	if ((btsrv_rdm_get_tws_role(br_conn->conn) == BTSRV_TWS_NONE) && (br_conn->role != dev_exp_role)) {
		/* Controler request do role swith after security */
		BT_LOG_INF("Do role(%d) switch", dev_exp_role);
		hostif_bt_conn_switch_role(br_conn->conn, dev_exp_role);
	}
}

static bool btsrv_check_connectable(uint8_t role)
{
	bool connectable = true;
	uint8_t dev_role = btsrv_rdm_get_dev_role();
	uint8_t connected_cnt = btsrv_rdm_get_connected_dev(NULL, NULL);

	BT_LOG_INF("check_connectable:%d,%d,%d,%d,%d",
		role, dev_role, connected_cnt,  s_btsrv_connect_ctx.param.max_conn_num, s_btsrv_connect_ctx.param.max_phone_num);

	if (connected_cnt > s_btsrv_connect_ctx.param.max_conn_num) {
		/* Already connect max conn */
		connectable = false;
	} else if ((dev_role == BTSRV_TWS_NONE) && (role == BTSRV_TWS_NONE) &&
				(connected_cnt > s_btsrv_connect_ctx.param.max_phone_num)) {
		/* Already connect max phone number, can't connect any phone */
		connectable = false;
	} else if (dev_role != BTSRV_TWS_NONE && role != BTSRV_TWS_NONE) {
		/* Already connect as tws device, Can't connect another tws device */
		connectable = false;
	}

	return connectable;
}


static void connected_dev_cb_do_disconnect(btsrv_br_conn_t* acl_conn, uint8_t tws_dev, btsrv_br_conn_type_t disconnect_mode)
{
	if (disconnect_mode == BTSRV_BR_CONN_DEVICE_ALL) {
		if (tws_dev) {
			//btsrv_event_notify_malloc(MSG_BTSRV_TWS, MSG_BTSRV_TWS_DISCONNECT, (uint8_t *)GET_CONN_BT_ADDR(base_conn), sizeof(bt_addr_t), 0);
		} else {
			btsrv_br_disconnect(acl_conn->acl_handle);
		}
	} else if (disconnect_mode == BTSRV_BR_CONN_DEVICE_PHONE) {
		if (!tws_dev) {
			btsrv_br_disconnect(acl_conn->acl_handle);
		}
	} else if (disconnect_mode == BTSRV_BR_CONN_DEVICE_TWS) {
		if (tws_dev) {
			//btsrv_event_notify_malloc(MSG_BTSRV_TWS, MSG_BTSRV_TWS_DISCONNECT, (uint8_t *)GET_CONN_BT_ADDR(base_conn), sizeof(bt_addr_t), 0);
		}
	}
}

static void btsrv_connect_disconnect_device(btsrv_br_conn_type_t type)
{
	BT_LOG_INF("disconnect  type %d", type);
	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		btsrv_br_conn_t* br_conn = &s_btsrv_connect_ctx.conns[i];
		if (BTSRV_BR_CONN_STATE_CONNECTED == br_conn->state || 
			BTSRV_BR_CONN_STATE_ENCRYPTED == br_conn->state) {
			connected_dev_cb_do_disconnect(br_conn, 0, type);
		}
	}
}

static void btsrv_br_conn_wait_disconnect_timer_handler(void* user_data)
{
	int wait_diconnect_cnt = 0;
	int err;

	for (uint8_t i = 0; i < BTSRV_BR_CONN_MAX; i++) {
		btsrv_br_conn_t* br_conn = &s_btsrv_connect_ctx.conns[i];
		if ((br_conn->state == BTSRV_BR_CONN_STATE_CONNECTED || br_conn->state == BTSRV_BR_CONN_STATE_ENCRYPTED) &&
			(br_conn->flag_mask & BTSRV_BR_CONN_FLAG_WAIT_DISCONNECT)) {
			if (btsrv_sniff_in_sniff_mode(br_conn->conn) == false) {
				err = btsrv_br_do_disconnect(br_conn->conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
				if (!err) {
					br_conn->flag_mask &= ~BTSRV_BR_CONN_FLAG_WAIT_DISCONNECT;
					br_conn->state = BTSRV_BR_CONN_STATE_DISCONNECTING;
				}
			} else {
				hostif_bt_conn_check_exit_sniff(br_conn->conn);
				wait_diconnect_cnt++;
			}
		}
	}

	if (wait_diconnect_cnt == 0) {
		bt_timer_stop(s_btsrv_connect_ctx.wait_disconnect_timer);
	}
}

static void btsrv_br_conn_passkey_display_cb(struct bt_conn *conn, unsigned int passkey)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	msg->value = passkey;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PASSKEY_DISPLAY, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_passkey_entry_cb(struct bt_conn *conn)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PASSKEY_ENTRY, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_pairing_confirm_cb(struct bt_conn *conn)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PAIRING_CONFIRM, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_pincode_entry_cb(struct bt_conn *conn, bool highsec)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	msg->value = highsec;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PINCODE_ENTRY, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_pairing_complete_cb(struct bt_conn *conn, bool bonded)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	msg->value = bonded;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PAIRING_COMPLETE, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_pairing_failed_cb(struct bt_conn *conn, enum bt_security_err reason)
{
	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	BT_ASSERT(msg);
	bt_mem_set(msg, 0, sizeof(sizeof(btsrv_br_conn_stack_data_t)));
	msg->conn = conn;
	msg->value = reason;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_PAIRING_FAIL, (uint8_t *)msg, sizeof(btsrv_br_conn_stack_data_t));
}

static void btsrv_br_conn_read_remote_name_cb(bt_addr_t *addr, uint8_t *name)
{
	char addr_str[BT_ADDR_STR_LEN];
	btsrv_adapter_read_name_finish_t* info;
	uint32_t name_len;

	uint8_t* msg = btsrv_message_alloc(sizeof(btsrv_adapter_read_name_finish_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	bt_mem_set(msg, 0, sizeof(btsrv_adapter_read_name_finish_t));
	info = (btsrv_adapter_read_name_finish_t*)msg;

	hostif_bt_addr_to_str(addr, addr_str, BT_ADDR_STR_LEN);
	info->role = btsrv_adapter_tws_check_role(addr, name);
	BT_LOG_INF("name_cb %s %s %d", name, addr_str, info->role);
	bt_mem_cpy(&info->addr, addr->val, sizeof(bt_addr_t));
	name_len = BT_MIN(CONFIG_MAX_BT_NAME_LEN, strlen(name));
	bt_mem_cpy(info->name, name, name_len);
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_GET_NAME_FINISH, msg, sizeof(btsrv_adapter_read_name_finish_t));
}

bt_status_t btsrv_br_conn_read_remote_name(bt_addr_t* addr)
{
	BT_LOG_INF("Read name\n");
	btsrv_br_conn_evt_read_remote_name_cfm_t read_name_cfm = {0};
	int err = hostif_bt_remote_name_request(addr, btsrv_br_conn_read_remote_name_cb);
	if (err) {
		read_name_cfm.status = err;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM, &read_name_cfm);
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_br_conn_read_remote_name_cancel(bt_addr_t* addr)
{
	int ret = hostif_bt_remote_name_cancel(addr);
	btsrv_br_conn_evt_read_remote_name_cancel_cfm_t cancel_cfm = {0};
	cancel_cfm.status = ret;
	cancel_cfm.addr = addr;
	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CANCEL_CFM, &cancel_cfm);
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_br_conn_read_name_finish(void *data)
{
	BT_LOG_INF("Read name finish\n");

	btsrv_adapter_read_name_finish_t* info = (btsrv_adapter_read_name_finish_t*)data;

	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(&info->addr);
	if (br_conn == NULL) {
		BT_LOG_ERR("Can't find conn for addr");
	} else {
		uint32_t len = strlen(info->name);
		len = len > CONFIG_MAX_BT_NAME_LEN ? CONFIG_MAX_BT_NAME_LEN : len;
		bt_mem_cpy(br_conn->dev_name, info->name, len);
	}
	btsrv_br_conn_evt_read_remote_name_cfm_t read_name_cfm = {0};
	read_name_cfm.status = BT_STATUS_SUCCESS;
	read_name_cfm.name = info->name;
	read_name_cfm.len = strlen(info->name);
	read_name_cfm.addr = &info->addr;
	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM, &read_name_cfm);

	if (info->role != BTSRV_TWS_NONE) {
		uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
		p_conn[0] = (uint32_t)br_conn->conn;
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_GET_NAME_FINISH, (uint8_t*)p_conn, sizeof(void*));
	}
	return BT_STATUS_SUCCESS;
}

static void btsrv_br_connected_dev_cb_check_idle(struct bt_conn *base_conn, uint8_t tws_dev, void *cb_param)
{
	struct btsrv_conn_call_info *info = cb_param;

	info->conn_rxtx_cnt += hostif_bt_conn_get_rxtx_cnt(base_conn);
	if (btsrv_hfp_is_call_state(base_conn)) {
		info->call_busy = 1;
	}

	if ((!btsrv_sniff_in_sniff_mode(base_conn)) && btsrv_sniff_is_enable()) {
		info->sniff_active = 1;
	}
}

static void btsrv_br_conn_idle_check_timer_handler(bt_timer_handle_t handle, void* user_data)
{
	static uint32_t conn_idle_start_time = 0;
	static uint32_t call_idle_start_time = 0;
	static uint32_t pre_conn_rxtx_cnt = 0;
	struct btsrv_conn_call_info info;
	uint32_t curr_time;

	bt_mem_set(&info, 0, sizeof(info));
	btsrv_rdm_get_connected_dev(btsrv_br_connected_dev_cb_check_idle, &info);

	curr_time = bt_os_get_system_uptime();

	if ((pre_conn_rxtx_cnt != info.conn_rxtx_cnt) || info.sniff_active) {
		conn_idle_start_time = curr_time;
		pre_conn_rxtx_cnt = info.conn_rxtx_cnt;
		if (s_btsrv_connect_ctx.link_idle){
			BT_LOG_INF("LINK BUSY");
		}
		s_btsrv_connect_ctx.link_idle = 0;
	} else {
		if ((curr_time - conn_idle_start_time) > BTSRV_IDLE_TIMEOUT) {
			if (!s_btsrv_connect_ctx.link_idle){
				BT_LOG_INF("LINK IDLE");
			}
			s_btsrv_connect_ctx.link_idle = 1;
		}
	}

	if (info.call_busy) {
		call_idle_start_time = curr_time;
		s_btsrv_connect_ctx.link_idle = 0;
	}
}

bool btsrv_br_conn_link_is_idle(void)
{
	return (s_btsrv_connect_ctx.link_idle) ? true : false;
}


static struct bt_conn_auth_cb s_btsrv_br_conn_ssp_cb = {0};

static void btsrv_br_conn_set_share_addr()
{
	bt_addr_t addr = {0};
#ifdef CONFIG_USE_SHARE_TWS_MAC
	char addr_str[BT_ADDR_STR_LEN];
	btsrv_get_local_mac(addr);
	if ((bt_property_get(CFG_BT_SHARE_TWS_MAC, addr.val, BT_MAC_LEN) == BT_MAC_LEN) &&
		(hostif_bt_addr_cmp(&addr, (const bt_addr_t *)BT_ADDR_ANY))) {
		hostif_bt_set_share_bd_addr(true, addr.val);
		hostif_bt_vs_write_bt_addr(&addr);
		hostif_bt_addr_to_str(&addr, addr_str, BT_ADDR_STR_LEN);
		BT_LOG_INF("BT_SHARE_MAC: %s", addr_str);
	} else {
		/* Just for clear share dev linkkey */
		bt_mem_set(&addr, 0, sizeof(addr));
		hostif_bt_set_share_bd_addr(false, addr.val);
	}
#else
		/* Just for clear share dev linkkey */
	bt_mem_set(&addr, 0, sizeof(addr));
	hostif_bt_set_share_bd_addr(false, addr.val);
#endif
}

bt_status_t btsrv_br_conn_init(btsrv_br_conn_init_t* param, btsrv_br_evt_callback cb)
{
	bt_mem_cpy(&s_btsrv_connect_ctx.param, param, sizeof(btsrv_br_conn_init_t));
	struct bt_stack_config_link_param link_param = {0};

	uint16_t link_policy = 0;
	link_policy |= (param->feature & BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF) ? BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE : 0;
	link_policy |= (param->feature & BTSRV_BR_CONN_FEATURE_SWITCH_ROLE) ? BTSRV_BR_CONN_LINK_POLICY_ROLE_SWITCH : 0;
	hostif_bt_br_write_default_link_policy(link_policy);

	link_param.linkkey_miss_reject = (param->feature & BTSRV_BR_CONN_FEATURE_LINKKEY_MISS_REJECT) ? 1 : 0;
	hostif_bt_init_config_link_param(&link_param);

	s_btsrv_connect_ctx.cb = cb;
	s_btsrv_connect_ctx.running = true;
	btsrv_message_handler_register(BTSRV_MSG_MODULE_CONNECT, btsrv_conn_message_handler);

	static btsrv_timer_param_t s_wait_disconnect_timer_data = {.handler = btsrv_br_conn_wait_disconnect_timer_handler, .user_data = NULL};
	s_btsrv_connect_ctx.wait_disconnect_timer = btsrv_timer_create(&s_wait_disconnect_timer_data);

	s_btsrv_connect_ctx.idle_check_timer = bt_timer_create(btsrv_br_conn_idle_check_timer_handler, NULL);
	bt_timer_start(s_btsrv_connect_ctx.idle_check_timer, BTSRV_TIMER_INTERVAL, true);

	btsrv_br_conn_set_share_addr();

	btsrv_rdm_init();
	if (s_btsrv_connect_ctx.param.feature & BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF) {
		btsrv_sniff_init(&param->sniff, true);
	} else {
		btsrv_sniff_init(&param->sniff, false);
	}
	btsrv_scan_init();

	hostif_bt_conn_cb_register(&s_conn_callbacks);
	switch (param->cap) {
		case BT_GAP_IO_DISPLAY_ONLY:
		{
			BT_LOG_INF("IO Display Only");
			s_btsrv_br_conn_ssp_cb.passkey_display = btsrv_br_conn_passkey_display_cb;
			break;
		}
		case BT_GAP_IO_DISPLAY_YESNO:
		{
			BT_LOG_INF("IO Display YesNo");
			s_btsrv_br_conn_ssp_cb.passkey_display = btsrv_br_conn_passkey_display_cb;
			s_btsrv_br_conn_ssp_cb.pairing_confirm = btsrv_br_conn_pairing_confirm_cb;
			break;
		}
		case BT_GAP_IO_KEYBOARD_ONLY:
		{
			BT_LOG_INF("IO Keybord Only");
			s_btsrv_br_conn_ssp_cb.passkey_entry = btsrv_br_conn_passkey_entry_cb;
			s_btsrv_br_conn_ssp_cb.pincode_entry = btsrv_br_conn_pincode_entry_cb;
			break;
		}
		case BT_GAP_IO_NO_INPUT_OUTPUT:
		{
			BT_LOG_INF("IO No Input No Output");
			break;
		}
		default:
			BT_LOG_ERR("Invalid IO Capbilitiy");
			break;
	}
	s_btsrv_br_conn_ssp_cb.pairing_complete = btsrv_br_conn_pairing_complete_cb;
	s_btsrv_br_conn_ssp_cb.pairing_failed = btsrv_br_conn_pairing_failed_cb;
	hostif_bt_conn_auth_cb_register(&s_btsrv_br_conn_ssp_cb);

	return BT_STATUS_SUCCESS;
}

void btsrv_br_conn_deinit(void)
{
	s_btsrv_connect_ctx.running = false;
	if (bt_timer_is_exist(s_btsrv_connect_ctx.wait_disconnect_timer)) {
		bt_timer_stop(s_btsrv_connect_ctx.wait_disconnect_timer);
	}
	bt_timer_destroy(s_btsrv_connect_ctx.wait_disconnect_timer);

	if (bt_timer_is_exist(s_btsrv_connect_ctx.idle_check_timer)) {
		bt_timer_stop(s_btsrv_connect_ctx.idle_check_timer);
	}
	bt_timer_destroy(s_btsrv_connect_ctx.idle_check_timer);

	btsrv_rdm_deinit();
	btsrv_scan_deinit();
	btsrv_sniff_deinit();
}

bt_status_t btsrv_br_connect(bt_addr_t *addr)
{
	btsrv_br_conn_evt_connect_cfm_t conn_cfm;
	conn_cfm.acl_handle = 0;
	conn_cfm.addr = addr;
	conn_cfm.status = BT_STATUS_CONN_NOT_EXIST;
	btsrv_br_conn_t* acl_conn = btsrv_br_conn_find_by_addr(addr);
	if (acl_conn) {
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CFM, &conn_cfm);
	}

	acl_conn = btsrv_br_conn_malloc(addr);
	if (!acl_conn) {
		conn_cfm.status = BT_STATUS_OOM;
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CFM, &conn_cfm);
	}
	struct bt_conn *conn = hostif_bt_conn_create_br((const bt_addr_t *)addr, BT_BR_CONN_PARAM_DEFAULT);

	if (!conn) {
		BT_LOG_ERR("Connection failed");
		btsrv_br_conn_free(acl_conn);
		conn_cfm.status = BT_STATUS_FAIL;
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CFM, &conn_cfm);
	} else {
		BT_LOG_INF("Connection pending");
		/* unref connection obj in advance as app user */
		hostif_bt_conn_unref(conn);
	}
	acl_conn->state = BTSRV_BR_CONN_STATE_CONNECTING_TO;
	acl_conn->role = BT_GAP_ROLE_CENTRAL;

	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_br_do_disconnect(struct bt_conn* conn, uint8_t reason)
{
	int err = -1;
	if (hostif_bt_conn_ref(conn) == NULL) {
		BT_LOG_INF("Conn already release");
		return err;
	}

	err = hostif_bt_conn_disconnect(conn, reason);
	if (err) {
		BT_LOG_ERR("Disconnect failed %d", err);
	}

	hostif_bt_conn_unref(conn);
	return err;
}

bt_status_t btsrv_br_disconnect(uint16_t acl_handle)
{
	btsrv_br_conn_t* acl_conn = btsrv_br_conn_find_by_handle(acl_handle);
	if (!acl_conn) {
		btsrv_br_conn_evt_disconnect_ind_t disconn_ind;
		disconn_ind.acl_handle = acl_handle;
		disconn_ind.status = BT_STATUS_CONN_NOT_EXIST;
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_DISCONNECT_IND, &disconn_ind);
	}

	int err = 0;

	hostif_bt_conn_check_exit_sniff(acl_conn->conn);

	if (btsrv_sniff_in_sniff_mode(acl_conn->conn)) {
		acl_conn->flag_mask |= BTSRV_BR_CONN_FLAG_WAIT_DISCONNECT;
		if (bt_timer_is_exist(s_btsrv_connect_ctx.wait_disconnect_timer)) {
			return BT_STATUS_FAIL;
		}

		BT_LOG_INF("start_wait_disconnect_timer");
		bt_timer_start(s_btsrv_connect_ctx.wait_disconnect_timer, BTSRV_BR_CONN_WAIT_DISCONNECT_INTERVAL, true);
	} else {
		btsrv_br_do_disconnect(acl_conn->conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
		acl_conn->state = BTSRV_BR_CONN_STATE_DISCONNECTING;
	}

	return err;
}

static bt_status_t btsrv_br_connect_cancel(bt_addr_t* addr)
{
	btsrv_br_conn_evt_connect_cancel_cfm_t cancel_cfm = {0};
	cancel_cfm.addr = addr;
	cancel_cfm.status = BT_STATUS_INVALID_PARAM;
	btsrv_br_conn_t* acl_conn = btsrv_br_conn_find_by_addr(addr);
	if (!acl_conn) {
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM, &cancel_cfm);
	}

	if (BTSRV_BR_CONN_STATE_CONNECTING_TO != acl_conn->state) {
		cancel_cfm.status = BT_STATUS_CONN_EXIST;
		return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM, &cancel_cfm);
	}

	int err;
	struct bt_conn *conn;

	conn = hostif_bt_conn_br_acl_connecting((const bt_addr_t *)addr);
	if (conn) {
		/* In connecting, hostif_bt_conn_disconnect will cancal connect */
		err = hostif_bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
		hostif_bt_conn_unref(conn);
		if (err) {
			cancel_cfm.status = err;
		} else {
			btsrv_br_conn_free(acl_conn);
			cancel_cfm.status = BT_STATUS_SUCCESS;
		}
		BT_LOG_INF("Cancal connect %d", err);
	} else {
		cancel_cfm.status = BT_STATUS_CONN_EXIST;
	}
	return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM, &cancel_cfm);
}

bt_gap_role_t btsrv_br_conn_get_role(uint16_t acl_handle)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(acl_handle);
	if (!br_conn) {
		return 0xFF;
	}
	return br_conn->role;
}

bt_status_t btsrv_br_conn_set_connection_timeout(uint16_t acl_handle, uint16_t timeout)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(acl_handle);
	if (!br_conn) {
		return BT_STATUS_INVALID_PARAM;
	}

	btsrv_br_conn_evt_set_conn_timeout_cfm_t timeout_cfm;
	timeout_cfm.status = BT_STATUS_SUCCESS;
	timeout_cfm.acl_handle = acl_handle;
	if (br_conn->role != BT_GAP_ROLE_CENTRAL) {
		timeout_cfm.status = BT_STATUS_INVALID_STATE;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SET_CONN_TIMEOUT_CFM, &timeout_cfm);
		return BT_STATUS_INVALID_STATE;
	}
	int ret = hostif_bt_conn_set_supervision_timeout(br_conn->conn, timeout);
	if (ret) {
		timeout_cfm.status = BT_STATUS_FAIL;
	}
	return btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SET_CONN_TIMEOUT_CFM, &timeout_cfm);
}

bt_status_t btsrv_br_conn_user_confirm_response(bt_addr_t* addr, bool accept)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(addr);
	if (!br_conn) {
		return BT_STATUS_INVALID_PARAM;
	}
	return bt_conn_auth_pairing_confirm(br_conn->conn);
}

bt_status_t btsrv_br_conn_passkey_confirm_response(bt_addr_t* addr, uint32_t value)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(addr);
	if (!br_conn) {
		return BT_STATUS_INVALID_PARAM;
	}
	return bt_conn_auth_passkey_entry(br_conn->conn, value);
}

bt_status_t btsrv_br_conn_pin_code_confirm_response(bt_addr_t* addr, uint8_t len, uint8_t* pin_code)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(addr);
	if (!br_conn) {
		return BT_STATUS_INVALID_PARAM;
	}
	return bt_conn_auth_pincode_entry(br_conn->conn, pin_code);
}

btsrv_br_conn_profile_mask_t btsrv_br_conn_get_connected_profile_state(uint16_t acl_handle)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(acl_handle);
	if (!br_conn) {
		return BT_STATUS_INVALID_PARAM;
	}

	return br_conn->profile_state;
}

static void btsrv_br_conn_handle_evt_connected(bt_addr_t* addr, struct bt_conn* conn, uint8_t err)
{
	btsrv_br_conn_evt_connect_cfm_t conn_cfm = {0};
	conn_cfm.addr = addr;
	char addr_buf[BT_ADDR_STR_LEN] = {0};
	hostif_bt_addr_to_str(addr, addr_buf, BT_ADDR_STR_LEN);
	BT_LOG_INF("Connected %s, %p, err: %d", addr_buf, conn, err);

	btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(addr);
	if (!br_conn) {
		BT_LOG_ERR("Don't find conn");
		if (!err){
			hostif_bt_conn_unref(conn);
		}
		return;
	}
	if (err) {
		conn_cfm.acl_handle = 0;
		conn_cfm.status = err;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CFM, &conn_cfm);

		uint16_t msg_len = sizeof(bt_addr_t) + sizeof(uint8_t);
		uint8_t* msg = btsrv_message_alloc(msg_len);
		bt_mem_cpy(msg, addr, sizeof(bt_addr_t));
		msg[sizeof(bt_addr_t)] = err;
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_TWS_CONNECTED, msg, msg_len);

		if (br_conn) {
			btsrv_br_conn_free(br_conn);
		}
	} else {
		int ret = btsrv_rdm_add_dev(conn);
		if (ret < 0) {
			BT_LOG_ERR("Should not run to here!!!!");
			return;
		}

		s_btsrv_connect_ctx.connect_is_pending = 1;
		s_btsrv_connect_ctx.connected_num++;
		br_conn->state = BTSRV_BR_CONN_STATE_CONNECTED;
		br_conn->conn = conn;
		br_conn->sniff.conn = conn;
		br_conn->sniff.enable = br_conn->link_policy & BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE ? 1 : 0;
		br_conn->sniff.sniff_mode = 0;
		br_conn->acl_handle = hostif_bt_conn_get_handle(conn);

		conn_cfm.acl_handle = br_conn->acl_handle;
		conn_cfm.status = BT_STATUS_SUCCESS;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_CONNECT_CFM, &conn_cfm);

		btsrv_sniff_update_idle_time(conn);
		btsrv_controler_role_discovery(br_conn);
		btsrv_base_set_system_performance(false);
		/* ref for bt servcie process MSG_BTSRV_CONNECTED,
		 * need unref conn after process MSG_BTSRV_CONNECTED.
		 */
		hostif_bt_conn_unref(conn);
	}
}

static void btsrv_br_conn_handle_evt_disconnected(struct bt_conn* conn, uint8_t reason)
{
	int role;
    uint8_t type;
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("disconnected: Don't find conn");
		return;
	}

	if (reason == BT_HCI_ERR_UNKNOWN_CONN_ID){
		uint16_t acl_handle = hostif_bt_conn_get_handle(conn);
		if (acl_handle != br_conn->acl_handle){
			BT_LOG_ERR("reason: %x hdl %x %x ", reason, acl_handle, br_conn->acl_handle);
			return;
		}
	}
	role = btsrv_rdm_get_tws_role(conn);
    type = hostif_bt_conn_get_type(conn);
	BT_LOG_INF("hdl: %x, reason: %x", br_conn->acl_handle, reason);

#ifdef CONFIG_SUPPORT_TWS
	if (role == BTSRV_TWS_NONE) {
		/* Connected, but still not change to tws pending or tws role,
		 * receive disconnect, need notify tws exit connecting state.
		 */
		uint8_t* msg = btsrv_message_alloc(sizeof(bt_addr_t));
		bt_mem_cpy(msg, &br_conn->addr, sizeof(bt_addr_t));
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_TWS_DISCONNECTED_ADDR, msg, sizeof(bt_addr_t));

		/* Phone disconnect need check and change active snoop link */
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_TWS_PHONE_ACTIVE_CHANGE, NULL, 0);
	} else if (role > BTSRV_TWS_NONE) {
		struct bt_conn* base_conn = (struct bt_conn*)btsrv_message_alloc(sizeof(struct bt_conn*));
		base_conn = conn;
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_TWS_DISCONNECTED, base_conn, sizeof(struct bt_conn*));
	}
#endif

	btsrv_br_conn_evt_disconnect_ind_t disc_ind = {0};
	disc_ind.acl_handle = br_conn->acl_handle;
	disc_ind.status = reason;
	if (br_conn->flag_mask & BTSRV_BR_CONN_FLAG_LINKKEY_MISS) {
		disc_ind.status = BT_STATUS_LINKKEY_MISS;
	}
	s_btsrv_connect_ctx.connected_num--;

	btsrv_sniff_update_idle_time(conn);
	btsrv_rdm_base_disconnected(conn);
	btsrv_rdm_remove_dev(br_conn->addr.val);
	btsrv_br_conn_free(br_conn);

	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_DISCONNECT_IND, &disc_ind);
}

static void btsrv_br_conn_handle_evt_role_change(struct bt_conn* conn, bt_gap_role_t role)
{
	BT_LOG_INF("new rolo: %d", role);
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No this conn, role: %d", role);
		return;
	}
	br_conn->role = role;
	if (role == BT_GAP_ROLE_CENTRAL) {
		hostif_bt_conn_set_supervision_timeout(conn, s_btsrv_connect_ctx.param.connection_timeout);
	}
	btsrv_sniff_update_idle_time(conn);

	btsrv_br_conn_evt_role_change_ind_t role_chg_ind = {0};
	role_chg_ind.acl_handle = br_conn->acl_handle;
	role_chg_ind.role = role;
	role_chg_ind.status = BT_STATUS_SUCCESS;
	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND, &role_chg_ind);

	btsrv_br_conn_stack_data_t* msg = (btsrv_br_conn_stack_data_t*)btsrv_message_alloc(sizeof(btsrv_br_conn_stack_data_t));
	if (!msg) {
		BT_LOG_ERR("OOM");
		return;
	}
	msg->conn = conn;
	msg->role = role;

	btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_TWS_ROLE_CHANGE, (uint8_t*)msg, sizeof(btsrv_br_conn_stack_data_t));	
}

uint8_t btsrv_br_conn_get_connected_device_num(btsrv_br_conn_type_t type)
{
	if (BTSRV_BR_CONN_DEVICE_TWS == type) {
		return 0;
	}
	return s_btsrv_connect_ctx.connected_num;
}

void btsrv_br_conn_set_profile_state(struct bt_conn* conn, btsrv_br_conn_profile_id_t id, btsrv_br_conn_profile_state_t state)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p, id: %d, state: %d", conn, id, state);
		return;
	}

	if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED) {
		BTSRV_BR_CONN_SET_PROFILE_CONNECTED(br_conn->profile_state, id);
	} else {
		BTSRV_BR_CONN_SET_PROFILE_DISCONNECTED(br_conn->profile_state, id);
	}

	switch (id)
	{
		case BTSRV_BR_CONN_PROFILE_ID_A2DP:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED) {
				BT_LOG_INF("MSG_BTSRV_A2DP_CONNECTED");
				btsrv_connect_a2dp_connected(conn);
				if (btsrv_rdm_get_tws_role(conn) != BTSRV_TWS_NONE) {
					uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
					p_conn[0] = (uint32_t)conn;
					btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_A2DP_CONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
				} else {
					/* Phone a2dp may in connecting when receive MSG_BTSRV_A2DP_CHECK_SWITCH_SBC
					 * check agine when phone a2dp connected.
					 */
					btsrv_connect_check_switch_sbc();
					btsrv_connect_proc_switch_sbc_state(conn, BTSRV_MSG_ID_A2DP_CONNECTED);
				}
			} else {
				BT_LOG_INF("MSG_BTSRV_A2DP_DISCONNECTED");
				if (btsrv_rdm_get_tws_role(conn) != BTSRV_TWS_NONE) {
					uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
					p_conn[0] = (uint32_t)conn;
					btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_A2DP_DISCONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
				}
				
				btsrv_connect_a2dp_disconnected(conn);
				btsrv_connect_proc_switch_sbc_state(conn, BTSRV_MSG_ID_A2DP_DISCONNECTED);
				btsrv_base_set_system_performance(false);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_AVRCP:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED) {
				BT_LOG_INF("MSG_BTSRV_AVRCP_CONNECTED");
				btsrv_connect_avrcp_connected(conn);
			} else {
				BT_LOG_INF("MSG_BTSRV_AVRCP_DISCONNECTED");
				btsrv_connect_avrcp_disconnected(conn);
				btsrv_base_set_system_performance(false);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_HFP:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED) {
				BT_LOG_INF("MSG_BTSRV_HFP_CONNECTED");
				uint32_t* p_conn = NULL;
				//btsrv_rdm_set_hfp_role(conn,BTSRV_HFP_ROLE_HF);
				btsrv_connect_hfp_connected(conn, BTSRV_MSG_ID_HFP_CONNECTED);

				if (btsrv_rdm_get_tws_role(conn) >= BTSRV_TWS_PENDING) {
					p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
					if (!p_conn) {
						BT_LOG_ERR("OOM");
						return;
					}
					p_conn[0] = (uint32_t)conn;
					btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_HFP_CONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
				}
			} else {
				BT_LOG_INF("MSG_BTSRV_HFP_DISCONNECTED");
				uint32_t* p_conn = NULL;
				btsrv_connect_hfp_disconnected(conn, BTSRV_MSG_ID_HFP_DISCONNECTED);
				if (btsrv_rdm_get_tws_role(conn) >= BTSRV_TWS_PENDING) {
					p_conn = (uint32_t*)btsrv_message_alloc(sizeof(uint32_t));
					if (!p_conn) {
						BT_LOG_ERR("OOM");
						return;
					}
					p_conn[0] = (uint32_t)conn;
					btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_HFP_DISCONNECTED, (uint8_t*)p_conn, sizeof(uint32_t));
				}
				btsrv_base_set_system_performance(false);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_SPP:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED){
				btsrv_connect_spp_connected(conn);
			} else {
				btsrv_connect_spp_disconnected(conn);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_PBAPC:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED){
				btsrv_connect_pbap_connected(conn);
			} else {
				btsrv_connect_pbap_disconnected(conn);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_MAPC:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED){
				btsrv_connect_map_connected(conn);
			} else {
				btsrv_connect_map_disconnected(conn);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_HID:
		{
			if (state == BTSRV_BR_CONN_PROFILE_STATE_CONNECTED){
				btsrv_connect_hid_connected(conn);
			} else {
				btsrv_connect_hid_disconnected(conn);
			}
			break;
		}
		case BTSRV_BR_CONN_PROFILE_ID_TWS:
		default:
			break;
	}
}

bool btsrv_br_conn_is_encrypted(struct bt_conn* conn)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p", conn);
		return false;
	}

	return br_conn->state == BTSRV_BR_CONN_STATE_ENCRYPTED ? true : false;
}

bt_gap_role_t btsrv_br_conn_get_role_by_conn(struct bt_conn* conn)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p", conn);
		return BT_GAP_ROLE_PERIPHERAL;
	}
	return br_conn->role;
}

bool btsrv_br_conn_support_sniff(struct bt_conn* conn)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p", conn);
		return false;
	}
	return (br_conn->link_policy & BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE) ? true : false;
}

btsrv_br_conn_sniff_t* btsrv_br_conn_get_sniff_info(struct bt_conn* conn)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p", conn);
		return NULL;
	}
	return &br_conn->sniff;
}

uint8_t btsrv_br_conn_get_all_sniff_info(btsrv_br_conn_sniff_t* sniff_info_buf[], uint8_t count)
{
	uint8_t sniff_count = 0;
	for (uint8_t i = 0; i < count; i++) {
		if (s_btsrv_connect_ctx.conns[i].state == BTSRV_BR_CONN_STATE_ENCRYPTED) {
			sniff_info_buf[sniff_count++] = &s_btsrv_connect_ctx.conns[i].sniff;
		}
	}
	return sniff_count;
}


bt_status_t btsrv_br_conn_set_link_policy(struct bt_conn* conn, bool sniff_enable)
{
	btsrv_br_conn_t* br_conn = btsrv_br_conn_find(conn);
	if (!br_conn) {
		BT_LOG_ERR("No This Conn: %p", conn);
		return BT_STATUS_INVALID_PARAM;
	}
	if (sniff_enable) {
		br_conn->link_policy |= BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE;
	} else {
		br_conn->link_policy &= ~BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE;
	}
	return hostif_bt_set_link_policy(br_conn->acl_handle, br_conn->link_policy);
}

bt_status_t btsrv_br_conn_set_default_link_policy(bool sniff)
{
	uint16_t link_policy = 0;
	if (s_btsrv_connect_ctx.param.feature & BTSRV_BR_CONN_FEATURE_SWITCH_ROLE) {
		link_policy |= BTSRV_BR_CONN_LINK_POLICY_ROLE_SWITCH;
	}

	if (sniff) {
		s_btsrv_connect_ctx.param.feature |= BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF;
		link_policy |= BTSRV_BR_CONN_LINK_POLICY_SNIFF_MODE;
	} else {
		s_btsrv_connect_ctx.param.feature &= ~BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF;
	}
	return hostif_bt_br_write_default_link_policy(link_policy);
}

bt_status_t btsrv_conn_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	BT_LOG_INF("Id: %x, data: %x, len: %d", id, (uint32_t)data, len);
	if (!s_btsrv_connect_ctx.running) {
		return BT_STATUS_DISALLOW;
	}
	switch (id) {
		case BTSRV_MSG_ID_CONNECT_STOP:
		{
			btsrv_br_conn_deinit();
			break;
		}
		case BTSRV_MSG_ID_CONNECT_TO:
		{
			btsrv_br_connect((bt_addr_t*)data);
			break;
		}
		case BTSRV_MSG_ID_DISCONNECT:
		{
			btsrv_br_disconnect(*((uint16_t*)data));
			break;
		}
		case BTSRV_MSG_ID_CANCEL_CONNECT:
		{
			btsrv_br_connect_cancel((bt_addr_t*)data);
			break;
		}
		case BTSRV_MSG_ID_CONNECTED:
		{
			btsrv_br_conn_stack_data_t* p = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_handle_evt_connected(&p->addr, p->conn, p->status);
			break;
		}
		case BTSRV_MSG_ID_DISCONNECTED:
		{
			btsrv_br_conn_stack_data_t* p = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_handle_evt_disconnected(p->conn, p->status);
			break;
		}
		case BTSRV_MSG_ID_ENABLE_SCAN_CMPL:
		{
			btsrv_br_conn_handle_enable_cmpl_evt();
			break;
		}
		case BTSRV_MSG_ID_ENABLE_SCAN:
		{
			bt_gap_scan_t scan = data[sizeof(btsrv_br_conn_scan_param_t)];
			btsrv_br_conn_scan_param_t* param = (btsrv_br_conn_scan_param_t*)data;
			btsrv_br_conn_scan_enable(scan, param);
			break;
		}
		case BTSRV_MSG_ID_ENABLE_INQUIRY:
		{
			btsrv_br_conn_inquiry_param_t* param = (btsrv_br_conn_inquiry_param_t*)data;
			btsrv_br_inquiry_enable(param);
			break;
		}
		case BTSRV_MSG_ID_DISABLE_INQUIRY:
		{
			btsrv_br_inquiry_disable();
			break;
		}
		case BTSRV_MSG_ID_READ_REMOTE_NAME:
		{
			btsrv_br_conn_read_remote_name((bt_addr_t*)data);
			break;
		}
		case BTSRV_MSG_ID_READ_REMOTE_NAME_CANCEL:
		{
			btsrv_br_conn_read_remote_name_cancel((bt_addr_t*)data);
			break;
		}
		case BTSRV_MSG_ID_GET_NAME_FINISH:
		{
			btsrv_adapter_read_name_finish_t* name = (btsrv_adapter_read_name_finish_t*)data;
			btsrv_br_conn_read_name_finish(data);
			if (!btsrv_check_connectable(name->role)) {
				btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(&name->addr);
				if (br_conn->state == BTSRV_BR_CONN_STATE_CONNECTED || 
					br_conn->state == BTSRV_BR_CONN_STATE_ENCRYPTED) {
					btsrv_br_do_disconnect(br_conn->conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
				}
			}
			break;
		}
		case BTSRV_MSG_ID_SWITCH_ROLE:
		{
			uint16_t* handle = (uint16_t*)data;
			bt_gap_role_t* role = (bt_gap_role_t*)&data[sizeof(uint16_t)];
			btsrv_br_conn_switch_role(*handle, *role);
			break;
		}
		case BTSRV_MSG_ID_ROLE_CHANGE:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_handle_evt_role_change(p_data->conn, p_data->role);
			break;
		}
		case BTSRV_MSG_ID_PASSKEY_DISPLAY:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_passkey_notify_ind_t passkey_ind = {0};
			passkey_ind.addr = &br_conn->addr;
			passkey_ind.num_value = p_data->value;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_PASSKEY_NOTIFY_IND, &passkey_ind);
			break;
		}
		case BTSRV_MSG_ID_PASSKEY_ENTRY:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_passkey_req_ind_t passkey_req = {0};
			passkey_req.addr = &br_conn->addr;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_PASSKEY_REQ_IND, &passkey_req);
			break;
		}
		case BTSRV_MSG_ID_PAIRING_CONFIRM:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_user_confirm_req_ind_t user_cfm = {0};
			user_cfm.addr = &br_conn->addr;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_USER_CONFIRM_IND, &user_cfm);
			break;
		}
		case BTSRV_MSG_ID_PINCODE_ENTRY:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_pin_code_req_ind_t pin_code_req_ind = {0};
			pin_code_req_ind.addr = &br_conn->addr;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_PIN_CODE_REQ_IND, &pin_code_req_ind);
			break;
		}
		case BTSRV_MSG_ID_PAIRING_COMPLETE:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_ssp_complete_ind_t complete_cfm = {0};
			complete_cfm.addr = &br_conn->addr;
			complete_cfm.status = BT_STATUS_SUCCESS;
			complete_cfm.bond = p_data->value;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND, &complete_cfm);
			break;
		}
		case BTSRV_MSG_ID_PAIRING_FAIL:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find(p_data->conn);
			btsrv_br_conn_evt_ssp_complete_ind_t complete_cfm = {0};
			complete_cfm.addr = &br_conn->addr;
			complete_cfm.status = p_data->value;
			complete_cfm.bond = false;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND, &complete_cfm);
			break;
		}
		case BTSRV_MSG_ID_ENABLE_SNIFF:
		{
			uint16_t* handle = (uint16_t*)data;
			bool* enable = (bool*)&data[sizeof(uint16_t)];
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(*handle);
			if (!br_conn){
				BT_LOG_INF("br_conn null");
				break;
			}

			bt_status_t err = btsrv_sniff_enable_by_conn(&br_conn->sniff, *enable);
			btsrv_br_conn_evt_sniff_enable_cfm_t sniff_cfm = {0};
			sniff_cfm.acl_handle = *handle;
			sniff_cfm.status = err;
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SNIFF_ENABLE_CFM, &sniff_cfm);
			break;
		}

		case BTSRV_MSG_ID_SETUP_QOS:
		{
			uint16_t* handle = (uint16_t*)data;
			btsrv_br_conn_qos_param_t* param = (btsrv_br_conn_qos_param_t*)&data[sizeof(uint16_t)];
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(*handle);
			struct bt_conn_qos_param _param = {0};
			_param.conn = br_conn->conn;
			_param.flags = 0;
			_param.service_type = param->type;
			_param.token_rate = param->token_rate;
			_param.peak_bandwidth = param->peak_bandwidth;
			_param.delay_variation = param->delay_variation;
			_param.latency = param->latency;
			hostif_bt_conn_qos_setup(&_param);
			break;
		}
		case BTSRV_MSG_ID_REMOTE_LINKKEY_MISS:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_addr(&p_data->addr);
			br_conn->flag_mask |= BTSRV_BR_CONN_FLAG_LINKKEY_MISS;
			break;
		}
		case BTSRV_MSG_ID_DISCONNECT_BY_TYPE:
		{
			btsrv_br_conn_type_t* type = (btsrv_br_conn_type_t*)data;
			btsrv_connect_disconnect_device(*type);
			break;
		}

		case BTSRV_MSG_ID_SECURITY_CHANGED:
		{
			btsrv_br_conn_stack_data_t* p_data = (btsrv_br_conn_stack_data_t*)data;
			btsrv_connect_security_changed(p_data->conn, p_data->status);
			break;
		}
		case BTSRV_MSG_ID_MODE_CHANGE:
		{
			btsrv_sniff_mode_change(data);
			break;
		}
		case BTSRV_MSG_ID_HFG_CONNECTED:
		{
			BT_LOG_INF("MSG_BTSRV_HFP_AG_CONNECTED");
			uint32_t* p_conn = (uint32_t*)data;
			struct bt_conn* conn = (struct bt_conn*)p_conn[0];
			uint32_t* param = NULL;

			btsrv_connect_hfp_connected(conn, BTSRV_MSG_ID_HFG_CONNECTED);
			if (btsrv_rdm_get_tws_role(conn) >= BTSRV_TWS_PENDING) {
				param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
				param[0] = (uint32_t)conn;
				btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_HFG_CONNECTED, (uint8_t*)param, sizeof(void*));
			}
			param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
			param[0] = (uint32_t)conn;
			btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_CONNECTED, (uint8_t*)param, sizeof(void*));
			break;
		}
		case BTSRV_MSG_ID_HFG_DISCONNECTED:
		{
			uint32_t* p_conn = (uint32_t*)data;
			struct bt_conn* conn = (struct bt_conn*)p_conn[0];
			BT_LOG_INF("MSG_BTSRV_HFP_DISCONNECTED");
			/* Why need check btsrv_rdm_is_hfp_connected ?? */
			if (btsrv_rdm_is_hfp_connected(conn)) {
				btsrv_connect_hfp_disconnected(conn, BTSRV_MSG_ID_HFG_DISCONNECTED);
			}
			if (btsrv_rdm_get_tws_role(conn) >= BTSRV_TWS_PENDING) {
				uint32_t* param = (uint32_t*)btsrv_message_alloc(sizeof(void*));
				param[0] = (uint32_t)conn;
				btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_DISCONNECTED, (uint8_t*)param, sizeof(void*));
			}
			btsrv_base_set_system_performance(false);
			break;
		}

		case BTSRV_MSG_ID_ADJUST_LINK_TIME:
		{
			uint16_t* msg = (uint16_t*)data;
			btsrv_br_conn_t* br_conn = btsrv_br_conn_find_by_handle(msg[0]);
			if (!br_conn) {
				return BT_STATUS_FAIL;
			}
			BT_LOG_INF("adjust link time hdl:%x, time:%d", msg[0], msg[1]);
			hostif_bt_vs_adjust_link_time(br_conn->conn, msg[1]);
			break;
		}
		case BTSRV_MSG_ID_GLOABL_SNIFF_ENABLE:
		{
			uint8_t len = data[0];
			bool enable = data[1] ? true: false;
			btsrv_br_conn_sniff_param_t* sniff = NULL;
			if (len > 1) {
				sniff = (btsrv_br_conn_sniff_param_t*)&data[2];
			}
			btsrv_br_conn_evt_global_sniff_enable_cfm_t global_sniff;
			global_sniff.status = btsrv_sniff_enable(enable, sniff);
			btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_GLOBAL_SNIFF_ENABLE_CFM, &global_sniff);
			break;
		}
		default:
			BT_LOG_WRN("unknown message %d", id);
			break;
	}
	return BT_STATUS_SUCCESS;
}

void btsrv_br_conn_dump_info(void)
{
	btsrv_rdm_dump_info();
	btsrv_scan_dump_info();
#ifdef CONFIG_SUPPORT_TWS
	btsrv_tws_dump_info();
#endif
}

