/** @file
 *  @brief Bluetooth SPP handling
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __BT_SPP_INTERNAL_H
#define __BT_SPP_INTERNAL_H

/**
 * @brief SPP
 * @defgroup SPP
 * @ingroup bluetooth
 * @{
 */

#ifdef __cplusplus
extern "C" {
#endif
#include "rfcomm.h"

#define SPP_UUID128_LEN		16

struct bt_spp_server {
	uint8_t spp_id;
	uint8_t state:4;
	uint8_t active_connect:1;
	uint8_t spp_uuid[SPP_UUID128_LEN];
	struct bt_conn *conn;
	struct bt_rfcomm_server rfcomm_server;		/* If need can separate bt_rfcomm_server,bt_rfcomm_dlc in diff struct  */
	struct bt_rfcomm_dlc rfcomm_dlc;
};

void bt_spp_conn_disconnect_notify(struct bt_conn *conn);

/* For snoop tws add start */
bool bt_spp_ready_sync_info(struct bt_conn *conn);
int bt_spp_get_sync_info(struct bt_conn *conn, void *info);
int bt_spp_set_sync_info(struct bt_conn *conn, void *info);
void bt_spp_dump_info(void);
/* For snoop tws add end */

#ifdef __cplusplus
}
#endif

/**
 * @}
 */
#endif /* __BT_SPP_INTERNAL_H */
