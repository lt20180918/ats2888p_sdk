#ifndef __BTSRV_BR_CONN_H__
#define __BTSRV_BR_CONN_H__

//#include "bt_addr.h"
#include "bt_status.h"
#include "btif_br_conn.h"
#include "bt_gap.h"

struct btsrv_mode_change_param {
	struct bt_conn *conn;
	uint8_t mode;
	uint16_t interval;
};


/* Bt device rdm state  */
struct bt_dev_rdm_state {
	bt_addr_t addr;
	uint8_t acl_connected:1;
	uint8_t hfp_connected:1;
	uint8_t a2dp_connected:1;
	uint8_t avrcp_connected:1;
	uint8_t hid_connected:1;
	uint8_t sco_connected:1;
	uint8_t a2dp_stream_started:1;
};

typedef enum {
	BTSRV_BR_CONN_PROFILE_ID_HFP  = 0,
	BTSRV_BR_CONN_PROFILE_ID_A2DP,
	BTSRV_BR_CONN_PROFILE_ID_AVRCP,
	BTSRV_BR_CONN_PROFILE_ID_SPP,
	BTSRV_BR_CONN_PROFILE_ID_PBAPC,
	BTSRV_BR_CONN_PROFILE_ID_MAPC,
	BTSRV_BR_CONN_PROFILE_ID_HID,
	BTSRV_BR_CONN_PROFILE_ID_TWS,

	BTSRV_BR_CONN_PROFILE_ID_MAX,
} btsrv_br_conn_profile_id_t;

typedef enum {
	BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED,
	BTSRV_BR_CONN_PROFILE_STATE_CONNECTED,
} btsrv_br_conn_profile_state_t;


int btsrv_rdm_get_dev_state(struct bt_dev_rdm_state *state);

void btsrv_br_conn_dump_info(void);

uint8_t btsrv_br_conn_get_connected_device_num(btsrv_br_conn_type_t type);

void btsrv_br_conn_set_profile_state(struct bt_conn* conn, btsrv_br_conn_profile_id_t id, btsrv_br_conn_profile_state_t state);

bool btsrv_br_conn_is_encrypted(struct bt_conn* conn);

bt_gap_role_t btsrv_br_conn_get_role_by_conn(struct bt_conn* conn);

#endif
