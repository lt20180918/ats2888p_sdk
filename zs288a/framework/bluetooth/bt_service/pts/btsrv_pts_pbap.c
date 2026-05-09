#include "btsrv_pts_pbap.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_pbapc.h"
#include <acts_bluetooth/parse_vcard.h>

#define BTSRV_PTS_PBAP_APP_ID      5
#define BTSRV_PTS_PBAP_PATH "telecom/pb.vcf"


static int btsrv_pts_pbap_start(size_t argc, char *argv[]);
static int btsrv_pts_pbap_stop(size_t argc, char *argv[]);
static int btsrv_pts_pbap_conn(size_t argc, char *argv[]);
static int btsrv_pts_pbap_get_pb(size_t argc, char *argv[]);
static int btsrv_pts_pbap_get_pb_size(size_t argc, char *argv[]);
static int btsrv_pts_pbap_disc(size_t argc, char *argv[]);
static int btsrv_pts_pbap_get_pba(size_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_pbap_cmds[] = {
	{"start",    btsrv_pts_pbap_start},
	{"stop",     btsrv_pts_pbap_stop},
	{"conn",     btsrv_pts_pbap_conn},
	{"getpb",    btsrv_pts_pbap_get_pb},
	{"getsize",  btsrv_pts_pbap_get_pb_size},
	{"disc",     btsrv_pts_pbap_disc},
	{"getpba",    btsrv_pts_pbap_get_pba},
};

typedef struct {
	uint8_t auto_conn:1;
	uint8_t auto_getpb:1;
	uint8_t conncted:1;
	uint16_t handle;
} btsrv_pts_pbap_ctx_t;

static btsrv_pts_pbap_ctx_t s_btsrv_pts_pbap_ctx;

extern void btsrv_pbap_get_phonebook_size(uint8_t app_id);
extern void btsrv_pbap_connect(struct bt_get_pb_param* param);
extern void btsrv_pbap_disconnect(uint8_t app_id);
extern void btsrv_pbap_get_phonebook(uint8_t app_id, uint16_t max_size);

static void btsrv_pts_pbap_callback(btsrv_pbap_event_e event, uint8_t app_id, void *data, uint8_t size)
{
	BT_LOG_INF("evt: %d, app_id: %d\n", event, app_id);
	switch (event) {
		case BTSRV_PBAP_CONNECTED:
			s_btsrv_pts_pbap_ctx.conncted = 1;
			break;
		case BTSRV_PBAP_DISCONNECTED:
			s_btsrv_pts_pbap_ctx.conncted = 0;
			break;
		case BTSRV_PBAP_VCARD_RESULT:
			BT_LOG_INF("Phonebook Result: %d\n", size);
			pbap_vcard_result_t* result = (pbap_vcard_result_t*)data;
			BT_LOG_INF("Name: %-30s, Tel: %s\n", result[0].data, result[1].data);
			break;
		default:
			break;
	}
}

static void btsrv_pts_pbap_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("hdl: %d, evt: %d\n",handle, evt);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
		{
			struct bt_get_pb_param param;
			param.app_id = BTSRV_PTS_PBAP_APP_ID;
			param.pb_path = BTSRV_PTS_PBAP_PATH;
			param.cb = btsrv_pts_pbap_callback;
			bt_mem_cpy(&param.bd, addr, sizeof(bt_addr_t));
			if (s_btsrv_pts_pbap_ctx.auto_conn) {
				BT_LOG_INF("connect pbap session...\n");
				btsrv_pbap_connect(&param);
			} else if (s_btsrv_pts_pbap_ctx.auto_getpb) {
				BT_LOG_INF("connect pbap session and get phonebook..\n");
				btif_pbap_get_phonebook(&param);
			}
		}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_pbap_ctx.auto_conn = 0;
			s_btsrv_pts_pbap_ctx.handle = 0;
			s_btsrv_pts_pbap_ctx.conncted = 0;
			break;
		default:
			break;
	}
}

static int btsrv_pts_pbap_conn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_pbap_ctx.conncted) {
		BT_LOG_ERR("pbap connected");
		return -1;
	}
	struct bt_get_pb_param  param;
	uint8_t tmp[6] = {0};

	if (argc >= 2) {
		BT_LOG_INF("addr: %s\n", argv[1]);
		btsrv_pts_utils_str2hex(tmp, argv[1], 6);
		btsrv_pts_utils_bytes_reverse(param.bd.val, tmp, 6);
		btsrv_pts_utils_print_addr(param.bd.val, true);
	}

	bt_addr_t* addr = btsrv_pts_conn_br_get_connected_device();
	if (!addr) {
		if (argc >= 2) {
			s_btsrv_pts_pbap_ctx.auto_conn = 1;
			return btsrv_pts_conn_br_connect(&param.bd, btsrv_pts_pbap_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}

	param.app_id = BTSRV_PTS_PBAP_APP_ID;
	param.pb_path = BTSRV_PTS_PBAP_PATH;
	param.cb = btsrv_pts_pbap_callback;
	bt_mem_cpy(&param.bd, addr, sizeof(bt_addr_t));
	btsrv_pbap_connect(&param);
	return 0;
}

static int btsrv_pts_pbap_get_pb(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_pbap_ctx.conncted) {
		BT_LOG_ERR("pbap don't connected");
		return -1;
	}

	btsrv_pbap_get_phonebook(BTSRV_PTS_PBAP_APP_ID, atoi(argv[1]));
	return 0;
}

static int btsrv_pts_pbap_get_pb_size(size_t argc, char *argv[])
{
	btsrv_pbap_get_phonebook_size(BTSRV_PTS_PBAP_APP_ID);
	return 0;
}

static int btsrv_pts_pbap_disc(size_t argc, char *argv[])
{
	btsrv_pbap_disconnect(BTSRV_PTS_PBAP_APP_ID);
	return 0;
}

static int btsrv_pts_pbap_get_pba(size_t argc, char *argv[])
{
	if (s_btsrv_pts_pbap_ctx.conncted) {
		BT_LOG_ERR("pbap connected");
		return -1;
	}
	struct bt_get_pb_param  param;
	uint8_t tmp[6] = {0};

	if (argc >= 2) {
		BT_LOG_INF("addr: %s\n", argv[1]);
		btsrv_pts_utils_str2hex(tmp, argv[1], 6);
		btsrv_pts_utils_bytes_reverse(param.bd.val, tmp, 6);
		btsrv_pts_utils_print_addr(param.bd.val, true);
	}

	bt_addr_t* addr = btsrv_pts_conn_br_get_connected_device();
	if (!addr) {
		if (argc >= 2) {
			s_btsrv_pts_pbap_ctx.auto_getpb = 1;
			return btsrv_pts_conn_br_connect(&param.bd, btsrv_pts_pbap_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}

	param.app_id = BTSRV_PTS_PBAP_APP_ID;
	param.pb_path = BTSRV_PTS_PBAP_PATH;
	param.cb = btsrv_pts_pbap_callback;
	bt_mem_cpy(&param.bd, addr, sizeof(bt_addr_t));
	btif_pbap_get_phonebook(&param);
	return 0;
}

static int btsrv_pts_pbap_start(size_t argc, char *argv[])
{
	btif_pbap_start();
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}

static int btsrv_pts_pbap_stop(size_t argc, char *argv[])
{
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
}

int btsrv_pts_pbap_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_pbap_cmds)/sizeof(s_btsrv_pts_pbap_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_pbap_cmds[i].name)) {
			if (s_btsrv_pts_pbap_cmds[i].handler) {
				return s_btsrv_pts_pbap_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

