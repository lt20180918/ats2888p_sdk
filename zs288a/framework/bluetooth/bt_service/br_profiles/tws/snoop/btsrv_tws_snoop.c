/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service tws snoop
 */
#include "btsrv_inner.h"

void btsrv_tws_sync_info_type(struct bt_conn *conn, uint8_t type, uint8_t cb_ev)
{
	if (btsrv_rdm_get_snoop_role(conn) != BTSRV_SNOOP_MASTER) {
		return;
	}

	switch (type) {
	case BTSRV_SYNC_TYPE_A2DP:
		btsrv_tws_sync_a2dp_info_to_remote(conn, cb_ev);
		break;
	case BTSRV_SYNC_TYPE_AVRCP:
		btsrv_tws_sync_avrcp_info_to_remote(conn, cb_ev);
		break;
	case BTSRV_SYNC_TYPE_HFP:
		btsrv_tws_sync_hfp_info_to_remote(conn, cb_ev);
		break;
	case BTSRV_SYNC_TYPE_SPP:
		btsrv_tws_sync_spp_info_to_remote(conn, cb_ev);
		break;
	default:
		break;
	}
}

void btsrv_tws_sync_hfp_cbev_data(struct bt_conn *conn, uint8_t cb_ev, uint8_t *data, uint8_t len)
{
	if (btsrv_rdm_get_snoop_role(conn) != BTSRV_SNOOP_MASTER) {
		return;
	}

	btsrv_tws_sync_hfp_cbev_data_to_remote(conn, cb_ev, data, len);
}
