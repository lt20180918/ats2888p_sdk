
#include "bt_bytes.h"

#include "btsrv_pts_conn_le.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_ascs.h"
#include "btsrv_pts_bap.h"
#include "btsrv_message.h"

#include "btsrv_inner.h"
#include "bt_property.h"

#define BT_NAME_LEN		(32+1)	/* 32(len) + 1(NULL) */
#define NUM_ASCS_CLI_ASE_PER_CONN	4
#define NUM_PACS_CLI_PAC_PER_CONN	2
#define NUM_PACS_PAC_PER_CONN	4
#define NUM_PACS_SRV_PAC	2
#define NUM_ASCS_SRV_ASE_PER_CONN	3
#define NUM_CIS_CHAN_PER_CONN	2
#define NUM_AICS_SRV	1
#define NUM_AICS_CLI_PER_CONN	1
#define NUM_BROAD_SRC_CONN	1
#define NUM_BROAD_SINK_CONN	1
#define NUM_BIS_CHAN_PER_CONN	2
#define NUM_SUBGROUP_PER_BASE	2
#define NUM_BIS_PER_SUBGROUP	2
#define NUM_BROAD_INFO	4

#define NUM_CONN_REPORT    2

struct pts_lea_role {
	/*
	 * call_gateway
	 * volume_controller
	 * microphone_controller
	 * media_device
	 * unicast_client
	 * broadcast_assistant
	 */
	uint32_t num_master_conn : 3;	/* as a master, range: [0: 7] */

	/*
	 * call_terminal
	 * volume_renderer
	 * microphone_device
	 * media_controller
	 * unicast_server
	 * scan_delegator
	 * broadcast_sink
	 */
	uint32_t num_slave_conn : 3;	/* as a slave, range: [0: 7] */

	/* if BR coexists */
	uint32_t br : 1;

	/* if support encryption as slave */
	uint32_t encryption : 1;
	/*
	 * Authenticated Secure Connections and 128-bit key which depends
	 * on encryption.
	 */
	uint32_t secure : 1;

	/* call */
	uint32_t call_gateway : 1;
	uint32_t call_terminal: 1;

	/* volume */
	uint32_t volume_controller : 1;
	uint32_t volume_renderer : 1;

	/* microphone */
	uint32_t microphone_controller : 1;
	uint32_t microphone_device : 1;

	/* media */
	uint32_t media_controller : 1;
	uint32_t media_device : 1;

	/* unicast stream */
	uint32_t unicast_client : 1;
	uint32_t unicast_server : 1;

	/* group */
	uint32_t set_coordinator : 1;
	uint32_t set_member : 1;

	/* only works for set_member */
	uint8_t set_size;
	uint8_t set_rank;
	uint8_t set_sirk[16];	/* depends on sirk_enabled */

	/* if set_sirk is enabled  */
	uint32_t sirk_enabled : 1;
	/* if set_sirk is encrypted (otherwise plain) */
	uint32_t sirk_encrypted : 1;

	/* broadcast */
	uint32_t broadcast_assistant : 1;
	uint32_t scan_delegator : 1;
	uint32_t broadcast_source : 1;
	uint32_t broadcast_sink : 1;

	/* if support encryption as master */
	uint32_t master_encryption : 1;

	uint8_t initial_volume;
	uint8_t volume_step;
	uint8_t volume_persisted : 1;
	uint8_t volume_muted : 1;

	/* Gaming audio configuration*/
	uint32_t gmas_client : 1;
	uint32_t gmas_server : 1;
	struct bt_gaming_audio_config gmas_config;
};

/* helper for struct bt_audio_capabilities */
struct pts_audio_capabilities_2 {
	uint16_t handle;	/* for client to distinguish different server */
	uint8_t source_cap_num;
	uint8_t sink_cap_num;

	uint16_t source_available_contexts;
	uint16_t source_supported_contexts;
	uint32_t source_locations;

	uint16_t sink_available_contexts;
	uint16_t sink_supported_contexts;
	uint32_t sink_locations;

	/* source cap first if any, followed by sink cap */
	struct bt_audio_capability cap[2];
};

typedef struct {
	struct bt_conn *conn;
	bt_addr_le_t peer_addr;
	struct bt_conn_cb conn_cbs;
	struct btsrv_pts_conn_cb *report[NUM_CONN_REPORT];
	uint8_t sec_level;
	uint8_t state;
	uint32_t adv_enable : 1;
	uint32_t scan_enable : 1;
	uint32_t resume_adv : 1;
	uint32_t resume_scan : 1;
	uint32_t is_master : 1;
} btsrv_pts_conn_le_t;

static btsrv_pts_conn_le_t s_conn_le_ctx;

extern struct pts_bap_context_t s_ctx;

static void pts_le_addr_output(char * str, bt_addr_le_t * addr)
{
	if (str) {
		bt_printf("%s:",str);
	}
	bt_printf("%02x%02x%02x%02x%02x%02x\n",
				addr->a.val[5],addr->a.val[4],addr->a.val[3],
				addr->a.val[2],addr->a.val[1],addr->a.val[0]);
}

static int pts_conn_le_audio_prepare(struct bt_conn *conn, uint8_t operation)
{
	int ret = 0;

	/* take care of disconnection */
	if (!conn) {
		BT_LOG_WRN("no conn");
		return -ENODEV;
	}

	if (operation == 0) {
		if (s_conn_le_ctx.is_master) {
			ret = bt_conn_set_security(conn, s_conn_le_ctx.sec_level);
		}
		return ret;
	}

	BT_LOG_DBG("state:%d,op:%d\n", s_conn_le_ctx.state, operation);

	if (s_conn_le_ctx.state == operation) {
		return 0;
	}

	switch (operation) {
	case BTSRV_AUDIO_EXCHG_MTU:
		ret = btsrv_audio_server_operation(conn, BTSRV_AUDIO_EXCHG_MTU, NULL);
		BT_LOG_DBG("op err:%d\n", ret);
		break;

	case BTSRV_AUDIO_DISCOVER_GATT:
		ret = btsrv_audio_server_operation(conn, BTSRV_AUDIO_DISCOVER_GATT, NULL);
		BT_LOG_DBG("op err:%d\n", ret);
		break;

	default:
		break;
	}

	s_conn_le_ctx.state = operation;
	return ret;
}

static uint8_t pts_conn_le_next_op(uint8_t state)
{
	switch (state)
	{
		case BTSRV_AUDIO_DISCOVER_PACS:
		{
			//return BTSRV_AUDIO_READ_PACS;
		}

		default:
			break;
	}
	return 0xFF;
}

extern bt_status_t btsrv_audio_process(btsrv_message_id_t id, uint8_t* data, uint8_t len);
static bt_status_t pts_conn_le_audio_process(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	if (id == BTSRV_MSG_ID_LEA_PREPARE) {
		uint8_t op = 0;
		if (s_conn_le_ctx.state) {
			op = pts_conn_le_next_op(s_conn_le_ctx.state);
		}
		pts_conn_le_audio_prepare((struct bt_conn *)data, op);
		return 0;
	}
	return btsrv_audio_process(id, data, len);
}

static void pts_le_audio_callback(btsrv_audio_event_e event, void *data, int size)
{
	BT_LOG_DBG("%d", event);

	switch (event) {
	case BTSRV_CIS_CONNECTED:
		break;
	case BTSRV_CIS_DISCONNECTED:
		break;

	/* PACS */
	case BTSRV_PACS_CAPS:
		break;
	/* CIS */
	case BTSRV_CIS_PARAMS:
		break;

	/* TBS */
	case BTSRV_TBS_INCOMING:
		break;
	case BTSRV_TBS_DIALING:
		break;
	case BTSRV_TBS_ALERTING:
		break;
	case BTSRV_TBS_ACTIVE:
		break;
	case BTSRV_TBS_LOCALLY_HELD:
		break;
	case BTSRV_TBS_REMOTELY_HELD:
		break;
	case BTSRV_TBS_HELD:
		break;
	case BTSRV_TBS_ENDED:
		break;

	/* VCS */
	case BTSRV_VCS_UP:
		break;
	case BTSRV_VCS_DOWN:
		break;
	case BTSRV_VCS_VALUE:
		break;
	case BTSRV_VCS_MUTE:
		break;
	case BTSRV_VCS_UNMUTE:
		break;
	case BTSRV_VCS_UNMUTE_UP:
		break;
	case BTSRV_VCS_UNMUTE_DOWN:
		break;
	case BTSRV_VCS_CLIENT_CONNECTED:
		break;
	case BTSRV_VCS_CLIENT_UP:
		break;
	case BTSRV_VCS_CLIENT_DOWN:
		break;
	case BTSRV_VCS_CLIENT_VALUE:
		break;
	case BTSRV_VCS_CLIENT_MUTE:
		break;
	case BTSRV_VCS_CLIENT_UNMUTE:
		break;
	case BTSRV_VCS_CLIENT_UNMUTE_UP:
		break;
	case BTSRV_VCS_CLIENT_UNMUTE_DOWN:
		break;

	/* MICS */
	case BTSRV_MICS_MUTE:
		break;
	case BTSRV_MICS_UNMUTE:
		break;
	case BTSRV_MICS_CLIENT_CONNECTED:
		break;
	case BTSRV_MICS_GAIN_VALUE:
		break;
	case BTSRV_MICS_CLIENT_MUTE:
		break;
	case BTSRV_MICS_CLIENT_UNMUTE:
		break;
	case BTSRV_MICS_CLIENT_GAIN_VALUE:
		break;

	/* MCS */
	case BTSRV_MCS_SERVER_PLAY:
		break;
	case BTSRV_MCS_SERVER_PAUSE:
		break;
	case BTSRV_MCS_SERVER_STOP:
		break;
	case BTSRV_MCS_CONNECTED:
		break;
	case BTSRV_MCS_PLAY:
		break;
	case BTSRV_MCS_PAUSE:
		break;
	case BTSRV_MCS_STOP:
		break;
	case BTSRV_SUPPORT_LEAUDIO:
		*((int*)data) =  1;
		break;

	/* broadcast source */
	case BTSRV_BROAD_SRC_CONFIG:
		break;
	case BTSRV_BROAD_SRC_ENABLE:
		break;
	case BTSRV_BROAD_SRC_UPDATE:
		break;
	case BTSRV_BROAD_SRC_DISABLE:
		break;
	case BTSRV_BROAD_SRC_RELEASE:
		break;
	case BTSRV_BROAD_SRC_SENDDATA_EMPTY:
		break;

	/* broadcast sink */
	case BTSRV_BROAD_SINK_CONFIG:
		break;
	case BTSRV_BROAD_SINK_ENABLE:
		break;
	case BTSRV_BROAD_SINK_UPDATE:
		break;
	case BTSRV_BROAD_SINK_DISABLE:
		break;
	case BTSRV_BROAD_SINK_RELEASE:
		break;
	case BTSRV_BROAD_SINK_BASE_CONFIG:
	{
		struct bt_broadcast_base_cfg_info *base_c_info = (struct bt_broadcast_base_cfg_info *)data;
		s_ctx.broadcast_id = base_c_info->broadcast_id;
		s_ctx.bis_indexes = base_c_info->bis_indexes;
		break;
	}

	case BTSRV_BROAD_SINK_SYNC:
	    break;

	default:
		break;
	}

	btsrv_pts_ascs_callback(event, data, size);
}

static int pts_le_audio_init(struct pts_lea_role *role)
{
	struct bt_audio_config c = {0};
	uint32_t num;

	BT_LOG_INF("num_master_conn: %d, num_slave_conn: %d",
		role->num_master_conn, role->num_slave_conn);

	c.num_master_conn = role->num_master_conn;
	c.num_slave_conn = role->num_slave_conn;
	c.br = role->br;
	c.sirk_enabled = role->sirk_enabled;
	c.sirk_encrypted = role->sirk_encrypted;
	if (role->sirk_enabled) {
		bt_mem_cpy(c.set_sirk, role->set_sirk, 16);
	}
	c.volume_step = role->volume_step;

	c.gmas_server = role->gmas_server;
	c.gmas_config = role->gmas_config;//todo add gmas service in gmas test

	if (role->num_master_conn) {
		c.master_encryption = role->master_encryption;

		if (role->broadcast_assistant || role->unicast_client) {
			c.pacs_cli_num = 1;
		}
		if (c.pacs_cli_num == 1) {
			c.pacs_cli_dev_num = role->num_master_conn;
			num = NUM_PACS_CLI_PAC_PER_CONN * role->num_master_conn;
			if (num > 31) {
				BT_LOG_ERR("pacs_cli_pac_num: %d", num);
				return -EINVAL;
			}
			c.pacs_cli_pac_num = num;
			num = NUM_PACS_PAC_PER_CONN * role->num_master_conn;
			if (num > 31) {
				BT_LOG_ERR("pacs_pac_num: %d", num);
				return -EINVAL;
			}
			c.pacs_pac_num = num;
		}
		if (role->set_coordinator) {
			c.cas_cli_num = 1;
			c.cas_cli_dev_num = role->num_master_conn;
		}
		if (role->call_gateway) {
			c.call_srv_num = 1;
		}
		if (role->volume_controller) {
			c.vol_cli_num = 1;
			c.vcs_cli_dev_num = role->num_master_conn;
		}
		if (role->microphone_controller) {
			c.mic_cli_num = 1;
			c.mic_cli_dev_num = role->num_master_conn;
			num = NUM_AICS_CLI_PER_CONN * role->num_master_conn;
			if (num > 31) {
				BT_LOG_ERR("aics cli num: %d", num);
				return -EINVAL;
			}
			c.aics_cli_num = num;
		}
		if (role->media_device) {
			c.media_srv_num = 1;
		}
		if (role->unicast_client) {
			c.uni_cli_num = 1;
			c.uni_cli_dev_num = role->num_master_conn;
			num = NUM_ASCS_CLI_ASE_PER_CONN * role->num_master_conn;
			if (num > 31) {
				BT_LOG_ERR("ascs_cli_ase_num: %d", num);
				return -EINVAL;
			}
			c.ascs_cli_ase_num = num;
		}
		if (role->broadcast_assistant) {
			c.bass_cli_num = 1;
			c.bass_cli_dev_num = role->num_master_conn;
		}
	}

	if (role->num_slave_conn) {
		c.encryption = role->encryption;

		c.pacs_srv_num = 1;
		c.pacs_srv_pac_num = NUM_PACS_SRV_PAC;
		if (role->set_member) {
			c.cas_srv_num = 1;
			c.set_size = role->set_size;
			c.set_rank = role->set_rank;
		}
		if (role->call_terminal) {
			c.call_cli_num = 1;
			c.call_cli_dev_num = role->num_slave_conn;
		}
		if (role->volume_renderer) {
			c.vol_srv_num = 1;
		}
		if (role->microphone_device) {
			c.mic_srv_num = 1;
			c.aics_srv_num = NUM_AICS_SRV;
		}
		if (role->media_controller) {
			c.media_cli_num = 1;
			c.mcs_cli_dev_num = role->num_slave_conn;
		}
		if (role->unicast_server) {
			c.uni_srv_num = 1;
			c.uni_srv_dev_num = role->num_slave_conn;
			num = NUM_ASCS_SRV_ASE_PER_CONN * role->num_slave_conn;
			if (num > 31) {
				BT_LOG_ERR("ascs_srv_ase_num: %d", num);
				return -EINVAL;
			}
			c.ascs_srv_ase_num = num;
		}
		if (role->scan_delegator) {
			c.bass_srv_num = 1;
		}
	}

	num = role->num_master_conn + role->num_slave_conn;

	if (num > 0) {
		c.tmas_cli_num = 1;
		c.tmas_cli_dev_num = num;
	}

	if (role->gmas_client) {
		c.gmas_cli_num = 1;
		c.gmas_cli_dev_num = num;
	}

	num *= NUM_CIS_CHAN_PER_CONN;
	if (num > 31) {
		BT_LOG_ERR("cis_chan_num: %d", num);
		return -EINVAL;
	}
	c.cis_chan_num = num;

#if 1
	if (role->broadcast_source) {
		c.broad_src_num = 1;
		c.broad_src_dev_num = NUM_BROAD_SRC_CONN;
	}
	if (role->broadcast_sink) {
		c.broad_sink_num = 1;
		c.broad_sink_dev_num = NUM_BROAD_SINK_CONN;
	}

	num = c.broad_src_num + c.broad_sink_num;
	if (num > 0) {
		num *= NUM_SUBGROUP_PER_BASE;
		if (num > 31) {
			BT_LOG_ERR("subgroup_num: %d", num);
			return -EINVAL;
		}
		c.broad_subgroup_num = num;

		num *= NUM_BIS_PER_SUBGROUP;
		if (num > 31) {
			BT_LOG_ERR("bis_num: %d", num);
			return -EINVAL;
		}
		c.broad_bis_num = num;

		num = c.broad_src_num + c.broad_sink_num;
		num *= NUM_BIS_CHAN_PER_CONN;
		if (num > 31) {
			BT_LOG_ERR("bis_chan_num: %d", num);
			return -EINVAL;
		}
		c.bis_chan_num = num;
	}

	if (role->broadcast_assistant || role->broadcast_sink) {
		c.broad_info_num = NUM_BROAD_INFO;
	}
#endif

	c.secure = role->secure;

	/*
	 * FIXME: authentication (L3 and L4) depends on OOB and IO,
	 * need to check auth.
	 */
	if (c.encryption) {
		s_conn_le_ctx.sec_level = BT_SECURITY_L2;
	}

	return btif_audio_init(c, pts_le_audio_callback);
}

static int pts_set_lea_name(uint8_t *leaudio_name)
{
	uint8_t len = 0;
	uint8_t *cfg_name = CFG_BLE_AUDIO;

	if (!leaudio_name){
		BT_LOG_ERR("null");
		return -1;
	}

	len = strlen(leaudio_name);
	if (len > (BT_NAME_LEN-1)){
		BT_LOG_ERR("name too long");
		return -1;
	}

	if (len > 0) {
		bt_property_set_factory(cfg_name, leaudio_name, len);
	}
	BT_LOG_INF("%s: %s", cfg_name, leaudio_name);

	return 0;
}

static int pts_le_audio_cap_init(void)
{
	struct pts_audio_capabilities_2 caps;
	struct bt_audio_capability *cap;

	caps.source_cap_num = 1;
	caps.sink_cap_num = 1;

	/* Audio Source */
	cap = &caps.cap[0];
	cap->format = BT_AUDIO_CODEC_LC3;
	cap->channels = BT_AUDIO_CHANNEL_COUNTS_1;
	cap->frames = 1;

	cap->samples = bt_supported_sampling_from_khz(8) |
			bt_supported_sampling_from_khz(16) |
			bt_supported_sampling_from_khz(24) |
			bt_supported_sampling_from_khz(32) |
			bt_supported_sampling_from_khz(48);
	cap->octets_min = 26;
	cap->octets_max = 155;
	cap->durations = bt_supported_frame_durations_from_ms(10, false);
	cap->durations |= bt_supported_frame_durations_from_ms(7, false);

	cap->preferred_contexts = 0x0FEF;
	caps.source_available_contexts = 0x0FEF;
	caps.source_supported_contexts = 0x0FEF;

	caps.source_locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;

	/* Audio Sink */
	cap = &caps.cap[1];
	cap->format = BT_AUDIO_CODEC_LC3;

	cap->channels = BT_AUDIO_CHANNEL_COUNTS_1;
	cap->frames = 1;

	cap->samples = bt_supported_sampling_from_khz(8) |
			bt_supported_sampling_from_khz(16) |
			bt_supported_sampling_from_khz(24) |
			bt_supported_sampling_from_khz(32) |
			bt_supported_sampling_from_khz(48);
	cap->octets_min = 26;
	cap->octets_max = 155;
	cap->durations = bt_supported_frame_durations_from_ms(10, false);
	cap->durations |= bt_supported_frame_durations_from_ms(7, false);

	cap->preferred_contexts = 0x0FEF;
	caps.sink_available_contexts = 0x0FEF;
	caps.sink_supported_contexts = 0x0FEF;

	caps.sink_locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;

	int ret = btif_audio_server_cap_init((struct bt_audio_capabilities *)&caps);
	BT_LOG_INF("ret:%d", ret);
	return ret;
}

static int btsrv_pts_lea_init(void)
{
	struct pts_lea_role role = {0};
	char le_audio_name[16]="\0";
	int ret = 0;

	ret = bt_property_get(CFG_BLE_AUDIO, le_audio_name, sizeof(le_audio_name));
	if (ret < 0) {
		strcpy(le_audio_name, "PTS_LEA");
	}

	pts_set_lea_name(le_audio_name);

	/* master */
	role.num_master_conn = 0;
	role.master_encryption = 1;
	role.unicast_client = 0;
	role.volume_controller = 0;
	role.microphone_controller = 0;
	role.media_device = 0;
	role.set_coordinator = 0;

	/* slave */
	role.num_slave_conn = 1;
	role.unicast_server = 0;
	role.volume_renderer = 0;
	role.microphone_device = 0;
	role.media_controller = 0;
	role.call_terminal = 0;
	role.call_gateway = 0;
	role.set_member = 0;
	role.set_rank = 1;
	role.set_size = 1;
	role.encryption = 1;

	role.volume_step = 1;

	/* broadcast */
	role.broadcast_sink = 1;
	role.broadcast_source = 1;
	role.scan_delegator = 1;

	pts_le_audio_init(&role);

	pts_le_audio_cap_init();

	return ret;
}

static int pts_conn_le_create_acl(size_t argc, char *argv[])
{
	uint8_t tmp[PTS_MAC_ADDR_SIZE] = {0};
	bt_addr_t addr;

	if (argc < 2 && (!bt_addr_le_cmp(&s_conn_le_ctx.peer_addr, BT_ADDR_LE_ANY))) {
		BT_LOG_ERR("use connect 'addr'\n");
		return -1;
	}

	if (s_conn_le_ctx.adv_enable) {
		btif_audio_stop_adv();
		s_conn_le_ctx.adv_enable = 0;
	}
	s_conn_le_ctx.resume_adv = 0;

	if (argc > 1) {
		BT_LOG_INF("addr: %s\n", argv[1]);
		btsrv_pts_utils_str2hex(tmp, argv[1], PTS_MAC_ADDR_SIZE);
		btsrv_pts_utils_bytes_reverse(addr.val, tmp, PTS_MAC_ADDR_SIZE);
		bt_mem_cpy(s_conn_le_ctx.peer_addr.a.val, addr.val, sizeof(addr.val));
		s_conn_le_ctx.peer_addr.type = 0;
	}
	pts_le_addr_output("pts create acl", &s_conn_le_ctx.peer_addr);

	int err = btif_audio_create_connect(&s_conn_le_ctx.peer_addr);
	if (err) {
		BT_LOG_ERR("failed %d\n", err);
		return err;
	}

	s_conn_le_ctx.scan_enable = 1;
	s_conn_le_ctx.resume_scan = 1;
	s_conn_le_ctx.is_master = 1;
	return 0;
}

static int pts_conn_le_acl_disconnect(size_t argc, char *argv[])
{
	int err;

	err = hostif_bt_conn_disconnect(s_conn_le_ctx.conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
	if (err) {
		BT_LOG_INF("Disconnection failed (err %d)\n", err);
	}

	return err;
}

static int pts_conn_le_wait_connect(size_t argc, char *argv[])
{
	s_conn_le_ctx.resume_scan = 0;

	int ret = btif_audio_start_adv();
	if (ret) {
		BT_LOG_ERR("adv start err:%d\n",ret);
		return ret;
	}

	s_conn_le_ctx.adv_enable = 1;
	s_conn_le_ctx.resume_adv = 1;
	return 0;
}

static void pts_connected(struct bt_conn *conn, uint8_t err)
{
	uint8_t idx = 0;
	if (bt_conn_get_type(conn) != BT_CONN_TYPE_LE) {
		return;
	}

	if (0 != err) {
		hostif_bt_le_clear_device(&s_conn_le_ctx.peer_addr);
		BT_LOG_ERR("connected err:%d\n", err);
		if (s_conn_le_ctx.resume_scan) {
			pts_conn_le_create_acl(0, NULL);
		}
		return;
	}

	if (s_conn_le_ctx.conn && conn != s_conn_le_ctx.conn) {
		BT_LOG_ERR("conn not match:%p(%p)\n", s_conn_le_ctx.conn, conn);
		return;
	}

	s_conn_le_ctx.conn = conn;

	if (s_conn_le_ctx.scan_enable) {
		s_conn_le_ctx.scan_enable = 0;
	}

	if (!bt_addr_le_cmp(&s_conn_le_ctx.peer_addr, BT_ADDR_LE_ANY)) {
		bt_addr_le_copy(&s_conn_le_ctx.peer_addr, bt_conn_get_dst(conn));
	}
	pts_le_addr_output("pts conn", &s_conn_le_ctx.peer_addr);

	for (idx = 0; idx < NUM_CONN_REPORT; idx++) {
		if (s_conn_le_ctx.report[idx]) {
			s_conn_le_ctx.report[idx]->connected(conn, err);
		}
	}
}

static void pts_disconnected(struct bt_conn *conn, uint8_t reason)
{
	uint8_t idx = 0;
	if (bt_conn_get_type(conn) != BT_CONN_TYPE_LE) {
		return;
	}

	if (s_conn_le_ctx.conn && s_conn_le_ctx.conn != conn) {
		BT_LOG_ERR("Error conn %p(%p)\n", s_conn_le_ctx.conn, conn);
		return;
	}

	pts_le_addr_output("pts disconn", &s_conn_le_ctx.peer_addr);
	s_conn_le_ctx.conn = NULL;
	s_conn_le_ctx.is_master = 0;
	s_conn_le_ctx.state = 0;

	if (!s_conn_le_ctx.adv_enable && s_conn_le_ctx.resume_adv) {
		pts_conn_le_wait_connect(0, NULL);
	}

	if (s_conn_le_ctx.resume_scan) {
		//pts_conn_le_create_acl(0, NULL);
	}

	for (idx = 0; idx < NUM_CONN_REPORT; idx++) {
		if (s_conn_le_ctx.report[idx]) {
			s_conn_le_ctx.report[idx]->disconnected(conn, reason);
		}
	}

}

static void pts_security_changed(struct bt_conn *conn, bt_security_t level, enum bt_security_err err)
{
	BT_LOG_INF("SC change:%d,err:%d\n", level, err);
	if (BT_GAP_CONN_TYPE_BR != hostif_bt_conn_get_type(conn))
		pts_conn_le_audio_prepare(conn, BTSRV_AUDIO_EXCHG_MTU);
}

static void pts_conn_le_init(void)
{
	struct bt_le_adv_param param = {0};
	struct bt_conn_le_create_param le_create_param = {0};
	struct bt_le_conn_param le_conn_param = {0};

	param.id = BT_ID_PUBLIC;
	param.interval_min = BT_GAP_ADV_FAST_INT_MIN_2;
	param.interval_max = BT_GAP_ADV_FAST_INT_MAX_2;
	param.options = (BT_LE_ADV_OPT_CONNECTABLE | BT_LE_ADV_OPT_USE_NAME);
	param.options = BT_LE_ADV_OPT_CONNECTABLE | BT_LE_ADV_OPT_USE_IDENTITY;
#if CONFIG_BT_EXT_ADV
	param.options |= BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_NO_2M;
	param.sid = BT_EXT_ADV_SID_UNICAST;
#endif

	btif_audio_adv_param_init(&param);

	le_create_param.options = BT_CONN_LE_OPT_NONE;
	le_create_param.interval = BT_GAP_SCAN_FAST_INTERVAL;
	le_create_param.window = BT_GAP_SCAN_FAST_WINDOW;
	le_create_param.interval_coded = 0;
	le_create_param.window_coded = 0;
	le_create_param.timeout = 0;

	btif_audio_conn_create_param_init(&le_create_param);

	le_conn_param.interval_min = 8;
	le_conn_param.interval_max = 8;
	le_conn_param.latency = 0;
	le_conn_param.timeout = 1000;

	btif_audio_conn_param_init(&le_conn_param);

	s_conn_le_ctx.conn_cbs.connected = pts_connected;
	s_conn_le_ctx.conn_cbs.disconnected = pts_disconnected;
	s_conn_le_ctx.conn_cbs.security_changed = pts_security_changed;
	hostif_bt_conn_cb_register(&s_conn_le_ctx.conn_cbs);
}
int btsrv_pts_conn_le_service_callback(btsrv_base_event_t event, void *param)
{
	int ret = 0;
	BT_LOG_INF("[BTSRV][PTS][LE]EVT: 0x%x 0x%x",event, param);
	switch (event) {
	case BTSRV_BASE_EVENT_READY:
		ret |= btsrv_message_handler_register(BTSRV_MSG_MODULE_LEA, &pts_conn_le_audio_process);
		ret |= btsrv_pts_lea_init();
		pts_conn_le_init();
		break;
	default:
		break;
	}

	return ret;
}

int btsrv_pts_conn_le_stack_config(btsrv_base_init_param_t *param)
{
	return 0;
}

int btsrv_pts_conn_le_stop_adv(void)
{
	if (!s_conn_le_ctx.adv_enable) {
		return 0;
	}

	int ret = btif_audio_stop_adv();
	if (ret) {
		BT_LOG_ERR("adv stop err:%d\n",ret);
		return ret;
	}

	s_conn_le_ctx.adv_enable = 0;
	s_conn_le_ctx.resume_adv = 0;
	return 0;
}


int btsrv_pts_conn_le_register_report(struct btsrv_pts_conn_cb *cb)
{
	uint8_t idx = 0;
	if (!cb || s_conn_le_ctx.conn) {
		BT_LOG_ERR("cannot register,cb:%p,conn:%p\n", cb, s_conn_le_ctx.conn);
		return -1;
	}

	for (idx = 0; idx < NUM_CONN_REPORT; idx++) {
		if (s_conn_le_ctx.report[idx] == NULL) {
			s_conn_le_ctx.report[idx] = cb;
			return 0;
		}
	}
	BT_LOG_ERR("no report cbs\n");
	return -1;
}

int btsrv_pts_conn_le_unregister_report(struct btsrv_pts_conn_cb *cb)
{
	uint8_t idx = 0;
	if (!cb || s_conn_le_ctx.conn) {
		BT_LOG_ERR("cannot unregister,cb:%p,conn:%p\n", cb, s_conn_le_ctx.conn);
		return -1;
	}

	for (idx = 0; idx < NUM_CONN_REPORT; idx++) {
		if (s_conn_le_ctx.report[idx] == cb) {
			s_conn_le_ctx.report[idx] = NULL;
			return 0;
		}
	}
	BT_LOG_ERR("cannot find\n");
	return -1;
}


void * btsrv_pts_conn_le_get_conn(void)
{
	return s_conn_le_ctx.conn;
}

static btsrv_pts_subcmd_t s_btsrv_pts_conn_le_cmds[] = {
	{"connect", pts_conn_le_create_acl},
	{"disconnect", pts_conn_le_acl_disconnect},
	{"adv", pts_conn_le_wait_connect},
};

int btsrv_pts_conn_le_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid cmd\n");
		return -1;
	}
	char *cmd = argv[1];

	int num = sizeof(s_btsrv_pts_conn_le_cmds)/sizeof(s_btsrv_pts_conn_le_cmds[0]);
	uint32_t idx = 0;

	for (idx = 0; idx < num; idx++) {
		if (s_btsrv_pts_conn_le_cmds[idx].name && s_btsrv_pts_conn_le_cmds[idx].handler
			&& (!strcmp(cmd, s_btsrv_pts_conn_le_cmds[idx].name))) {
			s_btsrv_pts_conn_le_cmds[idx].handler(argc -1, &argv[1]);
			BT_LOG_INF("cmd:%s, num:%d,idx:%d\n", cmd, num, idx);
			break;
		}
	}

	return 0;
}

