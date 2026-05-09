#include "btsrv_pts_hid.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_hid.h"

#define BTSRV_PTS_HID_STATE_DISCONNECTED 0
#define BTSRV_PTS_HID_STATE_CONNECTED  1


static int btsrv_pts_hid_start(size_t argc, char *argv[]);
static int btsrv_pts_hid_stop(size_t argc, char *argv[]);
static int btsrv_pts_hid_conn(size_t argc, char *argv[]);
static int btsrv_pts_hid_disconn(size_t argc, char *argv[]);
static int btsrv_pts_hid_send_ctrl(size_t argc, char *argv[]);
static int btsrv_pts_hid_send_data(size_t argc, char *argv[]);
static int btsrv_pts_hid_limit_disc(size_t argc, char *argv[]);


static btsrv_pts_subcmd_t s_btsrv_pts_hid_cmds[] = {
	{"start",    btsrv_pts_hid_start},
	{"stop",     btsrv_pts_hid_stop},
	{"conn",     btsrv_pts_hid_conn},
	{"disc",     btsrv_pts_hid_disconn},
	{"sctrl",    btsrv_pts_hid_send_ctrl},
	{"sdata",    btsrv_pts_hid_send_data},
	{"ldisc",    btsrv_pts_hid_limit_disc},
};

typedef struct {
	uint8_t state;
	uint8_t subcls;
	uint8_t auto_conn;
	uint16_t handle;
} btsrv_pts_hid_ctx_t;

static btsrv_pts_hid_ctx_t s_btsrv_pts_hid_ctx = {
	.subcls = 0xc0,
};

static void btsrv_pts_hid_event_cb(uint16_t hdl, btsrv_hid_event_e event, void *packet, int size)
{
	BT_LOG_INF("hdl: %x, evt: %d \n", hdl, event);
	struct bt_hid_report* hid_report = (struct bt_hid_report*)packet;
	switch (event) {
		case BTSRV_HID_CONNECTED:
			s_btsrv_pts_hid_ctx.state = BTSRV_PTS_HID_STATE_CONNECTED;
			s_btsrv_pts_hid_ctx.handle = hdl;
			break;
		case BTSRV_HID_DISCONNECTED:
			s_btsrv_pts_hid_ctx.state = BTSRV_PTS_HID_STATE_DISCONNECTED;
			s_btsrv_pts_hid_ctx.handle = 0;
		case BTSRV_HID_SET_PROTOCOL:
			if (hid_report->data[0] == 0) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_UNSUPPORTED_REQ);
			}
			break;
		case BTSRV_HID_GET_PROTOCOL:
			if (!hid_report->has_size) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_UNSUPPORTED_REQ);
			}
			break;
		case BTSRV_HID_GET_REPORT:
			if (hid_report->report_type == 3) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_INVALID_PARAM);
				break;
			}
			if (hid_report->data[0] >  2) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_INVALID_REP_ID);
				break;
			}
			break;
		case BTSRV_HID_SET_REPORT:
			if (hid_report->report_type == 3) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_INVALID_PARAM);
				break;
			}
			if (hid_report->data[0] >  2) {
				btif_hid_send_rsp(hdl, BTSRV_HID_HANDSHAKE_RSP_ERR_INVALID_REP_ID);
				break;
			}
			break;
		default:
			break;
	}
}

static void btsrv_pts_hid_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("hdl: %d, evt: %d\n",handle, evt);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
			s_btsrv_pts_hid_ctx.handle = handle;
			if (s_btsrv_pts_hid_ctx.auto_conn) {
				btif_hid_connect(handle);
			}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_hid_ctx.handle = 0;
			s_btsrv_pts_hid_ctx.auto_conn = 0;
			break;
		default:
			break;
	}
}

static int btsrv_pts_hid_conn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_hid_ctx.state > BTSRV_PTS_HID_STATE_DISCONNECTED) {
		BT_LOG_ERR("HID connected");
		return -1;
	}

	uint16_t handle = btsrv_pts_conn_br_get_connection_handle();
	if (!handle) {
		if (argc == 2) {
			uint8_t tmp[6] = {0};
			bt_addr_t addr;
			BT_LOG_INF("addr: %s\n", argv[1]);
			btsrv_pts_utils_str2hex(tmp, argv[1], 6);
			btsrv_pts_utils_bytes_reverse(addr.val, tmp, 6);
			btsrv_pts_utils_print_addr(addr.val, true);
			s_btsrv_pts_hid_ctx.auto_conn = 1;
			return btsrv_pts_conn_br_connect(&addr, btsrv_pts_hid_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}
	return btif_hid_connect(handle);
}

static int btsrv_pts_hid_disconn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_hid_ctx.state == BTSRV_PTS_HID_STATE_DISCONNECTED) {
		BT_LOG_ERR("HID disconnected");
		return -1;
	}

	return btif_hid_disconnect(s_btsrv_pts_hid_ctx.handle);
}

static int btsrv_pts_hid_send_ctrl(size_t argc, char *argv[])
{
	int type = atoi(argv[1]);
	return btif_hid_send_ctrl_data(s_btsrv_pts_hid_ctx.handle, type, argv[2], strlen(argv[2]));
}
static int btsrv_pts_hid_send_data(size_t argc, char *argv[])
{
	int type = atoi(argv[1]);
	return btif_hid_send_intr_data(s_btsrv_pts_hid_ctx.handle, type, argv[2], strlen(argv[2]));
}
static const uint8_t hid_descriptor[] =
{
    0x05, 0x01, //USAGE_PAGE (Generic Desktop Controls)
    0x09, 0x06, //USAGE (Keyboard)
    0xa1, 0x01, //COLLECTION (Application (mouse, keyboard))
    0x85, 0x01, //REPORT_ID (1)
    0x75, 0x08, //report size()
    0x95, 0x01, //report count()
    0x91, 0x03, //Output
    0xc0,       //END_COLLECTION

    0x05, 0x0c, // USAGE_PAGE (Consumer)
    0x09, 0x01, //USAGE (Consumer control)
    0xa1, 0x01, //COLLECTION (Application (mouse, keyboard))
    0x85, 0x02, //REPORT_ID (2)
    0x15, 0x00, //Logical Minimum
    0x25, 0x01, //Logical Maximum
    0x75, 0x01, //Report size(1)
    0x95, 0x08, //Report Count(8)

    0x09, 0xea, //USAGE (volume down)
    0x09, 0xe9, //USAGE (volume up)
    0x09, 0xe2, //USAGE (mute)
    0x09, 0xcd, //USAGE (play/pause)
    0x09, 0xb6, //USAGE (scan previous track)
    0x09, 0xb5, //USAGE (scan next track)
    0x09, 0x83, //USAGE (fast forward)
    0x09, 0xb4, //USAGE (rewind)
    0x81, 0x02, //input(data, variable, absolute)
    0xc0,       //END_COLLECTION
};

static struct bt_sdp_attribute s_btsrv_pts_hid_dev_attrs[] = {
	BT_SDP_NEW_RECORD_HANDLE,
	BT_SDP_LIST(
		BT_SDP_ATTR_SVCLASS_ID_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 3),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
			BT_SDP_ARRAY_16_CONST(BT_SDP_HID_SVCLASS)
		},
		)
	),
	BT_SDP_LIST(
		BT_SDP_ATTR_PROTO_DESC_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 13),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 6),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
				BT_SDP_ARRAY_16_CONST(BT_SDP_PROTO_L2CAP)
			},
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
				BT_SDP_ARRAY_16_CONST(0x0011)			/* HID-CONTROL */
			},
			)
		},
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 3),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
				BT_SDP_ARRAY_16_CONST(0x0011)
			},
			)
		},
		)
	),
	BT_SDP_LIST(
		BT_SDP_ATTR_LANG_BASE_ATTR_ID_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 9),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
			BT_SDP_ARRAY_16_CONST(0x656e) //BT_SDP_ARRAY_8_CONST('n', 'e')
		},
		{
			BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
			BT_SDP_ARRAY_16_CONST(106)
		},
		{
			BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
			BT_SDP_ARRAY_16_CONST(BT_SDP_PRIMARY_LANG_BASE)
		},
		)
	),
	BT_SDP_LIST(
		BT_SDP_ATTR_PROFILE_DESC_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 8),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 6),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
				BT_SDP_ARRAY_16_CONST(BT_SDP_HID_SVCLASS)
			},
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
				BT_SDP_ARRAY_16_CONST(0x0101)		/* Version 1.1 */
			},
			)
		},
		)
	),
	BT_SDP_LIST(
		BT_SDP_ATTR_ADD_PROTO_DESC_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 15),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 13),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 6),
				BT_SDP_DATA_ELEM_LIST_CONST(
				{
					BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
					BT_SDP_ARRAY_16_CONST(BT_SDP_PROTO_L2CAP)
				},
				{
					BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
					BT_SDP_ARRAY_16_CONST(0x0013)  /* HID-INTERRUPT */
				},
				)
			},
			{
				BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 3),
				BT_SDP_DATA_ELEM_LIST_CONST(
				{
					BT_SDP_TYPE_SIZE(BT_SDP_UUID16),
					BT_SDP_ARRAY_16_CONST(0x0011)
				},
				)
			},
			)
		},
		)
	),
	BT_SDP_SERVICE_NAME("HID CONTROL"),
	{
		BT_SDP_ATTR_HID_PARSER_VERSION,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT16), BT_SDP_ARRAY_16_CONST(0x0111) }
	},
	{
		BT_SDP_ATTR_HID_DEVICE_SUBCLASS,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT8),  &s_btsrv_pts_hid_ctx.subcls}
	},
	{
		BT_SDP_ATTR_HID_COUNTRY_CODE,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT8), BT_SDP_ARRAY_16_CONST(0x21) }
	},
	{
		BT_SDP_ATTR_HID_VIRTUAL_CABLE,
		{ BT_SDP_TYPE_SIZE(BT_SDP_BOOL), BT_SDP_ARRAY_8_CONST(0x1) }
	},
	{
		BT_SDP_ATTR_HID_RECONNECT_INITIATE,
		{ BT_SDP_TYPE_SIZE(BT_SDP_BOOL), BT_SDP_ARRAY_8_CONST(0x1) }
	},
	BT_SDP_LIST(
		BT_SDP_ATTR_HID_DESCRIPTOR_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ16, sizeof(hid_descriptor) + 8),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ16, sizeof(hid_descriptor) + 5),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UINT8),
				BT_SDP_ARRAY_8_CONST(0x22),
			},
			{
				BT_SDP_TYPE_SIZE_VAR(BT_SDP_TEXT_STR16,sizeof(hid_descriptor)),
				hid_descriptor,
			},
			),
		},
		)
	),
	BT_SDP_LIST(
		BT_SDP_ATTR_HID_LANG_ID_BASE_LIST,
		BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 8),
		BT_SDP_DATA_ELEM_LIST_CONST(
		{
			BT_SDP_TYPE_SIZE_VAR(BT_SDP_SEQ8, 6),
			BT_SDP_DATA_ELEM_LIST_CONST(
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
				BT_SDP_ARRAY_16_CONST(0x409),
			},
			{
				BT_SDP_TYPE_SIZE(BT_SDP_UINT16),
				BT_SDP_ARRAY_16_CONST(0x100),
			},
			),
		},
		)
	),
	{
		BT_SDP_ATTR_HID_NORMALLY_CONNECTABLE,
		{ BT_SDP_TYPE_SIZE(BT_SDP_BOOL), BT_SDP_ARRAY_8_CONST(0x1) }
	},
	{
		BT_SDP_ATTR_HID_BOOT_DEVICE,
		{ BT_SDP_TYPE_SIZE(BT_SDP_BOOL), BT_SDP_ARRAY_8_CONST(0x0) }
	},
	{
		BT_SDP_ATTR_HID_SUPERVISION_TIMEOUT,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT16), BT_SDP_ARRAY_16_CONST(5000) }
	},
	{
		BT_SDP_ATTR_HID_MAX_LATENCY,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT16), BT_SDP_ARRAY_16_CONST(240) }
	},
	{
		BT_SDP_ATTR_HID_MIN_LATENCY,
		{ BT_SDP_TYPE_SIZE(BT_SDP_UINT16), BT_SDP_ARRAY_16_CONST(0x0) }
	},
};

static int btsrv_pts_hid_limit_disc(size_t argc, char *argv[])
{
	extern int hostif_bt_br_write_iac(bool limit_iac);
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	hostif_bt_br_write_iac(true);
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
	return 0;
}

extern int hostif_bt_init_class(uint32_t classOfDevice);

static int btsrv_pts_hid_start(size_t argc, char *argv[])
{
	btif_hid_start(&btsrv_pts_hid_event_cb);
	btif_hid_register_sdp(s_btsrv_pts_hid_dev_attrs, BT_ARRAY_SIZE(s_btsrv_pts_hid_dev_attrs));
	hostif_bt_init_class(0x242414);
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}
static int btsrv_pts_hid_stop(size_t argc, char *argv[])
{
	extern int hostif_bt_init_class(uint32_t classOfDevice);
	hostif_bt_init_class(0x240414);
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	return btif_hid_stop();
}

int btsrv_pts_hid_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_hid_cmds)/sizeof(s_btsrv_pts_hid_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_hid_cmds[i].name)) {
			if (s_btsrv_pts_hid_cmds[i].handler) {
				return s_btsrv_pts_hid_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

