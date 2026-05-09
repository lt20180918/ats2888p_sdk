#include "btsrv_pts_conn_br.h"
#include "btsrv_pts_utils.h"
#include "btif_br_conn.h"
#include "btif_hfp.h"
#include "bt_hci_err.h"

#define BT_CLASE_OF_DEVICE  	0x244414	/* Rendering,Audio, Audio/Video, Wearable Headset Device, Loudspeaker, LE Audio*/
#define BT_DID_ACTIONS_COMPANY_ID		0x03E0
#define BT_DID_DEFAULT_COMPANY_ID		0xFFFF
#define BT_DID_PRODUCT_ID				0x0001
#define BT_DID_VERSION					0x0001
#define BT_DID_VENDOR_ID_SOURCE		    0x0001

#define BTSRV_PTS_CONN_RETRY_CREATE_ACL  5

static int btsrv_pts_conn_br_scan(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_connect_acl(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_disconnect(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_inquiry_enable(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_inquiry_disable(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_sniff_enable(size_t argc, char *argv[]);
static int btsrv_pts_conn_br_global_sniff_enable(size_t argc, char *argv[]);


static btsrv_pts_subcmd_t s_btsrv_pts_conn_br_cmds[] = {
	{"scan",       btsrv_pts_conn_br_scan},
	{"conn",       btsrv_pts_conn_br_connect_acl},
	{"disconn",    btsrv_pts_conn_br_disconnect},
	{"iqy_enable",    btsrv_pts_conn_br_inquiry_enable},
	{"iqy_disable",    btsrv_pts_conn_br_inquiry_disable},
	{"sniff",      btsrv_pts_conn_br_sniff_enable},
	{"dsniff",     btsrv_pts_conn_br_global_sniff_enable},
};

typedef struct {
	bool btsrv_enabled;
	uint8_t acl_requested:1;
	uint8_t acl_connected:1;
	uint8_t sco_connected:1;
	uint8_t retry_counter;
	uint16_t handle;
	uint16_t sco_handle;
	btsrv_pts_conn_br_cb cb;
	bt_addr_t addr;
} btsrv_pts_conn_br_t;

static btsrv_pts_conn_br_t s_btsrv_pts_conn_br_ctx;

typedef struct {
	btsrv_br_conn_scan_param_t param;
	bt_gap_scan_t cur_scan;
	bt_gap_scan_t except_scan;
} btsrv_pts_conn_br_scan_context_t;


static btsrv_pts_conn_br_scan_context_t s_btsrv_pts_scan_ctx = {\
	.param = {.inquiry_scan_type = 1, .inquiry_scan_window = 0x24, .inquiry_scan_interval = 0x1000, \
		.page_scan_type = 1, .page_scan_window = 0x24, .page_scan_interval = 0x800},
};


static bt_status_t btsrv_pts_conn_br_callback(btsrv_br_conn_evt_t event, void* param)
{
	btsrv_pts_conn_evt_e evt = BTSRV_PTS_CONN_BR_EVT_INVALID;

	BT_LOG_INF("[BTSRV][PTS][BR] conn evt: 0x%x", event);
	switch (event) {
		case BTSRV_BR_CONN_EVT_CONNECT_REQ_IND:
			s_btsrv_pts_conn_br_ctx.acl_requested = 1;
			return BT_STATUS_SUCCESS;

		case BTSRV_BR_CONN_EVT_CONNECT_CFM:
		{
			btsrv_br_conn_evt_connect_cfm_t* conn_cfm = (btsrv_br_conn_evt_connect_cfm_t*)param;
			if (conn_cfm->status) {
				if (s_btsrv_pts_conn_br_ctx.retry_counter < BTSRV_PTS_CONN_RETRY_CREATE_ACL) {
					s_btsrv_pts_conn_br_ctx.retry_counter++;
					BT_LOG_INF("[BTSRV][PTS][BR]Connection Timeout Retry %d\n", s_btsrv_pts_conn_br_ctx.retry_counter);
					btif_br_connect(&s_btsrv_pts_conn_br_ctx.addr);
				} else {
					BT_LOG_INF("[BTSRV][PTS][BR]Connection Timeout\n");
					s_btsrv_pts_conn_br_ctx.retry_counter = 0;
				}
			} else {
				s_btsrv_pts_conn_br_ctx.acl_connected = 1;
				s_btsrv_pts_conn_br_ctx.handle = conn_cfm->acl_handle;
				evt = BTSRV_PTS_CONN_BR_EVT_CONNECTED;
				bt_mem_cpy(&s_btsrv_pts_conn_br_ctx.addr, conn_cfm->addr, sizeof(bt_addr_t));
				s_btsrv_pts_conn_br_ctx.retry_counter = 0;
			}
		}
			break;
		case BTSRV_BR_CONN_EVT_DISCONNECT_IND:
			s_btsrv_pts_conn_br_ctx.acl_connected = 0;
			s_btsrv_pts_conn_br_ctx.handle = 0;
			evt = BTSRV_PTS_CONN_BR_EVT_DISCONNECTED;
			break;
		case BTSRV_BR_CONN_EVT_INQUIRY_RESULT_IND:
		{
			btsrv_br_conn_evt_inquiry_result_ind_t* result_ind = param;
			uint8_t i;
			char name [32] = {0};
			for (i = 0; i < result_ind->data_count; i++) {
				if (BT_DATA_NAME_SHORTENED == result_ind->data[i].type ||
					BT_DATA_NAME_COMPLETE == result_ind->data[i].type) {
					uint32_t len = (result_ind->data[i].data_len - 1) > 31 ? 31 : result_ind->data[i].data_len;
					bt_mem_cpy(name, result_ind->data[i].data, len);
					break;
				}
			}
			BT_LOG_INF("[BTSRV][PTS][BR] addr: %X:%X:%X:%X:%X:%X, RSSI: %d, Name: %s", result_ind->addr->val[0],result_ind->addr->val[1],result_ind->addr->val[2],
					result_ind->addr->val[3],result_ind->addr->val[4],result_ind->addr->val[5],result_ind->rssi, name);

			break;
		}
		case BTSRV_BR_CONN_EVT_INQUIRY_COMPLETE_IND:
			BT_LOG_INF("[BTSRV][PTS][BR]INQUIRY_COMPLETE_IND");
			break;
		default:
			break;
	}

	BT_LOG_INF("[BTSRV][PTS][BR]cb: 0x%x, evt: 0x%x\n", s_btsrv_pts_conn_br_ctx.cb, evt);
	if (s_btsrv_pts_conn_br_ctx.cb && BTSRV_PTS_CONN_BR_EVT_INVALID != evt) {
		s_btsrv_pts_conn_br_ctx.cb(evt, s_btsrv_pts_conn_br_ctx.handle, &s_btsrv_pts_conn_br_ctx.addr);
	}
	return BT_STATUS_SUCCESS;
}

static void btsrv_pts_conn_br_init()
{
	btsrv_br_conn_init_t param = {0};
	param.max_conn_num = 2;
	param.max_phone_num = 2;
	param.connection_timeout = 8000; // 5s
	param.cap = BT_GAP_IO_NO_INPUT_OUTPUT;
	param.sniff.idle_time = 5000;
	param.sniff.interval = 500;
	param.feature = BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF| BTSRV_BR_CONN_FEATURE_SWITCH_ROLE;
	btif_br_conn_start(&param, btsrv_pts_conn_br_callback);
}

int btsrv_pts_conn_br_service_callback(btsrv_base_event_t event, void *param)
{
	int ret = 0;
	BT_LOG_INF("[BTSRV][PTS][BR] base evt: %d, 0x%x",event, param);
	switch (event) {
	case BTSRV_BASE_EVENT_READY:
		btsrv_pts_conn_br_init();
		break;
	case BTSRV_BASE_EVENT_REQ_HIGH_PERFORMANCE:
	case BTSRV_BASE_EVENT_RELEASE_HIGH_PERFORMANCE:
		break;
	default:
		break;
	}

	return ret;
}

int btsrv_pts_conn_br_stack_config(btsrv_base_init_param_t *param){
	if (s_btsrv_pts_conn_br_ctx.btsrv_enabled) {
		BT_LOG_ERR("[BTSRV][PTS][BR]BT Service is enabled\n");
		return -EBADF;
	}
	s_btsrv_pts_conn_br_ctx.btsrv_enabled = true;

	param->max_pair_list_num = 1;
	param->bt_version = 0x0D;				/* Bt verson 5.4 */
	param->bt_sub_version = 0x0001;
	param->classOfDevice = BT_CLASE_OF_DEVICE;

	param->bt_device_id[0] = BT_DID_VENDOR_ID_SOURCE;
	param->bt_device_id[1] = BT_DID_ACTIONS_COMPANY_ID;
	param->bt_device_id[2] = BT_DID_PRODUCT_ID;
	param->bt_device_id[3] = BT_DID_VERSION;
	return 0;
}

static int btsrv_pts_conn_br_disconnect(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_conn_br_ctx.acl_connected || s_btsrv_pts_conn_br_ctx.handle == 0) {
		BT_LOG_ERR("[BTSRV][PTS][BR]No Device Connected!");
		return -1;
	}

	return btif_br_disconnect(s_btsrv_pts_conn_br_ctx.handle);
}

void btsrv_pts_conn_br_scan_update(bt_gap_scan_t scan)
{
	BT_LOG_INF("[BTSRV][PTS][BR]Scan: %d, cur: %d, exp: %d",scan, s_btsrv_pts_scan_ctx.cur_scan, s_btsrv_pts_scan_ctx.except_scan);
	s_btsrv_pts_scan_ctx.cur_scan = scan;
	if (s_btsrv_pts_scan_ctx.cur_scan == s_btsrv_pts_scan_ctx.except_scan) {
		return;
	}
	if (s_btsrv_pts_scan_ctx.cur_scan == BT_GAP_SCAN_DISABLED) {
		btif_br_conn_scan_enable(s_btsrv_pts_scan_ctx.except_scan, &s_btsrv_pts_scan_ctx.param);
	} else {
		btif_br_conn_scan_enable(BT_GAP_SCAN_DISABLED, NULL);
	}
}

void btsrv_pts_conn_br_scan_set(bt_gap_scan_t scan)
{
	BT_LOG_INF("[BTSRV][PTS][BR]Scan: %d, cur: %d",scan, s_btsrv_pts_scan_ctx.cur_scan);
	if (scan == s_btsrv_pts_scan_ctx.cur_scan) {
		return;
	}

	s_btsrv_pts_scan_ctx.except_scan = scan;
	btsrv_pts_conn_br_scan_update(s_btsrv_pts_scan_ctx.cur_scan);
}

int btsrv_pts_conn_br_set_scan_mode(btsrv_pts_conn_br_scan_mode_e mode)
{
	BT_LOG_INF("[BTSRV][PTS][BR]scan set %d\n", mode);
	bt_gap_scan_t scan = 0;
	switch (mode) {
		case BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE:
			break;
		case BTSRC_PTS_CONN_BR_SCAN_MODE_DISCOVERABLE:
		{
			scan = BT_GAP_SCAN_INQUIRY;
			break;
		}
		case BTSRC_PTS_CONN_BR_SCAN_MODE_CONNECTABLE:
		{
			scan = BT_GAP_SCAN_PAGE;
			break;
		}
		case BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE:
		{
			scan |= BT_GAP_SCAN_PAGE;
			scan |= BT_GAP_SCAN_INQUIRY;
			break;
		}
	}

	btsrv_pts_conn_br_scan_set(scan);
	return 0;
}

static int btsrv_pts_conn_br_scan(size_t argc, char *argv[])
{
	BT_LOG_INF("[BTSRV][PTS][BR]scan set %s\n", argv[1]);
	return btsrv_pts_conn_br_set_scan_mode(atoi(argv[1]));
}

static int btsrv_pts_conn_br_connect_acl(size_t argc, char *argv[])
{
	uint8_t tmp[6] = {0};
	bt_addr_t addr;
	BT_LOG_INF("[BTSRV][PTS][BR]addr: %s\n", argv[1]);
	btsrv_pts_utils_str2hex(tmp, argv[1], 6);
	btsrv_pts_utils_bytes_reverse(addr.val, tmp, 6);
	btsrv_pts_utils_print_addr(addr.val, true);
	return btif_br_connect(&addr);
}

static int btsrv_pts_conn_br_inquiry_enable(size_t argc, char *argv[])
{
	BT_LOG_INF("[BTSRV][PTS][BR]enable\n");
	btsrv_br_conn_inquiry_param_t param;
	param.length = 30;
	param.num_rsp = 0;
	return btif_br_conn_inquiry_enable(&param);
}

static int btsrv_pts_conn_br_sniff_enable(size_t argc, char *argv[])
{
	if (atoi(argv[1])) {
		btif_br_conn_sniff_enable(s_btsrv_pts_conn_br_ctx.handle, true);
	} else {
		btif_br_conn_sniff_enable(s_btsrv_pts_conn_br_ctx.handle, false);
	}
	return 0;
}

static int btsrv_pts_conn_br_global_sniff_enable(size_t argc, char *argv[])
{
	if (atoi(argv[1])) {
		btif_br_conn_global_sniff_enable(true, NULL);
	} else {
		btif_br_conn_global_sniff_enable(false, NULL);
	}
	return 0;
}

static int btsrv_pts_conn_br_inquiry_disable(size_t argc, char *argv[])
{
	BT_LOG_INF("[BTSRV][PTS][BR]disable\n");
	return btif_br_conn_inquiry_disable();
}

int btsrv_pts_conn_br_connect(bt_addr_t* addr, btsrv_pts_conn_br_cb cb)
{
	if (s_btsrv_pts_conn_br_ctx.acl_connected) {
		BT_LOG_ERR("[BTSRV][PTS][BR]device connected\n");
		return -1;
	}
	s_btsrv_pts_conn_br_ctx.cb = cb;
	return btif_br_connect(addr);
}

int btsrv_pts_conn_br_disconn(bt_addr_t* addr)
{
	if (!s_btsrv_pts_conn_br_ctx.acl_connected) {
		BT_LOG_ERR("[BTSRV][PTS][BR]No Device Connected\n");
		return -1;
	}

	if (!bt_mem_cmp(addr, &s_btsrv_pts_conn_br_ctx.addr, sizeof(bt_addr_t))) {
		BT_LOG_ERR("[BTSRV][PTS][BR]This Device didn't Connected\n");
		return -1;
	}

	return btif_br_disconnect(s_btsrv_pts_conn_br_ctx.handle);
}

bt_addr_t* btsrv_pts_conn_br_get_connected_device()
{
	if (!s_btsrv_pts_conn_br_ctx.acl_connected) {
		BT_LOG_ERR("[BTSRV][PTS][BR]No device connected\n");
		return NULL;
	}

	return &s_btsrv_pts_conn_br_ctx.addr;
}

uint16_t btsrv_pts_conn_br_get_connection_handle()
{
	if (!s_btsrv_pts_conn_br_ctx.acl_connected) {
		BT_LOG_ERR("[BTSRV][PTS][BR]No device connected\n");
		return 0;
	}
	return s_btsrv_pts_conn_br_ctx.handle;
}

int btsrv_pts_conn_br_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("[BTSRV][PTS][BR]Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_conn_br_cmds)/sizeof(s_btsrv_pts_conn_br_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_conn_br_cmds[i].name)) {
			if (s_btsrv_pts_conn_br_cmds[i].handler) {
				return s_btsrv_pts_conn_br_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}
