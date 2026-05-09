#include "btsrv_pts_spp.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_spp.h"


#define BTSRV_PTS_SPP_APP_ID      5

static int btsrv_pts_spp_start(size_t argc, char *argv[]);
static int btsrv_pts_spp_stop(size_t argc, char *argv[]);
static int btsrv_pts_spp_conn(size_t argc, char *argv[]);
static int btsrv_pts_spp_disconn(size_t argc, char *argv[]);
static int btsrv_pts_spp_send_data(size_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_spp_cmds[] = {
	{"start",    btsrv_pts_spp_start},
	{"stop",     btsrv_pts_spp_stop},
	{"conn",     btsrv_pts_spp_conn},
	{"disc",     btsrv_pts_spp_disconn},
	{"sddata",   btsrv_pts_spp_send_data}
};

typedef struct {
	uint8_t auto_conn:1;
	uint8_t conncted:1;
	uint16_t handle;
	uint8_t app_id;
} btsrv_pts_spp_ctx_t;

static btsrv_pts_spp_ctx_t s_btsrv_pts_spp_ctx;

static uint8_t btsrv_pts_spp_uuid[16] = {0xfb, 0x34, 0x9b, 0x5f, 0x80, 0x00, 0x00, 0x80,
    0x00, 0x10, 0x00, 0x00, 0x01, 0x11, 0x00, 0x00};


static void btsrv_pts_spp_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("[BTSRV][PTS][SPP] acl cb, hdl: 0X%X, evt: %d",handle, evt);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
			if (s_btsrv_pts_spp_ctx.auto_conn) {
				struct btsrv_spp_connect_param param;
				param.app_id = BTSRV_PTS_SPP_APP_ID;
				bt_mem_cpy(&param.addr, addr, sizeof(bt_addr_t));
				bt_mem_cpy(param.uuid, btsrv_pts_spp_uuid, BTSRV_SPP_UUID_LEN);
				btif_spp_connect(&param);
			}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_spp_ctx.auto_conn = 0;
			s_btsrv_pts_spp_ctx.handle = 0;
			break;
		default:
			break;
	}
}

static int btsrv_pts_spp_send_data(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_spp_ctx.conncted) {
		BT_LOG_ERR("No Device Connected\n");
		return -1;
	}
	if (argc < 2) {
		BT_LOG_ERR("No Command Input\n");
		return -1;
	}
	uint8_t data[64];
	return (int)btif_spp_send_data(BTSRV_PTS_SPP_APP_ID, data, sizeof(data));
}

static int btsrv_pts_spp_conn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_spp_ctx.conncted) {
		BT_LOG_ERR("[BTSRV][PTS][SPP]SPP connected");
		return -1;
	}
	struct btsrv_spp_connect_param param;
	uint8_t tmp[6] = {0};

	if (argc >= 2) {
		BT_LOG_INF("[BTSRV][PTS][SPP]addr: %s\n", argv[1]);
		btsrv_pts_utils_str2hex(tmp, argv[1], 6);
		btsrv_pts_utils_bytes_reverse(param.addr.val, tmp, 6);
		btsrv_pts_utils_print_addr(param.addr.val, true);
	}

	bt_addr_t* addr = btsrv_pts_conn_br_get_connected_device();
	if (!addr) {
		if (argc >= 2) {
			s_btsrv_pts_spp_ctx.auto_conn = 1;
			return btsrv_pts_conn_br_connect(&param.addr, btsrv_pts_spp_conn_cb);
		}
		BT_LOG_ERR("[BTSRV][PTS][SPP] No Dev connected");
		return -1;
	}
	
	param.app_id = BTSRV_PTS_SPP_APP_ID;
	bt_mem_cpy(&(param.addr), addr, sizeof(bt_addr_t));
	bt_mem_cpy(param.uuid, btsrv_pts_spp_uuid, BTSRV_SPP_UUID_LEN);
	return btif_spp_connect(&param);
}

static int btsrv_pts_spp_disconn(size_t argc, char *argv[])
{
	BT_LOG_INF("[BTSRV][PTS][SPP] disc req, %d, %d", s_btsrv_pts_spp_ctx.conncted, s_btsrv_pts_spp_ctx.app_id);

	if (!s_btsrv_pts_spp_ctx.conncted || !s_btsrv_pts_spp_ctx.app_id) {
		return -1;
	}
	return (int)btif_spp_disconnect(s_btsrv_pts_spp_ctx.app_id);
}

static bt_status_t btsrv_pts_spp_callback(btsrv_spp_event_t event_id, void* params)
{
	BT_LOG_INF("[BTSRV][PTS][SPP]evt:0x%x, params: 0x%x", event_id, params);
	switch (event_id) {
		case BTSRV_SPP_EVENT_CONNECT_CFM:
		{
			btsrv_spp_evt_connect_cnf_t *event = (btsrv_spp_evt_connect_cnf_t *)params;
			BT_LOG_INF("[BTSRV][PTS][SPP] conn cfm, app id:0x%x, status: 0x%x", event->app_id, event->result);
			if (event->result == BT_STATUS_SUCCESS) {
				s_btsrv_pts_spp_ctx.conncted = 1;
				s_btsrv_pts_spp_ctx.app_id = event->app_id;
			} else {
				BT_LOG_WRN("SPP Connecte fail, ret:0x%x", event->result);
			}
		}
		break;

		case BTSRV_SPP_EVENT_DISCONNECT_IND:
		{
			btsrv_spp_evt_disconnect_ind_t *event = (btsrv_spp_evt_disconnect_ind_t *)params;
			BT_LOG_INF("[BTSRV][PTS][SPP] disc ind, app id:0x%x, status: 0x%x", event->app_id, event->result);
			s_btsrv_pts_spp_ctx.conncted = 0;
			s_btsrv_pts_spp_ctx.app_id = 0;
		}
		break;

		default:
		{

		}
		break;
	}

	return BT_STATUS_SUCCESS;
}

static int btsrv_pts_spp_start(size_t argc, char *argv[])
{
	struct btsrv_spp_reg_param param;
	param.app_id = BTSRV_PTS_SPP_APP_ID + 1;
	bt_mem_cpy(param.uuid, btsrv_pts_spp_uuid, BTSRV_SPP_UUID_LEN);
	btif_spp_start(btsrv_pts_spp_callback);
	btif_spp_register_service(&param);
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}

static int btsrv_pts_spp_stop(size_t argc, char *argv[])
{
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	return btif_spp_stop();
}

int btsrv_pts_spp_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("[BTSRV][PTS][SPP]Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_spp_cmds)/sizeof(s_btsrv_pts_spp_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_spp_cmds[i].name)) {
			if (s_btsrv_pts_spp_cmds[i].handler) {
				return s_btsrv_pts_spp_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

