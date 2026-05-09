#ifndef __BTSRV_AVRCP_H__
#define __BTSRV_AVRCP_H__

struct btsrv_sync_avrcp_info {
	bt_addr_t addr;
	uint8_t callback_ev;		/* Event callback to bt manager */
	uint8_t avrcp_connected:1;
} __packed;

int btsrv_avrcp_connect(struct bt_conn *conn);
int btsrv_avrcp_disconnect(struct bt_conn *conn);

bool btsrv_avrcp_is_playing(struct bt_conn *conn);

bool btsrv_avrcp_is_connected(struct bt_conn *conn);
#endif
