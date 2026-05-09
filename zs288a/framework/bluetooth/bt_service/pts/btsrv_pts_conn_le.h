#ifndef __BTSRV_PTS_CONN_LE_H__
#define __BTSRV_PTS_CONN_LE_H__

#include "btsrv_pts_common.h"
#define PTS_MAC_ADDR_SIZE           (6)
#define PTS_LOCAL_NAME              "PTS-"
#define PTS_LOCAL_NAME_LEN          (sizeof(PTS_LOCAL_NAME) - 1)

struct btsrv_pts_conn_cb {
	void (*connected)(void *conn, uint8_t err);
	void (*disconnected)(void *conn, uint8_t reason);
};

int btsrv_pts_conn_le_stop_adv(void);
void * btsrv_pts_conn_le_get_conn(void);
int btsrv_pts_conn_le_register_report(struct btsrv_pts_conn_cb *cb);
int btsrv_pts_conn_le_unregister_report(struct btsrv_pts_conn_cb *cb);

int btsrv_pts_conn_le_service_callback(btsrv_base_event_t event, void *param);
int btsrv_pts_conn_le_stack_config(btsrv_base_init_param_t *param);

int btsrv_pts_conn_le_command_handler(const struct shell *shell, size_t argc, char *argv[]);

#endif /*__BTSRV_PTS_CONN_LE_H__*/

