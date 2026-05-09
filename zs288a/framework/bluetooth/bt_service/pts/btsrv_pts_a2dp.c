#include "btsrv_pts_a2dp.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_a2dp.h"

#define A2DP_ENDPOINT_MAX		2
#define A2DP_SBC_MAX_BITPOOL_INDEX	5

static int btsrv_pts_a2dp_start(size_t argc, char *argv[]);
static int btsrv_pts_a2dp_stop(size_t argc, char *argv[]);
static int btsrv_pts_a2dp_conn(size_t argc, char *argv[]);
static int btsrv_pts_a2dp_disconn(size_t argc, char *argv[]);
static int btsrv_pts_a2dp_delayreport(size_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_a2dp_cmds[] = {
	{"start",        btsrv_pts_a2dp_start},
	{"stop",         btsrv_pts_a2dp_stop},
	{"conn",         btsrv_pts_a2dp_conn},
	{"disconn",      btsrv_pts_a2dp_disconn},
	{"delayreport",  btsrv_pts_a2dp_delayreport},
};

typedef struct {
	bool connected;
	uint8_t auto_conn:1 ;
	uint8_t auto_src: 1;
	uint16_t acl_handle;
} btsrv_pts_a2dp_ctx_t;

static btsrv_pts_a2dp_ctx_t s_btsrv_pts_a2dp_ctx;


static int btsrv_pts_a2dp_callback(uint16_t hdl, btsrv_a2dp_evt_t event, void *packet)
{
	BT_LOG_INF("hdl: 0x%x, evt: %d \n", hdl, event);
	switch (event) {
		case BTSRV_A2DP_EVT_CONNECT_IND:
			s_btsrv_pts_a2dp_ctx.connected = true;
			s_btsrv_pts_a2dp_ctx.acl_handle = hdl;
			break;
		case BTSRV_A2DP_EVT_DISCONNECT_IND:
			s_btsrv_pts_a2dp_ctx.connected = false;
			break;
		default:
			BT_LOG_WRN("Invalid event %d \n", event);
			break;
	}
	return 0;
}

void btsrv_pts_a2dp_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("evt: %d, hdl: %x, a_c: %d, src: %d\n", evt, handle, s_btsrv_pts_a2dp_ctx.auto_conn, s_btsrv_pts_a2dp_ctx.auto_src);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
			if (s_btsrv_pts_a2dp_ctx.auto_conn) {
				btif_a2dp_connect(handle);
			}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_a2dp_ctx.auto_conn = 0;
			s_btsrv_pts_a2dp_ctx.auto_src = 0;
			break;
		default:
			break;
	}
}

int btsrv_pts_a2dp_start(size_t argc, char *argv[])
{
	btsrv_a2dp_codec_sbc_t codec_sbc = {0};
	btsrv_a2dp_sbc_info_t sbc_info = {0};
	sbc_info.count = 1;
	sbc_info.sbc = &codec_sbc;
	codec_sbc.header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
	codec_sbc.header.codec_type = BTSRV_A2DP_CODEC_TYPE_SBC;
	codec_sbc.chl_mode_mask = (BTSRV_A2DP_SBC_CHANNEL_MODE_MONO| BTSRV_A2DP_SBC_CHANNEL_MODE_DUAL_CHANNEL| \
		                       BTSRV_A2DP_SBC_CHANNEL_MODE_STEREO | BTSRV_A2DP_SBC_CHANNEL_MODE_JOINT_STEREO);
	codec_sbc.freq_mask = BTSRV_A2DP_SBC_FREQ_16000 | BTSRV_A2DP_SBC_FREQ_32000| BTSRV_A2DP_SBC_FREQ_44100 | BTSRV_A2DP_SBC_FREQ_48000;
	codec_sbc.alloc_method_mask = BTSRV_A2DP_SBC_ALLOC_METHOD_SNR|BTSRV_A2DP_SBC_ALLOC_METHOD_LOUDNESS;
	codec_sbc.subbands_mask = BTSRV_A2DP_SBC_SUBBANDS_4|BTSRV_A2DP_SBC_SUBBANDS_8;
	codec_sbc.block_len_mask = BTSRV_A2DP_SBC_BLOCK_LEN_4 | BTSRV_A2DP_SBC_BLOCK_LEN_8| BTSRV_A2DP_SBC_BLOCK_LEN_12|BTSRV_A2DP_SBC_BLOCK_LEN_16;
	codec_sbc.min_bitpool = 2;
	codec_sbc.max_bitpool = 53;

	btsrv_a2dp_codec_aac_t codec_aac = {0};
	btsrv_a2dp_aac_info_t aac_info = {0};
	if (atoi(argv[1])) {
		codec_aac.header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
		codec_aac.header.codec_type = BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC;
		codec_aac.object_type_mask = BTSRV_A2DP_AAC_OBJECT_MPEG2_AAC_LC | BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LC | \
							        BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LTP | BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_SCALABLE;
		codec_aac.channels_mask = BTSRV_A2DP_ACC_CHANNELS_1 | BTSRV_A2DP_ACC_CHANNELS_2;
		codec_aac.freq_mask = BTSRV_A2DP_AAC_FREQ_48000;
		codec_aac.bit_rate = 0xFFFFFF;
		aac_info.count = 1;
		aac_info.aac = &codec_aac;
	}

	btsrv_a2dp_codec_vendor_t codec_vendor = {0};
	btsrv_a2dp_vendor_info_t vendor_info = {0};
	if (atoi(argv[2])) {
		codec_vendor.header.media_type = BTSRV_A2DP_MEDIA_TYPE_AUDIO;
		codec_vendor.header.codec_type = BTSRV_A2DP_CODEC_TYPE_VENDOR;
		codec_vendor.verdor_id = 0x01;
		codec_vendor.vendor_codec_id = 0xAA;
		codec_vendor.spec_data[0] = 0x3C;
		codec_vendor.spec_data[1] = 0x07;
		vendor_info.count = 1;
		vendor_info.vendor = &codec_vendor;
	}

	btsrv_a2dp_init_t init_param = {0};
	init_param.sbc = &sbc_info;
	init_param.aac = &aac_info;
	init_param.vendor = &vendor_info;
	if (atoi(argv[3])) {
		init_param.content_protect_support = true;
	}
	if (atoi(argv[4])) {
		init_param.delayreport_support = true;
	}
	init_param.default_delay = 1000;

	BT_LOG_INF("Support aac(%d), ldac(%d) security content support(%d) delay_report(%d)\n",
				init_param.aac->count ? 1 : 0, init_param.vendor->count, init_param.content_protect_support, init_param.delayreport_support);
	btif_a2dp_start(&init_param, btsrv_pts_a2dp_callback);
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
	return 0;
}

static int btsrv_pts_a2dp_conn(size_t argc, char *argv[])
{
	bool is_source = false;
	if (s_btsrv_pts_a2dp_ctx.connected) {
		BT_LOG_ERR("A2DP connected");
		return -1;
	}

	if (atoi(argv[1]) == 1) {
		is_source = true;
	}

	bt_addr_t* _addr = btsrv_pts_conn_br_get_connected_device();
	if (!_addr) {
		if (argc == 3) {
			uint8_t tmp[6] = {0};
			bt_addr_t addr;
			BT_LOG_INF("addr: %s\n", argv[2]);
			btsrv_pts_utils_str2hex(tmp, argv[2], 6);
			btsrv_pts_utils_bytes_reverse(addr.val, tmp, 6);
			btsrv_pts_utils_print_addr(addr.val, true);
			s_btsrv_pts_a2dp_ctx.auto_conn = 1;
			s_btsrv_pts_a2dp_ctx.auto_src = is_source ? 1 : 0;
			return btsrv_pts_conn_br_connect(&addr, btsrv_pts_a2dp_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}

	return btif_a2dp_connect(btsrv_pts_conn_br_get_connection_handle());
}
static int btsrv_pts_a2dp_disconn(size_t argc, char *argv[])
{
	if (!s_btsrv_pts_a2dp_ctx.connected) {
		BT_LOG_ERR("No connected a2dp\n");
		return -EIO;
	}
	return btif_a2dp_disconnect(s_btsrv_pts_a2dp_ctx.acl_handle);
}

static int btsrv_pts_a2dp_delayreport(size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_ERR("input the delay time\n");
		return -1;
	}
	return btif_a2dp_send_delayreport(btsrv_pts_conn_br_get_connection_handle(), atoi(argv[1]));
}

int btsrv_pts_a2dp_stop(size_t argc, char *argv[])
{
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	return btif_a2dp_stop();
}

int btsrv_pts_a2dp_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_a2dp_cmds)/sizeof(s_btsrv_pts_a2dp_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_a2dp_cmds[i].name)) {
			if (s_btsrv_pts_a2dp_cmds[i].handler) {
				return s_btsrv_pts_a2dp_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}
