/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt device manager interface
 */
#include "bt_property.h"

#include "btsrv_inner.h"
#include "btsrv_avrcp.h"
#include "btsrv_a2dp.h"
#include "btsrv_base.h"
#include "bt_list.h"
#include "btsrv_message.h"

#include "btsrv_br_conn.h"

enum {
	BTSERV_DEV_DEACTIVE,
	BTSERV_DEV_ACTIVED,
	BTSERV_DEV_ACTIVE_PENDING,
};

typedef enum {
	BTSRV_CONNECT_ACL,
	BTSRV_CONNECT_A2DP,
	BTSRV_CONNECT_AVRCP,
	BTSRV_CONNECT_HFP,
	BTSRV_CONNECT_SPP,
	BTSRV_CONNECT_PBAP,
	BTSRV_CONNECT_HID,
	BTSRV_CONNECT_MAP,
} btsrv_rdm_connect_type;

struct rdm_device {
	bt_node_t node;

	bt_addr_t bt_addr;
	struct bt_conn *base_conn;
	uint16_t acl_hdl;
	uint8_t tws:3;
	uint8_t sco_snoop_disconnecting:1;

	/* Snoop tws add */
	uint8_t snoop_role:3;
	uint8_t snoop_mode:1;
	uint8_t snoop_switch_lock:1;

	uint8_t connected:1;

	uint8_t spp_connected:3;

	uint8_t hid_connected:1;
	uint8_t hid_plug:1;

	uint8_t pbap_connected:3;
	uint8_t map_connected:3;
    uint8_t tws_connected:1;
};

#define __RMT_DEV(_node) BT_CONTAINER_OF(_node, struct rdm_device, node)

struct btsrv_rdm_priv {
	/* TODO, protect me, no need, ensure all opration in btsrv thread */
	bt_list_t dev_list;	/* connected device list */
	uint8_t role_type:3;		/* Current device role: tws master, tws slave, tws none */
};

static struct btsrv_rdm_priv *p_rdm;
static struct btsrv_rdm_priv btsrv_rdm;

int btsrv_rdm_hid_actived(struct bt_conn *base_conn, uint8_t actived);

static struct rdm_device *btsrv_rdm_find_dev_by_addr(bt_addr_t *addr)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {
		dev = __RMT_DEV(node);
		if (dev->connected == 1 &&
			bt_mem_cmp(addr, dev->bt_addr.val, sizeof(bt_addr_t)) == 0)
			return dev;
	}

	return NULL;
}

static struct rdm_device *btsrv_rdm_find_dev_by_conn(struct bt_conn *base_conn)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->base_conn == base_conn)
			return dev;
	}

	return NULL;
}

static struct rdm_device *btsrv_rdm_find_dev_by_connect_type(struct bt_conn *base_conn, int type)
{
	struct rdm_device *dev;
	bool paired = false;

	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);

		if (type == BTSRV_CONNECT_ACL) {
			paired = (dev->connected == 1);
		} else if (type == BTSRV_CONNECT_SPP) {
			paired = (dev->spp_connected != 0);
		} else if (type == BTSRV_CONNECT_PBAP) {
			paired = (dev->pbap_connected != 0);
		} else if (type == BTSRV_CONNECT_HID) {
			paired = (dev->hid_connected != 0);
		} else if (type == BTSRV_CONNECT_MAP) {
			paired = (dev->map_connected != 0);
		}

		if (paired && dev->base_conn == base_conn)
			return dev;
	}

	return NULL;
}

static struct rdm_device *btsrv_rdm_find_dev_by_connect_type_tws(struct bt_conn *base_conn, int type, uint8_t role)
{
	struct rdm_device *dev;
	bool paired = false;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);

		if (type == BTSRV_CONNECT_ACL) {
			paired = (dev->connected == 1);
		} else if (type == BTSRV_CONNECT_HID) {
			paired = (dev->hid_connected == 1);
		}

		if (paired && dev->base_conn == base_conn && dev->tws == role)
			return dev;
	}

	return NULL;
}

/* Only for BTSRV_TWS_NONE */
static struct rdm_device *btsrv_rdm_find_second_dev_by_connect_type(struct bt_conn *base_conn, int type)
{
	struct rdm_device *dev;
	bool paired = false;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);

		if (type == BTSRV_CONNECT_ACL) {
			paired = (dev->connected == 1);
		} else if (type == BTSRV_CONNECT_HID) {
			paired = (dev->hid_connected == 1);
		}

		if (paired && dev->base_conn != base_conn && dev->tws == BTSRV_TWS_NONE)
			return dev;
	}

	return NULL;
}

bool btsrv_rdm_need_high_performance(void)
{
	bool high_performance = false;
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->connected) {

			if (dev->tws != BTSRV_TWS_NONE){
				continue;
			}
			
			if (!dev->spp_connected &&
				!dev->pbap_connected && !dev->hid_connected &&
				!dev->map_connected ) {
				high_performance = true;
			}
		}
	}

	return high_performance;
}

struct bt_conn *btsrv_rdm_find_conn_by_addr(bt_addr_t *addr)
{
	struct rdm_device *dev = btsrv_rdm_find_dev_by_addr(addr);

	if (dev)
		return dev->base_conn;

	return NULL;
}

struct bt_conn *btsrv_rdm_find_conn_by_hdl(uint16_t hdl)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->connected == 1 && dev->acl_hdl == hdl)
			return dev->base_conn;
	}

	return NULL;
}

struct bt_conn *btsrv_rdm_sync_find_conn_by_addr(bt_addr_t *addr)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (bt_mem_cmp(addr, dev->bt_addr.val, sizeof(bt_addr_t)) == 0)
			return dev->base_conn;
	}

	return NULL;
}

void *btsrv_rdm_get_addr_by_conn(struct bt_conn *base_conn)
{
	struct rdm_device *dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return NULL;
	}

	return dev->bt_addr.val;
}

int btsrv_rdm_get_connected_dev(rdm_connected_dev_cb cb, void *cb_param)
{
	struct rdm_device *dev;
	int count = 0;

	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->connected) {
			count++;
			if (cb) {
				cb(dev->base_conn, dev->tws, cb_param);
			}
		}
	}

	return count;
}

int btsrv_rdm_get_connected_dev_cnt_by_type(int type)
{
	struct rdm_device *dev;
	int count = 0;
	bt_node_t *node;

	if (p_rdm == NULL)
		return 0;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->connected) {
			if (BTSRV_BR_CONN_DEVICE_ALL == type
				|| (BTSRV_BR_CONN_DEVICE_PHONE == type && dev->tws == BTSRV_TWS_NONE)
				|| (BTSRV_BR_CONN_DEVICE_TWS == type && dev->tws != BTSRV_TWS_NONE)) {
				count++;
			}
		}
	}

	return count;
}
int btsrv_rdm_get_dev_state(struct bt_dev_rdm_state *state)
{
	int ret = 0;
	struct rdm_device *dev = btsrv_rdm_find_dev_by_addr(&state->addr);

	if (dev == NULL) {
		state->acl_connected = 0;
		state->hfp_connected = 0;
		state->a2dp_connected = 0;
		state->hid_connected = 0;
		state->a2dp_stream_started = 0;
		state->sco_connected = 0;
		ret = -1;
	} else {
		state->acl_connected = dev->connected;
		//state->hfp_connected = dev->hfp_connected;
		//state->a2dp_connected = dev->a2dp_connected;
		state->hid_connected = dev->hid_connected;
		//state->a2dp_stream_started = (dev->a2dp_priority & A2DP_PRIOROTY_STREAM_OPEN) ? 1 : 0;
	}

	return ret;
}


int btsrv_rdm_base_disconnected(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev == NULL) {
		BT_LOG_WRN("not connected or already disconnected\n");
		return -ENODEV;
	}

	dev->connected = 0;
	return 0;
}

int btsrv_rdm_add_dev(struct bt_conn *base_conn)
{
	char addr_str[BT_ADDR_STR_LEN];
	struct rdm_device *dev;

	bt_addr_t *addr = (bt_addr_t *)GET_CONN_BT_ADDR(base_conn);

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev != NULL) {
		BT_LOG_WRN("already connected??\n");
		return -EEXIST;
	}

	dev = bt_mem_malloc(sizeof(struct rdm_device));
	if (dev == NULL) {
		BT_LOG_ERR("malloc failed!!\n");
		return -ENODEV;
	}

	bt_mem_set(dev, 0, sizeof(struct rdm_device));
	bt_mem_cpy(dev->bt_addr.val, addr, sizeof(bt_addr_t));
	dev->connected = 1;
	dev->base_conn = hostif_bt_conn_ref(base_conn);
	dev->acl_hdl = hostif_bt_conn_get_handle(base_conn);
	bt_list_insert_node(&p_rdm->dev_list, &dev->node, BT_LIST_INSERT_BACK);

	hostif_bt_addr_to_str((const bt_addr_t *)addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("add_dev %s 0x%x", addr_str, hostif_bt_conn_get_handle(dev->base_conn));
	return 0;
}

int btsrv_rdm_remove_dev(uint8_t *mac)
{
	char addr_str[BT_ADDR_STR_LEN];
	struct rdm_device *dev;
	uint8_t find = 0;

	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (bt_mem_cmp(mac, dev->bt_addr.val, sizeof(bt_addr_t)) == 0) {
			find = 1;
			break;
		}
	}

	if (!find) {
		BT_LOG_WRN("not connected??\n");
		return -EALREADY;
	}

	if (dev->connected || dev->hid_connected || 
		dev->spp_connected || dev->pbap_connected) {
		BT_LOG_WRN("Still connected %d %d %d %d\n", dev->connected,
					 dev->hid_connected, dev->spp_connected, dev->pbap_connected);
		return -EBUSY;
	}

	/* Tws disconnected, set device rolt to BTSRV_TWS_NONE */
	if (dev->tws != BTSRV_TWS_NONE) {
		p_rdm->role_type = BTSRV_TWS_NONE;
	}

	hostif_bt_conn_unref(dev->base_conn);
	bt_list_delete_node(&p_rdm->dev_list, &dev->node);
	bt_mem_free(dev);

	hostif_bt_addr_to_str((const bt_addr_t *)mac, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("remove_dev %s\n", addr_str);
	return 0;
}

bool btsrv_rdm_is_connected(struct bt_conn *base_conn)
{
	return (btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL) != NULL);
}

bool btsrv_rdm_is_hfp_connected(struct bt_conn *base_conn)
{
	return (btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_HFP) != NULL);
}

bool btsrv_rdm_is_spp_connected(struct bt_conn *base_conn)
{
	return (btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_SPP) != NULL);
}

bool btsrv_rdm_is_hid_connected(struct bt_conn *base_conn)
{
	return (btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_HID) != NULL);
}

int btsrv_rdm_set_a2dp_connected(struct bt_conn *base_conn, bool connected)
{
#if 0
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	if ((connected && dev->a2dp_connected) ||
		((!connected) && (!dev->a2dp_connected))) {
		BT_LOG_WRN("a2dp already %s\n", connected ? "connected" : "disconnected");
		return -EALREADY;
	}

	if (connected) {
		dev->a2dp_connected = 1;
	} else {
		dev->a2dp_connected = 0;
	}
#endif
	return 0;
}

struct bt_conn *btsrv_rdm_a2dp_get_active_dev(void)
{
#if 0
	struct rdm_device *dev = btsrv_rdm_a2dp_get_actived_device();

	if (dev) {
		return dev->base_conn;
	}
#endif
	return NULL;
}


int btsrv_rdm_set_hfp_connected(struct bt_conn *base_conn, bool connected)
{
#if 0
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("not connected??\n");
		return -ENODEV;
	}

	if ((connected && dev->hfp_connected) ||
		((!connected) && (!dev->hfp_connected))) {
		BT_LOG_WRN("hfp already %s\n", connected ? "connected" : "disconnected");
		return -EALREADY;
	}

	if (connected) {
		dev->hfp_connected = 1;
	} else {
		dev->hfp_connected = 0;
	}
#endif
	return 0;
}

#if 0
struct bt_conn *btsrv_rdm_hfp_get_actived_dev(void)
{
	struct rdm_device *dev = btsrv_rdm_hfp_get_actived_device();
	if (dev) {
		/* BT_LOG_INF("base_conn : %p actived %d\n", dev->base_conn, dev->hfp_actived); */
		return dev->base_conn;
	}

	return NULL;
}

struct bt_conn *btsrv_rdm_hfp_get_second_dev(void)
{
	struct bt_conn *conn = btsrv_rdm_hfp_get_actived_dev();
	struct rdm_device *dev = btsrv_rdm_find_second_dev_by_connect_type(conn, BTSRV_CONNECT_ACL);

	if (dev) {
		/* BT_LOG_INF("base_conn : %p second %d\n", dev->base_conn, dev->hfp_actived); */
		return dev->base_conn;
	}

	return NULL;
}
#endif
struct bt_conn *btsrv_rdm_hfp_get_actived_sco(void)
{
#if 0
	struct rdm_device *dev = btsrv_rdm_hfp_get_actived_device();

	if (dev) {
		/* BT_LOG_INF("base_conn : %p actived %d\n", dev->base_conn, dev->hfp_actived); */
		return dev->sco_conn;
	}
#endif
	return NULL;
}

void btsrv_rdm_set_sco_snoop_disconnecting(struct bt_conn *base_conn, uint8_t set)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (!dev) {
		BT_LOG_WRN("not connected");
		return;
	}

	dev->sco_snoop_disconnecting = set ? 1 : 0;
}

uint8_t btsrv_rdm_get_sco_snoop_disconnecting(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (!dev) {
		BT_LOG_WRN("not connected");
		return 0;
	}

	return dev->sco_snoop_disconnecting;
}

int btsrv_rdm_set_spp_connected(struct bt_conn *base_conn, bool connected)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	if (!connected && !dev->spp_connected) {
		BT_LOG_WRN("All spp already disconnected\n");
		return -EALREADY;
	}

	if (connected) {
		dev->spp_connected++;
	} else {
		dev->spp_connected--;
	}
	return 0;
}

int btsrv_rdm_set_pbap_connected(struct bt_conn *base_conn, bool connected)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	if (!connected && !dev->pbap_connected) {
		BT_LOG_WRN("All pbap already disconnected\n");
		return -EALREADY;
	}

	if (connected) {
		dev->pbap_connected++;
	} else {
		dev->pbap_connected--;
	}
	return 0;
}

int btsrv_rdm_set_map_connected(struct bt_conn *base_conn, bool connected)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	if (!connected && !dev->map_connected) {
		BT_LOG_WRN("All pbap already disconnected\n");
		return -EALREADY;
	}

	if (connected) {
		dev->map_connected++;
	} else {
		dev->map_connected--;
	}
	return 0;
}


int btsrv_rdm_hid_actived(struct bt_conn *base_conn, uint8_t actived)
{
	struct rdm_device *dev;
	struct rdm_device *others;

	dev = btsrv_rdm_find_dev_by_connect_type_tws(base_conn, BTSRV_CONNECT_ACL, BTSRV_TWS_NONE);
	if (dev == NULL) {
		BT_LOG_WRN("No tws_none dev connected\n");
		return -ENODEV;
	}
	
	others = btsrv_rdm_find_second_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);

	/* only one phone , this phone always actived */
	if (!others) {
		dev->hid_plug = 1;
		return 0;
	}else{
		if(dev->hid_connected || !others->hid_connected){
			dev->hid_plug = actived;
			others->hid_plug = !actived;
		}
	}

	return 0;
}

int btsrv_rdm_set_hid_connected(struct bt_conn *base_conn, bool connected)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	if (!connected && !dev->hid_connected) {
		BT_LOG_WRN("All hid already disconnected\n");
		return -EALREADY;
	}

	if (connected) {
		dev->hid_connected = 1;
		btsrv_rdm_hid_actived(base_conn,1);
	} else {
		dev->hid_connected = 0;
		btsrv_rdm_hid_actived(base_conn,0);
	}
	return 0;
}

int btsrv_rdm_set_tws_disconnected(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("dev not add\n");
		return -ENODEV;
	}

	dev->tws_connected = 0;
	return 0;
}

static struct rdm_device *btsrv_rdm_hid_get_actived_device(void)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if ((dev->tws == BTSRV_TWS_NONE) && dev->hid_connected) {
			return dev;
		}
	}

	for (node = p_rdm->dev_list.head; node; node = node->next) {
		dev = __RMT_DEV(node);
		if ((dev->tws == BTSRV_TWS_NONE) && dev->hid_plug) {
			return dev;
		}
	}
	//hid connect info may be clear,so just use a2dp info
	return NULL;
}

struct bt_conn *btsrv_rdm_hid_get_actived(void)
{
	struct rdm_device *dev = btsrv_rdm_hid_get_actived_device();

	if (dev) {
		return dev->base_conn;
	}

	return btsrv_rdm_get_actived_phone();
}

int btsrv_rdm_set_tws_role(struct bt_conn *base_conn, uint8_t role)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev == NULL) {
		BT_LOG_WRN("not connected??\n");
		return -ENODEV;
	}

	dev->tws = role&0x7;
	if (role != BTSRV_TWS_NONE) {
		p_rdm->role_type = role;
		BT_LOG_INF("set_tws_role %d", role);
        if((role == BTSRV_TWS_MASTER) || (role == BTSRV_TWS_SLAVE)){
		    dev->tws_connected = 1;
            btif_tws_set_expect_role(role);
        }
	}
	return 0;
}

int btsrv_rdm_get_tws_role(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		BT_LOG_WRN("not connected??\n");
		return -ENODEV;
	}

	return dev->tws;
}

struct bt_conn *btsrv_rdm_get_tws_by_role(uint8_t role)
{
	struct rdm_device *dev;
	bt_node_t *node;

	for (node = p_rdm->dev_list.head; node; node = node->next) {

		dev = __RMT_DEV(node);
		if (dev->tws == role)
			return dev->base_conn;
	}

	return NULL;
}

int btsrv_rdm_get_dev_role(void)
{
	if (p_rdm) {
		return p_rdm->role_type;
	}

	return 0;
}

/* Get active device, check by hfp active dev and a2dp active device */
struct bt_conn *btsrv_rdm_get_actived_phone(void)
{
#if 0
	struct rdm_device *hfp_dev = btsrv_rdm_hfp_get_actived_device();
	struct rdm_device *a2dp_dev = btsrv_rdm_a2dp_get_actived_device();

	if (!hfp_dev && !a2dp_dev) {
		return NULL;
	}

	if (hfp_dev && !a2dp_dev) {
		return hfp_dev->base_conn;
	} else if (!hfp_dev && a2dp_dev) {
		return a2dp_dev->base_conn;
	} else {
		if (hfp_dev->hfp_active_state == BTSERV_DEV_ACTIVED) {
			return hfp_dev->base_conn;
		} else {
			return a2dp_dev->base_conn;
		}
	}
#endif
	return NULL;
}

int btsrv_rdm_set_snoop_role(struct bt_conn *base_conn, uint8_t role)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev == NULL) {
		return -ENODEV;
	}

	dev->snoop_role = role;
	return 0;
}

int btsrv_rdm_get_snoop_role(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -ENODEV;
	}

	return dev->snoop_role;
}

int btsrv_rdm_set_snoop_mode(struct bt_conn *base_conn, uint8_t mode)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev == NULL) {
		return -ENODEV;
	}

	dev->snoop_mode = mode ? 1 : 0;
	return 0;
}

int btsrv_rdm_get_snoop_mode(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -ENODEV;
	}

	return dev->snoop_mode;
}

int btsrv_rdm_set_snoop_switch_lock(struct bt_conn *base_conn, uint8_t lock)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_connect_type(base_conn, BTSRV_CONNECT_ACL);
	if (dev == NULL) {
		return -ENODEV;
	}

	dev->snoop_switch_lock = lock ? 1 : 0;
	return 0;
}

int btsrv_rdm_get_snoop_switch_lock(struct bt_conn *base_conn)
{
	struct rdm_device *dev;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -ENODEV;
	}

	return dev->snoop_switch_lock;
}

int btsrv_rdm_sync_base_info(struct bt_conn *base_conn, void *local_info, void *remote_info)
{
	struct rdm_device *dev;
	//struct btsrv_sync_base_info *info;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -EEXIST;
	}
#if 0
	if (local_info) {
		info = local_info;
		bt_mem_set(info, 0, sizeof(*info));
		hostif_bt_addr_copy((bt_addr_t *)&info->addr, (bt_addr_t *)&dev->bt_addr);
		info->security_changed = dev->security_changed;
		info->controler_role = dev->controler_role;
		info->sniff_mode = dev->sniff.sniff_mode;
		bt_mem_cpy(info->device_name, dev->device_name, strlen(dev->device_name));
	}

	if (remote_info) {
		info = remote_info;
		dev->security_changed = info->security_changed;
		dev->controler_role = info->controler_role;
		dev->sniff.sniff_mode = info->sniff_mode;
		bt_mem_cpy(dev->device_name, info->device_name, strlen(info->device_name));
	}
#endif
	return 0;
}

#if 0
int btsrv_rdm_sync_paired_list_info(void *local_info, void *remote_info, uint8_t max_cnt)
{
	struct btsrv_sync_paired_list_info *info;
    if(local_info){
		info = (struct btsrv_sync_paired_list_info *)local_info;
		bt_mem_set(info, 0, sizeof(struct btsrv_sync_paired_list_info));
	    btsrv_connect_get_auto_reconnect_info(info->paired_list, BTSRV_SAVE_AUTOCONN_NUM);
        info->pl_len = BTSRV_SAVE_AUTOCONN_NUM;
    }

	if(remote_info){
		info = (struct btsrv_sync_paired_list_info *)remote_info;
		btsrv_sync_remote_paired_list_info(info->paired_list,info->pl_len);
	}
	return 0;
}
#endif

int btsrv_rdm_sync_a2dp_info(struct bt_conn *base_conn, void *local_info, void *remote_info)
{
	struct rdm_device *dev;
	struct btsrv_sync_a2dp_info *info;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -EEXIST;
	}

	if (local_info) {
		info = local_info;
		bt_mem_set(info, 0, sizeof(*info));
		hostif_bt_addr_copy((bt_addr_t *)&info->addr, (bt_addr_t *)&dev->bt_addr);
		//info->a2dp_connected = dev->a2dp_connected;
		//info->a2dp_active = dev->a2dp_active;
		//info->a2dp_priority = dev->a2dp_priority;
		//info->format = dev->format;
		//info->sample_rate = dev->sample_rate;
		//info->cp_type = dev->cp_type;
		//info->a2dp_media_rx_cid = dev->a2dp_media_rx_cid;
	}

	if (remote_info) {
		info = remote_info;
		//dev->a2dp_connected = info->a2dp_connected;
		//dev->a2dp_active = info->a2dp_active;
		//dev->a2dp_priority = info->a2dp_priority;
		//dev->format = info->format;
		//dev->sample_rate = info->sample_rate;
		//dev->cp_type = info->cp_type;
		//dev->a2dp_media_rx_cid = info->a2dp_media_rx_cid;
	}

	return 0;
}

int btsrv_rdm_sync_avrcp_info(struct bt_conn *base_conn, void *local_info, void *remote_info)
{
	struct rdm_device *dev;
	struct btsrv_sync_avrcp_info *info;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -EEXIST;
	}

	if (local_info) {
		info = local_info;
		bt_mem_set(info, 0, sizeof(*info));
		hostif_bt_addr_copy((bt_addr_t *)&info->addr, (bt_addr_t *)&dev->bt_addr);
		//info->avrcp_connected = dev->avrcp_connected;
	}

	if (remote_info) {
		info = remote_info;
		//dev->avrcp_connected = info->avrcp_connected;
	}

	return 0;
}

int btsrv_rdm_sync_hfp_info(struct bt_conn *base_conn, void *local_info, void *remote_info)
{
	struct rdm_device *dev;
	struct btsrv_sync_hfp_info *info;

	dev = btsrv_rdm_find_dev_by_conn(base_conn);
	if (dev == NULL) {
		return -EEXIST;
	}

	if (local_info) {
		info = local_info;
		bt_mem_set(info, 0, sizeof(*info));
		hostif_bt_addr_copy((bt_addr_t *)&info->addr, (bt_addr_t *)&dev->bt_addr);
#if 0
		info->hfp_connected = dev->hfp_connected;
		info->hfp_notify_phone_num = dev->hfp_notify_phone_num;
		info->hfp_active_state = dev->hfp_active_state;
		info->hfp_state = dev->hfp_state;
		info->siri_state = dev->siri_state;
		info->sco_state = dev->sco_state;
		info->active_call = dev->active_call;
		info->held_call = dev->held_call;
		info->incoming_call = dev->incoming_call;
		info->outgoing_call = dev->outgoing_call;
		info->hfp_format = dev->hfp_format;
		info->hfp_sample_rate = dev->hfp_sample_rate;
#endif
	}

	if (remote_info) {
		info = remote_info;
#if 0
		dev->hfp_connected = info->hfp_connected;
		dev->hfp_notify_phone_num = info->hfp_notify_phone_num;
		dev->hfp_active_state = info->hfp_active_state;
		dev->hfp_state = info->hfp_state;
		dev->siri_state = info->siri_state;
		dev->sco_state = info->sco_state;
		dev->active_call = info->active_call;
		dev->held_call = info->held_call;
		dev->incoming_call = info->incoming_call;
		dev->outgoing_call = info->outgoing_call;
		dev->hfp_format = info->hfp_format;
		dev->hfp_sample_rate = info->hfp_sample_rate;
#endif
	}

	return 0;
}

#define CFG_TWS_PEER_BLE_ADDR "TWS_PEER_LEADDR"
void btsrv_rdm_set_tws_peer_ble_addr(uint8_t *addr, int len )
{
	uint8_t mac[BT_MAC_LEN] = "\0";
	char need_update = 0;

	if (!addr || (len < BT_MAC_LEN)){
		BT_LOG_WRN(" invalid\n");
		return;
	}
		
	if (bt_property_get(CFG_TWS_PEER_BLE_ADDR, mac, BT_MAC_LEN) != BT_MAC_LEN ) {
		need_update = 1;
	} else {
		if (bt_mem_cmp(addr, mac, BT_MAC_LEN) != 0){
			need_update = 1;
		}
	}

	if (need_update){
		char addr_str[BT_ADDR_STR_LEN];
		bt_mem_set(addr_str, 0, sizeof(addr_str));
		hostif_bt_addr_to_str((bt_addr_t *)addr, addr_str, BT_ADDR_STR_LEN);
		BT_LOG_INF("PEER_LE_MAC: %s", addr_str);
		bt_property_set(CFG_TWS_PEER_BLE_ADDR, addr, BT_MAC_LEN);
		btsrv_base_notify_flush_property(CFG_TWS_PEER_BLE_ADDR);
	}
}


int btsrv_rdm_get_tws_peer_ble_addr(uint8_t *addr, int len )
{
	uint8_t mac[BT_MAC_LEN] = "\0";
	
	if (!addr || (len < BT_MAC_LEN)){
		BT_LOG_WRN(" invalid\n");
		return -1;
	}
	
	if (bt_property_get(CFG_TWS_PEER_BLE_ADDR, mac, BT_MAC_LEN) == BT_MAC_LEN ) {
		bt_mem_cpy(addr, mac, BT_MAC_LEN);
		return 0;
	} 
	return -1;
}

int btsrv_rdm_init(void)
{
	p_rdm = &btsrv_rdm;

	bt_mem_set(p_rdm, 0, sizeof(struct btsrv_rdm_priv));
	bt_list_init(&p_rdm->dev_list);
	return 0;
}

void btsrv_rdm_deinit(void)
{
	struct rdm_device *dev;
	bt_node_t *node;

	if (p_rdm == NULL)
		return;

	for (node = p_rdm->dev_list.head; node; node = node->next) {
		dev = __RMT_DEV(node);

		if (dev->connected == 1) {
			bt_mem_free(dev);
			break;
		}
	}

	p_rdm = NULL;
}

static char *tws_role_info(uint8_t role_type)
{
	switch(role_type)
	{
	case BTSRV_TWS_MASTER:
		return "master";
	case BTSRV_TWS_SLAVE:
		return "slave";
	case BTSRV_TWS_PENDING:
		return "pending";
	}
	return "none";
}

void btsrv_rdm_dump_info(void)
{
	char addr_str[BT_ADDR_STR_LEN];
	struct rdm_device *dev;
	bt_node_t *node;

	if (p_rdm == NULL) {
		BT_LOG_INF("rdm not init\n");
		return;
	}

	BT_LOG_INF("rdm info\n");
	BT_LOG_INF("p_rdm->role_type: %d(%s)\n", p_rdm->role_type, tws_role_info(p_rdm->role_type));

	for (node = p_rdm->dev_list.head; node; node = node->next) {
		dev = __RMT_DEV(node);
		hostif_bt_addr_to_str((const bt_addr_t *)&dev->bt_addr, addr_str, BT_ADDR_STR_LEN);
		BT_LOG_INF("MAC %s hdl 0x%x\n", addr_str, dev->acl_hdl);
		BT_LOG_INF("Acl %d tws %d snoop %d(%d) \n", dev->connected, dev->tws, dev->snoop_role, dev->snoop_mode);
		BT_LOG_INF("spp %d pbap %d hid %d map %d\n", dev->spp_connected, dev->pbap_connected, dev->hid_connected,dev->map_connected);

		BT_LOG_INF("Hid plug %d\n", dev->hid_plug);
	}
	BT_LOG_INF("\n");
}
