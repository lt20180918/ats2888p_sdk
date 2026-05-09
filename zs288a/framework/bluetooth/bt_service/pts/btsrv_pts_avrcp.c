#include "btsrv_pts_avrcp.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btif_avrcp.h"

#define BTSRV_PTS_AVRCP_STATE_DISCONNECTED 0
#define BTSRV_PTS_AVRCP_STATE_CONNECTED  1
#define BTSRV_PTS_AVRCP_STATE_PLAYING    2
#define BTSRV_PTS_AVRCP_STATE_PAUSE      3
#define BTSRV_PTS_AVRCP_STATE_STOP       4

static int btsrv_pts_avrcp_start(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_stop(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_send_cmd(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_conn(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_volume(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_abs_volume(size_t argc, char *argv[]);
static int btsrv_pts_avrcp_get_attrs(size_t argc, char *argv[]);

static btsrv_pts_subcmd_t s_btsrv_pts_avrcp_cmds[] = {
	{"start",    btsrv_pts_avrcp_start},
	{"stop",     btsrv_pts_avrcp_stop},
	{"conn",     btsrv_pts_avrcp_conn},
	{"cmd",      btsrv_pts_avrcp_send_cmd},
	{"volume",   btsrv_pts_avrcp_volume},
	{"absvol",   btsrv_pts_avrcp_abs_volume},
	{"getattr",  btsrv_pts_avrcp_get_attrs},
};

typedef struct {
	uint8_t state;
	uint8_t auto_conn:1;
	uint8_t volume;
	uint16_t handle;
} btsrv_pts_avrcp_ctx_t;

static btsrv_pts_avrcp_ctx_t s_btsrv_pts_avrcp_ctx;

static int btsrv_pts_avrcp_event_cb(uint16_t hdl, btsrv_avrcp_evt_t event, void *param)
{
	BT_LOG_INF("hdl: %x, evt: %d \n", hdl, event);
	switch (event) {
		case BTSRV_AVRCP_EVT_CONNECT_CFM:
		case BTSRV_AVRCP_EVT_CONNECT_IND:
			s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_CONNECTED;
			s_btsrv_pts_avrcp_ctx.handle = hdl;
			break;
		case BTSRV_AVRCP_EVT_DISCONNECT_IND:
			s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_DISCONNECTED;
			s_btsrv_pts_avrcp_ctx.handle = 0;
			s_btsrv_pts_avrcp_ctx.auto_conn = 0;
			break;
		case BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND:
		{
			btsrv_avrcp_evt_notify_changed_ind_t* notify = (btsrv_avrcp_evt_notify_changed_ind_t*)param;
			BT_LOG_INF("Notify: %d", notify->evt_info.evt);
			switch (notify->evt_info.evt) {
				case BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED:
					BT_LOG_INF("Play Track: %lld", notify->evt_info.track.id);
					break;
				case BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED:
				{
					BT_LOG_INF("Play Status: %d", notify->evt_info.playback_status.status);
					btsrv_avrcp_play_status_t status = notify->evt_info.playback_status.status;
					if (BTSRV_AVRCP_PLAY_STATUS_PLAYING == status) {
						s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_PLAYING;
					} else if (BTSRV_AVRCP_PLAY_STATUS_STOPPED == status) {
						s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_STOP;
					} else if (BTSRV_AVRCP_PLAY_STATUS_PAUSED == status) {
						s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_PAUSE;
					}
				}
				break;

				case BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED:
					BT_LOG_INF("volume changed: %d", notify->evt_info.volume.volume);
					break;
				default:
					break;
			}
			s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_STOP;
		}
			break;

		case BTSRV_AVRCP_EVT_CMD_IND:
		{
			btsrv_avrcp_evt_cmd_ind_t* cmd = (btsrv_avrcp_evt_cmd_ind_t*)param;
			BT_LOG_INF("cmd: %d", cmd->cmd);
		}
			break;
		case BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM:
		{
			btsrv_avrcp_get_element_attrs_t* attrs = (btsrv_avrcp_get_element_attrs_t*)param;
			BT_LOG_INF("Get Element Attrs %d", attrs->count);
			for (uint8_t i = 0; i < attrs->count; i++) {
				BT_LOG_INF("Attrs [%d : id: %d, %s]", i, attrs->attrs[i].id, attrs->attrs[i].data);
			}
		}

		default:
			break;
	}
	return 0;
}

static void btsrv_pts_avrcp_conn_cb(btsrv_pts_conn_evt_e evt, uint16_t handle, bt_addr_t* addr)
{
	BT_LOG_INF("hdl: %d, evt: %d\n",handle, evt);
	switch (evt) {
		case BTSRV_PTS_CONN_BR_EVT_CONNECTED:
			if (s_btsrv_pts_avrcp_ctx.auto_conn) {
				btif_avrcp_connect(handle);
			}
			break;
		case BTSRV_PTS_CONN_BR_EVT_DISCONNECTED:
			s_btsrv_pts_avrcp_ctx.auto_conn = 0;
			s_btsrv_pts_avrcp_ctx.handle = 0;
			s_btsrv_pts_avrcp_ctx.state = BTSRV_PTS_AVRCP_STATE_DISCONNECTED;
			break;
		default:
			break;
	}
}

static int btsrv_pts_avrcp_send_cmd(size_t argc, char *argv[])
{
	if (s_btsrv_pts_avrcp_ctx.state == BTSRV_PTS_AVRCP_STATE_DISCONNECTED) {
		BT_LOG_ERR("No Device Connected\n");
		return -1;
	}
	if (argc < 2) {
		BT_LOG_ERR("No Command Input\n");
		return -1;
	}
	int cmd = atoi(argv[1]);
	BT_LOG_INF("Cmd: %d\n", cmd);
	return btif_avrcp_send_command(s_btsrv_pts_avrcp_ctx.handle, cmd);
}

static int btsrv_pts_avrcp_conn(size_t argc, char *argv[])
{
	if (s_btsrv_pts_avrcp_ctx.state > BTSRV_PTS_AVRCP_STATE_DISCONNECTED) {
		BT_LOG_ERR("AVRCP connected");
		return -1;
	}
	uint8_t tmp[6] = {0};
	bt_addr_t tmp_addr;

	if (argc >= 2) {
		BT_LOG_INF("addr: %s\n", argv[1]);
		btsrv_pts_utils_str2hex(tmp, argv[1], 6);
		btsrv_pts_utils_bytes_reverse(tmp_addr.val, tmp, 6);
		btsrv_pts_utils_print_addr(tmp_addr.val, true);
	}

	bt_addr_t* addr = btsrv_pts_conn_br_get_connected_device();
	if (!addr) {
		if (argc >= 2) {
			s_btsrv_pts_avrcp_ctx.auto_conn = 1;
			return btsrv_pts_conn_br_connect(&tmp_addr, btsrv_pts_avrcp_conn_cb);
		}
		BT_LOG_ERR("No Device connected");
		return -1;
	}
	uint16_t handle = btsrv_pts_conn_br_get_connection_handle();
	return btif_avrcp_connect(handle);
}

static int btsrv_pts_avrcp_start(size_t argc, char *argv[])
{
	btsrv_avrcp_init_t param = {0};
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED);
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED);
	param.reg_evt_mask |= BTSRV_AVRCP_EVT_ID_2_MASK(BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED);
	param.volume.volume = 0x7F;
	param.sync_volume = true;
	btif_avrcp_start(&param, btsrv_pts_avrcp_event_cb);
	return btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_ENABLE);
}

static int btsrv_pts_avrcp_stop(size_t argc, char *argv[])
{
	btsrv_pts_conn_br_set_scan_mode(BTSRC_PTS_CONN_BR_SCAN_MODE_ALL_DISABLE);
	return btif_avrcp_stop();
}

static int btsrv_pts_avrcp_volume(size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_ERR("Input volume\n");
		return -1;
	}
	s_btsrv_pts_avrcp_ctx.volume = atoi(argv[1]);
	return btif_avrcp_sync_volume(s_btsrv_pts_avrcp_ctx.handle, s_btsrv_pts_avrcp_ctx.volume);
}

static int btsrv_pts_avrcp_abs_volume(size_t argc, char *argv[])
{
	if (s_btsrv_pts_avrcp_ctx.state == BTSRV_PTS_AVRCP_STATE_DISCONNECTED) {
		BT_LOG_ERR("No Device Connected\n");
		return -1;
	}
	if (argc < 2) {
		BT_LOG_ERR("No Command Input\n");
		return -1;
	}
	int vol = atoi(argv[1]);
	BT_LOG_INF("vol: %d\n", vol);

	return btif_avrcp_set_absolute_volume(s_btsrv_pts_avrcp_ctx.handle, vol);
}

static int btsrv_pts_avrcp_get_attrs(size_t argc, char *argv[])
{
	if (s_btsrv_pts_avrcp_ctx.state == BTSRV_PTS_AVRCP_STATE_DISCONNECTED) {
		BT_LOG_ERR("No Device Connected\n");
		return -1;
	}

	uint32_t media_attr_id_mask = 0;
	if (argc == 2) {
		media_attr_id_mask = atoi(argv[1]);
	} else {
		media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_TITLE);
		media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_ARTIST);
		media_attr_id_mask |= BTSRV_AVRCP_ATTR_ID_2_MASK(BTSRV_AVRCP_MEIDA_ATTR_ID_PLAYING_TIME);
	}
	return btif_avrcp_get_element_attributes(s_btsrv_pts_avrcp_ctx.handle,  media_attr_id_mask);
}

int btsrv_pts_avrcp_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid command\n");
		return -1;
	}

	int len = sizeof(s_btsrv_pts_avrcp_cmds)/sizeof(s_btsrv_pts_avrcp_cmds[0]);
	for (int i = 0; i < len; i++) {
		if (!strcmp(argv[1], s_btsrv_pts_avrcp_cmds[i].name)) {
			if (s_btsrv_pts_avrcp_cmds[i].handler) {
				return s_btsrv_pts_avrcp_cmds[i].handler(argc - 1, argv + 1);
			}
		}
	}
	return 0;
}

