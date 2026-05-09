/*
 * Copyright (c) 2017 Nordic Semiconductor ASA
 * Copyright (c) 2015 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <acts_bluetooth/l2cap.h>

#include "hci_core.h"
#include "conn_internal.h"
#include "iso_internal.h"
#include "common_internal.h"
#include "bt_net_buf.h"
#include "bt_debug.h"

extern struct net_data_pool host_rx_pool;
extern struct net_data_pool host_tx_pool;

struct net_buf_pool* hci_rx_pool = NULL;
struct net_buf_pool* num_complete_pool = NULL;

#if defined(CONFIG_BT_CONN)
#if defined(CONFIG_BT_ISO)
#define MAX_EVENT_COUNT CONFIG_BT_MAX_CONN + CONFIG_BT_ISO_MAX_CHAN
#else
#define MAX_EVENT_COUNT CONFIG_BT_MAX_CONN
#endif /* CONFIG_BT_ISO */
#elif defined(CONFIG_BT_ISO)
#define MAX_EVENT_COUNT CONFIG_BT_ISO_MAX_CHAN
#endif /* CONFIG_BT_CONN */

#if defined(CONFIG_BT_CONN) || defined(CONFIG_BT_ISO)
#define NUM_COMLETE_EVENT_SIZE BT_BUF_SIZE(\
	sizeof(struct bt_hci_evt_hdr) +                                \
	sizeof(struct bt_hci_cp_host_num_completed_packets) +          \
	MAX_EVENT_COUNT * sizeof(struct bt_hci_handle_count))
/* Dedicated pool for HCI_Number_of_Completed_Packets. This event is always
 * consumed synchronously by bt_recv_prio() so a single buffer is enough.
 * Having a dedicated pool for it ensures that exhaustion of the RX pool
 * cannot block the delivery of this priority event.
 */
///BT_BUF_POOL_DEFINE(num_complete_pool, 1, NUM_COMLETE_EVENT_SIZE, 4, NULL, &host_rx_pool);
#endif /* CONFIG_BT_CONN || CONFIG_BT_ISO */

#if defined(CONFIG_BT_DISCARDABLE_BUF_COUNT)
#define DISCARDABLE_EVENT_SIZE BT_BUF_SIZE(CONFIG_BT_DISCARDABLE_BUF_SIZE)
struct net_buf_pool* discardable_pool = NULL;
#endif /* CONFIG_BT_DISCARDABLE_BUF_COUNT */

#if defined(CONFIG_BT_HCI_ACL_FLOW_CONTROL)
#define ACL_IN_SIZE BT_L2CAP_BUF_SIZE(CONFIG_BT_L2CAP_RX_MTU)
struct net_buf_pool* acl_in_pool = NULL;
#endif /* CONFIG_BT_HCI_ACL_FLOW_CONTROL */

struct net_buf *bt_buf_get_rx(enum bt_buf_type type, uint32_t timeout)
{
	struct net_buf *buf;

	BT_ASSERT_MSG(type == BT_BUF_EVT || type == BT_BUF_ACL_IN || type == BT_BUF_SCO_IN ||
		 type == BT_BUF_ISO_IN, "Invalid buffer type requested");

	if ((BT_IS_ENABLED(CONFIG_BT_ISO_UNICAST) ||
	     BT_IS_ENABLED(CONFIG_BT_ISO_SYNC_RECEIVER)) &&
	     type == BT_BUF_ISO_IN) {
		return bt_iso_get_rx(timeout);
	}

#if defined(CONFIG_BT_HCI_ACL_FLOW_CONTROL)
	if (type == BT_BUF_EVT) {
		buf = net_buf_alloc(hci_rx_pool, timeout);
	} else {
		buf = net_buf_alloc(acl_in_pool, timeout);
	}
#else
	buf = net_buf_alloc(hci_rx_pool, timeout);
#endif

	if (buf) {
		net_buf_reserve(buf, BT_BUF_RESERVE);
		bt_buf_set_type(buf, type);
	}

	return buf;
}

struct net_buf *bt_buf_get_rx_len(enum bt_buf_type type, uint32_t timeout, int len)
{
	struct net_buf *buf;
	uint16_t alloc_len;

	if(type != BT_BUF_ISO_IN){
		uint16_t rx_max_len = bti_br_max_mtu_a2dp() + BT_HCI_ACL_HDR_SIZE + BT_L2CAP_HDR_SIZE;

		if (len > rx_max_len) {
			BT_LOG_ERR("Too length %d(%d)\n", len, rx_max_len);
			/* For check, later just drop this packet */
			//BT_ASSERT_MSG(false, "Too larger!!");
			return NULL;
		}
	}

	BT_ASSERT_MSG(type == BT_BUF_EVT || type == BT_BUF_ACL_IN || type == BT_BUF_SCO_IN ||
		 type == BT_BUF_ISO_IN, "Invalid buffer type requested");

	alloc_len = len + BT_BUF_RESERVE;

#if defined(CONFIG_BT_HCI_ACL_FLOW_CONTROL)
	if (type == BT_BUF_EVT) {
		buf = net_buf_alloc_len(hci_rx_pool, alloc_len, timeout);
#if defined(CONFIG_BT_ISO)
	} else if (type == BT_BUF_ISO_IN) {
		return bt_iso_get_rx_len(timeout, alloc_len);
#endif /* CONFIG_BT_ISO */
	} else {
		buf = net_buf_alloc(acl_in_pool, timeout);
	}
#else
#if defined(CONFIG_BT_ISO)
	if (type == BT_BUF_ISO_IN) {
		return bt_iso_get_rx_len(timeout, alloc_len);
	} else
#endif /* CONFIG_BT_ISO */
		buf = net_buf_alloc_len(hci_rx_pool, alloc_len, timeout);
#endif

	if (buf) {
		net_buf_reserve(buf, BT_BUF_RESERVE);
		bt_buf_set_type(buf, type);
	}

	return buf;
}

struct net_buf *bt_buf_get_cmd_complete(uint32_t timeout)
{
	struct net_buf *buf;
	unsigned int key;

	key = bt_os_irq_lock();
	buf = bt_dev.sent_cmd;
	bt_dev.sent_cmd = NULL;
	bt_os_irq_unlock(key);

	BT_LOG_DBG("sent_cmd %p", buf);

	if (buf) {
		bt_buf_set_type(buf, BT_BUF_EVT);
		buf->len = 0U;
		net_buf_reserve(buf, BT_BUF_RESERVE);

		return buf;
	}

	return bt_buf_get_rx(BT_BUF_EVT, timeout);
}

struct net_buf *bt_buf_get_evt(uint8_t evt, bool discardable, uint32_t timeout)
{
	switch (evt) {
#if defined(CONFIG_BT_CONN) || defined(CONFIG_BT_ISO)
	case BT_HCI_EVT_NUM_COMPLETED_PACKETS:
		{
			struct net_buf *buf;

			buf = net_buf_alloc(num_complete_pool, timeout);
			if (buf) {
				net_buf_reserve(buf, BT_BUF_RESERVE);
				bt_buf_set_type(buf, BT_BUF_EVT);
			}

			return buf;
		}
#endif /* CONFIG_BT_CONN || CONFIG_BT_ISO */
	case BT_HCI_EVT_CMD_COMPLETE:
	case BT_HCI_EVT_CMD_STATUS:
		return bt_buf_get_cmd_complete(timeout);
	default:
#if defined(CONFIG_BT_DISCARDABLE_BUF_COUNT)
		if (discardable) {
			struct net_buf *buf;

			buf = net_buf_alloc(discardable_pool, timeout);
			if (buf) {
				net_buf_reserve(buf, BT_BUF_RESERVE);
				bt_buf_set_type(buf, BT_BUF_EVT);
			}

			return buf;
		}
#endif /* CONFIG_BT_DISCARDABLE_BUF_COUNT */

		return bt_buf_get_rx(BT_BUF_EVT, timeout);
	}
}

struct net_buf *bt_buf_get_evt_len(uint8_t evt, bool discardable,
			       uint32_t timeout, int len)
{
	switch (evt) {
#if defined(CONFIG_BT_CONN)
	case BT_HCI_EVT_NUM_COMPLETED_PACKETS:
		{
			struct net_buf *buf;

			buf = net_buf_alloc_len(num_complete_pool, len, timeout);
			if (buf) {
				net_buf_reserve(buf, BT_BUF_RESERVE);
				bt_buf_set_type(buf, BT_BUF_EVT);
			}

			return buf;
		}
#endif /* CONFIG_BT_CONN */
	case BT_HCI_EVT_CMD_COMPLETE:
	case BT_HCI_EVT_CMD_STATUS:
		return bt_buf_get_cmd_complete(timeout);
	default:
#if defined(CONFIG_BT_DISCARDABLE_BUF_COUNT)
		if (discardable) {
			struct net_buf *buf;

			buf = net_buf_alloc(discardable_pool, timeout, len);
			if (buf) {
				net_buf_reserve(buf, BT_BUF_RESERVE);
				bt_buf_set_type(buf, BT_BUF_EVT);
			}

			return buf;
		}
#endif /* CONFIG_BT_DISCARDABLE_BUF_COUNT */

		return bt_buf_get_rx_len(BT_BUF_EVT, timeout, len);
	}
}


void bt_buf_init_pool(void)
{
	static struct net_buf net_buf_hci_rx[CONFIG_BT_RX_BUF_COUNT] __IN_BT_STACK_SECTION;
	hci_rx_pool = bt_net_buf_add_pool(net_buf_hci_rx, CONFIG_BT_RX_BUF_COUNT, &host_rx_pool, (BT_BUF_RX_SIZE + 4));

	static struct net_buf net_buf_num_complete[1] __IN_BT_STACK_SECTION;
	num_complete_pool = bt_net_buf_add_pool(net_buf_num_complete, 1, &host_rx_pool, (NUM_COMLETE_EVENT_SIZE + 4));

#if defined(CONFIG_BT_DISCARDABLE_BUF_COUNT)
	static struct net_buf net_buf_discardable[CONFIG_BT_DISCARDABLE_BUF_COUNT] __IN_BT_STACK_SECTION;
	discardable_pool = bt_net_buf_add_pool(net_buf_discardable, CONFIG_BT_DISCARDABLE_BUF_COUNT, &host_tx_pool, (DISCARDABLE_EVENT_SIZE + 4));
#endif

#if defined(CONFIG_BT_HCI_ACL_FLOW_CONTROL)
	static struct net_buf net_buf_acl_in[CONFIG_BT_ACL_RX_COUNT] __IN_BT_STACK_SECTION;
	acl_in_pool = bt_net_buf_add_pool(net_buf_acl_in, CONFIG_BT_ACL_RX_COUNT, &host_rx_pool, (ACL_IN_SIZE + sizeof(struct acl_data)));
#endif
}

