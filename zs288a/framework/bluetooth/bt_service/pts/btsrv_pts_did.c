#include "btsrv_pts_did.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_did.h"

static int btsrv_pts_did_start(uint32_t argc, char *argv[]);
static int btsrv_pts_did_stop(uint32_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_did_cmds[] = {
	{"start",    btsrv_pts_did_start},
	{"stop",     btsrv_pts_did_stop},
};

typedef struct {
	uint16_t vendor_id;
	uint16_t product_id;
	uint16_t id_source;
}btsrv_pts_did_t;

static btsrv_pts_did_t s_btsrv_pts_did = {
	.vendor_id = 0x03E0,
	.product_id = 0x3560,
	.id_source = 0x01};

static void btsrv_pts_did_evt_callback(uint16_t acl_handle, btsrv_did_evt_t evt, void* data)
{
	BT_LOG_INF("Evt: %d, Handle: %x", evt, acl_handle);
}

static int btsrv_pts_did_start(uint32_t argc, char *argv[])
{
	btif_did_start(btsrv_pts_did_evt_callback);
	btif_did_register_sdp((uint8_t*)&s_btsrv_pts_did, sizeof(s_btsrv_pts_did));
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}

static int btsrv_pts_did_stop(uint32_t argc, char *argv[])
{
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
}

int btsrv_pts_did_command_handler(const struct shell *shell, uint32_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_did_cmds)/sizeof(s_btsrv_pts_did_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_did_cmds[i].name)) {
			if (s_btsrv_pts_did_cmds[i].handler) {
				return s_btsrv_pts_did_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

