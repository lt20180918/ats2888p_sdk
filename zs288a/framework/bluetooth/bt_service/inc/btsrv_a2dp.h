#ifndef __BTSRV_A2DP_H__
#define __BTSRV_A2DP_H__

bool btsrv_a2dp_is_stream_start_by_conn(struct bt_conn *conn);
int btsrv_a2dp_disconnect(uint16_t handle);

bool btsrv_a2dp_is_connected(struct bt_conn* conn);

#endif
