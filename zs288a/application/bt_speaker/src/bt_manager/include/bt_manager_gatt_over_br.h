/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief
*/

#ifndef __BT_MANAGER_GATT_OVER_BR_H__
#define __BT_MANAGER_GATT_OVER_BR_H__
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/gatt.h>

/**
 * @brief get mtu
 *
 * This routine provides to get mtu
 *
 * @return mtu
 */
uint16_t bt_manager_get_gatt_over_br_mtu_ext(struct bt_conn *conn);
uint16_t bt_manager_get_gatt_over_br_mtu(bt_addr_t* addr);

int bt_manager_gatt_over_br_send_data_ext(struct bt_conn *conn, struct bt_gatt_attr *chrc_attr,
							struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len);
int bt_manager_gatt_over_br_send_data(bt_addr_t* addr, struct bt_gatt_attr *chrc_attr,
							struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len);


#endif  // __BT_MANAGER_GATT_OVER_BR_H__
