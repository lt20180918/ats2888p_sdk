/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt ble manager.
 */
#define SYS_LOG_DOMAIN "btmgr_gatt_over_br"

#include "bt_manager_internal.h"

struct br_mgr_info {
	uint8_t device_mac[6];
	struct bt_conn *conn;
};

extern void stream_ble_connect_cb(uint8_t *mac, uint8_t connected);

static struct br_mgr_info br_info = {0};

OS_SEM_DEFINE(ind_sem, 1, 1);
static struct bt_gatt_indicate_params ind_params __IN_BT_SECTION;

static int notify_data(struct bt_conn *conn, struct bt_gatt_attr *attr, uint8_t *data, uint16_t len)
{
	int ret;

	ret = hostif_bt_gatt_notify(conn, attr, data, len);
	if (ret < 0) {
		return ret;
	} else {
		return (int)len;
	}
}

static void indicate_cb(struct bt_conn *conn, struct bt_gatt_indicate_params *attr, uint8_t err)
{
	os_sem_give(&ind_sem);
}

static int indicate_data(struct bt_conn *conn, struct bt_gatt_attr *attr, uint8_t *data, uint16_t len)
{
	int ret;

	if (os_sem_take(&ind_sem, OS_NO_WAIT) < 0) {
		return -EBUSY;
	}

	ind_params.attr = attr;
	ind_params.func = indicate_cb;
	ind_params.len = len;
	ind_params.data = data;

	ret = hostif_bt_gatt_indicate(conn, &ind_params);
	if (ret < 0) {
		return ret;
	} else {
		return (int)len;
	}
}

uint16_t bt_manager_get_gatt_over_br_mtu_ext(struct bt_conn *conn)
{
	return (conn) ? hostif_bt_gatt_over_br_get_mtu(conn) : 0;
}

uint16_t bt_manager_get_gatt_over_br_mtu(bt_addr_t* addr)
{
	if (addr && !memcmp(br_info.device_mac, addr, 6)){
		return (br_info.conn) ? hostif_bt_gatt_over_br_get_mtu(br_info.conn) : 0;

	}
	return 0;
}


int bt_manager_gatt_over_br_send_data_ext(struct bt_conn *conn, struct bt_gatt_attr *chrc_attr,
							struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len)
{
	struct bt_gatt_chrc *chrc = (struct bt_gatt_chrc *)(chrc_attr->user_data);

	if (!conn) {
		return -EIO;
	}

	if (len > (bt_manager_get_gatt_over_br_mtu_ext(conn) - 3)) {
		return -EFBIG;
	}

	if (chrc->properties & BT_GATT_CHRC_NOTIFY) {
		return notify_data(conn, des_attr, data, len);
	} else if (chrc->properties & BT_GATT_CHRC_INDICATE) {
		return indicate_data(conn, des_attr, data, len);
	}
	return -EIO;
}


int bt_manager_gatt_over_br_send_data(bt_addr_t* addr, struct bt_gatt_attr *chrc_attr,
							struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len)
{
	if (addr && !memcmp(br_info.device_mac, addr, 6)){
		return (br_info.conn) ? bt_manager_gatt_over_br_send_data_ext(br_info.conn,chrc_attr,des_attr,data,len) : 0;
	
	}
	return -EIO;
}


static int bt_manager_gatt_over_br_user_cb(struct bt_conn *conn, uint8_t connected)
{
	char addr[13];
	struct bt_conn_info info;

	if ((hostif_bt_conn_get_info(conn, &info) < 0) ||
	    (info.type != BT_CONN_TYPE_BR)) {
		return -1;
	}

	if(connected) {
		memcpy(br_info.device_mac, info.br.dst->val, 6);
		memset(addr, 0, 13);
		bin2hex(br_info.device_mac, 6, addr, 13);
		br_info.conn = conn;
		SYS_LOG_INF("connected MAC: %s", addr);
		stream_ble_connect_cb(br_info.device_mac, true);
	}else {
		memset(br_info.device_mac, 0, 6);
		br_info.conn = NULL;
		SYS_LOG_INF("disconnected");
		stream_ble_connect_cb(br_info.device_mac, false);
		os_sem_give(&ind_sem);
	}
	return 0;
}

static struct bt_gatt_over_br_user_info callback = {
	.user_cb = bt_manager_gatt_over_br_user_cb,
	};

int bt_manager_gatt_over_br_init(void)
{
	hostif_bt_gatt_over_br_cb_register(&callback);
	return 0;
}
