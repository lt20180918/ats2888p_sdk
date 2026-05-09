#include "btsrv_pts_hfp.h"
#include "btsrv_pts_conn_br.h"
#include "btsrv_pts_utils.h"
#include "btif_hfp.h"

static int btsrv_pts_hfp_start(size_t argc, char *argv[]);
static int btsrv_pts_hfp_stop(size_t argc, char *argv[]);
static int btsrv_pts_hfp_accept_call(size_t argc, char *argv[]);
static int btsrv_pts_hfp_hangup_call(size_t argc, char *argv[]);
static int btsrv_pts_hfp_conn(size_t argc, char *argv[]);
static int btsrv_pts_hfp_conn_sco(size_t argc, char *argv[]);
static int btsrv_pts_hfp_disconn_sco(size_t argc, char *argv[]);
static int btsrv_pts_hfp_dial_last(size_t argc, char *argv[]);
static int btsrv_pts_hfp_voice_rec(size_t argc, char *argv[]);
static int btsrv_pts_hfp_codec_neg(size_t argc, char *argv[]);
static int btsrv_pts_hfp_clcc(size_t argc, char *argv[]);
static int btsrv_pts_hfp_cmd(size_t argc, char *argv[]);
static int btsrv_pts_hfp_hold(size_t argc, char *argv[]);
static int btsrv_pts_hfp_ecnr(size_t argc, char *argv[]);
static int btsrv_pts_hfp_set_speak_volume(size_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_hfp_hf_cmds[] = {
	{"start",    btsrv_pts_hfp_start},
	{"stop",     btsrv_pts_hfp_stop},
	{"conn",     btsrv_pts_hfp_conn},
	{"conn_sco", btsrv_pts_hfp_conn_sco},
	{"disc_sco", btsrv_pts_hfp_disconn_sco},
	{"apt",      btsrv_pts_hfp_accept_call},
	{"hup",      btsrv_pts_hfp_hangup_call},
	{"dlast",    btsrv_pts_hfp_dial_last},
	{"vr",       btsrv_pts_hfp_voice_rec},
	{"bcc",      btsrv_pts_hfp_codec_neg},
	{"clcc",     btsrv_pts_hfp_clcc},
	{"cmd",      btsrv_pts_hfp_cmd},
	{"hold",     btsrv_pts_hfp_hold},
	{"ecnr",     btsrv_pts_hfp_ecnr},
	{"spk_vol",  btsrv_pts_hfp_set_speak_volume},
};

typedef struct {
	bool connected;
	uint16_t handle;
	uint16_t sco_handle;
	uint32_t auto_conn: 1;
	uint32_t call_incoming:1;
	uint32_t call_ongoing: 1;
	uint32_t sco_connected: 1;
} btsrv_pts_hfp_ctx_t;

static btsrv_pts_hfp_ctx_t s_btsrv_pts_hfp_ctx;

static bt_status_t btsrv_pts_hfp_callback(uint16_t hdl, btsrv_hfp_evt_t event, void *param)
{
	BT_LOG_INF("hdl: %d, evt: %d\n",hdl, event);
	switch (event) {
		case BTSRV_HFP_EVT_CONNECT_CFM:
			s_btsrv_pts_hfp_ctx.connected = true;
			s_btsrv_pts_hfp_ctx.handle = hdl;
			break;
		case BTSRV_HFP_EVT_DISCONNECT_IND:
			s_btsrv_pts_hfp_ctx.connected = false;
			s_btsrv_pts_hfp_ctx.call_incoming = 0;
			s_btsrv_pts_hfp_ctx.call_ongoing = 0;
			s_btsrv_pts_hfp_ctx.handle = 0;
			break;
		case BTSRV_HFP_EVT_PHONE_NUMBER_IND:
			BT_LOG_INF("Phone Num: %s\n", param);
			break;
		case BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND:
		{
			btsrv_hfp_evt_call_status_change_ind_t* call_status = (btsrv_hfp_evt_call_status_change_ind_t*)param;
			BT_LOG_INF("==> CALL_STATUS: %d", call_status->call_status);
			switch (call_status->call_status) {
				case BTSRV_HFP_CALL_STATUS_INCOMING:
					s_btsrv_pts_hfp_ctx.call_incoming = 1;
					s_btsrv_pts_hfp_ctx.handle = hdl;
					break;
				case BTSRV_HFP_CALL_STATUS_ACTIVE:
					s_btsrv_pts_hfp_ctx.call_ongoing = 1;
					s_btsrv_pts_hfp_ctx.call_incoming = 0;
					s_btsrv_pts_hfp_ctx.handle = hdl;
					break;
				case BTSRV_HFP_CALL_STATUS_IDLE:
					s_btsrv_pts_hfp_ctx.call_incoming = 0;
					s_btsrv_pts_hfp_ctx.call_ongoing = 0;
					break;
				default:
					break;
			}
		}
		case BTSRV_HFP_EVT_AUDIO_CONNECT_IND:
			s_btsrv_pts_hfp_ctx.sco_connected = 1;
			s_btsrv_pts_hfp_ctx.sco_handle = hdl;
			break;
		case BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND:
			s_btsrv_pts_hfp_ctx.sco_connected = 0;
			s_btsrv_pts_hfp_ctx.sco_handle = 0;
			break;
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

void btsrv_pts_hfp_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("hdl: %d, evt: %d\n",handle, evt);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
			s_btsrv_pts_hfp_ctx.handle = handle;
			if (s_btsrv_pts_hfp_ctx.auto_conn) {
				btif_hfp_connect(handle);
			}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_hfp_ctx.auto_conn = 0;
			s_btsrv_pts_hfp_ctx.handle = 0;
			break;
		default:
			break;
	}
}


static int btsrv_pts_hfp_accept_call(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected && !s_btsrv_pts_hfp_ctx.sco_connected) {
		BT_LOG_ERR("Not connected\n");
		return -1;
	}

	return btif_hfp_accept_call(s_btsrv_pts_hfp_ctx.handle, true);
}

static int btsrv_pts_hfp_hangup_call(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.call_ongoing && !s_btsrv_pts_hfp_ctx.call_incoming) {
		BT_LOG_ERR("No Call Ongoing\n");
		return -1;
	}
	return btif_hfp_hangup_call(s_btsrv_pts_hfp_ctx.handle);
}


static int btsrv_pts_hfp_start(size_t argc, char *argv[])
{
	btsrv_hfp_init_t init_param = {0};
	init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_CODEC_NEGOIATION;
	init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_RECOGNITION;
	init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_THREEWAY_CALL;
	init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_VOLUME_CONTROL;
	init_param.feature_mask |= BTSRV_HFP_FEATURE_MASK_VOICE_ECNR;
	init_param.codec_mask = BTSRV_HFP_CODEC_MASK_MSBC | BTSRV_HFP_CODEC_MASK_LC3_SWB;

	btif_hfp_start(&init_param, btsrv_pts_hfp_callback);
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}
static int btsrv_pts_hfp_stop(size_t argc, char *argv[])
{
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	return btif_hfp_stop();
}

static int btsrv_pts_hfp_conn_sco(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("HFP not connected");
		return -1;
	}
	return btif_hfp_audio_transfer(s_btsrv_pts_hfp_ctx.handle, BTSRV_HFP_AUDIO_TRANSFER_TO_HFP);
}

static int btsrv_pts_hfp_disconn_sco(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.sco_connected) {
		BT_LOG_ERR("No SCO Ongoing");
		return -1;
	}
	return btif_hfp_audio_disconnect(s_btsrv_pts_hfp_ctx.sco_handle);
}


static int btsrv_pts_hfp_conn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("HFP connected");
		return -1;
	}

	uint16_t acl_handle = btsrv_pts_conn_br_get_connection_handle();
	if (!acl_handle) {
		if (argc == 2) {
			uint8_t tmp[6] = {0};
			bt_addr_t addr;
			BT_LOG_INF("addr: %s\n", argv[1]);
			btsrv_pts_utils_str2hex(tmp, argv[1], 6);
			btsrv_pts_utils_bytes_reverse(addr.val, tmp, 6);
			btsrv_pts_utils_print_addr(addr.val, true);
			s_btsrv_pts_hfp_ctx.auto_conn = 1;
			return btsrv_pts_conn_br_connect(&addr, btsrv_pts_hfp_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}
	return btif_hfp_connect(acl_handle);
}

static int btsrv_pts_hfp_dial_last(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	return btif_hfp_dial_last_number(s_btsrv_pts_hfp_ctx.handle);
}

static int btsrv_pts_hfp_voice_rec(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	if (argc < 2) {
		BT_LOG_ERR("input on/off enable/disable voice recognition\n");
		return -1;
	}
	if (!strcmp("on", argv[1])) {
		return btif_hfp_enable_voice_recognition(s_btsrv_pts_hfp_ctx.handle, true);
	}
	else {
		return btif_hfp_enable_voice_recognition(s_btsrv_pts_hfp_ctx.handle, false);
	}
}

static int btsrv_pts_hfp_codec_neg(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	return btif_hfp_send_vendor_cmd(s_btsrv_pts_hfp_ctx.handle, 0, "AT+BCC", NULL);
}

static int btsrv_pts_hfp_clcc(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	return btif_hfp_send_vendor_cmd(s_btsrv_pts_hfp_ctx.handle, 0, "AT+CLCC", NULL);
}

static int btsrv_pts_hfp_cmd(size_t argc, char *argv[])
{
	return btif_hfp_send_vendor_cmd(s_btsrv_pts_hfp_ctx.handle, 0, argv[1], NULL);
}

static int btsrv_pts_hfp_hold(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	return btif_hfp_call_hold(s_btsrv_pts_hfp_ctx.handle, atoi(argv[1]), atoi(argv[2]));
}

static int btsrv_pts_hfp_ecnr(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}

	return btif_hfp_disable_nrec(s_btsrv_pts_hfp_ctx.handle);
}

static int btsrv_pts_hfp_set_speak_volume(size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_ERR("volume must 0~15");
		return -1;
	}
	if (!s_btsrv_pts_hfp_ctx.connected) {
		BT_LOG_ERR("Hfp not connected\n");
		return -1;
	}
	uint8_t vol = atoi(argv[1]);
	BT_LOG_INF("volume: %d", vol);
	btif_hfp_sync_speaker_gain(s_btsrv_pts_hfp_ctx.handle, vol);
	return 0;
}

int btsrv_pts_hfp_hf_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_hfp_hf_cmds)/sizeof(s_btsrv_pts_hfp_hf_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_hfp_hf_cmds[i].name)) {
			if (s_btsrv_pts_hfp_hf_cmds[i].handler) {
				return s_btsrv_pts_hfp_hf_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

