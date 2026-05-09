/* conn.c - Bluetooth connection handling */

/*
 * Copyright (c) 2015-2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "bt_types.h"
#include "bt_debug.h"
#include "bt_list.h"
#include "bt_str.h"

#include <acts_bluetooth/hci.h>
#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/att.h>
#include <acts_bluetooth/addr.h>

#include "hci_core.h"
#include "id.h"
#include "adv.h"
#include "conn_internal.h"
#include "l2cap_internal.h"
#include "keys.h"
#include "smp.h"
#include "ssp.h"
#include "att_internal.h"
#include "gatt_internal.h"
#include "iso_internal.h"
#include "hfp_internal.h"
#include "common_internal.h"
#include "bt_list.h"

extern struct bt_conn acl_conns[CONFIG_BT_MAX_CONN];
extern struct bt_conn sco_conns[CONFIG_BT_MAX_BR_CONN];
extern struct bt_conn acl_le_adv_conn;
extern struct net_data_pool host_tx_pool;

#define SNIFF_ENTER_EXIT_TIMEOUT		1100		/* Enter sniff or exit sniff timeout */
#define SNIFF_MAX_INTERVAL		800		/* 800*0.625ms = 500ms */
#define SNIFF_MIN_INTERVAL		800		/* 800*0.625ms = 500ms */
#define SNIFF_ATTEMPT			4
#define SNIFF_TIMEOUT			1
#define SNIFF_ENTER_IDLE_CNT	5
#define CONN_TX_PKT_RESERVE		2

/* How long until we cancel HCI_LE_Create_Connection */
#define CONN_TIMEOUT	BT_OS_SEC(3)
//static uint8_t bt_conn_enable_sniff_check;
//static struct k_delayed_work sniff_mode_work;
static uint16_t bt_conn_br_tx_pending_cnt(struct bt_conn *conn);
static bool bt_conn_check_pkts(struct bt_conn *conn);
static void bt_conn_set_wait_pkts(struct bt_conn *conn);
static bool bt_conn_check_wait_pkts(struct bt_conn *conn);
static int bt_conn_wait_signal_event(struct bt_conn *conn,
			bt_event_handle_t events[], uint8_t *br_signal, uint8_t *le_signal);

/* Actions add end */

/* Peripheral timeout to initialize Connection Parameter Update procedure */
#define CONN_UPDATE_TIMEOUT  CONFIG_BT_CONN_PARAM_UPDATE_TIMEOUT

struct tx_meta {
	struct bt_conn_tx *tx;
};

#define tx_data(buf) ((struct tx_meta *)net_buf_user_data(buf))
struct net_buf_pool* acl_tx_pool = NULL;
struct net_buf_pool* tws_media_tx_pool = NULL;
struct net_buf_pool* tws_sync_tx_pool = NULL;

#if CONFIG_BT_L2CAP_TX_FRAG_COUNT > 0

#if defined(CONFIG_BT_CTLR_TX_BUFFER_SIZE)
#define FRAG_SIZE BT_L2CAP_BUF_SIZE(CONFIG_BT_CTLR_TX_BUFFER_SIZE - 4)
#else
#define FRAG_SIZE BT_L2CAP_BUF_SIZE(CONFIG_BT_L2CAP_TX_MTU)
#endif

/* Dedicated pool for fragment buffers in case queued up TX buffers don't
 * fit the controllers buffer size. We can't use the acl_tx_pool for the
 * fragmentation, since it's possible that pool is empty and all buffers
 * are queued up in the TX queue. In such a situation, trying to allocate
 * another buffer from the acl_tx_pool would result in a deadlock.
 */
struct net_buf_pool* frag_pool = NULL;

#endif /* CONFIG_BT_L2CAP_TX_FRAG_COUNT > 0 */

//#if defined(CONFIG_BT_SMP) || defined(CONFIG_BT_BREDR)		/* For build lib, always keep member */
const struct bt_conn_auth_cb *bt_auth;
const struct bt_conn_auth_cb *le_auth;
//#endif /* CONFIG_BT_SMP || CONFIG_BT_BREDR */

static struct bt_conn_cb *callback_list = NULL;

static struct bt_conn_tx conn_tx[CONFIG_BT_CONN_TX_MAX];
static bt_fifo_handle_t free_tx;

#if defined(CONFIG_BT_ISO)
/* Callback TX buffers for ISO */
static struct bt_conn_tx iso_tx[CONFIG_BT_ISO_TX_BUF_COUNT];

int bt_conn_iso_init(void)
{
	for (uint32_t i = 0; i < BT_ARRAY_SIZE(iso_tx); i++) {
		bt_os_fifo_put(free_tx, &iso_tx[i]);
	}

	return 0;
}
#endif /* CONFIG_BT_ISO */

bt_sem_handle_t bt_conn_get_pkts(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		return bt_dev.br.pkts;
	}
#endif /* CONFIG_BT_BREDR */
#if defined(CONFIG_BT_ISO)
	if (conn->type == BT_CONN_TYPE_ISO && bt_dev.le.iso_mtu) {
		if (bt_os_sem_get_limit(bt_dev.le.iso_pkts)) {
			return bt_dev.le.iso_pkts;
		}
	}
#endif /* CONFIG_BT_ISO */
	return bt_dev.le.acl_pkts;
}

static inline const char *state2str(bt_conn_state_t state)
{
	switch (state) {
	case BT_CONN_DISCONNECTED:
		return "disconnected";
	case BT_CONN_DISCONNECT_COMPLETE:
		return "disconnect-complete";
	case BT_CONN_CONNECT_SCAN:
		return "connect-scan";
	case BT_CONN_CONNECT_DIR_ADV:
		return "connect-dir-adv";
	case BT_CONN_CONNECT_ADV:
		return "connect-adv";
	case BT_CONN_CONNECT_AUTO:
		return "connect-auto";
	case BT_CONN_CONNECT:
		return "connect";
	case BT_CONN_CONNECTED:
		return "connected";
	case BT_CONN_DISCONNECT:
		return "disconnect";
	case BT_CONN_CONNECT_COMPLETE:
		return "connect-complete";		
	default:
		return "(unknown)";
	}
}

static void notify_connected(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->connected) {
			cb->connected(conn, conn->err);
		}
	}

	if (conn->type == BT_CONN_TYPE_BR || conn->type == BT_CONN_TYPE_BR_SNOOP) {
		conn->br.mode = 0;
		conn->br.mode_entering = 0;
		conn->br.mode_exiting = 0;
		conn->br.flags = 0;
	}

	if (!conn->err && conn->type == BT_CONN_TYPE_LE) {
		bt_gatt_connected(conn);
	}
}

static void notify_disconnected(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->disconnected) {
			cb->disconnected(conn, conn->err);
		}
	}

#ifdef CONFIG_BT_SPP
	if (conn->type == BT_CONN_TYPE_BR) {
		extern void bt_spp_conn_disconnect_notify(struct bt_conn *conn);
		bt_spp_conn_disconnect_notify(conn);
	}
#endif
}

#if defined(CONFIG_BT_REMOTE_INFO)
void notify_remote_info(struct bt_conn *conn)
{
	struct bt_conn_remote_info remote_info;
	struct bt_conn_cb *cb;
	int err;

	err = bt_conn_get_remote_info(conn, &remote_info);
	if (err) {
		BT_LOG_DBG("Notify remote info failed %d", err);
		return;
	}

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->remote_info_available) {
			cb->remote_info_available(conn, &remote_info);
		}
	}
}
#endif /* defined(CONFIG_BT_REMOTE_INFO) */

void notify_le_param_updated(struct bt_conn *conn,uint8_t status)
{
	struct bt_conn_cb *cb;

	/* If new connection parameters meet requirement of pending
	 * parameters don't send slave conn param request anymore on timeout
	 */
    if(!status){
        if (bt_flag_is_set_bit(conn->flags, BT_CONN_SLAVE_PARAM_SET) &&
            conn->le.interval >= conn->le.interval_min &&
            conn->le.interval <= conn->le.interval_max &&
            conn->le.latency == conn->le.pending_latency &&
            conn->le.timeout == conn->le.pending_timeout) {
            bt_flag_clean_bit(&conn->flags, BT_CONN_SLAVE_PARAM_SET);
        }
    }
	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->le_param_updated) {
			cb->le_param_updated(conn, conn->le.interval,
					     conn->le.latency,
					     conn->le.timeout,status);
		}
	}
}

#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
void notify_le_data_len_updated(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->le_data_len_updated) {
			cb->le_data_len_updated(conn, &conn->le.data_len);
		}
	}
}
#endif

#if defined(CONFIG_BT_USER_PHY_UPDATE)
void notify_le_phy_updated(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->le_phy_updated) {
			cb->le_phy_updated(conn, &conn->le.phy);
		}
	}
}
#endif


void notify_remote_linkkey_miss(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->remote_linkkey_miss) {
			cb->remote_linkkey_miss(&conn->br.dst);
		}
	}

}


bool le_param_req(struct bt_conn *conn, struct bt_le_conn_param *param)
{
	struct bt_conn_cb *cb;

	if (!bt_le_conn_params_valid(param)) {
		return false;
	}

	for (cb = callback_list; cb; cb = cb->_next) {
		if (!cb->le_param_req) {
			continue;
		}

		if (!cb->le_param_req(conn, param)) {
			return false;
		}

		/* The callback may modify the parameters so we need to
		 * double-check that it returned valid parameters.
		 */
		if (!bt_le_conn_params_valid(param)) {
			return false;
		}
	}

	/* Default to accepting if there's no app callback */
	return true;
}

static int send_conn_le_param_update(struct bt_conn *conn,
				const struct bt_le_conn_param *param)
{
	BT_LOG_DBG("conn %p features 0x%02x params (%d-%d %d %d)", conn,
	       conn->le.features[0], param->interval_min,
	       param->interval_max, param->latency, param->timeout);

	/* Proceed only if connection parameters contains valid values*/
	if (!bt_le_conn_params_valid(param)) {
		return -EINVAL;
	}

	/* Use LE connection parameter request if both local and remote support
	 * it; or if local role is master then use LE connection update.
	 */
	if ((BT_FEAT_LE_CONN_PARAM_REQ_PROC(bt_dev.le.features) &&
	     BT_FEAT_LE_CONN_PARAM_REQ_PROC(conn->le.features) &&
	     !bt_flag_is_set_bit(conn->flags, BT_CONN_SLAVE_PARAM_L2CAP)) ||
	     (conn->role == BT_HCI_ROLE_MASTER)) {
		int rc;

		rc = bt_conn_le_conn_update(conn, param);

		/* store those in case of fallback to L2CAP */
		if (rc == 0) {
			conn->le.pending_latency = param->latency;
			conn->le.pending_timeout = param->timeout;
		}

		return rc;
	}

	/* If remote master does not support LL Connection Parameters Request
	 * Procedure
	 */
	return bt_l2cap_update_conn_param(conn, param);
}

static void tx_free(struct bt_conn_tx *tx)
{
	tx->cb = NULL;
	tx->user_data = NULL;
	tx->pending_no_cb = 0U;
	bt_os_fifo_put(free_tx, tx);
}

static void conn_tx_destroy(struct bt_conn *conn, struct bt_conn_tx *tx)
{
	BT_ASSERT(tx);

	bt_conn_tx_cb_t cb = tx->cb;
	void *user_data = tx->user_data;

	/* Free up TX metadata before calling callback in case the callback
	 * tries to allocate metadata
	 */
	tx_free(tx);

	cb(conn, user_data);
}


static void tx_notify(struct bt_conn *conn)
{
	BT_LOG_DBG("conn %p", conn);

	while (1) {
		struct bt_conn_tx *tx = NULL;
		unsigned int key;
		bt_conn_tx_cb_t cb;
		void *user_data;

		key = bt_os_irq_lock();
		if (!bt_list_is_empty(&conn->tx_complete)) {
			tx = BT_CONTAINER_OF(bt_list_popup_first_node(&conn->tx_complete),  struct bt_conn_tx, node);
		}
		bt_os_irq_unlock(key);

		if (!tx) {
			return;
		}

		BT_LOG_DBG("tx %p cb %p user_data %p", tx, tx->cb, tx->user_data);

		/* Copy over the params */
		cb = tx->cb;
		user_data = tx->user_data;

		/* Free up TX notify since there may be user waiting */
		tx_free(tx);

		/* Run the callback, at this point it should be safe to
		 * allocate new buffers since the TX should have been
		 * unblocked by tx_free.
		 */
		cb(conn, user_data);
	}
}

static void tx_complete_work(bt_work_handle_t work)
{
	struct bt_conn *conn = (struct bt_conn *)bt_os_work_get_user_data(work);

	BT_LOG_DBG("conn %p", conn);

	tx_notify(conn);
}

#if defined(CONFIG_BT_ISO_UNICAST)
static struct bt_conn *conn_lookup_iso(struct bt_conn *conn)
{
	int i;

	for (i = 0; i < BT_ARRAY_SIZE(iso_conns); i++) {
		struct bt_conn *iso = bt_conn_ref(&iso_conns[i]);

		if (iso == NULL) {
			continue;
		}

		if (iso->iso.acl == conn) {
			return iso;
		}

		bt_conn_unref(iso);
	}

	return NULL;
}
#endif /* CONFIG_BT_ISO_UNICAST */

static void deferred_work(bt_delayed_work_handle_t work)
{
	struct bt_conn *conn = (struct bt_conn *)bt_os_delayed_work_get_user_data(work);
	const struct bt_le_conn_param *param;

	BT_LOG_DBG("conn %p", conn);

	if (conn->state == BT_CONN_DISCONNECTED) {
#if defined(CONFIG_BT_ISO_UNICAST)
		struct bt_conn *iso;

		if (conn->type == BT_CONN_TYPE_ISO) {
			/* bt_iso_disconnected is responsible for unref'ing the
			 * connection pointer, as it is conditional on whether
			 * the connection is a central or peripheral.
			 */
			bt_iso_disconnected(conn);
			return;
		}

		/* Mark all ISO channels associated
		 * with ACL conn as not connected, and
		 * remove ACL reference
		 */
		iso = conn_lookup_iso(conn);
		while (iso != NULL) {
			struct bt_iso_chan *chan = iso->iso.chan;

			if (chan != NULL) {
				bt_iso_chan_set_state(chan, BT_ISO_DISCONNECT);
			}

			bt_iso_cleanup_acl(iso);

			bt_conn_unref(iso);
			iso = conn_lookup_iso(conn);
		}
#endif

		bt_l2cap_disconnected(conn);
		notify_disconnected(conn);

		/* Release the reference we took for the very first
		 * state transition.
		 */
		bt_conn_unref(conn);
		return;
	}

	if (conn->type != BT_CONN_TYPE_LE) {
		return;
	}

	if (BT_IS_ENABLED(CONFIG_BT_CENTRAL) &&
	    conn->role == BT_CONN_ROLE_MASTER) {
		/* we don't call bt_conn_disconnect as it would also clear
		 * auto connect flag if it was set, instead just cancel
		 * connection directly
		 */
		bt_le_create_conn_cancel();
		return;
	}

	/* if application set own params use those, otherwise use defaults. */
	if (bt_flag_test_and_clean_bit(&conn->flags,
				      BT_CONN_SLAVE_PARAM_SET)) {
		param = BT_LE_CONN_PARAM(conn->le.interval_min,
					 conn->le.interval_max,
					 conn->le.pending_latency,
					 conn->le.pending_timeout);
		send_conn_le_param_update(conn, param);
	} else if (BT_IS_ENABLED(CONFIG_BT_GAP_AUTO_UPDATE_CONN_PARAMS)) {
#if defined(CONFIG_BT_GAP_PERIPHERAL_PREF_PARAMS)
		param = BT_LE_CONN_PARAM(
				CONFIG_BT_PERIPHERAL_PREF_MIN_INT,
				CONFIG_BT_PERIPHERAL_PREF_MAX_INT,
				CONFIG_BT_PERIPHERAL_PREF_SLAVE_LATENCY,
				CONFIG_BT_PERIPHERAL_PREF_TIMEOUT);
		send_conn_le_param_update(conn, param);
#endif
	}

	bt_flag_set_bit(&conn->flags, BT_CONN_SLAVE_PARAM_UPDATE);
}

struct bt_conn *bt_conn_new(struct bt_conn *conns, uint32_t size)
{
	struct bt_conn *conn = NULL;
	int i;

	for (i = 0; i < size; i++) {
		if (conns[i].ref == 0) {
			conns[i].ref = 1;
			conn = &conns[i];
			break;
		}
	}

	if (!conn) {
		return NULL;
	}

	(void)bt_mem_set(conn, 0, offsetof(struct bt_conn, ref));

	conn->deferred_work = bt_os_delayed_work_create(deferred_work);
	bt_os_delayed_work_set_user_data(conn->deferred_work, (uint32_t)conn);
	conn->tx_complete_work = bt_os_work_create(tx_complete_work);
	bt_os_work_set_user_data(conn->tx_complete_work, (uint32_t)conn);

	return conn;
}

static struct bt_conn *acl_conn_new(void)
{
	return bt_conn_new(acl_conns, bti_max_conn());
}

#if defined(CONFIG_BT_BREDR)
void bt_sco_cleanup(struct bt_conn *sco_conn)
{
	bt_conn_unref(sco_conn->sco.acl);
	sco_conn->sco.acl = NULL;
	bt_conn_unref(sco_conn);
}

static struct bt_conn *sco_conn_new(void)
{
	return bt_conn_new(sco_conns, bti_br_max_paired());
}

struct bt_conn *bt_conn_create_br(const bt_addr_t *peer,
				  const struct bt_br_conn_param *param)
{
	struct bt_hci_cp_connect *cp;
	struct bt_conn *conn;
	struct net_buf *buf;

	conn = bt_conn_lookup_addr_br(peer);
	if (conn) {
		switch (conn->state) {
		case BT_CONN_CONNECT:
		case BT_CONN_CONNECTED:
			return conn;
		default:
			bt_conn_unref(conn);
			return NULL;
		}
	}

	conn = bt_conn_add_br(peer);
	if (!conn) {
		return NULL;
	}

	buf = bt_hci_cmd_create(BT_HCI_OP_CONNECT, sizeof(*cp));
	if (!buf) {
		bt_conn_unref(conn);
		return NULL;
	}

	cp = net_buf_add(buf, sizeof(*cp));

	(void)bt_mem_set(cp, 0, sizeof(*cp));

	bt_mem_cpy(&cp->bdaddr, peer, sizeof(cp->bdaddr));
	cp->packet_type = bt_bytes_cpu_to_le16(0xcc18); /* DM1 DH1 DM3 DH5 DM5 DH5 */
	cp->pscan_rep_mode = 0x02; /* R2 */
	cp->allow_role_switch = param->allow_role_switch ? 0x01 : 0x00;
	cp->clock_offset = 0x0000; /* TODO used cached clock offset */

	if (bt_hci_cmd_send_sync(BT_HCI_OP_CONNECT, buf, NULL) < 0) {
		bt_conn_unref(conn);
		return NULL;
	}

	bt_conn_set_state(conn, BT_CONN_CONNECT);
	conn->role = BT_CONN_ROLE_MASTER;
	conn->br.active_connect = 1;

	return conn;
}

int bt_conn_create_sco(struct bt_conn *br_conn)
{
	struct bt_hci_cp_setup_sync_conn *cp;
	struct bt_conn *sco_conn;
	struct net_buf *buf;
	int link_type;
	uint8_t remote_esco_capable;

	sco_conn = bt_conn_lookup_addr_sco(&br_conn->br.dst);
	if (sco_conn) {
		switch (sco_conn->state) {
		case BT_CONN_CONNECT:
		case BT_CONN_CONNECTED:
			bt_conn_unref(sco_conn);
			return 0;
		default:
			bt_conn_unref(sco_conn);
			return -EBUSY;
		}
	}

	remote_esco_capable = BT_FEAT_LMP_ESCO_CAPABLE(br_conn->br.features);
	if (BT_FEAT_LMP_ESCO_CAPABLE(bt_dev.features) && remote_esco_capable) {
		link_type = BT_HCI_ESCO;
	} else {
		link_type = BT_HCI_SCO;
	}

	sco_conn = bt_conn_add_sco(&br_conn->br.dst, link_type);
	if (!sco_conn) {
		return -ENOMEM;
	}

	buf = bt_hci_cmd_create(BT_HCI_OP_SETUP_SYNC_CONN, sizeof(*cp));
	if (!buf) {
		bt_sco_cleanup(sco_conn);
		return -EIO;
	}

	cp = net_buf_add(buf, sizeof(*cp));

	bt_mem_set(cp, 0, sizeof(*cp));

	BT_LOG_DBG("handle : %x", sco_conn->sco.acl->handle);

	cp->handle = sco_conn->sco.acl->handle;
	cp->pkt_type = sco_conn->sco.pkt_type;
	cp->tx_bandwidth = 0x00001f40;
	cp->rx_bandwidth = 0x00001f40;
	cp->max_latency = 0x0007;
	/* Adapt controller, remote only support sco, set retrans_effort 0xFF */
	cp->retrans_effort = (remote_esco_capable) ? 0x01 : 0xFF;
	cp->content_format = BT_VOICE_CVSD_16BIT;

	if (bt_hci_cmd_send_sync(BT_HCI_OP_SETUP_SYNC_CONN, buf,
				 NULL) < 0) {
		bt_sco_cleanup(sco_conn);
		return -EIO;
	}

	bt_conn_set_state(sco_conn, BT_CONN_CONNECT);

	bt_conn_unref(sco_conn);
	return 0;
}

struct bt_conn *bt_conn_lookup_addr_sco(const bt_addr_t *peer)
{
	int i;

	for (i = 0; i < bti_br_max_paired(); i++) {
		struct bt_conn *conn = bt_conn_ref(&sco_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_SCO) {
			bt_conn_unref(conn);
			continue;
		}

		if (bt_addr_cmp(peer, &conn->sco.acl->br.dst) != 0) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_lookup_addr_sco_snoop(const bt_addr_t *peer)
{
	int i;

	for (i = 0; i < bti_br_max_paired(); i++) {
		struct bt_conn *conn = bt_conn_ref(&sco_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_SCO_SNOOP) {
			bt_conn_unref(conn);
			continue;
		}

		if (bt_addr_cmp(peer, &conn->sco.acl->br.dst) != 0) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_lookup_addr_br(const bt_addr_t *peer)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_BR) {
			bt_conn_unref(conn);
			continue;
		}

		if (bt_addr_cmp(peer, &conn->br.dst) != 0) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_lookup_addr_br_snoop(const bt_addr_t *peer)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_BR_SNOOP) {
			bt_conn_unref(conn);
			continue;
		}

		if (bt_addr_cmp(peer, &conn->br.dst) != 0) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_add_sco(const bt_addr_t *peer, int link_type)
{
	struct bt_conn *sco_conn = sco_conn_new();

	if (!sco_conn) {
		return NULL;
	}

	sco_conn->sco.acl = bt_conn_lookup_addr_br(peer);
	sco_conn->type = BT_CONN_TYPE_SCO;

	BT_LOG_WRN("bt_conn_add_sco, acl: 0x%x", sco_conn->sco.acl->handle);

	if (link_type == BT_HCI_SCO) {
		sco_conn->sco.pkt_type = (bt_dev.br.esco_pkt_type &
								sco_conn->sco.acl->br.esco_pkt_type);
		sco_conn->sco.pkt_type &= ESCO_PKT_MASK;
#if 0
		if (BT_FEAT_LMP_ESCO_CAPABLE(bt_dev.features)) {
			sco_conn->sco.pkt_type = (bt_dev.br.esco_pkt_type &
						  ESCO_PKT_MASK);
		} else {
			sco_conn->sco.pkt_type = (bt_dev.br.esco_pkt_type &
						  SCO_PKT_MASK);
		}
#endif
	} else if (link_type == BT_HCI_ESCO) {
		sco_conn->sco.pkt_type = (bt_dev.br.esco_pkt_type &
								sco_conn->sco.acl->br.esco_pkt_type);
		sco_conn->sco.pkt_type &= (~EDR_ESCO_PKT_MASK);
	}

	return sco_conn;
}

struct bt_conn *bt_conn_add_br(const bt_addr_t *peer)
{
	struct bt_conn *conn = acl_conn_new();

	if (!conn) {
		return NULL;
	}

	bt_addr_copy(&conn->br.dst, peer);
	conn->type = BT_CONN_TYPE_BR;
	conn->br.active_connect = 0;

	return conn;
}

static int bt_hci_connect_br_cancel(struct bt_conn *conn)
{
	struct bt_hci_cp_connect_cancel *cp;
	struct bt_hci_rp_connect_cancel *rp;
	struct net_buf *buf, *rsp;
	int err;

	buf = bt_hci_cmd_create(BT_HCI_OP_CONNECT_CANCEL, sizeof(*cp));
	if (!buf) {
		return -ENOBUFS;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	bt_mem_cpy(&cp->bdaddr, &conn->br.dst, sizeof(cp->bdaddr));

	err = bt_hci_cmd_send_sync(BT_HCI_OP_CONNECT_CANCEL, buf, &rsp);
	if (err) {
		return err;
	}

	rp = (void *)rsp->data;

	err = rp->status ? -EIO : 0;

	net_buf_unref(rsp);

	return err;
}

#endif /* CONFIG_BT_BREDR */

#if defined(CONFIG_BT_SMP)
void bt_conn_identity_resolved(struct bt_conn *conn)
{
	const bt_addr_le_t *rpa;
	struct bt_conn_cb *cb;

	if (conn->role == BT_HCI_ROLE_MASTER) {
		rpa = &conn->le.resp_addr;
	} else {
		rpa = &conn->le.init_addr;
	}

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->identity_resolved) {
			cb->identity_resolved(conn, rpa, &conn->le.dst);
		}
	}
}

int bt_conn_le_start_encryption(struct bt_conn *conn, uint8_t rand[8],
				uint8_t ediv[2], const uint8_t *ltk, uint32_t len)
{
	struct bt_hci_cp_le_start_encryption *cp;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_LE_START_ENCRYPTION, sizeof(*cp));
	if (!buf) {
		return -ENOBUFS;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	cp->handle = bt_bytes_cpu_to_le16(conn->handle);
	bt_mem_cpy(&cp->rand, rand, sizeof(cp->rand));
	bt_mem_cpy(&cp->ediv, ediv, sizeof(cp->ediv));

	bt_mem_cpy(cp->ltk, ltk, len);
	if (len < sizeof(cp->ltk)) {
		(void)bt_mem_set(cp->ltk + len, 0, sizeof(cp->ltk) - len);
	}

	return bt_hci_cmd_send_sync(BT_HCI_OP_LE_START_ENCRYPTION, buf, NULL);
}
#endif /* CONFIG_BT_SMP */

#if defined(CONFIG_BT_SMP) || defined(CONFIG_BT_BREDR)
uint8_t bt_conn_enc_key_size(struct bt_conn *conn)
{
	if (!conn->encrypt) {
		return 0;
	}

	if (BT_IS_ENABLED(CONFIG_BT_BREDR) &&
	    conn->type == BT_CONN_TYPE_BR) {
		struct bt_hci_cp_read_encryption_key_size *cp;
		struct bt_hci_rp_read_encryption_key_size *rp;
		struct net_buf *buf;
		struct net_buf *rsp;
		uint8_t key_size;

		buf = bt_hci_cmd_create(BT_HCI_OP_READ_ENCRYPTION_KEY_SIZE,
					sizeof(*cp));
		if (!buf) {
			return 0;
		}

		cp = net_buf_add(buf, sizeof(*cp));
		cp->handle = bt_bytes_cpu_to_le16(conn->handle);

		if (bt_hci_cmd_send_sync(BT_HCI_OP_READ_ENCRYPTION_KEY_SIZE,
					buf, &rsp)) {
			return 0;
		}

		rp = (void *)rsp->data;

		key_size = rp->status ? 0 : rp->key_size;

		net_buf_unref(rsp);

		return key_size;
	}

	if (BT_IS_ENABLED(CONFIG_BT_SMP)) {
		return conn->le.keys ? conn->le.keys->enc_size : 0;
	}

	return 0;
}

static void reset_pairing(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR) {
		bt_flag_clean_bit(&conn->flags, BT_CONN_BR_PAIRING);
		bt_flag_clean_bit(&conn->flags, BT_CONN_BR_PAIRING_INITIATOR);
		bt_flag_clean_bit(&conn->flags, BT_CONN_BR_LEGACY_SECURE);
	}
#endif /* CONFIG_BT_BREDR */

	/* Reset required security level to current operational */
	conn->required_sec_level = conn->sec_level;
}

void bt_conn_security_changed(struct bt_conn *conn, uint8_t hci_err,
			      enum bt_security_err err)
{
	struct bt_conn_cb *cb;

	reset_pairing(conn);
	bt_l2cap_security_changed(conn, hci_err);

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->security_changed) {
			cb->security_changed(conn, conn->sec_level, err);
		}
	}
#if BT_IS_ENABLED(CONFIG_BT_KEYS_OVERWRITE_OLDEST)
	if (!err && conn->sec_level >= BT_SECURITY_L2) {
		if (conn->type == BT_CONN_TYPE_LE) {
			bt_keys_update_usage(conn->id, bt_conn_get_dst(conn));
		}

#if defined(CONFIG_BT_BREDR)
		if (conn->type == BT_CONN_TYPE_BR) {
			bt_keys_link_key_update_usage(&conn->br.dst);
		}
#endif /* CONFIG_BT_BREDR */
	}
#endif
}

static int start_security(struct bt_conn *conn)
{
	if (BT_IS_ENABLED(CONFIG_BT_BREDR) && conn->type == BT_CONN_TYPE_BR) {
		return bt_ssp_start_security(conn);
	}

	if (BT_IS_ENABLED(CONFIG_BT_SMP)) {
		return bt_smp_start_security(conn);
	}

	return -EINVAL;
}

int bt_conn_start_link_security(struct bt_conn *conn)
{
    if (BT_IS_ENABLED(CONFIG_BT_BREDR) && conn->type == BT_CONN_TYPE_BR){
        return bt_ssp_link_encrypt(conn);
    }
    return -EINVAL;
}

int bt_conn_set_security(struct bt_conn *conn, bt_security_t sec)
{
	int err;

	if (conn->state != BT_CONN_CONNECTED) {
		return -ENOTCONN;
	}

	if (BT_IS_ENABLED(CONFIG_BT_SMP_SC_ONLY)) {
		sec = BT_SECURITY_L4;
	}

	if (BT_IS_ENABLED(CONFIG_BT_SMP_OOB_LEGACY_PAIR_ONLY)) {
		sec = BT_SECURITY_L3;
	}

	if (BT_IS_ENABLED(CONFIG_BT_BR_SC_ONLY_MODE)) {
		sec = BT_SECURITY_L4;
	}

	/* nothing to do */
	if (conn->sec_level >= sec || conn->required_sec_level >= sec) {
		return 0;
	}

	if ((BT_IS_ENABLED(CONFIG_BT_BR_SC_ONLY_MODE) || (BT_IS_ENABLED(CONFIG_BT_BR_SC_HOST_SUPP) && sec == BT_SECURITY_L4)) &&
		conn->encrypt > 0){
		BT_LOG_WRN("Security enabled, sec_level: %d, sec: %d, req_level: %d", conn->sec_level, sec, conn->required_sec_level);
		return -ENOTBLK;
	}

	bt_flag_set_bit_to(&conn->flags, BT_CONN_FORCE_PAIR,
			  sec & BT_SECURITY_FORCE_PAIR);
	conn->required_sec_level = sec & ~BT_SECURITY_FORCE_PAIR;

	err = start_security(conn);

	/* reset required security level in case of error */
	if (err) {
		conn->required_sec_level = conn->sec_level;
	}

	return err;
}

bt_security_t bt_conn_get_security(struct bt_conn *conn)
{
	return conn->sec_level;
}
#else
bt_security_t bt_conn_get_security(struct bt_conn *conn)
{
	return BT_SECURITY_L1;
}
#endif /* CONFIG_BT_SMP */

void bt_conn_cb_register(struct bt_conn_cb *cb)
{
	cb->_next = callback_list;
	callback_list = cb;
}

void bt_conn_cb_unregister(struct bt_conn_cb *cb)
{
	struct bt_conn_cb *tmp_cb, *pre_cb;

	pre_cb = callback_list;
	for (tmp_cb = callback_list; tmp_cb; tmp_cb = tmp_cb->_next) {
		if (tmp_cb == cb) {
			if (pre_cb == tmp_cb) {
				callback_list = tmp_cb->_next;
			} else {
				pre_cb->_next = tmp_cb->_next;
			}
			break;
		}
		pre_cb = tmp_cb;
	}
}

void bt_conn_reset_rx_state(struct bt_conn *conn)
{
	if (!conn->rx) {
		return;
	}

	net_buf_unref(conn->rx);
	conn->rx = NULL;
}

void bt_conn_packet_statistics(struct bt_conn *conn)
{
	struct bt_conn_cb *cb;

	conn->conn_rxtx_cnt++;
	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->txrx_cnts_updated) {
			cb->txrx_cnts_updated(conn);
		}
	}
}

void bt_conn_recv(struct bt_conn *conn, struct net_buf *buf, uint8_t flags)
{
	uint16_t acl_total_len;
	/* Make sure we notify any pending TX callbacks before processing
	 * new data for this connection.
	 */
	tx_notify(conn);
	bt_conn_packet_statistics(conn);

	BT_LOG_DBG("handle %u len %u flags %02x", conn->handle, buf->len, flags);

	if ((BT_IS_ENABLED(CONFIG_BT_ISO_UNICAST) ||
	     BT_IS_ENABLED(CONFIG_BT_ISO_SYNC_RECEIVER)) &&
	    conn->type == BT_CONN_TYPE_ISO) {
		bt_iso_recv(conn, buf, flags);
		return;
	}

	/* Check packet boundary flags */
	switch (flags) {
	case BT_ACL_START:
		if (conn->rx) {
			BT_LOG_ERR("Unexpected first L2CAP frame");
			bt_conn_reset_rx_state(conn);
		}

		BT_LOG_DBG("First, len %u final %u", buf->len,
		       (buf->len < sizeof(uint16_t)) ?
		       0 :bt_bytes_get_le16(buf->data));

		conn->rx = buf;
		break;
	case BT_ACL_CONT:
		if (!conn->rx) {
			BT_LOG_ERR("Unexpected L2CAP continuation");
			bt_conn_reset_rx_state(conn);
			net_buf_unref(buf);
			return;
		}

		if (!buf->len) {
			BT_LOG_DBG("Empty ACL_CONT");
			net_buf_unref(buf);
			return;
		}

		if (buf->len > net_buf_tailroom(conn->rx)) {
			BT_LOG_ERR("Not enough buffer space for L2CAP data");
			bt_conn_reset_rx_state(conn);
			net_buf_unref(buf);
			return;
		}

		net_buf_add_mem(conn->rx, buf->data, buf->len);
		net_buf_unref(buf);
		break;
	default:
		/* BT_ACL_START_NO_FLUSH and BT_ACL_COMPLETE are not allowed on
		 * LE-U from Controller to Host.
		 * Only BT_ACL_POINT_TO_POINT is supported.
		 */
		BT_LOG_ERR("Unexpected ACL flags (0x%02x)", flags);
		bt_conn_reset_rx_state(conn);
		net_buf_unref(buf);
		return;
	}

	if (conn->rx->len < sizeof(uint16_t)) {
		/* Still not enough data recieved to retrieve the L2CAP header
		 * length field.
		 */
		return;
	}

	acl_total_len =bt_bytes_get_le16(conn->rx->data) + sizeof(struct bt_l2cap_hdr);

	if (conn->rx->len < acl_total_len) {
		/* L2CAP frame not complete. */
		return;
	}

	if (conn->rx->len > acl_total_len) {
		BT_LOG_ERR("ACL len mismatch (%u > %u)",
		       conn->rx->len, acl_total_len);
		bt_conn_reset_rx_state(conn);
		return;
	}

	/* L2CAP frame complete. */
	buf = conn->rx;
	conn->rx = NULL;

	BT_LOG_DBG("Successfully parsed %u byte L2CAP packet", buf->len);
	bt_l2cap_recv(conn, buf);
}

static struct bt_conn_tx *conn_tx_alloc(void)
{
	/* The TX context always get freed in the system workqueue,
	 * so if we're in the same workqueue but there are no immediate
	 * contexts available, there's no chance we'll get one by waiting.
	 */
	if (bt_os_work_q_is_current_thread()) {
		return bt_os_fifo_get(free_tx, BT_OS_NO_WAIT);
	}

	if (BT_IS_ENABLED(CONFIG_BT_DEBUG_CONN)) {
		struct bt_conn_tx *tx = bt_os_fifo_get(free_tx, BT_OS_NO_WAIT);

		if (tx) {
			return tx;
		}

		BT_LOG_WRN("Unable to get an immediate free conn_tx");
	}

	return bt_os_fifo_get(free_tx, BT_OS_FOREVER);
}

int bt_conn_send_cb(struct bt_conn *conn, struct net_buf *buf,
		    bt_conn_tx_cb_t cb, void *user_data)
{
	struct bt_conn_tx *tx;

	BT_LOG_DBG("conn handle %u buf len %u cb %p user_data %p", conn->handle,
	       buf->len, cb, user_data);

	if (conn->state != BT_CONN_CONNECTED) {
		BT_LOG_ERR("not connected!");
		net_buf_unref(buf);
		return -ENOTCONN;
	}

	if (cb) {
		tx = conn_tx_alloc();
		if (!tx) {
			BT_LOG_ERR("Unable to allocate TX context");
			net_buf_unref(buf);
			return -ENOBUFS;
		}

		/* Verify that we're still connected after blocking */
		if (conn->state != BT_CONN_CONNECTED) {
			BT_LOG_WRN("Disconnected while allocating context");
			net_buf_unref(buf);
			tx_free(tx);
			return -ENOTCONN;
		}

		tx->cb = cb;
		tx->user_data = user_data;
		tx->pending_no_cb = 0U;

		tx_data(buf)->tx = tx;
	} else {
		tx_data(buf)->tx = NULL;
	}

	bt_conn_check_exit_sniff(conn);
	net_buf_put(conn->tx_queue, buf);

	/* Let buf send out quickly */
	if (bt_os_thread_current_compare_coop_prio(CONFIG_BT_HCI_TX_PRIO)) {
		BT_LOG_WRN("Priority higher than tx thread!");
	}

	bt_os_thread_yield();
	return 0;
}

static bool send_buf(struct bt_conn *conn, struct net_buf *buf);

int bt_conn_send_direct(struct bt_conn *conn, struct net_buf *buf)
{
	BT_LOG_DBG("conn handle %u buf len %u", conn->handle, buf->len);

	if (conn->state != BT_CONN_CONNECTED) {
		BT_LOG_ERR("not connected!");
		net_buf_unref(buf);
		return -ENOTCONN;
	}

	tx_data(buf)->tx = NULL;

	if (!send_buf(conn, buf)) {
		net_buf_unref(buf);
		return -EINVAL;
	}

	return 0;
}

enum {
	FRAG_START,
	FRAG_CONT,
	FRAG_SINGLE,
	FRAG_END
};

static int send_acl(struct bt_conn *conn, struct net_buf *buf, uint8_t flags)
{
	struct bt_hci_acl_hdr *hdr;

	switch (flags) {
	case FRAG_START:
	case FRAG_SINGLE:
		flags = BT_ACL_START_NO_FLUSH;
		break;
	case FRAG_CONT:
	case FRAG_END:
		flags = BT_ACL_CONT;
		break;
	default:
		return -EINVAL;
	}

	hdr = net_buf_push(buf, sizeof(*hdr));
	hdr->handle = bt_bytes_cpu_to_le16(bt_acl_handle_pack(conn->handle, flags));
	hdr->len = bt_bytes_cpu_to_le16(buf->len - sizeof(*hdr));

	bt_buf_set_type(buf, BT_BUF_ACL_OUT);

	return bt_send(buf);
}

static int send_iso(struct bt_conn *conn, struct net_buf *buf, uint8_t flags)
{
	struct bt_hci_iso_hdr *hdr;

	switch (flags) {
	case FRAG_START:
		flags = BT_ISO_START;
		break;
	case FRAG_CONT:
		flags = BT_ISO_CONT;
		break;
	case FRAG_SINGLE:
		flags = BT_ISO_SINGLE;
		break;
	case FRAG_END:
		flags = BT_ISO_END;
		break;
	default:
		return -EINVAL;
	}

	hdr = net_buf_push(buf, sizeof(*hdr));
	hdr->handle = bt_bytes_cpu_to_le16(bt_iso_handle_pack(conn->handle, flags,
							 0));
	hdr->len = bt_bytes_cpu_to_le16(buf->len - sizeof(*hdr));

	bt_buf_set_type(buf, BT_BUF_ISO_OUT);

	return bt_send(buf);
}

static bool send_frag(struct bt_conn *conn, struct net_buf *buf, uint8_t flags,
		      bool always_consume)
{
	struct bt_conn_tx *tx = tx_data(buf)->tx;
	uint32_t *pending_no_cb = NULL;
	unsigned int key;
	int err;

	BT_LOG_DBG("conn %p buf %p len %u flags 0x%02x", conn, buf, buf->len,
	       flags);

	/* Wait until the controller can accept ACL packets */
	if (bt_os_sem_take(bt_conn_get_pkts(conn), 0)) {
		BT_LOG_WRN("Conn(type:%d) need wait pkts", conn->type);
		bt_os_sem_take_forever(bt_conn_get_pkts(conn));
	}

	/* Check for disconnection while waiting for pkts_sem */
	if (conn->state != BT_CONN_CONNECTED) {
		goto fail;
	}

	/* Add to pending, it must be done before bt_buf_set_type */
	key = bt_os_irq_lock();
	if (tx) {
		bt_list_insert_node(&conn->tx_pending, &tx->node, BT_LIST_INSERT_BACK);
	} else {
		struct bt_conn_tx *tail_tx;

		tail_tx = (void *)conn->tx_pending.tail;
		if (tail_tx) {
			pending_no_cb = &tail_tx->pending_no_cb;
		} else {
			pending_no_cb = &conn->pending_no_cb;
		}

		(*pending_no_cb)++;
	}
	conn->debug_tx_pending++;
	bt_os_irq_unlock(key);

	if (BT_IS_ENABLED(CONFIG_BT_ISO) && conn->type == BT_CONN_TYPE_ISO) {
		err = send_iso(conn, buf, flags);
	} else {
		err = send_acl(conn, buf, flags);
	}

	if (err) {
		BT_LOG_ERR("Unable to send to driver (err %d)", err);
		key = bt_os_irq_lock();
		/* Roll back the pending TX info */
		if (tx) {
			bt_list_delete_node(&conn->tx_pending, &tx->node);
		} else {
			BT_ASSERT(*pending_no_cb > 0);
			(*pending_no_cb)--;
		}
		conn->debug_tx_pending--;
		bt_os_irq_unlock(key);
		goto fail;
	}

	return true;

fail:
	bt_os_sem_give(bt_conn_get_pkts(conn));

	if (tx) {
		/* `buf` might not get destroyed, and its `tx` pointer will still be reachable.
		 * Make sure that we don't try to use the destroyed context later.
		 */
		tx_data(buf)->tx = NULL;
		conn_tx_destroy(conn, tx);
	}
	
	bt_conn_set_pkts_signal(conn);

	if (always_consume) {
		net_buf_unref(buf);
	}
	return false;
}

static inline uint16_t conn_mtu(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		return bt_dev.br.mtu;
	}
#endif /* CONFIG_BT_BREDR */
#if defined(CONFIG_BT_ISO)
	if (conn->type == BT_CONN_TYPE_ISO && bt_dev.le.iso_mtu) {
		return bt_dev.le.iso_mtu;
	}
#endif /* CONFIG_BT_ISO */
	return bt_dev.le.acl_mtu;
}

static struct net_buf *create_frag(struct bt_conn *conn, struct net_buf *buf)
{
	struct net_buf *frag;
	uint16_t frag_len;

	switch (conn->type) {
#if defined(CONFIG_BT_ISO)
	case BT_CONN_TYPE_ISO:
		frag = bt_iso_create_frag(0);
		break;
#endif
	default:
		frag = bt_conn_create_frag(0);
	}

	if (conn->state != BT_CONN_CONNECTED) {
		net_buf_unref(frag);
		return NULL;
	}

	/* Fragments never have a TX completion callback */
	tx_data(frag)->tx = NULL;

	frag_len = BT_MIN(conn_mtu(conn), net_buf_tailroom(frag));

	net_buf_add_mem(frag, buf->data, frag_len);
	net_buf_pull(buf, frag_len);

	return frag;
}

static bool send_buf(struct bt_conn *conn, struct net_buf *buf)
{
	struct net_buf *frag;

	BT_LOG_DBG("conn %p buf %p len %u", conn, buf, buf->len);

	/* Send directly if the packet fits the ACL MTU */
	if (buf->len <= conn_mtu(conn)) {
		return send_frag(conn, buf, FRAG_SINGLE, false);
	}

	/* Create & enqueue first fragment */
	frag = create_frag(conn, buf);
	if (!frag) {
		return false;
	}

	if (!send_frag(conn, frag, FRAG_START, true)) {
		return false;
	}

	/*
	 * Send the fragments. For the last one simply use the original
	 * buffer (which works since we've used net_buf_pull on it.
	 */
	while (buf->len > conn_mtu(conn)) {
		frag = create_frag(conn, buf);
		if (!frag) {
			return false;
		}

		if (!send_frag(conn, frag, FRAG_CONT, true)) {
			return false;
		}
	}

	return send_frag(conn, buf, FRAG_END, false);
}

static bt_signal_handle_t conn_change;

static void conn_cleanup(struct bt_conn *conn)
{
	struct net_buf *buf;

	/* Give back any allocated buffers */
	while ((buf = net_buf_get(conn->tx_queue, BT_OS_NO_WAIT))) {
		struct bt_conn_tx *tx = tx_data(buf)->tx;

		tx_data(buf)->tx = NULL;

		/* destroy the buffer */
		net_buf_unref(buf);

		/* destroy the tx context (and any associated meta-data) */
		if (tx) {
			conn_tx_destroy(conn, tx);
		}
	}

	bt_os_fifo_delete(conn->tx_queue);
	conn->tx_queue = BT_OS_INVALID_HANDLE;

	while ((buf = net_buf_slist_get(&conn->switch_rx_pending))) {
		net_buf_unref(buf);
	}

	BT_ASSERT_MSG(bt_list_is_empty(&conn->tx_pending), "Pending TX packets");
	BT_ASSERT(conn->pending_no_cb == 0);

	bt_conn_reset_rx_state(conn);

	bt_os_delayed_work_cancel(conn->deferred_work);
	bt_os_delayed_work_submit(conn->deferred_work, BT_OS_NO_WAIT);
}

static int conn_prepare_events(struct bt_conn *conn,
			       bt_event_handle_t *events)
{
	uint8_t br_signal = 0, le_signal = 0;

	if (!conn->ref) {
		return -ENOTCONN;
	}

	if (conn->state == BT_CONN_DISCONNECTED &&  bt_flag_test_and_clean_bit(&conn->flags, BT_CONN_CLEANUP)) {
		conn_cleanup(conn);
		return -ENOTCONN;
	}

	if (conn->state != BT_CONN_CONNECTED) {
		return -ENOTCONN;
	}

	BT_LOG_DBG("Adding conn %p to poll list", conn);

	if (bt_conn_check_wait_pkts(conn)) {
		if (!bt_conn_wait_signal_event(conn, &events[0], &br_signal, &le_signal)) {
			return -ENOTCONN;
		}
	} else {
		bt_os_event_set_obj(events[0], BT_OS_EVENT_TYPE_FIFO, conn->tx_queue);
		bt_os_event_set_user_data(events[0], BT_EVENT_CONN_TX_QUEUE);
	}

	return 0;
}

int bt_conn_prepare_events(bt_event_handle_t events[])
{
	int i, ev_count = 0;
	struct bt_conn *conn;

	BT_LOG_DBG("");

	bt_os_signal_set_signaled(conn_change, 0);
	bt_os_event_set_obj(events[ev_count++], BT_OS_EVENT_TYPE_SIGNAL, conn_change);

	for (i = 0; i < bti_max_conn(); i++) {
		conn = &acl_conns[i];

		if (!conn_prepare_events(conn, &events[ev_count])) {
			ev_count++;
		}
	}

#if defined(CONFIG_BT_ISO)
	for (i = 0; i < BT_ARRAY_SIZE(iso_conns); i++) {
		conn = &iso_conns[i];

		if (!conn_prepare_events(conn, &events[ev_count])) {
			ev_count++;
		}
	}
#endif

	return ev_count;
}

#if defined(CONFIG_NET_BUF_POOL_USAGE)
static void bt_conn_dump_pending(void)
{
	int i;
	struct bt_conn *conn;

	for (i = 0; i < bti_max_conn(); i++) {
		conn = &acl_conns[i];

		if (!conn || !conn->ref || conn->type != BT_CONN_TYPE_BR) {
			continue;
		}
		BT_LOG_WRN("hdl 0x%x pending %d", conn->handle, bt_conn_br_tx_pending_cnt(conn));
	}
}
#endif

void bt_conn_process_tx(struct bt_conn *conn)
{
	struct net_buf *buf;
#if defined(CONFIG_NET_BUF_POOL_USAGE)
	uint32_t timestamp;
#endif

	BT_LOG_DBG("conn %p", conn);

	if (conn->state == BT_CONN_DISCONNECTED &&
	    bt_flag_test_and_clean_bit(&conn->flags, BT_CONN_CLEANUP)) {
		BT_LOG_DBG("handle %u disconnected - cleaning up", conn->handle);
		conn_cleanup(conn);
		return;
	}

	if (!bt_conn_check_pkts(conn)) {
		bt_conn_set_wait_pkts(conn);
		return;
	}

	/* Get next ACL packet for connection */
	buf = net_buf_get(conn->tx_queue, BT_OS_NO_WAIT);
	BT_ASSERT(buf);

#if defined(CONFIG_NET_BUF_POOL_USAGE)
	timestamp = bt_os_get_system_uptime();
	if ((timestamp - buf->timestamp) > BT_NET_BUF_TIMESTAMP_CHECK_TIME) {
		BT_LOG_WRN("Tx queue time:%d ms", (timestamp - buf->timestamp));
		bt_conn_dump_pending();
	}
#endif

	if (conn->type == BT_CONN_TYPE_BR_SNOOP) {
		BT_LOG_ERR("Send acl in snoop link!\n");
        BT_LOG_INF("Error tx snoop buf, %s", bt_hex(buf->data,  BT_MIN(buf->len, 32)));
		net_buf_unref(buf);
		return;
	}

	bt_conn_packet_statistics(conn);
	if (!send_buf(conn, buf)) {
		net_buf_unref(buf);
	}
}

bool bt_conn_exists_le(uint8_t id, const bt_addr_le_t *peer)
{
	struct bt_conn *conn = bt_conn_lookup_addr_le(id, peer);

	if (conn) {
		/* Connection object already exists.
		 * If the connection state is not "disconnected",then the
		 * connection was created but has not yet been disconnected.
		 * If the connection state is "disconnected" then the connection
		 * still has valid references. The last reference of the stack
		 * is released after the disconnected callback.
		 */
		BT_LOG_WRN("Found valid connection in %s state",
			state2str(conn->state));
		bt_conn_unref(conn);
		return true;
	}

	return false;
}

struct bt_conn *bt_conn_add_le(uint8_t id, const bt_addr_le_t *peer)
{
	struct bt_conn *conn = acl_conn_new();

	if (!conn) {
		return NULL;
	}

	conn->id = id;
	bt_addr_le_copy(&conn->le.dst, peer);
#if defined(CONFIG_BT_SMP)
	conn->sec_level = BT_SECURITY_L1;
	conn->required_sec_level = BT_SECURITY_L1;
#endif /* CONFIG_BT_SMP */
	conn->type = BT_CONN_TYPE_LE;
	conn->le.interval_min = BT_GAP_INIT_CONN_INT_MIN;
	conn->le.interval_max = BT_GAP_INIT_CONN_INT_MAX;

    bt_conn_le_adv_update(NULL);

	return conn;
}

static void process_unack_tx(struct bt_conn *conn)
{
	/* Return any unacknowledged packets */
	while (1) {
		struct bt_conn_tx *tx;
		bt_node_t *node;
		unsigned int key;

		key = bt_os_irq_lock();

		if (conn->pending_no_cb) {
			conn->pending_no_cb--;
			bt_os_irq_unlock(key);
			bt_os_sem_give(bt_conn_get_pkts(conn));
			bt_conn_set_pkts_signal(conn);
			continue;
		}

		node = bt_list_popup_first_node(&conn->tx_pending);
		bt_os_irq_unlock(key);

		if (!node) {
			break;
		}

		tx = BT_CONTAINER_OF(node, struct bt_conn_tx, node);

		key = bt_os_irq_lock();
		conn->pending_no_cb = tx->pending_no_cb;
		tx->pending_no_cb = 0U;
		bt_os_irq_unlock(key);

		conn_tx_destroy(conn, tx);

		bt_os_sem_give(bt_conn_get_pkts(conn));
		bt_conn_set_pkts_signal(conn);
	}
}

static struct bt_conn *conn_lookup_handle(struct bt_conn *conns, uint32_t size, uint16_t handle)
{
	int i;

	for (i = 0; i < size; i++) {
		struct bt_conn *conn = bt_conn_ref(&conns[i]);

		if (!conn) {
			continue;
		}

		/* We only care about connections with a valid handle */
		if (!bt_conn_is_handle_valid(conn)) {
			bt_conn_unref(conn);
			continue;
		}

		if (conn->handle != handle) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

static struct bt_conn *conn_lookup_tx_queue(struct bt_conn *conns, uint8_t size, bt_fifo_handle_t tx_queue)
{
	uint8_t i;

	for (i = 0; i < size; i++) {
		struct bt_conn *conn = bt_conn_ref(&conns[i]);

		if (!conn) {
			continue;
		}

		/* We only care about connections with a valid handle */
		if (!bt_conn_is_handle_valid(conn)) {
			bt_conn_unref(conn);
			continue;
		}

		if (conn->tx_queue != tx_queue) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_lookup_tx_queue(bt_fifo_handle_t tx_queue)
{
	struct bt_conn *conn;

	conn = conn_lookup_tx_queue(acl_conns, bti_max_conn(), tx_queue);
	if (conn) {
		return conn;
	}

#if defined(CONFIG_BT_ISO)
	conn = conn_lookup_tx_queue(iso_conns, BT_ARRAY_SIZE(iso_conns), tx_queue);
	if (conn) {
		return conn;
	}
#endif

 #if defined(CONFIG_BT_BREDR)
	conn = conn_lookup_tx_queue(sco_conns, bti_br_max_paired(), tx_queue);
	if (conn) {
		return conn;
	}
#endif

	return NULL;
}

void bt_conn_set_state(struct bt_conn *conn, bt_conn_state_t state)
{
	bt_conn_state_t old_state;

	BT_LOG_INF("0x%x: %s -> %s", conn->handle, state2str(conn->state), state2str(state));

	if (conn->state == state) {
		BT_LOG_WRN("no transition %s", state2str(state));
		return;
	}

	old_state = conn->state;
	conn->state = state;

	/* Actions needed for exiting the old state */
	switch (old_state) {
	case BT_CONN_DISCONNECTED:
		/* Take a reference for the first state transition after
		 * bt_conn_add_le() and keep it until reaching DISCONNECTED
		 * again.
		 */
		if (conn->type != BT_CONN_TYPE_ISO) {
			bt_conn_ref(conn);
		}
		break;
	case BT_CONN_CONNECT:
		if (BT_IS_ENABLED(CONFIG_BT_CENTRAL) &&
		    conn->type == BT_CONN_TYPE_LE) {
			bt_os_delayed_work_cancel(conn->deferred_work);
		}
		break;
	default:
		break;
	}

	/* Actions needed for entering the new state */
	switch (conn->state) {
	case BT_CONN_CONNECTED:
		/*
		 * The disconnect process is split into two parts, the prio
		 * part may race with connected event, check old state first
		 * to avoid the race condition.
		 */
		if (old_state == BT_CONN_DISCONNECT_COMPLETE) {
			/* revert state */
			conn->state = old_state;
			BT_LOG_WRN("revert state");
			return;
		}

		if (conn->type == BT_CONN_TYPE_SCO ||
			conn->type == BT_CONN_TYPE_SCO_SNOOP) {
			notify_connected(conn);
			break;
		}
		conn->tx_queue = bt_os_fifo_create();
		bt_list_init(&conn->switch_rx_pending);
		bt_os_signal_raise(conn_change);

		if (BT_IS_ENABLED(CONFIG_BT_ISO) &&
		    conn->type == BT_CONN_TYPE_ISO) {
			bt_iso_connected(conn);
			break;
		}

		bt_list_init(&conn->channels);

		bt_l2cap_connected(conn);
		notify_connected(conn);

		if (BT_IS_ENABLED(CONFIG_BT_PERIPHERAL) &&
		    conn->role == BT_CONN_ROLE_SLAVE) {
			bt_os_delayed_work_submit(conn->deferred_work,
					      CONN_UPDATE_TIMEOUT);
		}

		break;
	case BT_CONN_DISCONNECTED:
		if (conn->type == BT_CONN_TYPE_SCO ||
			conn->type == BT_CONN_TYPE_SCO_SNOOP) {
			if (old_state == BT_CONN_CONNECTED ||
				old_state == BT_CONN_DISCONNECT ||
				old_state == BT_CONN_DISCONNECT_COMPLETE) {
				notify_disconnected(conn);
			}

			bt_conn_unref(conn);
			break;
		}

		/* Notify disconnection and queue a dummy buffer to wake
		 * up and stop the tx thread for states where it was
		 * running.
		 */
		switch (old_state) {
		case BT_CONN_DISCONNECT_COMPLETE:
			tx_notify(conn);

			/* Cancel Connection Update if it is pending */
			if ((conn->type == BT_CONN_TYPE_LE) &&
			    (bt_os_delayed_work_is_pending(conn->deferred_work)
			    && (bt_os_delayed_work_pending_queued(conn->deferred_work)
			     || bt_os_delayed_work_pending_delayed(conn->deferred_work)))) {

				bt_os_delayed_work_cancel(conn->deferred_work);
			}

			bt_flag_set_bit(&conn->flags, BT_CONN_CLEANUP);
			bt_os_signal_raise(conn_change);
			/* The last ref will be dropped during cleanup */
			break;
		case BT_CONN_CONNECT:
			/* do nothing for ISO */
			if (conn->type == BT_CONN_TYPE_ISO) {
				break;
			}

			/* LE Create Connection command failed. This might be
			 * directly from the API, don't notify application in
			 * this case.
			 */
			if (conn->err) {
				notify_connected(conn);
			}

			bt_conn_unref(conn);
			break;
		case BT_CONN_CONNECT_SCAN:
			/* this indicate LE Create Connection with peer address
			 * has been stopped. This could either be triggered by
			 * the application through bt_conn_disconnect or by
			 * timeout set by bt_conn_le_create_param.timeout.
			 */
			if (conn->err) {
				notify_connected(conn);
			}

			bt_conn_unref(conn);
			break;
		case BT_CONN_CONNECT_DIR_ADV:
			/* this indicate Directed advertising stopped */
			if (conn->err) {
				notify_connected(conn);
			}

			bt_conn_unref(conn);
			break;
		case BT_CONN_CONNECT_AUTO:
			/* this indicates LE Create Connection with filter
			 * policy has been stopped. This can only be triggered
			 * by the application, so don't notify.
			 */
			bt_conn_unref(conn);
			break;
		case BT_CONN_CONNECT_ADV:
			/* This can only happen when application stops the
			 * advertiser, conn->err is never set in this case.
			 */
			bt_conn_unref(conn);
			break;
		case BT_CONN_CONNECTED:
		case BT_CONN_DISCONNECT:
		case BT_CONN_DISCONNECTED:
		case BT_CONN_CONNECT_COMPLETE:	
			/* Cannot happen. */
			BT_LOG_WRN("Invalid (%u) old state", state);
			break;
		}
		break;
	case BT_CONN_CONNECT_AUTO:
		break;
	case BT_CONN_CONNECT_ADV:
		break;
	case BT_CONN_CONNECT_SCAN:
		break;
	case BT_CONN_CONNECT_DIR_ADV:
		break;
	case BT_CONN_CONNECT:
		if (conn->type == BT_CONN_TYPE_SCO) {
			break;
		}
		/*
		 * Timer is needed only for LE. For other link types controller
		 * will handle connection timeout.
		 */
		if (BT_IS_ENABLED(CONFIG_BT_CENTRAL) &&
		    conn->type == BT_CONN_TYPE_LE) {
			bt_os_delayed_work_submit(
				conn->deferred_work,
				(10 * bt_dev.create_param.timeout));
		}

		break;
	case BT_CONN_DISCONNECT:
		break;
	case BT_CONN_DISCONNECT_COMPLETE:
		process_unack_tx(conn);
		break;
	case BT_CONN_CONNECT_COMPLETE:
		break;
	default:
		BT_LOG_WRN("no valid (%u) state was set", state);

		break;
	}
}

struct bt_conn *bt_conn_lookup_handle(uint16_t handle)
{
	struct bt_conn *conn;

	conn = conn_lookup_handle(acl_conns, bti_max_conn(), handle);
	if (conn) {
		return conn;
	}

#if defined(CONFIG_BT_ISO)
	conn = conn_lookup_handle(iso_conns, BT_ARRAY_SIZE(iso_conns), handle);
	if (conn) {
		return conn;
	}
#endif

 #if defined(CONFIG_BT_BREDR)
	conn = conn_lookup_handle(sco_conns, bti_br_max_paired(), handle);
	if (conn) {
		return conn;
	}
#endif

	return NULL;
}

bool bt_conn_is_peer_addr_le(const struct bt_conn *conn, uint8_t id,
			     const bt_addr_le_t *peer)
{
	if (id != conn->id) {
		return false;
	}

	/* Check against conn dst address as it may be the identity address */
	if (!bt_addr_le_cmp(peer, &conn->le.dst)) {
		return true;
	}

	/* Check against initial connection address */
	if (conn->role == BT_HCI_ROLE_MASTER) {
		return bt_addr_le_cmp(peer, &conn->le.resp_addr) == 0;
	}

	return bt_addr_le_cmp(peer, &conn->le.init_addr) == 0;
}

struct bt_conn *bt_conn_lookup_addr_le(uint8_t id, const bt_addr_le_t *peer)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_LE) {
			bt_conn_unref(conn);
			continue;
		}

		if (!bt_conn_is_peer_addr_le(conn, id, peer)) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

struct bt_conn *bt_conn_lookup_state_le(uint8_t id, const bt_addr_le_t *peer,
					const bt_conn_state_t state)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

		if (!conn) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_LE) {
			bt_conn_unref(conn);
			continue;
		}

		if (peer && !bt_conn_is_peer_addr_le(conn, id, peer)) {
			bt_conn_unref(conn);
			continue;
		}

		if (!(conn->state == state && conn->id == id)) {
			bt_conn_unref(conn);
			continue;
		}

		return conn;
	}

	return NULL;
}

void bt_conn_le_adv_update(struct bt_conn *conn)
{
    if(conn){
        bt_mem_cpy(&acl_le_adv_conn,conn,sizeof(struct bt_conn));
    }
    else{
        bt_mem_set(&acl_le_adv_conn,0,sizeof(struct bt_conn));
    }
}


struct bt_conn *bt_conn_lookup_state_le_adv(uint8_t id, const bt_addr_le_t *peer,
					const bt_conn_state_t state)
{
    struct bt_conn *conn;

    if (acl_le_adv_conn.type == BT_CONN_TYPE_LE){
        if ((acl_le_adv_conn.state == state) && (acl_le_adv_conn.id == id)){
            conn = bt_conn_add_le(id,peer);
            if(conn){
	            bt_conn_set_state(conn,state);
	            return conn;
            }
        }
	}
	return NULL;
}

void bt_conn_foreach(int type, void (*func)(struct bt_conn *conn, void *data),
		     void *data)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

		if (!conn) {
			continue;
		}

		if (!(conn->type & type)) {
			bt_conn_unref(conn);
			continue;
		}

		func(conn, data);
		bt_conn_unref(conn);
	}
#if defined(CONFIG_BT_BREDR)
	if (type & BT_CONN_TYPE_SCO) {
		for (i = 0; i < bti_br_max_paired(); i++) {
			struct bt_conn *conn = bt_conn_ref(&sco_conns[i]);

			if (!conn) {
				continue;
			}

			func(conn, data);
			bt_conn_unref(conn);
		}
	}
#endif /* defined(CONFIG_BT_BREDR) */

#if defined(CONFIG_BT_ISO)
	if (type & BT_CONN_TYPE_ISO) {
		for (i = 0; i < BT_ARRAY_SIZE(iso_conns); i++) {
			struct bt_conn *conn = bt_conn_ref(&iso_conns[i]);

			if (!conn) {
				continue;
			}

			func(conn, data);
			bt_conn_unref(conn);
		}
	}
#endif /* defined(CONFIG_BT_ISO) */
}

struct bt_conn *bt_conn_ref(struct bt_conn *conn)
{
	uint32_t old;

	/* Reference counter must be checked to avoid incrementing ref from
	 * zero, then we should return NULL instead.
	 * Loop on clear-and-set in case someone has modified the reference
	 * count since the read, and start over again when that happens.
	 */

	old = conn->ref;

	if (!old) {
		return NULL;
	}

	conn->ref++;

	BT_LOG_DBG("handle %u ref %u -> %u", conn->handle, old, old + 1);

	return conn;
}

void bt_conn_unref(struct bt_conn *conn)
{
	uint32_t old;

	old = conn->ref--;

	BT_LOG_DBG("handle %u ref %lu -> %lu", conn->handle, old, conn->ref);

	/* reset handle at last time */
	if (conn->ref == 0) {
		conn->handle = 0U;
		bt_os_delayed_work_cancel(conn->deferred_work);
		bt_os_delayed_work_delete(conn->deferred_work);
		conn->deferred_work = 0;

		bt_os_work_delete(conn->tx_complete_work);
		conn->tx_complete_work = 0;

		if (conn->tx_queue != BT_OS_INVALID_HANDLE) {
			bt_os_fifo_delete(conn->tx_queue);
			conn->tx_queue = BT_OS_INVALID_HANDLE;
		}
	}

	BT_ASSERT_MSG(old > 0, "Conn reference counter is 0");

	if (BT_IS_ENABLED(CONFIG_BT_PERIPHERAL) && conn->type == BT_CONN_TYPE_LE &&
	    conn->ref == 0) {
		bt_le_adv_resume();
	}
}

const bt_addr_le_t *bt_conn_get_dst(const struct bt_conn *conn)
{
	return &conn->le.dst;
}

int bt_conn_get_info(const struct bt_conn *conn, struct bt_conn_info *info)
{
	info->type = conn->type;
	info->role = conn->role;
	info->id = conn->id;

	switch (conn->type) {
	case BT_CONN_TYPE_LE:
		info->le.dst = &conn->le.dst;
		info->le.src = &bt_dev.id_addr[conn->id];
		if (conn->role == BT_HCI_ROLE_MASTER) {
			info->le.local = &conn->le.init_addr;
			info->le.remote = &conn->le.resp_addr;
		} else {
			info->le.local = &conn->le.resp_addr;
			info->le.remote = &conn->le.init_addr;
		}
		info->le.interval = conn->le.interval;
		info->le.latency = conn->le.latency;
		info->le.timeout = conn->le.timeout;
#if defined(CONFIG_BT_USER_PHY_UPDATE)
		info->le.phy = &conn->le.phy;
#endif
#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
		info->le.data_len = &conn->le.data_len;
#endif
		return 0;
#if defined(CONFIG_BT_BREDR)
	case BT_CONN_TYPE_BR:
	case BT_CONN_TYPE_BR_SNOOP:
		info->br.dst = &conn->br.dst;
		return 0;
#endif
#if defined(CONFIG_BT_ISO)
	case BT_CONN_TYPE_ISO:
		if (BT_IS_ENABLED(CONFIG_BT_ISO_UNICAST) &&
		    conn->iso.type == BT_ISO_CHAN_TYPE_CONNECTED) {
			info->le.dst = &conn->iso.acl->le.dst;
			info->le.src = &bt_dev.id_addr[conn->iso.acl->id];
		} else {
			info->le.src = BT_ADDR_LE_NONE;
			info->le.dst = BT_ADDR_LE_NONE;
		}
		return 0;
#endif
	}

	return -EINVAL;
}


int bt_conn_get_info_by_handle(uint16_t handle, struct bt_conn_info *info)
{
	int ret = 0;
	struct bt_conn *conn = bt_conn_lookup_handle(handle);
	if (conn) {
		ret = bt_conn_get_info(conn, info);
		bt_conn_unref(conn);
		return ret;
	}

	return -EINVAL;	/* invalid */
}

int bt_conn_get_remote_info(struct bt_conn *conn,
			    struct bt_conn_remote_info *remote_info)
{
	if (!bt_flag_is_set_bit(conn->flags, BT_CONN_AUTO_FEATURE_EXCH) ||
	    (BT_IS_ENABLED(CONFIG_BT_REMOTE_VERSION) &&
	     !bt_flag_is_set_bit(conn->flags, BT_CONN_AUTO_VERSION_INFO))) {
		return -EBUSY;
	}

	remote_info->type = conn->type;
#if defined(CONFIG_BT_REMOTE_VERSION)
	/* The conn->rv values will be just zeroes if the operation failed */
	remote_info->version = conn->rv.version;
	remote_info->manufacturer = conn->rv.manufacturer;
	remote_info->subversion = conn->rv.subversion;
#else
	remote_info->version = 0;
	remote_info->manufacturer = 0;
	remote_info->subversion = 0;
#endif

	switch (conn->type) {
	case BT_CONN_TYPE_LE:
		remote_info->le.features = conn->le.features;
		return 0;
#if defined(CONFIG_BT_BREDR)
	case BT_CONN_TYPE_BR:
		/* TODO: Make sure the HCI commands to read br features and
		*  extended features has finished. */
		return -ENOTSUP;
#endif
	default:
		return -EINVAL;
	}
}

/* Read Transmit Power Level HCI command */
static int bt_conn_get_tx_power_level(struct bt_conn *conn, uint8_t type,
				      int8_t *tx_power_level)
{
	int err;
	struct bt_hci_rp_read_tx_power_level *rp;
	struct net_buf *rsp;
	struct bt_hci_cp_read_tx_power_level *cp;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_READ_TX_POWER_LEVEL, sizeof(*cp));
	if (!buf) {
		return -ENOBUFS;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	cp->type = type;
	cp->handle = bt_bytes_cpu_to_le16(conn->handle);

	err = bt_hci_cmd_send_sync(BT_HCI_OP_READ_TX_POWER_LEVEL, buf, &rsp);
	if (err) {
		return err;
	}

	rp = (void *) rsp->data;
	*tx_power_level = rp->tx_power_level;
	net_buf_unref(rsp);

	return 0;
}

int bt_conn_le_get_tx_power_level(struct bt_conn *conn,
				  struct bt_conn_le_tx_power *tx_power_level)
{
	int err;

	if (tx_power_level->phy != 0) {
		/* Extend the implementation when LE Enhanced Read Transmit
		 * Power Level HCI command is available for use.
		 */
		return -ENOTSUP;
	}

	err = bt_conn_get_tx_power_level(conn, BT_TX_POWER_LEVEL_CURRENT,
					 &tx_power_level->current_level);
	if (err) {
		return err;
	}

	err = bt_conn_get_tx_power_level(conn, BT_TX_POWER_LEVEL_MAX,
					 &tx_power_level->max_level);
	return err;
}

static int conn_disconnect(struct bt_conn *conn, uint8_t reason)
{
	int err;

	err = bt_hci_disconnect(conn->handle, reason);
	if (err) {
		return err;
	}

	if (conn->state == BT_CONN_CONNECTED) {
		bt_conn_set_state(conn, BT_CONN_DISCONNECT);
	}

	return 0;
}

int bt_conn_le_param_update(struct bt_conn *conn,
			    const struct bt_le_conn_param *param)
{
	BT_LOG_DBG("conn %p features 0x%02x params (%d-%d %d %d)", conn,
	       conn->le.features[0], param->interval_min,
	       param->interval_max, param->latency, param->timeout);

	if (conn->state != BT_CONN_CONNECTED) {
		BT_LOG_ERR("conn(0x%x) disconnecting, no need update conn params ", conn->handle);
		return 0;
	}		   

	/* Check if there's a need to update conn params */
	if (conn->le.interval >= param->interval_min &&
	    conn->le.interval <= param->interval_max &&
	    conn->le.latency == param->latency &&
	    conn->le.timeout == param->timeout) {
		bt_flag_clean_bit(&conn->flags, BT_CONN_SLAVE_PARAM_SET);
		return -EALREADY;
	}

	if (BT_IS_ENABLED(CONFIG_BT_CENTRAL) &&
	    conn->role == BT_CONN_ROLE_MASTER) {
		return send_conn_le_param_update(conn, param);
	}

	if (BT_IS_ENABLED(CONFIG_BT_PERIPHERAL)) {
		/* if slave conn param update timer expired just send request */
		if (bt_flag_is_set_bit(conn->flags, BT_CONN_SLAVE_PARAM_UPDATE)) {
			return send_conn_le_param_update(conn, param);
		}

		/* store new conn params to be used by update timer */
		conn->le.interval_min = param->interval_min;
		conn->le.interval_max = param->interval_max;
		conn->le.pending_latency = param->latency;
		conn->le.pending_timeout = param->timeout;
		bt_flag_set_bit(&conn->flags, BT_CONN_SLAVE_PARAM_SET);
	}

	return 0;
}

#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
int bt_conn_le_data_len_update(struct bt_conn *conn,
			       const struct bt_conn_le_data_len_param *param)
{
	if (conn->le.data_len.tx_max_len == param->tx_max_len &&
	    conn->le.data_len.tx_max_time == param->tx_max_time) {
		return -EALREADY;
	}

	if (BT_IS_ENABLED(CONFIG_BT_AUTO_DATA_LEN_UPDATE) &&
	    !bt_flag_is_set_bit(conn->flags, BT_CONN_AUTO_DATA_LEN_COMPLETE)) {
		return -EAGAIN;
	}

	return bt_le_set_data_len(conn, param->tx_max_len, param->tx_max_time);
}
#endif

#if defined(CONFIG_BT_USER_PHY_UPDATE)
int bt_conn_le_phy_update(struct bt_conn *conn,
			  const struct bt_conn_le_phy_param *param)
{
	uint8_t phy_opts, all_phys;

	if (BT_IS_ENABLED(CONFIG_BT_AUTO_PHY_UPDATE) &&
	    !bt_flag_is_set_bit(conn->flags, BT_CONN_AUTO_PHY_COMPLETE)) {
		return -EAGAIN;
	}

	if ((param->options & BT_CONN_LE_PHY_OPT_CODED_S2) &&
	    (param->options & BT_CONN_LE_PHY_OPT_CODED_S8)) {
		phy_opts = BT_HCI_LE_PHY_CODED_ANY;
	} else if (param->options & BT_CONN_LE_PHY_OPT_CODED_S2) {
		phy_opts = BT_HCI_LE_PHY_CODED_S2;
	} else if (param->options & BT_CONN_LE_PHY_OPT_CODED_S8) {
		phy_opts = BT_HCI_LE_PHY_CODED_S8;
	} else {
		phy_opts = BT_HCI_LE_PHY_CODED_ANY;
	}

	all_phys = 0U;
	if (param->pref_tx_phy == BT_GAP_LE_PHY_NONE) {
		all_phys |= BT_HCI_LE_PHY_TX_ANY;
	}

	if (param->pref_rx_phy == BT_GAP_LE_PHY_NONE) {
		all_phys |= BT_HCI_LE_PHY_RX_ANY;
	}

	return bt_le_set_phy(conn, all_phys, param->pref_tx_phy,
			     param->pref_rx_phy, phy_opts);
}
#endif

int bt_conn_disconnect(struct bt_conn *conn, uint8_t reason)
{
	/* Disconnection is initiated by us, so auto connection shall
	 * be disabled. Otherwise the passive scan would be enabled
	 * and we could send LE Create Connection as soon as the remote
	 * starts advertising.
	 */
#if !defined(CONFIG_BT_WHITELIST)
	if (BT_IS_ENABLED(CONFIG_BT_CENTRAL) &&
	    conn->type == BT_CONN_TYPE_LE) {
		bt_le_set_auto_conn(&conn->le.dst, NULL);
	}
#endif /* !defined(CONFIG_BT_WHITELIST) */

	switch (conn->state) {
	case BT_CONN_CONNECT_SCAN:
		conn->err = reason;
		bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
		if (BT_IS_ENABLED(CONFIG_BT_CENTRAL)) {
			bt_le_scan_update(false);
		}
		return 0;
	case BT_CONN_CONNECT:
#if defined(CONFIG_BT_BREDR)
		if (conn->type == BT_CONN_TYPE_BR) {
			return bt_hci_connect_br_cancel(conn);
		}
#endif /* CONFIG_BT_BREDR */

		if (BT_IS_ENABLED(CONFIG_BT_CENTRAL)) {
			bt_os_delayed_work_cancel(conn->deferred_work);
			bt_os_delayed_work_delete(conn->deferred_work);
			conn->deferred_work = 0;
			return bt_le_create_conn_cancel();
		}

		return 0;
	case BT_CONN_CONNECTED:
		return conn_disconnect(conn, reason);
	case BT_CONN_DISCONNECT:
		return 0;
	case BT_CONN_DISCONNECTED:
	default:
		return -ENOTCONN;
	}
}

int bt_conn_disconnect_by_handle(uint16_t handle, uint8_t reason)
{
	struct bt_conn *conn;
	int ret;

	conn = bt_conn_lookup_handle(handle);
	if (conn) {
		ret = bt_conn_disconnect(conn, reason);
		bt_conn_unref(conn);
		return ret;
	}

	return -ENODEV;
}

#if defined(CONFIG_BT_CENTRAL)
static void bt_conn_set_param_le(struct bt_conn *conn,
				 const struct bt_le_conn_param *param)
{
	conn->le.interval_min = param->interval_min;
	conn->le.interval_max = param->interval_max;
	conn->le.latency = param->latency;
	conn->le.timeout = param->timeout;
}

static bool create_param_validate(const struct bt_conn_le_create_param *param)
{
#if defined(CONFIG_BT_PRIVACY)
	/* Initiation timeout cannot be greater than the RPA timeout */
	const uint32_t timeout_max = (BT_OS_MSEC_PER_SEC / 10) * CONFIG_BT_RPA_TIMEOUT;

	if (param->timeout > timeout_max) {
		return false;
	}
#endif

	return true;
}

static void create_param_setup(const struct bt_conn_le_create_param *param)
{
	bt_dev.create_param = *param;

	bt_dev.create_param.timeout =
		(bt_dev.create_param.timeout != 0) ?
		bt_dev.create_param.timeout :
		(BT_OS_MSEC_PER_SEC / 10) * CONFIG_BT_CREATE_CONN_TIMEOUT;

	bt_dev.create_param.interval_coded =
		(bt_dev.create_param.interval_coded != 0) ?
		bt_dev.create_param.interval_coded :
		bt_dev.create_param.interval;

	bt_dev.create_param.window_coded =
		(bt_dev.create_param.window_coded != 0) ?
		bt_dev.create_param.window_coded :
		bt_dev.create_param.window;
}

#if defined(CONFIG_BT_WHITELIST)
int bt_conn_le_create_auto(const struct bt_conn_le_create_param *create_param,
			   const struct bt_le_conn_param *param)
{
	struct bt_conn *conn;
	int err;

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		return -EAGAIN;
	}

	if (!bt_le_conn_params_valid(param)) {
		return -EINVAL;
	}

	conn = bt_conn_lookup_state_le(BT_ID_DEFAULT, BT_ADDR_LE_NONE,
				       BT_CONN_CONNECT_AUTO);
	if (conn) {
		bt_conn_unref(conn);
		return -EALREADY;
	}

	/* Scanning either to connect or explicit scan, either case scanner was
	 * started by application and should not be stopped.
	 */
	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_SCANNING)) {
		return -EINVAL;
	}

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_INITIATING)) {
		return -EINVAL;
	}

	if (!bt_id_scan_random_addr_check()) {
		return -EINVAL;
	}

	conn = bt_conn_add_le(BT_ID_DEFAULT, BT_ADDR_LE_NONE);
	if (!conn) {
		return -ENOMEM;
	}

	bt_conn_set_param_le(conn, param);
	create_param_setup(create_param);

	bt_flag_set_bit(&conn->flags, BT_CONN_AUTO_CONNECT);
	bt_conn_set_state(conn, BT_CONN_CONNECT_AUTO);

	err = bt_le_create_conn(conn);
	if (err) {
		BT_LOG_ERR("Failed to start whitelist scan");
		conn->err = 0;
		bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
		bt_conn_unref(conn);
		return err;
	}

	/* Since we don't give the application a reference to manage in
	 * this case, we need to release this reference here.
	 */
	bt_conn_unref(conn);
	return 0;
}

int bt_conn_create_auto_stop(void)
{
	struct bt_conn *conn;
	int err;

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		return -EINVAL;
	}

	conn = bt_conn_lookup_state_le(BT_ID_DEFAULT, BT_ADDR_LE_NONE,
				       BT_CONN_CONNECT_AUTO);
	if (!conn) {
		return -EINVAL;
	}

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_INITIATING)) {
		return -EINVAL;
	}

	bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
	bt_conn_unref(conn);

	err = bt_le_create_conn_cancel();
	if (err) {
		BT_LOG_ERR("Failed to stop initiator");
		return err;
	}

	return 0;
}
#endif /* defined(CONFIG_BT_WHITELIST) */

static int conn_le_create_common_checks(const bt_addr_le_t *peer,
					const struct bt_le_conn_param *conn_param)
{

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		return -EAGAIN;
	}

	if (!bt_le_conn_params_valid(conn_param)) {
		return -EINVAL;
	}

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_EXPLICIT_SCAN)) {
		return -EAGAIN;
	}

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_INITIATING)) {
		return -EALREADY;
	}

	if (!bt_id_scan_random_addr_check()) {
		return -EINVAL;
	}

	if (bt_conn_exists_le(BT_ID_DEFAULT, peer)) {
		return -EINVAL;
	}

	return 0;
}

static struct bt_conn *conn_le_create_helper(const bt_addr_le_t *peer,
				     const struct bt_le_conn_param *conn_param)
{
	bt_addr_le_t dst;
	struct bt_conn *conn;

	if (bt_addr_le_is_resolved(peer)) {
		bt_addr_le_copy_resolved(&dst, peer);
	} else {
		bt_addr_le_copy(&dst, bt_lookup_id_addr(BT_ID_DEFAULT, peer));
	}

	/* Only default identity supported for now */
	conn = bt_conn_add_le(BT_ID_DEFAULT, &dst);
	if (!conn) {
		return NULL;
	}

	bt_conn_set_param_le(conn, conn_param);

	return conn;
}

int bt_conn_le_create(const bt_addr_le_t *peer,
		      const struct bt_conn_le_create_param *create_param,
		      const struct bt_le_conn_param *conn_param,
		      struct bt_conn **ret_conn)
{
	struct bt_conn *conn;
	bt_addr_le_t dst;
	int err;

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		return -EAGAIN;
	}

	if (!bt_le_conn_params_valid(conn_param)) {
		return -EINVAL;
	}

	if (!create_param_validate(create_param)) {
		return -EINVAL;
	}

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_EXPLICIT_SCAN)) {
		return -EINVAL;
	}

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_INITIATING)) {
		return -EALREADY;
	}

	if (!bt_id_scan_random_addr_check()) {
		return -EINVAL;
	}

	if (bt_conn_exists_le(BT_ID_DEFAULT, peer)) {
		return -EINVAL;
	}

	if (peer->type == BT_ADDR_LE_PUBLIC_ID ||
	    peer->type == BT_ADDR_LE_RANDOM_ID) {
		bt_addr_le_copy(&dst, peer);
		dst.type -= BT_ADDR_LE_PUBLIC_ID;
	} else {
		bt_addr_le_copy(&dst, bt_lookup_id_addr(BT_ID_DEFAULT, peer));
	}

	/* Only default identity supported for now */
	conn = bt_conn_add_le(BT_ID_DEFAULT, &dst);
	if (!conn) {
		return -ENOMEM;
	}

	bt_conn_set_param_le(conn, conn_param);
	create_param_setup(create_param);

#if defined(CONFIG_BT_SMP)
	if (!bt_dev.le.rl_size || bt_dev.le.rl_entries > bt_dev.le.rl_size) {
		bt_conn_set_state(conn, BT_CONN_CONNECT_SCAN);

		err = bt_le_scan_update(true);
		if (err) {
			bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
			bt_conn_unref(conn);

			return err;
		}

		*ret_conn = conn;
		return 0;
	}
#endif

	bt_conn_set_state(conn, BT_CONN_CONNECT);

	err = bt_le_create_conn(conn);
	if (err) {
		conn->err = 0;
		bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
		bt_conn_unref(conn);

		bt_le_scan_update(false);
		return err;
	}

	*ret_conn = conn;
	return 0;
}

int bt_conn_le_create_synced(const struct bt_le_ext_adv *adv,
			     const struct bt_conn_le_create_synced_param *synced_param,
			     const struct bt_le_conn_param *conn_param, struct bt_conn **ret_conn)
{
	struct bt_conn *conn;
	int err;

	err = conn_le_create_common_checks(synced_param->peer, conn_param);
	if (err) {
		return err;
	}

	if (!bt_flag_is_set_bit(adv->flags, BT_PER_ADV_ENABLED)) {
		return -EINVAL;
	}

	if (!BT_FEAT_LE_PAWR_ADVERTISER(bt_dev.le.features)) {
		return -ENOTSUP;
	}

	if (synced_param->subevent >= BT_HCI_PAWR_SUBEVENT_MAX) {
		return -EINVAL;
	}

	conn = conn_le_create_helper(synced_param->peer, conn_param);
	if (!conn) {
		return -ENOMEM;
	}

	/* The connection creation timeout is not really useful for PAwR.
	 * The controller will give a result for the connection attempt
	 * within a periodic interval. We do not know the periodic interval
	 * used, so disable the timeout.
	 */
	bt_dev.create_param.timeout = 0;
	bt_conn_set_state(conn, BT_CONN_CONNECT);

	err = bt_le_create_conn_synced(conn, adv, synced_param->subevent);
	if (err) {
		conn->err = 0;
		bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
		bt_conn_unref(conn);

		return err;
	}

	*ret_conn = conn;
	return 0;
}

#if !defined(CONFIG_BT_WHITELIST)
int bt_le_set_auto_conn(const bt_addr_le_t *addr,
			const struct bt_le_conn_param *param)
{
	struct bt_conn *conn;

	if (!bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		return -EAGAIN;
	}

	if (param && !bt_le_conn_params_valid(param)) {
		return -EINVAL;
	}

	if (!bt_id_scan_random_addr_check()) {
		return -EINVAL;
	}

	/* Only default identity is supported */
	conn = bt_conn_lookup_addr_le(BT_ID_DEFAULT, addr);
	if (!conn) {
		conn = bt_conn_add_le(BT_ID_DEFAULT, addr);
		if (!conn) {
			return -ENOMEM;
		}
	}

	if (param) {
		bt_conn_set_param_le(conn, param);

		if (!bt_flag_test_and_set_bit(&conn->flags,  BT_CONN_AUTO_CONNECT)) {
			bt_conn_ref(conn);
		}
	} else {
		if (bt_flag_test_and_clean_bit(&conn->flags, BT_CONN_AUTO_CONNECT)) {
			bt_conn_unref(conn);
			if (conn->state == BT_CONN_CONNECT_SCAN) {
				bt_conn_set_state(conn, BT_CONN_DISCONNECTED);
			}
		}
	}

	if (conn->state == BT_CONN_DISCONNECTED &&
	    bt_flag_is_set_bit(bt_dev.flags, BT_DEV_READY)) {
		if (param) {
			bt_conn_set_state(conn, BT_CONN_CONNECT_SCAN);
		}
		bt_le_scan_update(false);
	}

	bt_conn_unref(conn);

	return 0;
}
#endif /* !defined(CONFIG_BT_WHITELIST) */
#endif /* CONFIG_BT_CENTRAL */

int bt_conn_le_conn_update(struct bt_conn *conn,
			   const struct bt_le_conn_param *param)
{
	struct hci_cp_le_conn_update *conn_update;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_LE_CONN_UPDATE,
				sizeof(*conn_update));
	if (!buf) {
		return -ENOBUFS;
	}

	conn_update = net_buf_add(buf, sizeof(*conn_update));
	(void)bt_mem_set(conn_update, 0, sizeof(*conn_update));
	conn_update->handle = bt_bytes_cpu_to_le16(conn->handle);
	conn_update->conn_interval_min = bt_bytes_cpu_to_le16(param->interval_min);
	conn_update->conn_interval_max = bt_bytes_cpu_to_le16(param->interval_max);
	conn_update->conn_latency = bt_bytes_cpu_to_le16(param->latency);
	conn_update->supervision_timeout = bt_bytes_cpu_to_le16(param->timeout);

	return bt_hci_cmd_send_sync(BT_HCI_OP_LE_CONN_UPDATE, buf, NULL);
}

#if defined(CONFIG_NET_BUF_LOG)
struct net_buf *bt_conn_create_frag_timeout_debug(uint32_t reserve,
						  uint32_t timeout, const char *func, int line)
#else
struct net_buf *bt_conn_create_frag_timeout(uint32_t reserve, uint32_t timeout)
#endif
{
	struct net_buf_pool *pool = NULL;

#if CONFIG_BT_L2CAP_TX_FRAG_COUNT > 0
	pool = frag_pool;
#endif

#if defined(CONFIG_NET_BUF_LOG)
	return bt_conn_create_pdu_timeout_debug(pool, reserve, timeout, func, line);
#else
	return bt_conn_create_pdu_timeout(pool, reserve, timeout);
#endif /* CONFIG_NET_BUF_LOG */
}

#if defined(CONFIG_NET_BUF_LOG)
struct net_buf *bt_conn_create_pdu_timeout_debug(struct net_buf_pool *pool,
						 uint32_t reserve, uint32_t timeout,
						 const char *func, int line)
#else
struct net_buf *bt_conn_create_pdu_timeout(struct net_buf_pool *pool,
					   uint32_t reserve, uint32_t timeout)
#endif
{
	struct net_buf *buf;

	/*
	 * PDU must not be allocated from ISR as we block with 'K_FOREVER'
	 * during the allocation
	 */
	BT_ASSERT(!bt_os_is_in_isr());

	if (!pool) {
		pool = acl_tx_pool;
	}

	if (BT_IS_ENABLED(CONFIG_BT_DEBUG_CONN)) {
#if defined(CONFIG_NET_BUF_LOG)
		buf = net_buf_alloc_fixed_debug(pool, BT_OS_NO_WAIT, func, line);
#else
		buf = net_buf_alloc(pool, BT_OS_NO_WAIT);
#endif
		if (!buf) {
			BT_LOG_WRN("Unable to allocate buffer with K_NO_WAIT");
#if defined(CONFIG_NET_BUF_LOG)
			buf = net_buf_alloc_fixed_debug(pool, timeout, func, line);
#else
			buf = net_buf_alloc(pool, timeout);
#endif
		}
	} else {
#if defined(CONFIG_NET_BUF_LOG)
		buf = net_buf_alloc_fixed_debug(pool, timeout, func, line);
#else
		buf = net_buf_alloc(pool, timeout);
#endif
	}

	if (!buf) {
		BT_LOG_WRN("Unable to allocate buffer within timeout");
		return NULL;
	}

	reserve += sizeof(struct bt_hci_acl_hdr) + BT_BUF_RESERVE;
	net_buf_reserve(buf, reserve);

	return buf;
}

#if defined(CONFIG_NET_BUF_LOG)
struct net_buf *bt_conn_create_pdu_timeout_len_debug(struct net_buf_pool *pool,
						 uint32_t reserve, uint32_t len, uint32_t timeout,
						 const char *func, int line)
#else
struct net_buf *bt_conn_create_pdu_timeout_len(struct net_buf_pool *pool,
					   uint32_t reserve, uint32_t len, uint32_t timeout)
#endif
{
	struct net_buf *buf;
	uint32_t ext_reserve = sizeof(struct bt_hci_acl_hdr) + BT_BUF_RESERVE;
	uint32_t alloc_len = ext_reserve + reserve + len;

	/*
	 * PDU must not be allocated from ISR as we block with 'K_FOREVER'
	 * during the allocation
	 */
	BT_ASSERT(!bt_os_is_in_isr());

	if (!pool) {
		pool = acl_tx_pool;
	}

	if (BT_IS_ENABLED(CONFIG_BT_DEBUG_CONN)) {
#if defined(CONFIG_NET_BUF_LOG)
		buf = net_buf_alloc_len_debug(pool, alloc_len, BT_OS_NO_WAIT, func, line);
#else
		buf = net_buf_alloc_len(pool, alloc_len, BT_OS_NO_WAIT);
#endif
		if (!buf) {
			BT_LOG_WRN("Unable to allocate buffer with K_NO_WAIT");
#if defined(CONFIG_NET_BUF_LOG)
			buf = net_buf_alloc_len_debug(pool, alloc_len, timeout, func, line);
#else
			buf = net_buf_alloc_len(pool, alloc_len, timeout);
#endif
		}
	} else {
#if defined(CONFIG_NET_BUF_LOG)
		buf = net_buf_alloc_len_debug(pool, alloc_len, timeout, func, line);
#else
		buf = net_buf_alloc_len(pool, alloc_len, timeout);
#endif
	}

	if (!buf) {
		BT_LOG_WRN("Unable to allocate buffer within timeout");
		return NULL;
	}

	reserve += sizeof(struct bt_hci_acl_hdr) + BT_BUF_RESERVE;
	net_buf_reserve(buf, reserve);

	return buf;
}

//#if defined(CONFIG_BT_SMP) || defined(CONFIG_BT_BREDR)		/* For build lib, always keep member */
int bt_conn_auth_cb_register(const struct bt_conn_auth_cb *cb)
{
	if (!cb) {
		bt_auth = NULL;
		return 0;
	}

	if (bt_auth) {
		return -EALREADY;
	}

	/* The cancel callback must always be provided if the app provides
	 * interactive callbacks.
	 */
	if (!cb->cancel &&
	    (cb->passkey_display || cb->passkey_entry || cb->passkey_confirm ||
#if defined(CONFIG_BT_BREDR)
	     cb->pincode_entry ||
#endif
	     cb->pairing_confirm)) {
		return -EINVAL;
	}

	bt_auth = cb;
	return 0;
}

int bt_conn_le_auth_cb_register(const struct bt_conn_auth_cb *cb)
{
	if (!cb) {
		le_auth = NULL;
		return 0;
	}

	if (le_auth) {
		return -EALREADY;
	}

	/* The cancel callback must always be provided if the app provides
	 * interactive callbacks.
	 */
	if (!cb->cancel &&
	    (cb->passkey_display || cb->passkey_entry || cb->passkey_confirm ||
	     cb->pairing_confirm)) {
		return -EINVAL;
	}

	le_auth = cb;
	return 0;
}

int bt_conn_auth_passkey_entry(struct bt_conn *conn, unsigned int passkey)
{
	if (BT_IS_ENABLED(CONFIG_BT_SMP) && conn->type == BT_CONN_TYPE_LE) {
		if (!le_auth) {
			return -EINVAL;
		}
		bt_smp_auth_passkey_entry(conn, passkey);
		return 0;
	}

	if (BT_IS_ENABLED(CONFIG_BT_BREDR) && conn->type == BT_CONN_TYPE_BR) {
		if (!bt_auth) {
			return -EINVAL;
		}
		return bt_ssp_auth_passkey_entry(conn, passkey);
	}

	return -EINVAL;
}

int bt_conn_auth_passkey_confirm(struct bt_conn *conn)
{
	if (BT_IS_ENABLED(CONFIG_BT_SMP) &&
	    conn->type == BT_CONN_TYPE_LE) {
		if (!le_auth) {
			return -EINVAL;
		}
		return bt_smp_auth_passkey_confirm(conn);
	}

	if (BT_IS_ENABLED(CONFIG_BT_BREDR) &&
	    conn->type == BT_CONN_TYPE_BR) {
		if (!bt_auth) {
			return -EINVAL;
		}
		return bt_ssp_auth_passkey_confirm(conn);
	}

	return -EINVAL;
}

int bt_conn_auth_cancel(struct bt_conn *conn)
{
	if (BT_IS_ENABLED(CONFIG_BT_SMP) && conn->type == BT_CONN_TYPE_LE) {
		if (!le_auth) {
			return -EINVAL;
		}
		return bt_smp_auth_cancel(conn);
	}

#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR) {
		if (!bt_auth) {
			return -EINVAL;
		}
		return bt_ssp_auth_cancel(conn);
	}
#endif /* CONFIG_BT_BREDR */

	return -EINVAL;
}

int bt_conn_auth_pairing_confirm(struct bt_conn *conn)
{
	switch (conn->type) {
#if defined(CONFIG_BT_SMP)
	case BT_CONN_TYPE_LE:
		if (!le_auth) {
			return -EINVAL;
		}
		return bt_smp_auth_pairing_confirm(conn);
#endif /* CONFIG_BT_SMP */
#if defined(CONFIG_BT_BREDR)
	case BT_CONN_TYPE_BR:
		if (!bt_auth) {
			return -EINVAL;
		}
		return bt_ssp_auth_pairing_confirm(conn);
#endif /* CONFIG_BT_BREDR */
	default:
		return -EINVAL;
	}
}
//#endif /* CONFIG_BT_SMP || CONFIG_BT_BREDR */

uint8_t bt_conn_index(struct bt_conn *conn)
{
	ptrdiff_t index;

	switch (conn->type) {
#if defined(CONFIG_BT_ISO)
	case BT_CONN_TYPE_ISO:
		index = conn - iso_conns;
		BT_ASSERT_MSG(0 <= index && index < BT_ARRAY_SIZE(iso_conns),
			"Invalid bt_conn pointer");
		break;
#endif
#if defined(CONFIG_BT_BREDR)
	case BT_CONN_TYPE_SCO:
		index = conn - sco_conns;
		BT_ASSERT_MSG(0 <= index && index < bti_br_max_paired(),
			"Invalid bt_conn pointer");
		break;
#endif
	default:
		index = conn - acl_conns;
		BT_ASSERT_MSG(0 <= index && index < bti_max_conn(),
			 "Invalid bt_conn pointer");
		break;
	}

	return (uint8_t)index;
}

struct bt_conn *bt_conn_lookup_index(uint8_t index)
{
	if (index >= bti_max_conn()) {
		return NULL;
	}

	return bt_conn_ref(&acl_conns[index]);
}

void bt_conn_init_pool(void)
{
	static struct net_buf net_buf_acl_tx[CONFIG_BT_L2CAP_TX_BUF_COUNT] __IN_BT_STACK_SECTION;
	acl_tx_pool = bt_net_buf_add_pool(net_buf_acl_tx, CONFIG_BT_L2CAP_TX_BUF_COUNT, &host_tx_pool, (BT_L2CAP_BUF_SIZE(CONFIG_BT_L2CAP_TX_MTU) + sizeof(struct tx_meta)));

	static struct net_buf net_buf_tws_media_tx[4]__IN_BT_STACK_SECTION;
	tws_media_tx_pool = bt_net_buf_add_pool(net_buf_tws_media_tx, 4, &host_tx_pool, (BT_L2CAP_BUF_SIZE(CONFIG_BT_L2CAP_TX_MTU) + sizeof(struct tx_meta)));

	static struct net_buf net_buf_tws_sync_tx[10] __IN_BT_STACK_SECTION;
	tws_sync_tx_pool = bt_net_buf_add_pool(net_buf_tws_sync_tx, 10, &host_tx_pool, (BT_L2CAP_BUF_SIZE(CONFIG_BT_L2CAP_TX_MTU) + sizeof(struct tx_meta)));

	static struct net_buf net_buf_frag[CONFIG_BT_L2CAP_TX_FRAG_COUNT] __IN_BT_STACK_SECTION;
	frag_pool = bt_net_buf_add_pool(net_buf_frag, CONFIG_BT_L2CAP_TX_FRAG_COUNT, &host_tx_pool, (FRAG_SIZE + 4));
}

int bt_conn_init(void)
{
	int err, i;

	free_tx = bt_os_fifo_create();
	for (i = 0; i < BT_ARRAY_SIZE(conn_tx); i++) {
		bt_os_fifo_put(free_tx, &conn_tx[i]);
	}

	bt_att_init();

	err = bt_smp_init();
	if (err) {
		return err;
	}

	bt_l2cap_init();

	/* Initialize background scan */
	if (BT_IS_ENABLED(CONFIG_BT_CENTRAL)) {
		for (i = 0; i < bti_max_conn(); i++) {
			struct bt_conn *conn = bt_conn_ref(&acl_conns[i]);

			if (!conn) {
				continue;
			}

#if !defined(CONFIG_BT_WHITELIST)
			if (bt_flag_is_set_bit(conn->flags,
					    BT_CONN_AUTO_CONNECT)) {
				/* Only the default identity is supported */
				conn->id = BT_ID_DEFAULT;
				bt_conn_set_state(conn, BT_CONN_CONNECT_SCAN);
			}
#endif /* !defined(CONFIG_BT_WHITELIST) */

			bt_conn_unref(conn);
		}
	}

	return 0;
}

#if defined(CONFIG_BT_BREDR)
int bt_conn_role_discovery(struct bt_conn *conn, uint8_t *role)
{
	int err;
	struct bt_hci_cp_role_discovery *rp;
	struct net_buf *buf;
	struct net_buf *rsp;

	if (conn->type != BT_CONN_TYPE_BR ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	buf = bt_hci_cmd_create(BT_HCI_OP_ROLE_DISCOVERY, sizeof(uint16_t));
	if (!buf) {
		return -ENOMEM;
	}

	net_buf_add_le16(buf, conn->handle);
	err = bt_hci_cmd_send_sync(BT_HCI_OP_ROLE_DISCOVERY, buf, &rsp);
	if (err) {
		return err;
	}

	rp = (void *)rsp->data;
	*role = rp->role;
	net_buf_unref(rsp);

	return 0;
}

int bt_conn_switch_role(struct bt_conn *conn, uint8_t role)
{
	struct bt_hci_cp_switch_role *cp;
	struct net_buf *buf;

	if (role != BT_HCI_ROLE_MASTER && role != BT_HCI_ROLE_SLAVE) {
		return -EINVAL;
	}

	buf = bt_hci_cmd_create(BT_HCI_OP_SWITCH_ROLE, sizeof(*cp));
	if (!buf) {
		return -ENOMEM;
	}

	cp = net_buf_add(buf, sizeof(*cp));

	bt_mem_set(cp, 0, sizeof(*cp));
	bt_mem_cpy(&cp->bdaddr, &conn->br.dst, sizeof(cp->bdaddr));
	cp->role = role;

	return bt_hci_cmd_send(BT_HCI_OP_SWITCH_ROLE, buf);
}

int bt_conn_set_supervision_timeout(struct bt_conn *conn, uint16_t timeout)
{
	struct bt_hci_cp_write_link_supervision_timeout *cp;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT, sizeof(*cp));
	if (!buf) {
		return -ENOMEM;
	}

	net_buf_add_le16(buf, conn->handle);
	net_buf_add_le16(buf, timeout);

	return bt_hci_cmd_send(BT_HCI_OP_WRITE_LINK_SUPERVISION_TIMEOUT, buf);
}
#endif

static int bt_conn_enter_sniff(struct bt_conn *conn, uint16_t min_interval, uint16_t max_interval)
{
	struct bt_hci_cp_sniff_mode *cp;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_SNIFF_MODE, sizeof(*cp));
	if (!buf) {
		return -ENOMEM;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	cp->handle = bt_bytes_cpu_to_le16(conn->handle);
	cp->max_interval = bt_bytes_cpu_to_le16(max_interval);
	cp->min_interval = bt_bytes_cpu_to_le16(min_interval);
	cp->attempt = bt_bytes_cpu_to_le16(SNIFF_ATTEMPT);
	cp->timeout = bt_bytes_cpu_to_le16(SNIFF_TIMEOUT);

	return bt_hci_cmd_send(BT_HCI_OP_SNIFF_MODE, buf);
}

int bt_conn_check_enter_sniff(struct bt_conn *conn, uint16_t min_interval, uint16_t max_interval)
{
//	if (!bti_sniff_enable()) {
//		return -EACCES;
//	}

	if (conn->type != BT_CONN_TYPE_BR  ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if (conn->br.mode == BT_SNIFF_MODE) {
		return 0;
	}

	if (conn->br.mode_entering &&
		((bt_os_get_system_uptime() - conn->br.mode_enter_time) < SNIFF_ENTER_EXIT_TIMEOUT)) {
		return 0;
	}

	conn->br.mode_entering = 1;
	conn->br.mode_enter_time = bt_os_get_system_uptime();

	return bt_conn_enter_sniff(conn, min_interval, max_interval);
}

static int bt_conn_exit_sniff(struct bt_conn *conn)
{
	struct bt_hci_cp_exit_sniff_mode *cp;
	struct net_buf *buf;

	buf = bt_hci_cmd_create(BT_HCI_OP_EXIT_SNIFF_MODE, sizeof(*cp));
	if (!buf) {
		return -ENOMEM;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	cp->handle = bt_bytes_cpu_to_le16(conn->handle);

	return bt_hci_cmd_send(BT_HCI_OP_EXIT_SNIFF_MODE, buf);
}

int bt_conn_check_exit_sniff(struct bt_conn *conn)
{
	if (conn->type != BT_CONN_TYPE_BR  ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if ((conn->br.mode == BT_ACTIVE_MODE) && (conn->br.mode_entering == 0)) {
		return -EALREADY;
	}

	if ((conn->br.mode == BT_ACTIVE_MODE) && conn->br.mode_entering &&
		((bt_os_get_system_uptime() - conn->br.mode_enter_time) < SNIFF_ENTER_EXIT_TIMEOUT)) {
		/* Controler request can't do sniff exit when in sniff entering.
		 * Carefull: when in entering sniff state, will take same time to exit sniff.
		 */
		return -EBUSY;
	}

	if (conn->br.mode_exiting &&
		((bt_os_get_system_uptime() - conn->br.mode_exit_time) < SNIFF_ENTER_EXIT_TIMEOUT)) {
		return -EBUSY;
	}

	conn->br.mode_exiting = 1;
	conn->br.mode_exit_time = bt_os_get_system_uptime();

	return bt_conn_exit_sniff(conn);
}

int bt_conn_qos_setup(struct bt_conn_qos_param *qos)
{
    struct bt_hci_cp_qos_setup *cp;
    struct net_buf *buf;
    struct bt_conn *conn = qos->conn;

    buf = bt_hci_cmd_create(BT_HCI_OP_QOS_SETUP, sizeof(*cp));
    if (!buf) {
        return -ENOMEM;
    }

	cp = net_buf_add(buf, sizeof(*cp));
	cp->handle = bt_bytes_cpu_to_le16(qos->conn->handle);

    cp->flags = 0;
    cp->service_type = qos->service_type;
    cp->token_rate = qos->token_rate;
    cp->latency = qos->latency;
    cp->peak_bandwidth = qos->peak_bandwidth;
    cp->delay_variation = qos->delay_variation;

    BT_LOG_DBG("conn:%d type:%d rate:%d latency:%d peak:%d delay:%d",
        (uint32_t)conn,
        cp->service_type,
        cp->token_rate,
        cp->latency,
        cp->peak_bandwidth,
        cp->delay_variation);

    return bt_hci_cmd_send(BT_HCI_OP_QOS_SETUP, buf);
}

uint16_t bt_conn_get_rxtx_cnt(struct bt_conn *conn)
{
	return conn->conn_rxtx_cnt;
}

void* bt_conn_alloc_act_fix_cid_netbuf(uint16_t len,uint32_t timeout_ms)
{
	struct net_buf *buf = NULL;

	buf = bt_l2cap_create_pdu_timeout_len(tws_sync_tx_pool, 0, len, timeout_ms);
	if (!buf) {
		return NULL;
	}

	return buf;
}

int bt_conn_send_act_fix_cid_data_with_netbuf(struct bt_conn *conn, uint16_t cid, uint8_t *data, uint16_t len, void*netbuf)
{
	struct net_buf *buf = netbuf;

	if (conn->type != BT_CONN_TYPE_BR ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if (len > CONFIG_BT_L2CAP_TX_MTU) {
		return -EIO;
	}

	if (!bt_l2cap_is_br_act_fix_cid(cid)) {
		return -EIO;
	}

	if (!buf) {
		return -ENOMEM;
	}

	net_buf_add_mem(buf, data, len);
	bt_l2cap_send(conn, cid, buf);

	return 0;
}


int bt_conn_send_act_fix_cid_data(struct bt_conn *conn, uint16_t cid, uint8_t *data, uint16_t len)
{
	struct net_buf *buf;

	if (conn->type != BT_CONN_TYPE_BR ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if (len > CONFIG_BT_L2CAP_TX_MTU) {
		return -EIO;
	}

	if (!bt_l2cap_is_br_act_fix_cid(cid)) {
		return -EIO;
	}

	buf = bt_l2cap_create_pdu_len(tws_sync_tx_pool, 0, len);
	if (!buf) {
		return -ENOMEM;
	}

	net_buf_add_mem(buf, data, len);
	bt_l2cap_send(conn, cid, buf);

	return 0;
}

int bt_conn_send_act_fix_cid_data_by_media(struct bt_conn *conn, uint16_t cid, uint8_t *data, uint16_t len, uint32_t timeout_ms)
{
	struct net_buf *buf;

	if (conn->type != BT_CONN_TYPE_BR ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if (len > CONFIG_BT_L2CAP_TX_MTU) {
		return -EIO;
	}

	if (!bt_l2cap_is_br_act_fix_cid(cid)) {
		return -EIO;
	}
	buf = bt_l2cap_create_pdu_timeout_len(tws_media_tx_pool, 0, len, timeout_ms);
	if (!buf) {
		BT_LOG_WRN("TWS media allocate buffer failure");
		return -ENOMEM;
	}

	net_buf_add_mem(buf, data, len);
	bt_l2cap_send(conn, cid, buf);

	return 0;
}


void bt_conn_notify_sco_data(struct bt_conn *conn, uint8_t *buf, uint8_t len, uint8_t pkg_flag)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->rx_sco_data) {
			cb->rx_sco_data(conn, buf, len, pkg_flag);
		}
	}
}

void bt_conn_notify_connectionless_data(struct bt_conn *conn, uint16_t cid, uint8_t *data, uint16_t len)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->rx_act_fix_cid_data) {
			cb->rx_act_fix_cid_data(conn, cid, data, len);
		}
	}
}

void bt_conn_notify_role_change(struct bt_conn *conn, uint8_t role)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->role_change) {
			cb->role_change(conn, role);
		}
	}
}

void bt_conn_notify_mode_change(struct bt_conn *conn, uint8_t mode, uint16_t interval)
{
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->mode_change) {
			cb->mode_change(conn, mode, interval);
		}
	}
}

bool bt_conn_notify_connect_req(bt_addr_t *peer)
{
	bool accept_req = true;
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->connect_req) {
			if (!cb->connect_req(peer)) {
				accept_req = false;
			}
		}
	}

	return accept_req;
}

bool bt_conn_notify_sco_connect_req(bt_addr_t *peer)
{
	bool accept_req = true;
	struct bt_conn_cb *cb;

	for (cb = callback_list; cb; cb = cb->_next) {
		if (cb->connect_req) {
			if (!cb->sco_connect_req(peer)) {
				accept_req = false;
			}
		}
	}

	return accept_req;
}


static uint16_t bt_conn_br_tx_pending_cnt(struct bt_conn *conn)
{
	uint16_t cnt = 0;
	struct bt_conn_tx *tx;

	for (bt_node_t* tmp = conn->tx_pending.head; tmp; tmp = tmp->next) {
		tx = BT_CONTAINER_OF(tmp, struct bt_conn_tx, node);
		/* node is one pending packet, pending_no_cb is extern pending packet. */
		cnt = cnt + 1 + tx->pending_no_cb;
	}

	return (uint16_t)(cnt + conn->pending_no_cb);
}

static bool bt_conn_check_pkts(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		if (bt_os_sem_get_count(bt_dev.br.pkts) > (bt_dev.br.pkts_num - CONN_TX_PKT_RESERVE)) {
		} else {
			if (bt_conn_br_tx_pending_cnt(conn) > (bt_dev.br.pkts_num - CONN_TX_PKT_RESERVE)) {
				return false;
			} else if (bt_os_sem_get_count(bt_dev.br.pkts)) {
				return true;
			} else {
				return false;
			}
		}
		return true;
	}
#endif /* CONFIG_BT_BREDR */

	if (bt_os_sem_get_count(bt_dev.le.acl_pkts)) {
		return true;
	} else {
		return false;
	}
}

static void bt_conn_set_wait_pkts(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		/* bt_flag_set_bit(&bt_dev.flags, BT_DEV_WAIT_BR_PKTS); */
		bt_flag_set_bit(&conn->br.flags, BT_DEV_WAIT_BR_PKTS);
		return;
	}
#endif /* CONFIG_BT_BREDR */

	bt_flag_set_bit(&bt_dev.flags, BT_DEV_WAIT_LE_PKTS);
}

static bool bt_conn_check_wait_pkts(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		/* if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_WAIT_BR_PKTS)) { */
		if (bt_flag_is_set_bit(conn->br.flags, BT_DEV_WAIT_BR_PKTS)) {
			return true;
		} else {
			return false;
		}
	}
#endif /* CONFIG_BT_BREDR */

	if (bt_flag_is_set_bit(bt_dev.flags, BT_DEV_WAIT_LE_PKTS)) {
		return true;
	} else {
		return false;
	}
}

static int bt_conn_wait_signal_event(struct bt_conn *conn,
			bt_event_handle_t events[], uint8_t *br_signal, uint8_t *le_signal)
{
#if defined(CONFIG_BT_BREDR)
	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		if ((*br_signal) == 1) {
		} else {
			bt_os_signal_reset(bt_dev.brpkts_signal);
			bt_os_event_set_obj(events[0], BT_OS_EVENT_TYPE_SIGNAL, bt_dev.brpkts_signal);
			*br_signal = 1;
			return 1;
		}
		return 0;
	}
#endif /* CONFIG_BT_BREDR */

	if ((*le_signal) == 1) {
	} else {
		bt_os_signal_reset(bt_dev.lepkts_signal);
		bt_os_event_set_obj(events[0], BT_OS_EVENT_TYPE_SIGNAL, bt_dev.lepkts_signal);
		*le_signal = 1;
		return 1;
	}
	return 0;
}

#if defined(CONFIG_BT_BREDR)
/* When connect more than 2 br conn, 2 of conn may used all br.pkts,
 * the third conn will set BT_DEV_WAIT_BR_PKTS without tx_pending,
 * need check and clear the third conn is BT_DEV_WAIT_BR_PKTS when bt_conn_set_pkts_signal.
 */
static void bt_conn_check_clear_wait_br_pkts(uint8_t signal_raise)
{
	uint8_t need_signal = 0;
	int i;
	struct bt_conn *conn;

	for (i = 0; i < bti_max_conn(); i++) {
		conn = &acl_conns[i];

		if (!conn->ref || (conn->type != BT_CONN_TYPE_BR) ||
			(conn->state != BT_CONN_CONNECTED)) {
			continue;
		}

		if (bt_flag_is_set_bit(conn->br.flags, BT_DEV_WAIT_BR_PKTS) && (bt_conn_br_tx_pending_cnt(conn) == 0)) {
			bt_flag_clean_bit(&conn->br.flags, BT_DEV_WAIT_BR_PKTS);
			need_signal = 1;
		}
	}

	if (need_signal && (signal_raise == 0)) {
		bt_os_signal_raise(bt_dev.brpkts_signal);
	}
}
#endif

void bt_conn_set_pkts_signal(struct bt_conn *conn)
{
#if defined(CONFIG_BT_BREDR)
	uint8_t signal_raise = 0;

	if (conn->type == BT_CONN_TYPE_BR || !bt_dev.le.acl_mtu) {
		/* if (atomic_test_and_clear_bit(bt_dev.flags, BT_DEV_WAIT_BR_PKTS)) { */
		if (bt_flag_test_and_clean_bit(&conn->br.flags, BT_DEV_WAIT_BR_PKTS)) {
			bt_os_signal_raise(bt_dev.brpkts_signal);
			signal_raise = 1;
		}

		bt_conn_check_clear_wait_br_pkts(signal_raise);
		return;
	}
#endif /* CONFIG_BT_BREDR */

	if (bt_flag_test_and_clean_bit(&bt_dev.flags, BT_DEV_WAIT_LE_PKTS)) {
		bt_os_signal_raise(bt_dev.lepkts_signal);
	}
}

int bt_br_conn_ready_send_data(struct bt_conn *conn)
{
	if ((conn->state != BT_CONN_CONNECTED) ||
		bt_os_fifo_is_empty(free_tx) ||
		(bt_os_sem_get_count(bt_dev.br.pkts) <= bti_br_reserve_pkts())) {
		/* BT_LOG_WRN("Conn(%p):%d, free_tx empty:%d, pkts:%d", conn, conn->state,
		 * bt_os_fifo_is_empty(free_tx), bt_os_sem_get_count(bt_dev.br.pkts));
		 */
		return 0;
	} else {
		return 1;
	}
}

int bt_br_conn_pending_pkt(struct bt_conn *conn, uint8_t *host_pending, uint8_t *controler_pending)
{
	if (!conn || !conn->ref || conn->state != BT_CONN_CONNECTED) {
		goto get_pending_exit;
	}

	if (conn->type == BT_CONN_TYPE_SCO) {
		*host_pending = 0;
		*controler_pending = conn->sco.pending_cnt;
		return 0;
	} else if (conn->type == BT_CONN_TYPE_BR) {
		*host_pending = (uint8_t)bt_os_fifo_queue_cnt_sum(conn->tx_queue);
		*controler_pending = bt_conn_br_tx_pending_cnt(conn);
		return 0;
	}

get_pending_exit:
	*host_pending = 0;
	*controler_pending = 0;
	return -EIO;
}

int bt_le_conn_ready_send_data(struct bt_conn *conn)
{
	if ((conn->state != BT_CONN_CONNECTED) ||
		bt_os_fifo_is_empty(free_tx) ||
		(bt_os_sem_get_count(bt_dev.le.acl_pkts) <= bti_le_reserve_pkts())) {
		BT_LOG_WRN("Conn(%p):%d, free_tx empty:%d, pkts:%d", conn, conn->state,
			bt_os_fifo_is_empty(free_tx), bt_os_sem_get_count(bt_dev.le.acl_pkts));
		return 0;
	} else {
		return 1;
	}
}

void bt_conn_disconnect_all(uint8_t id)
{
	int i;

	for (i = 0; i < bti_max_conn(); i++) {
		struct bt_conn *conn = &acl_conns[i];

		if (!conn->ref) {
			continue;
		}

		if (conn->state == BT_CONN_CONNECTED) {
			bt_conn_disconnect(conn,
					   BT_HCI_ERR_REMOTE_USER_TERM_CONN);
		}
	}
}

uint8_t bt_conn_get_type(const struct bt_conn *conn)
{
	if(conn)
		return conn->type;
	else
		return 0;
}

uint8_t bt_conn_get_role(const struct bt_conn *conn)
{
	if(conn)
		return conn->role;
	else
		return 0xFF;	/* invalid */
}

uint16_t bt_conn_get_handle(const struct bt_conn *conn)
{
	return conn ? conn->handle : 0;
}

uint16_t bt_conn_get_acl_handle(const struct bt_conn *conn)
{
	if (bt_conn_get_type(conn) == BT_CONN_TYPE_SCO) {
		return conn->sco.acl->handle;
	}

	return conn->handle;
}

uint8_t bt_conn_get_type_by_handle(uint16_t handle)
{
	struct bt_conn *conn = bt_conn_lookup_handle(handle);
	if (conn) {
		bt_conn_unref(conn);
		return conn->type;
	}

	return 0;
}

struct bt_conn * bt_conn_get_conn_by_handle(uint16_t handle)
{
	struct bt_conn *conn = bt_conn_lookup_handle(handle);
	if (conn) {
		bt_conn_unref(conn);
		return conn;
	}

	return NULL;
}

uint8_t bt_conn_get_role_by_handle(uint16_t handle)
{
	struct bt_conn *conn = bt_conn_lookup_handle(handle);
	if (conn) {
		bt_conn_unref(conn);
		return conn->role;
	}

	return 0xFF;	/* invalid */
}

struct bt_conn *bt_conn_get_acl_conn_by_sco(const struct bt_conn *sco_conn)
{
	if(sco_conn)
		return sco_conn->sco.acl;
	else
		return NULL;
}

int bt_conn_send_sco_data(struct bt_conn *conn, uint8_t *data, uint8_t len)
{
	int err;
	struct net_buf *buf;
	struct bt_hci_sco_hdr *hdr;

	if (conn->type == BT_CONN_TYPE_SCO_SNOOP) {
		/* Not send snoop slave sco data */
		return 0;
	}

	if (conn->type != BT_CONN_TYPE_SCO ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	if ((uint16_t)len > CONFIG_BT_L2CAP_TX_MTU) {
		return -EIO;
	}

	buf = net_buf_alloc(acl_tx_pool, BT_OS_NO_WAIT);
	if (!buf) {
		return -ENOMEM;
	}

	net_buf_reserve(buf, sizeof(*hdr));
	hdr = net_buf_push(buf, sizeof(*hdr));
	hdr->handle = bt_bytes_cpu_to_le16(bt_acl_handle_pack(conn->handle, 0x0));
	hdr->len = len;
	net_buf_add_mem(buf, data, len);

	bt_buf_set_type(buf, BT_BUF_SCO_OUT);
	err = bt_send(buf);
	if (err) {
		BT_LOG_ERR("Unable to send to driver (err %d)", err);
		net_buf_unref(buf);
	} else {
		conn->sco.pending_cnt++;
	}

	return err;
}

struct bt_conn *bt_conn_br_acl_connecting(const bt_addr_t *addr)
{
	struct bt_conn *conn;

	conn = bt_conn_lookup_addr_br(addr);
	if (conn) {
		switch (conn->state) {
		case BT_CONN_CONNECT:
			return conn;
		default:
			bt_conn_unref(conn);
			return NULL;
		}
	}

	return NULL;
}

bool bt_conn_is_br_acl_send_block(struct bt_conn *conn)
{
	bool ret = true;

	if (conn->type != BT_CONN_TYPE_BR ||
		conn->state != BT_CONN_CONNECTED) {
		goto exit_check;
	}

	if (bt_os_fifo_queue_cnt_sum(conn->tx_queue) < (bt_dev.br.pkts_num - CONN_TX_PKT_RESERVE)) {
		ret = false;
	}

exit_check:
	return ret;
}

int bt_conn_connected_le_cnt(void)
{
	int i, cnt = 0;
	struct bt_conn *conn;

	for (i = 0; i < bti_max_conn(); i++) {
		conn = &acl_conns[i];

		if (!conn || !conn->ref) {
			continue;
		}

		if (conn->type == BT_CONN_TYPE_LE) {
			if (conn->handle) {
				cnt++;
			}
		}
	}

	return cnt;
}

int bt_conn_set_snoop_media_rx_cid(struct bt_conn *conn, uint16_t cid)
{
	if (conn->type != BT_CONN_TYPE_BR_SNOOP ||
		conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}
	BT_LOG_INF("handle 0x%x, set snoop media rx cid 0x%x\n", conn->handle,cid);

	conn->snoop_a2dp_media_rx_cid = cid;
	return 0;
}

bool bt_conn_is_snoop_media_rx_cid(uint16_t handle, uint16_t cid)
{
	bool ret = false;
	struct bt_conn *conn;

	conn = bt_conn_lookup_handle(handle);
	if (conn == NULL) {
		goto exit_check;
	}

	if (conn->type == BT_CONN_TYPE_BR_SNOOP) {
		//if (conn->snoop_a2dp_media_rx_cid == cid)
			ret = true;
	}
	bt_conn_unref(conn);

exit_check:
	return ret;
}

int bt_conn_set_snoop_switch_lock(struct bt_conn *conn, uint8_t lock)
{
	struct net_buf *buf;

	if (conn->state != BT_CONN_CONNECTED) {
		return -EIO;
	}

	conn->snoop_switch_lock = lock ? 1 : 0;

	if (conn->snoop_switch_lock == 0) {
		while ((buf = net_buf_slist_get(&conn->switch_rx_pending))) {
			if (conn->type == BT_CONN_TYPE_BR) {
				BT_LOG_INF("Add pending_rx %d\n", buf->len);
				bt_l2cap_br_recv(conn, buf);
			} else {
				net_buf_unref(buf);
			}
		}
	}

	return 0;
}

int bt_conn_is_le_switch_connected(struct bt_conn *conn)
{
	if (conn->type != BT_CONN_TYPE_LE) {
		return 0;
	}

	return conn->le_switch_connected;
}

/* Just for pts test
 * for BT_HCI_OP_SETUP_SYNC_CONN command
 * controler will create esco when ag/hf both support
 */
int bt_pts_conn_creat_add_sco_cmd(struct bt_conn *br_conn)
{
	struct bt_hci_cp_add_sco_conn *cp;
	struct bt_conn *sco_conn;
	struct net_buf *buf;

	sco_conn = bt_conn_lookup_addr_sco(&br_conn->br.dst);
	if (sco_conn) {
		switch (sco_conn->state) {
		case BT_CONN_CONNECT:
		case BT_CONN_CONNECTED:
			bt_conn_unref(sco_conn);
			return 0;
		default:
			bt_conn_unref(sco_conn);
			return -EBUSY;
		}
	}

	sco_conn = bt_conn_add_sco(&br_conn->br.dst, BT_HCI_SCO);
	if (!sco_conn) {
		return -ENOMEM;
	}

	buf = bt_hci_cmd_create(BT_HCI_OP_ADD_SCO_CONN, sizeof(*cp));
	if (!buf) {
		bt_sco_cleanup(sco_conn);
		return -EIO;
	}

	cp = net_buf_add(buf, sizeof(*cp));
	bt_mem_set(cp, 0, sizeof(*cp));

	BT_LOG_DBG("handle : %x", sco_conn->sco.acl->handle);
	cp->handle = sco_conn->sco.acl->handle;
	cp->pkt_type = (sco_conn->sco.pkt_type << 5);

	if (bt_hci_cmd_send_sync(BT_HCI_OP_ADD_SCO_CONN, buf,
				 NULL) < 0) {
		bt_sco_cleanup(sco_conn);
		return -EIO;
	}

	bt_conn_set_state(sco_conn, BT_CONN_CONNECT);
	bt_conn_unref(sco_conn);

	return 0;
}

void bt_conn_dump_info(void)
{
	int i;
	struct bt_conn *conn;
	struct bt_l2cap_chan *chan;
	struct bt_l2cap_br_chan *br_chan;

	BT_LOG_INF("Dump conn info:\n");
	for (i = 0; i < bti_max_conn(); i++) {
		conn = &acl_conns[i];

		if (!conn || !conn->ref) {
			continue;
		}

		if (conn->type == BT_CONN_TYPE_LE) {
			BT_LOG_INF("ACL hdl 0x%x type 0x%x role %d ref %d id %d sec %d %d %d state %d\n",
					conn->handle, conn->type, conn->role, conn->ref, conn->id,
					conn->sec_level, conn->required_sec_level, conn->encrypt, conn->state);
			BT_LOG_INF("\t Le interval %d %d %d latency %d %d timeout %d %d\n",
					conn->le.interval, conn->le.interval_min, conn->le.interval_max,
					conn->le.latency, conn->le.pending_latency, conn->le.timeout, conn->le.pending_timeout);
			continue;
		}

		if (conn->type != BT_CONN_TYPE_BR && conn->type != BT_CONN_TYPE_BR_SNOOP) {
			continue;
		}

		BT_LOG_INF("ACL hdl 0x%x type 0x%x role %d ref %d flags 0x%x sec %d reqsec %d enc %d state %d media_cid 0x%x lock %d\n",
				conn->handle, conn->type, conn->role, conn->ref, conn->flags, conn->sec_level,
				conn->required_sec_level, conn->encrypt, conn->state, conn->snoop_a2dp_media_rx_cid, conn->snoop_switch_lock);

		for (bt_node_t* tmp = conn->channels.head; tmp; tmp = tmp->next) {
			chan = BT_CONTAINER_OF(tmp, struct bt_l2cap_chan, node);
			br_chan = BT_CONTAINER_OF(chan, struct bt_l2cap_br_chan, chan);
			BT_LOG_INF("\t Chan psm 0x%x state %d ident %d rx cid 0x%x, tx cid 0x%x flags 0x%x\n", br_chan->chan.psm,
					br_chan->chan.state, br_chan->chan.ident, br_chan->rx.cid, br_chan->tx.cid, br_chan->flags);

		}

		BT_LOG_INF("\t BR io_cap 0x%x auth 0x%x meth 0x%x pkt_type 0x%x flags 0x%x mode %d(%d %d)\n", conn->br.remote_io_capa,
				conn->br.remote_auth, conn->br.pairing_method, conn->br.esco_pkt_type, conn->br.flags,
				conn->br.mode, conn->br.mode_entering, conn->br.mode_exiting);
		BT_LOG_INF("\t pending_cnt %d debug_tx_pending %d\n", bt_conn_br_tx_pending_cnt(conn), conn->debug_tx_pending);
	}

	for (i = 0; i < bti_br_max_paired(); i++) {
		conn = &sco_conns[i];

		if (!conn || !conn->ref) {
			continue;
		}

		if (conn->type != BT_CONN_TYPE_SCO && conn->type != BT_CONN_TYPE_SCO_SNOOP) {
			continue;
		}

		BT_LOG_INF("SCO hdl 0x%x type 0x%x role %d ref %d flags 0x%x sec %d reqsec %d enc %d state %d pkt_type 0x%x\n",
				conn->handle, conn->type, conn->role, conn->ref, conn->flags, conn->sec_level,
				conn->required_sec_level, conn->encrypt, conn->state, conn->sco.pkt_type);
	}

	BT_LOG_INF("\n");
}

int bt_conn_drop_tx_buffer(struct bt_conn *conn,bt_conn_buffer_match buffer_match,uint8_t drop_count)
{
	struct net_buf *buf;
	bt_fifo_handle_t tx_queue;
	uint8_t drop = 0;

	if (!conn || !buffer_match) {
		return -EIO;
	}

	tx_queue = bt_os_fifo_create();

	bt_os_thread_sched_lock();
	while ((buf = net_buf_get(conn->tx_queue, BT_OS_NO_WAIT))) {
		if(drop < drop_count && buffer_match(conn,buf->data,buf->len)){
			if (tx_data(buf)->tx) {
				tx_free(tx_data(buf)->tx);
			}
			net_buf_unref(buf);
			drop++;
		}else{
			net_buf_put(tx_queue,buf);
		}
	}

	while ((buf = net_buf_get(tx_queue, BT_OS_NO_WAIT))) {
		net_buf_put(conn->tx_queue,buf);
	}
	bt_os_fifo_delete(tx_queue);
	bt_os_thread_sched_unlock();
	return drop;
}

void bt_conn_signal_init(void)
{
	conn_change = bt_os_signal_create();
}

/* Actions add end */
