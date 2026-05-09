#ifndef __BTSRV_PTS_CONN_BR_H__
#define __BTSRV_PTS_CONN_BR_H__

#include "btsrv_pts_common.h"
typedef enum {
	BTSRV_PTS_CONN_BR_EVT_CONNECTED,
	BTSRV_PTS_CONN_BR_EVT_DISCONNECTED,

	BTSRV_PTS_CONN_BR_EVT_INVALID = 0xFF,
}btsrv_pts_conn_evt_e;

typedef void (*btsrv_pts_conn_br_cb)(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr);

typedef enum {
	BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE = 0,
	BTSRC_PTS_CONN_BR_SCAN_MODE_DISCOVERABLE,
	BTSRC_PTS_CONN_BR_SCAN_MODE_CONNECTABLE,
	BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE,
} btsrv_pts_conn_br_scan_mode_e;

int btsrv_pts_conn_br_stack_config(btsrv_base_init_param_t *param);
int btsrv_pts_conn_br_service_callback(btsrv_base_event_t event, void *param);

bt_addr_t* btsrv_pts_conn_br_get_connected_device();

uint16_t btsrv_pts_conn_br_get_connection_handle();

int btsrv_pts_conn_br_set_scan_mode(btsrv_pts_conn_br_scan_mode_e mode);

int btsrv_pts_conn_br_connect(bt_addr_t* addr, btsrv_pts_conn_br_cb cb);
int btsrv_pts_conn_br_disconn(bt_addr_t* addr);

int btsrv_pts_conn_br_command_handler(const struct shell *shell, uint32_t argc, char *argv[]);

#endif

