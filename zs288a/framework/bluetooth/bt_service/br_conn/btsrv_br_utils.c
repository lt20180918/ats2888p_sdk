/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service core interface
 */
#include "bt_property.h"
#include "btsrv_inner.h"

bt_addr_t *GET_CONN_BT_ADDR(struct bt_conn *conn)
{
	struct bt_conn_info info;

	if (conn != NULL) {
		if (hostif_bt_conn_get_info(conn, &info) >= 0) {
			return (bt_addr_t *)info.br.dst;
		}
	}

	return NULL;
}


bool btsrv_is_snoop_conn(struct bt_conn *conn)
{
	uint8_t type;

	if (conn == NULL) {
		return false;
	}

	type = hostif_bt_conn_get_type(conn);
	if (type == BT_CONN_TYPE_BR_SNOOP || type == BT_CONN_TYPE_SCO_SNOOP) {
		return true;
	} else {
		return false;
	}
}
