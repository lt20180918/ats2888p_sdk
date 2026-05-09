#include "btsrv_pts_common.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btsrv_pts_conn_le.h"
#include "btif_br_conn.h"
#include "btif_tws.h"
static uint8_t pts_btsrv_enabled = 0;


bt_status_t btsrv_pts_service_callback(btsrv_base_event_t event, void *param)
{
	int ret = 0;
	BT_LOG_INF("[BTSRV][PTS][COM]evt: 0x%x, 0x%x",event, param);
	ret |= btsrv_pts_conn_br_service_callback(event, param);
	ret |= btsrv_pts_conn_le_service_callback(event, param);

	return ret;
}

int btsrv_pts_get_stack_config_cb(btsrv_base_callback*cb, btsrv_base_init_param_t *param)
{
	int ret = 0;
	if (pts_btsrv_enabled) {
		BT_LOG_ERR("[BTSRV][PTS][COM] BT Srv enabled");
		return -EBADF;
	}
	pts_btsrv_enabled = 1;

	ret = btsrv_pts_conn_br_stack_config(param);
	if (ret) {
		BT_LOG_ERR("br config err\n");
		return ret;
	}

	ret = btsrv_pts_conn_le_stack_config(param);
	if (ret) {
		BT_LOG_ERR("le config err\n");
		return ret;
	}

	*cb = btsrv_pts_service_callback;
	return 0;
}

