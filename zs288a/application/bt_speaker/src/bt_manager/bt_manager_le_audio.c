/*
 * Copyright (c) 2021 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <bt_manager_internal.h>

#define CFG_BT_LEA_PEER_ADDR                 "BT_LEA_PEER"

const char sirk_priv_pre[4]={0xcd, 0xcc, 0x72, 0xdd};   
const char sirk_publ_pre[4]={0xaa, 0xbb, 0xcc, 0xdd};  

/*
 * BT Audio state
 *
 * UNKNOWN -> INITED: init()
 * INITED -> STARTED: start()
 * INITED -> UNKNOWN: exit()
 * STARTED -> STOPPING: stop() and return -EINPROGRESS
 * STARTED -> STOPPED: stop() and return 0 (success)
 * STOPPING -> STOPPED: stopped event
 * STOPPED -> STARTED: start()
 * STOPPED -> UNKNOWN: exit()
 */
/* BT Audio is uninitialized */
#define BT_AUDIO_STATE_UNKNOWN	0
/* BT Audio is initialized, could enter unknown/started state */
#define BT_AUDIO_STATE_INITED	1
/* BT Audio is started, could enter stopping/stopped state */
#define BT_AUDIO_STATE_STARTED	2
/* BT Audio is stopping, could enter stopped state only */
#define BT_AUDIO_STATE_STOPPING	3
/* BT Audio is stopped, could enter started/unknown state */
#define BT_AUDIO_STATE_STOPPED	4


struct le_audio_runtime {
	uint8_t le_audio_state;

	uint8_t le_audio_init : 1;
	uint8_t le_audio_start : 1;
	uint8_t le_audio_pause : 1;

	uint8_t le_audio_source_prefered_qos : 1;
	uint8_t le_audio_sink_prefered_qos : 1;

	uint8_t le_audio_adv_by_TDM : 1;
	uint8_t le_audio_connected : 1;
	uint8_t le_audio_is_foreground_dev : 1;
	
	uint8_t le_audio_adv_enable;

	/* default preferred qos for all servers */
	struct bt_audio_preferred_qos_default source_qos;
	struct bt_audio_preferred_qos_default sink_qos;


	/*
	 * In order to support stop() and stopped event model.
	 *
	 * WARNNING: We only take care of some cases, it could be kind
	 * of complicated if we take care of all cases. So please be
	 * careful and make sure the application layer is simple enough.
	 *
	 * Because the stop process of LE Audio will be divided into 2
	 * parts if there are connections. part 1 is stop() and it will
	 * return -EINPROGRESS to indicate part 2 is existed, part 2 is
	 * stopped event which will handle exit() and so on if necessary.
	 *
	 * case 1: stop() and success, exit(), init(), start()
	 *         simple case, no pending_xxx bit is used.
	 *
	 * case 2: stop() and pending, start()
	 *         pending_start bit is set, it will be handled
	 *         in stopped event.
	 *
	 * case 3: stop() and pending, exit(), init(), start()
	 *         pending_exit, pending_init and pending_start
	 *         are set, le_audio_role will be updated in
	 *         init(), it will be handled in stopped_event.
	 */
	uint8_t le_audio_pending_exit : 1;
	uint8_t le_audio_pending_init : 1;
	uint8_t le_audio_pending_start : 1;
	/* NOTE: append more bits it necessary */
	uint8_t le_audio_pending_caps : 1;
	uint8_t le_audio_pending_adv_param : 1;

	struct bt_audio_role le_audio_role;
	struct bt_le_conn_param le_audio_conn_param;
	struct bt_le_adv_param le_audio_adv_param;
	bt_addr_le_t le_audio_adv_peer;
	/* FIXME: support other number of capability, 2 is enough for now */
	struct bt_audio_capabilities_2 caps;
};

static struct le_audio_runtime le_audio;



struct le_audio_runtime *le_audio_get_context(void)
{
	return &le_audio;
}


static void bt_manager_le_audio_callback(btsrv_audio_event_e event,
				void *data, int size);

static void _bt_manager_le_audio_stopped_event(void);


/* FIXME: move to Kconfig or any better way? */
#define NUM_PACS_CLI_PAC_PER_CONN	2
#define NUM_PACS_PAC_PER_CONN	4
#define NUM_ASCS_CLI_ASE_PER_CONN	2
#define NUM_PACS_SRV_PAC	2
#define NUM_ASCS_SRV_ASE_PER_CONN	3
#define NUM_CIS_CHAN_PER_CONN	2
#define NUM_AICS_SRV	1
#define NUM_AICS_CLI_PER_CONN	1

// TODO: broadcast source/sink ...
#define NUM_BROAD_SRC_CONN	1	// TODO: rename???
#define NUM_BROAD_SINK_CONN	1	// TODO: rename???
#define NUM_BIS_CHAN_PER_CONN	2
#define NUM_SUBGROUP_PER_BASE	2
#define NUM_BIS_PER_SUBGROUP	2
#define NUM_BROAD_INFO	4



/* check if all channels have the same handle. */
static bool check_valid(struct bt_audio_chan **chans, uint8_t num_chans)
{
	uint16_t handle;
	uint8_t i;

	if (!chans || !num_chans || !chans[0]) {
		return false;
	}

	if (num_chans == 1) {
		return true;
	}

	handle = chans[0]->handle;
	for (i = 1; i < num_chans; i++) {
		if (!chans[i] || (handle != chans[i]->handle)) {
			return false;
		}
	}

	return true;
}

/*
 * check if the direction is valid.
 *
 * NOTICE: no need to check direction for BR Audio yet!
 */
static bool check_direction(struct bt_audio_chan **chans, uint8_t num_chans,
				bool source_stream)
{
	struct bt_audio_chan *chan;
	uint8_t i, role, dir;

	role = bt_manager_audio_get_role(chans[0]->handle);
	if (role == BT_ROLE_MASTER) {
		if (source_stream) {
			dir = BT_AUDIO_DIR_SINK;
		} else {
			dir = BT_AUDIO_DIR_SOURCE;
		}
	} else if (role == BT_ROLE_SLAVE) {
		if (source_stream) {
			dir = BT_AUDIO_DIR_SOURCE;
		} else {
			dir = BT_AUDIO_DIR_SINK;
		}
	} else {
		return false;
	}

	for (i = 0; i < num_chans; i++) {
		chan = chans[i];
		if (bt_manager_umr_stream_dir(chan->handle, chan->id) != dir) {
			return false;
		}
	}

	return true;
}



static uint8_t lea_volume_to_local_volume(uint8_t lea_volume)
{
	uint8_t  local_vol = 0;
	uint8_t  max_volume = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_LE_MUSIC);

	if (lea_volume == 0) {
		local_vol = 0;
	} else if (lea_volume >= 0xff) {
		local_vol = max_volume;
	} else {
		local_vol = (lea_volume + 1) * max_volume / 0x100;
		if (local_vol == 0) {
			local_vol = 1;
		}
	}
	SYS_LOG_INF("%d -> %d", lea_volume, local_vol);
	
	return local_vol;
}


static void le_audio_volume_init(struct bt_audio_config *config)
{
	int vol;

	if (!config->vol_srv_num) {
		return;
	}

	vol = bt_manager_aal_get_volume(BT_AUDIO_STREAM_LE_MUSIC);
	if (vol < 0) {
		SYS_LOG_ERR("vol: %d", vol);
	}

	uint8_t max_volume = bt_manager_aal_get_max_volume(BT_AUDIO_STREAM_LE_MUSIC);
	if (max_volume <= 0) {
		SYS_LOG_ERR("vol: %d", max_volume);
		max_volume = 16;
	}

	config->volume_step = ((uint32_t)((uint8_t)0xff + max_volume -1))/max_volume;

	config->initial_volume = vol * config->volume_step;
	
	SYS_LOG_INF("volume_step %d initial_volume %d", config->volume_step, config->initial_volume);
}


static int _bt_manager_le_audio_init(struct bt_audio_role *role)
{
	struct bt_audio_config c = {0};
	uint32_t num;

	if (!role) {
		return -EINVAL;
	}

	SYS_LOG_INF("num_master_conn: %d, num_slave_conn: %d",
		role->num_master_conn, role->num_slave_conn);

	c.num_master_conn = role->num_master_conn;
	c.num_slave_conn = role->num_slave_conn;
	c.br = role->br;
	c.remote_keys = role->remote_keys;
	c.test_addr = role->test_addr;
	c.master_latency = role->master_latency;
	c.sirk_enabled = role->sirk_enabled;
	c.sirk_encrypted = role->sirk_encrypted;
	if (role->sirk_enabled) {
		memcpy(c.set_sirk, role->set_sirk, 16);
	}

	/* disable remote_keys in test_addr case */
	if (role->test_addr) {
		c.remote_keys = 0;
	}

	c.relay = role->relay;
	c.disable_name_match = role->disable_name_match;

	if (role->num_master_conn) {
		c.master_encryption = role->master_encryption;

		if (role->broadcast_assistant || role->unicast_client) {
			c.pacs_cli_num = 1;
		}
		if (c.pacs_cli_num == 1) {
			c.pacs_cli_dev_num = role->num_master_conn;
			num = NUM_PACS_CLI_PAC_PER_CONN * role->num_master_conn;
			if (num > 31) {
				SYS_LOG_ERR("pacs_cli_pac_num: %d", num);
				return -EINVAL;
			}
			c.pacs_cli_pac_num = num;
			num = NUM_PACS_PAC_PER_CONN * role->num_master_conn;
			if (num > 31) {
				SYS_LOG_ERR("pacs_pac_num: %d", num);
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
				SYS_LOG_ERR("aics cli num: %d", num);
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
				SYS_LOG_ERR("ascs_cli_ase_num: %d", num);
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
				SYS_LOG_ERR("ascs_srv_ase_num: %d", num);
				return -EINVAL;
			}
			c.ascs_srv_ase_num = num;
		}
		if (role->scan_delegator) {
			c.bass_srv_num = 1;
		}
	}else if(role->broadcast_sink){
		c.pacs_srv_num = 1;
		c.pacs_srv_pac_num = NUM_PACS_SRV_PAC;
	}

	num = role->num_master_conn + role->num_slave_conn;

	if (num > 0) {
		c.tmas_cli_num = 1;
		c.tmas_cli_dev_num = num;
	}

	num *= NUM_CIS_CHAN_PER_CONN;
	if (num > 31) {
		SYS_LOG_ERR("cis_chan_num: %d", num);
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
			SYS_LOG_ERR("subgroup_num: %d", num);
			return -EINVAL;
		}
		c.broad_subgroup_num = num;

		num *= NUM_BIS_PER_SUBGROUP;
		if (num > 31) {
			SYS_LOG_ERR("bis_num: %d", num);
			return -EINVAL;
		}
		c.broad_bis_num = num;

		num = c.broad_src_num + c.broad_sink_num;
		num *= NUM_BIS_CHAN_PER_CONN;
		if (num > 31) {
			SYS_LOG_ERR("bis_chan_num: %d", num);
			return -EINVAL;
		}
		c.bis_chan_num = num;
	}

	if (role->broadcast_assistant || role->broadcast_sink) {
		c.broad_info_num = NUM_BROAD_INFO;
	}
#endif

	c.secure = role->secure;

	c.adv_enable_when_disconnect = role->adv_enable_when_disconnect;
	le_audio_volume_init(&c);

	return btif_audio_init(c, bt_manager_le_audio_callback);
}






static void bt_manager_le_audio_callback(btsrv_audio_event_e event,
				void *data, int size)
{
	struct bt_volume_report rep;
	SYS_LOG_DBG("%d", event);

	switch (event) {
	case BTSRV_ACL_CONNECTED:
		bt_manager_audio_conn_event(BTEV_CONNECTED, data, size);
		break;
	case BTSRV_ACL_DISCONNECTED:
		bt_manager_audio_conn_event(BTEV_DISCONNECTED, data, size);
		break;
	case BTSRV_CIS_CONNECTED:
		bt_manager_audio_conn_event(BTEV_AUDIO_CONNECTED, data, size);
		break;
	case BTSRV_CIS_DISCONNECTED:
		bt_manager_audio_conn_event(BTEV_AUDIO_DISCONNECTED, data, size);
		break;
	case BTSRV_AUDIO_STOPPED:
		_bt_manager_le_audio_stopped_event();
		break;
	case BTSRV_ASCS_CONNECT:
		bt_manager_audio_conn_event(BTEV_AUDIO_ASCS_CONNECTION, data, size);
		break;
	case BTSRV_ASCS_DISCONNECT:
		bt_manager_audio_conn_event(BTEV_AUDIO_ASCS_DISCONNECTION, data, size);
		break;
		
	/* ASCS */
	case BTSRV_ASCS_CONFIG_CODEC:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_CODEC, data, size);
		break;
	case BTSRV_ASCS_PREFER_QOS:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_PREFER_QOS, data, size);
		break;
	case BTSRV_ASCS_CONFIG_QOS:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_CONFIG_QOS, data, size);
		break;
	case BTSRV_ASCS_ENABLE:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_ENABLE, data, size);
		break;
	case BTSRV_ASCS_DISABLE:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_DISABLE, data, size);
		break;
	case BTSRV_ASCS_UPDATE:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_UPDATE, data, size);
		break;
	case BTSRV_ASCS_RECV_START:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_START, data, size);
		break;
	case BTSRV_ASCS_RECV_STOP:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_STOP, data, size);
		break;
	case BTSRV_ASCS_RELEASE:
		bt_manager_audio_stream_event(BTEV_AUDIO_STREAM_RELEASE, data, size);
		break;
	case BTSRV_ASCS_ASES:
		bt_manager_audio_stream_event(BTEV_AUDIO_DISCOVER_ENDPOINTS, data, size);
		break;
	/* PACS */
	case BTSRV_PACS_CAPS:
		bt_manager_audio_stream_event(BTEV_AUDIO_DISCOVER_CAPABILITY, data, size);
		break;
	/* CIS */
	case BTSRV_CIS_PARAMS:
		bt_manager_audio_stream_event(BTEV_AUDIO_PARAMS, data, size);
		break;

	/* TBS */
	case BTSRV_TBS_INCOMING:
		bt_manager_call_event(BTEV_CALL_INCOMING, data, size);
		break;
	case BTSRV_TBS_DIALING:
		bt_manager_call_event(BTEV_CALL_DIALING, data, size);
		break;
	case BTSRV_TBS_ALERTING:
		bt_manager_call_event(BTEV_CALL_ALERTING, data, size);
		break;
	case BTSRV_TBS_ACTIVE:
		bt_manager_call_event(BTEV_CALL_ACTIVE, data, size);
		break;
	case BTSRV_TBS_LOCALLY_HELD:
		bt_manager_call_event(BTEV_CALL_LOCALLY_HELD, data, size);
		break;
	case BTSRV_TBS_REMOTELY_HELD:
		bt_manager_call_event(BTEV_CALL_REMOTELY_HELD, data, size);
		break;
	case BTSRV_TBS_HELD:
		bt_manager_call_event(BTEV_CALL_HELD, data, size);
		break;
	case BTSRV_TBS_ENDED:
		bt_manager_call_event(BTEV_CALL_ENDED, data, size);
		break;

	/* VCS */
	case BTSRV_VCS_UP:
	case BTSRV_VCS_DOWN:
	case BTSRV_VCS_VALUE:{		
		memcpy(&rep, data, sizeof(struct bt_volume_report));
		rep.value =  lea_volume_to_local_volume(rep.value);
		rep.from_phone = 1;		
		bt_manager_volume_event(BTEV_VOLUME_VALUE, &rep, sizeof(struct bt_volume_report));
	}
		break;
	case BTSRV_VCS_MUTE:
		bt_manager_volume_event(BTEV_VOLUME_MUTE, data, size);
		break;
	case BTSRV_VCS_UNMUTE:
		bt_manager_volume_event(BTEV_VOLUME_UNMUTE, data, size);
		break;
	case BTSRV_VCS_UNMUTE_UP:
		bt_manager_volume_event(BTEV_VOLUME_VALUE, data, size);
		break;
	case BTSRV_VCS_UNMUTE_DOWN:
		bt_manager_volume_event(BTEV_VOLUME_VALUE, data, size);
		break;
	case BTSRV_VCS_CLIENT_CONNECTED:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_CONNECTED, data, size);
		break;
	case BTSRV_VCS_CLIENT_UP:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_UP, data, size);
		break;
	case BTSRV_VCS_CLIENT_DOWN:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_DOWN, data, size);
		break;
	case BTSRV_VCS_CLIENT_VALUE:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_VALUE, data, size);
		break;
	case BTSRV_VCS_CLIENT_MUTE:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_MUTE, data, size);
		break;
	case BTSRV_VCS_CLIENT_UNMUTE:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_UNMUTE, data, size);
		break;
	case BTSRV_VCS_CLIENT_UNMUTE_UP:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_UNMUTE_UP, data, size);
		break;
	case BTSRV_VCS_CLIENT_UNMUTE_DOWN:
		bt_manager_volume_event(BTEV_VOLUME_CLIENT_UNMUTE_DOWN, data, size);
		break;

	/* MICS */
	case BTSRV_MICS_MUTE:
		bt_manager_mic_event(BTEV_MIC_MUTE, data, size);
		break;
	case BTSRV_MICS_UNMUTE:
		bt_manager_mic_event(BTEV_MIC_UNMUTE, data, size);
		break;
	case BTSRV_MICS_CLIENT_CONNECTED:
		bt_manager_mic_event(BTEV_MIC_CLIENT_CONNECTED, data, size);
	case BTSRV_MICS_GAIN_VALUE:
		bt_manager_mic_event(BTEV_MIC_GAIN_VALUE, data, size);
		break;
	case BTSRV_MICS_CLIENT_MUTE:
		bt_manager_mic_event(BTEV_MIC_CLIENT_MUTE, data, size);
		break;
	case BTSRV_MICS_CLIENT_UNMUTE:
		bt_manager_mic_event(BTEV_MIC_CLIENT_UNMUTE, data, size);
		break;
	case BTSRV_MICS_CLIENT_GAIN_VALUE:
		bt_manager_mic_event(BTEV_MIC_CLIENT_GAIN_VALUE, data, size);
		break;

	/* MCS */
	case BTSRV_MCS_SERVER_PLAY:
		bt_manager_media_event(BTEV_MEDIA_SERVER_PLAY, data, size);
		break;
	case BTSRV_MCS_SERVER_PAUSE:
		bt_manager_media_event(BTEV_MEDIA_SERVER_PAUSE, data, size);
		break;
	case BTSRV_MCS_SERVER_STOP:
		bt_manager_media_event(BTEV_MEDIA_SERVER_STOP, data, size);
		break;
	case BTSRV_MCS_SERVER_FAST_REWIND:
		bt_manager_media_event(BTEV_MEDIA_SERVER_FAST_REWIND, data, size);
		break;
	case BTSRV_MCS_SERVER_FAST_FORWARD:
		bt_manager_media_event(BTEV_MEDIA_SERVER_FAST_FORWARD, data, size);
		break;
	case BTSRV_MCS_SERVER_NEXT_TRACK:
		bt_manager_media_event(BTEV_MEDIA_SERVER_NEXT_TRACK, data, size);
		break;
	case BTSRV_MCS_SERVER_PREV_TRACK:
		bt_manager_media_event(BTEV_MEDIA_SERVER_PREV_TRACK, data, size);
		break;
	case BTSRV_MCS_PLAY:
		bt_manager_media_event(BTEV_MEDIA_PLAY, data, size);
		break;
	case BTSRV_MCS_PAUSE:
		bt_manager_media_event(BTEV_MEDIA_PAUSE, data, size);
		break;
	case BTSRV_MCS_STOP:
		bt_manager_media_event(BTEV_MEDIA_STOP, data, size);
		break;
	case BTSRV_SUPPORT_LEAUDIO:
		*((int*)data) =  bt_manager_audio_support_leaudio();
		break;

	/*
	 * Broadcast Audio
	 */
	/* broadcast source */
	case BTSRV_BROAD_SRC_ADV_START:
		bt_manager_broadcast_event(BTEV_BROADCAST_ADV_START, data, size);
		break;
	case BTSRV_BROAD_SRC_ADV_STOP:
		bt_manager_broadcast_event(BTEV_BROADCAST_ADV_STOP, data, size);
		break;
	case BTSRV_BROAD_SRC_ADV_DELETE:
		bt_manager_broadcast_event(BTEV_BROADCAST_ADV_DELETE, data, size);
		break;
	case BTSRV_BROAD_SRC_PA_START:
		bt_manager_broadcast_event(BTEV_BROADCAST_PA_START, data, size);
		break;
	case BTSRV_BROAD_SRC_PA_STOP:
		bt_manager_broadcast_event(BTEV_BROADCAST_PA_STOP, data, size);
		break;
	case BTSRV_BROAD_SRC_PAWR_DATA_REQ:
		bt_manager_broadcast_event(BTEV_BROADCAST_PAWR_DATA_REQ, data, size);
		break;
	case BTSRV_BROAD_SRC_PAWR_RSP_DATA_REPORT:
		bt_manager_broadcast_event(BTEV_BROADCAST_PAWR_RSP_DATA_REPORT, data, size);
		break;
	case BTSRV_BROAD_SRC_CONFIG:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_CONFIG, data, size);
		break;
	case BTSRV_BROAD_SRC_ENABLE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_ENABLE, data, size);
		break;
	case BTSRV_BROAD_SRC_UPDATE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_UPDATE, data, size);
		break;
	case BTSRV_BROAD_SRC_DISABLE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_DISABLE, data, size);
		break;
	case BTSRV_BROAD_SRC_RELEASE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_RELEASE, data, size);
		break;
	case BTSRV_BROAD_SRC_SENDDATA_EMPTY:
	    bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_SENDDATA_EMPTY, data, size);
		break;
	case BTSRV_BROAD_SRC_BIS_PARAMS:
		bt_manager_broadcast_event(BTEV_BROADCAST_SOURCE_ISO_PARAMS, data, size);
		break;	

	/* broadcast sink */
	case BTSRV_BROAD_SINK_SYNC_ESTABLISH:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_ESTABLISH, data, size);
		break;
	case BTSRV_BROAD_SINK_SYNC_PAST_ESTABLISH:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_PAST_ESTABLISH, data, size);
		break;
	case BTSRV_BROAD_SINK_SYNC_DATA_RECV_START:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_DATA_RECV_START, data, size);
		break;
	case BTSRV_BROAD_SINK_SYNC_DATA_RECV_STOP:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_DATA_RECV_STOP, data, size);
		break;
	case BTSRV_BROAD_SINK_SYNC_TERMINATE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_TERMINATE, data, size);
		break;
	case BTSRV_BROAD_SINK_SYNC_PA_REPORT:
		bt_manager_broadcast_event(BTEV_BROADCAST_SYNC_PA_REPORT, data, size);
		break;
	case BTSRV_BROAD_SINK_CONFIG:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_CONFIG, data, size);
		break;
	case BTSRV_BROAD_SINK_ENABLE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_ENABLE, data, size);
		break;
	case BTSRV_BROAD_SINK_UPDATE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_UPDATE, data, size);
		break;
	case BTSRV_BROAD_SINK_DISABLE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_DISABLE, data, size);
		break;
	case BTSRV_BROAD_SINK_RELEASE:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_RELEASE, data, size);
		break;
	case BTSRV_BROAD_SINK_BASE_CONFIG:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_BASE_CONFIG, data, size);
	    break;
	case BTSRV_BROAD_SINK_SYNC:	
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_SYNC, data, size);
	    break;	
	case BTSRV_BROAD_SINK_BIS_PARAMS:
		bt_manager_broadcast_event(BTEV_BROADCAST_SINK_ISO_PARAMS, data, size);
		break;

	/* broadcast assistant */
	case BTSRV_BROAD_ASST_XXX:
		bt_manager_broadcast_event(BTEV_BROADCAST_ASSISTANT_xxx, data, size);
		break;

	/* scan delegator */
	case BTSRV_SCAN_DELE_XXX:
		bt_manager_broadcast_event(BTEV_SCAN_DELEGATOR_xxx, data, size);
		break;

	default:
		break;
	}
}


static void lea_adv_req_start_cb(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();

	SYS_LOG_INF("LEA ADV req start");

	le_audio->le_audio_adv_enable = ADV_STATE_BIT_ENABLE;
	le_audio->le_audio_adv_enable |= ADV_STATE_BIT_UPDATE;
}

static void lea_adv_req_stop_cb(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();

	SYS_LOG_INF("LEA ADV req stop");

	le_audio->le_audio_adv_enable = ADV_STATE_BIT_DISABLE;
	le_audio->le_audio_adv_enable |= ADV_STATE_BIT_UPDATE;
}

static int audio_init(struct bt_audio_role *role)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	int ret;
	
	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		/* FIMXE: clear possible le_audio_pending_start bit? */
		le_audio->le_audio_pending_init = 1;
		memcpy(&le_audio->le_audio_role, role, sizeof(*role));
		SYS_LOG_INF("stopping");
		return 0;
	}

	if (le_audio->le_audio_init) {
		SYS_LOG_WRN("already");
		return -EALREADY;
	}

	ret = _bt_manager_le_audio_init(role);
	if (ret) {
		SYS_LOG_ERR("%d", ret);
		return ret;
	}

	le_audio->le_audio_init = 1;
	le_audio->le_audio_state = BT_AUDIO_STATE_INITED;
	le_audio->le_audio_adv_enable = 0;
	if(role->adv_enable_by_TDM){
		le_audio->le_audio_adv_by_TDM = 1;
		btif_audio_adv_cb_register(lea_adv_req_start_cb, lea_adv_req_stop_cb);
	}
	
	return 0;
}


int bt_manager_lea_init(struct bt_audio_role *role)
{
	int ret;

	if (role == NULL) {
		return -EINVAL;
	}

	os_sched_lock();
	ret = audio_init(role);
	os_sched_unlock();

	return ret;
}

static int audio_exit(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	int ret;

	if (!le_audio->le_audio_init) {
		SYS_LOG_WRN("already");
		return -EALREADY;
	}

	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		le_audio->le_audio_pending_exit = 1;
		/* NOTICE: the latter exit() will clear the former init() */
		le_audio->le_audio_pending_init = 0;
		SYS_LOG_INF("stopping");
		return 0;
	}

	if (le_audio->le_audio_start) {
		SYS_LOG_WRN("not stop");
		return -EINVAL;
	}

	ret = btif_audio_exit();
	if (ret) {
		SYS_LOG_ERR("%d", ret);
		return ret;
	}

	le_audio->le_audio_init = 0;
	le_audio->le_audio_state = BT_AUDIO_STATE_UNKNOWN;

	return 0;
}

int bt_manager_lea_exit(void)
{
	int ret;

	os_sched_lock();
	ret = audio_exit();
	os_sched_unlock();

	return ret;
}


int bt_manager_umr_clear_paired_list(void)
{
	if (!bt_manager_is_ready()){
		return 0;
	}

	bt_addr_le_t peer;
	memset(&peer,0,sizeof(bt_addr_le_t));
	bt_manager_le_audio_save_peer_addr(&peer);

	struct bt_audio_conn *leaudio_conn = find_conn_by_prio(BT_GAP_CONN_TYPE_LE, 0);
	if (leaudio_conn){
		btif_br_disconnect(leaudio_conn->handle);
	}

	SYS_LOG_INF("leaudio clear paired");
	
	return 0;
}



static int audio_start(void)
{
	int ret;
	struct le_audio_runtime * le_audio =le_audio_get_context();

	if (!le_audio->le_audio_init) {
		SYS_LOG_WRN("not init");
		return -EINVAL;
	}

	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		le_audio->le_audio_pending_start = 1;
		SYS_LOG_INF("stopping");
		return 0;
	}

	if (le_audio->le_audio_start) {
		SYS_LOG_WRN("already");
		return -EALREADY;
	}

	ret = btif_audio_start();
	if (ret) {
		SYS_LOG_ERR("%d", ret);
		return ret;
	}

	le_audio->le_audio_start = 1;
	le_audio->le_audio_state = BT_AUDIO_STATE_STARTED;

	return 0;
}

int bt_manager_umr_start(void)
{
	int ret;

	os_sched_lock();
	ret = audio_start();
	os_sched_unlock();

	return ret;
}

static int audio_stop(void)
{
	int ret;
	struct le_audio_runtime * le_audio =le_audio_get_context();

	if (!le_audio->le_audio_init) {
		SYS_LOG_WRN("not init");
		return -EINVAL;
	}

	if (!le_audio->le_audio_start) {
		SYS_LOG_WRN("already");
		return -EALREADY;
	}

	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		le_audio->le_audio_pending_start = 0;
		SYS_LOG_INF("stopping");
		return 0;
	}

	ret = btif_audio_stop();
	if (ret == -EINPROGRESS) {
		le_audio->le_audio_state = BT_AUDIO_STATE_STOPPING;
		SYS_LOG_INF("stopping");
		return ret;
	} else if (ret) {
		SYS_LOG_ERR("%d", ret);
		return ret;
	}

	/*
	 * stop successfully
	 */
	le_audio->le_audio_start = 0;
	/* force to clear puase bits too */
	le_audio->le_audio_pause = 0;
	le_audio->le_audio_state = BT_AUDIO_STATE_STOPPED;

	return 0;
}

int bt_manager_umr_stop(void)
{
	int ret;

	os_sched_lock();
	ret = audio_stop();
	os_sched_unlock();

	return ret;
}

/* NOTE: there is no need to lock the scheduler in this context */
static void _bt_manager_le_audio_stopped_event(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();

	/*
	 * stop successfully
	 */
	le_audio->le_audio_start = 0;
	/* force to clear puase bits too */
	le_audio->le_audio_pause = 0;
	le_audio->le_audio_state = BT_AUDIO_STATE_STOPPED;

	/*
	 * if pending_exit is not set, all other pending bits
	 * except pending_start should not be set too.
	 */
	if (!le_audio->le_audio_pending_exit) {
		goto pending_start;
	}

	/* le_audio_pending_exit */
	audio_exit();
	le_audio->le_audio_pending_exit = 0;

	if (le_audio->le_audio_pending_init) {
		audio_init(&le_audio->le_audio_role);
		le_audio->le_audio_pending_init = 0;
	}

	if (le_audio->le_audio_pending_caps) {
		bt_manager_umr_server_cap_init(&le_audio->caps);
		le_audio->le_audio_pending_caps = 0;
	}

	if (le_audio->le_audio_pending_adv_param) {
		bt_manager_le_audio_adv_param_init(&le_audio->le_audio_adv_param);
		le_audio->le_audio_pending_adv_param = 0;
	}


pending_start:
	if (le_audio->le_audio_pending_start) {
		audio_start();
		le_audio->le_audio_pending_start = 0;
	}
}

int bt_manager_umr_server_cap_init(struct bt_audio_capabilities_2 *caps)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	uint16_t len;

	if (!caps) {
		return -EINVAL;
	}

	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		len = caps->source_cap_num + caps->sink_cap_num;
		len *= sizeof(struct bt_audio_capability);
		len += sizeof(struct bt_audio_capabilities);

		/* check size */
		if (len > sizeof(le_audio->caps)) {
			SYS_LOG_ERR("no mem");
			return -ENOMEM;
		}

		le_audio->le_audio_pending_caps = 1;
		memcpy(&le_audio->caps, caps, len);
		SYS_LOG_INF("stopping");
		return 0;
	}

	return btif_audio_server_cap_init((struct bt_audio_capabilities*)caps);
}


int bt_manager_umr_server_qos_init(bool source,
				struct bt_audio_preferred_qos_default *qos)
{
	struct bt_audio_preferred_qos_default *default_qos;
	struct le_audio_runtime * le_audio =le_audio_get_context();

	if (!qos) {
		return -EINVAL;
	}

	if (source) {
		le_audio->le_audio_source_prefered_qos = 1;
		default_qos = &le_audio->source_qos;
	} else {
		le_audio->le_audio_sink_prefered_qos = 1;
		default_qos = &le_audio->sink_qos;
	}

	default_qos->framing = qos->framing;
	default_qos->phy = qos->phy;
	default_qos->rtn = qos->rtn;
	default_qos->latency = qos->latency;
	default_qos->delay_min = qos->delay_min;
	default_qos->delay_max = qos->delay_max;
	default_qos->preferred_delay_min = qos->preferred_delay_min;
	default_qos->preferred_delay_max = qos->preferred_delay_max;

	return 0;
}

int bt_manager_lea_stream_prefer_qos(struct bt_audio_preferred_qos *qos)
{
	uint8_t type;

	if (!qos) {
		return -EINVAL;
	}

	type = bt_manager_audio_get_type(qos->handle);

	if (type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_stream_prefer_qos(qos);
	}

	return -EINVAL;
}

int bt_manager_lea_stream_prefer_qos_default(uint16_t handle, uint8_t id, uint8_t dir, uint8_t target_latency)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	struct bt_audio_preferred_qos_default *default_qos;
	struct bt_audio_preferred_qos qos;

	if (dir == BT_AUDIO_DIR_SOURCE) {
		if (!le_audio->le_audio_source_prefered_qos) {
			return 0;
		}
		default_qos = &le_audio->source_qos;
	} else if (dir == BT_AUDIO_DIR_SINK) {
		if (!le_audio->le_audio_sink_prefered_qos) {
			return 0;
		}
		default_qos = &le_audio->sink_qos;
	} else {
		return 0;
	}

	qos.handle = handle;
	qos.id = id;
	qos.framing = default_qos->framing;
	qos.phy = default_qos->phy;
	qos.rtn = default_qos->rtn;
	qos.latency = default_qos->latency;
	qos.delay_min = default_qos->delay_min;
	qos.delay_max = default_qos->delay_max;
	qos.preferred_delay_min = default_qos->preferred_delay_min;
	qos.preferred_delay_max = default_qos->preferred_delay_max;

	return bt_manager_lea_stream_prefer_qos(&qos);
}

int bt_manager_umr_stream_start(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	uint8_t type;

	if (!check_valid(chans, num_chans)) {
		return -EINVAL;
	}

	type = bt_manager_audio_get_type(chans[0]->handle);

	if (type == BT_GAP_CONN_TYPE_LE) {
		if (!check_direction(chans, num_chans, false)) {
			return -EINVAL;
		}

		return btif_audio_sink_stream_start(chans, num_chans);
	}

	return -EINVAL;
}

int bt_manager_umr_stream_stop(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	uint8_t type;

	if (!check_valid(chans, num_chans)) {
		return -EINVAL;
	}

	type = bt_manager_audio_get_type(chans[0]->handle);

	if (type == BT_GAP_CONN_TYPE_LE) {
		if (!check_direction(chans, num_chans, false)) {
			return -EINVAL;
		}

		return btif_audio_sink_stream_stop(chans, num_chans);
	}

	return -EINVAL;
}

int bt_manager_le_audio_adv_param_init(struct bt_le_adv_param *param)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	if (!param) {
		return -EINVAL;
	}

	if (le_audio->le_audio_state == BT_AUDIO_STATE_STOPPING) {
		le_audio->le_audio_pending_adv_param = 1;
		memcpy(&le_audio->le_audio_adv_param, param, sizeof(*param));
		if (param->peer) {
			bt_addr_le_copy(&le_audio->le_audio_adv_peer, param->peer);
			le_audio->le_audio_adv_param.peer = &le_audio->le_audio_adv_peer;
		}
		SYS_LOG_INF("stopping");
		return 0;
	}

	return btif_audio_adv_param_init(param);
}



int bt_manager_le_audio_vnd_register_rx_cb(uint16_t handle,
				bt_audio_vnd_rx_cb rx_cb)
{
	if (!handle || !rx_cb) {
		return -EINVAL;
	}

	return btif_audio_vnd_register_rx_cb(handle, rx_cb);
}

int bt_manager_le_audio_vnd_send(uint16_t handle, uint8_t *buf, uint16_t len)
{
	if (!handle || !buf || !len) {
		return -EINVAL;
	}

	return btif_audio_vnd_send(handle, buf, len);
}


int bt_manager_umr_start_adv(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();

	if (le_audio->le_audio_adv_by_TDM ){
		bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();
		bt_addr_le_t peer;
		int ret = 0;

		SYS_LOG_INF("LEA ADV start");

		if (leaudio_config->leaudio_dir_adv_enable){
			ret = bt_manager_le_audio_get_peer_addr(&peer);
			if (ret == 0){	
				/*use LEA directed advertising*/			
				bt_manager_le_audio_dir_adv_param_init(&peer);
			}else{
				if(btif_tws_get_dev_role() == BTSRV_TWS_SLAVE){
					/*TWS slave only use directed advertising*/
					return 0;
				}
				bt_manager_le_audio_dir_adv_param_init(NULL);
			}
		}else{
			bt_manager_le_audio_dir_adv_param_init(NULL);
		}

		if (le_audio->le_audio_adv_enable & ADV_STATE_BIT_ENABLE){
			le_audio->le_audio_adv_enable &= ~ADV_STATE_BIT_UPDATE;
		}
	}

	return btif_audio_start_adv();
}

int bt_manager_umr_stop_adv(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();

	if (le_audio->le_audio_adv_by_TDM ){

		if ((le_audio->le_audio_adv_enable & ADV_STATE_BIT_ENABLE) == 0){
			le_audio->le_audio_adv_enable &= ~ADV_STATE_BIT_UPDATE;
		}
	}

	return btif_audio_stop_adv();
}


int bt_manager_umr_adv_state(void)
{
	struct le_audio_runtime * le_audio =le_audio_get_context();
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();
	struct bt_audio_conn *audio_conn;
	bt_manager_leaudio_config_t* leaudio_config = bt_manager_get_leaudio_config();

//	SYS_LOG_INF(":%d %d\n",bt_audio.le_audio_init,bt_audio.le_audio_start);

	if (le_audio->le_audio_adv_enable & ADV_STATE_BIT_ENABLE){

		/*if device has been connected 2 BR, don't advertising LEA*/
		if (bt_manager_get_connected_dev_num() >=2){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));
		}

		/*If br calling, don't advertising LEA */
		if (bt_manager_audio_in_btcall()){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));
		}

		if (bt_audio->take_over_flag){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));             
		}

		/*If force dev BR , don't advertising LEA */
		if (leaudio_config->force_active_dev_type_init && bt_audio->force_active_dev_type != BT_GAP_CONN_TYPE_LE){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));
		}

		/*If br playing, don't advertising LEA */
		if (bt_manager_audio_in_btmusic() && leaudio_config->br_mode_disable_leaudio){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));
		}

		/*if device has been connected LEA, don't advertising LEA*/
		audio_conn = find_conn_by_prio(BT_GAP_CONN_TYPE_LE, 0);
		if (audio_conn){
			return (le_audio->le_audio_adv_enable&(~ADV_STATE_BIT_ENABLE));
		}

	}
	return le_audio->le_audio_adv_enable;
}





 

int bt_manager_le_audio_get_sirk(char* sirkbuf, int sirkbuf_size)
{
	int ret = 0;
	uint8_t sirk[SIRK_LEN];
	uint8_t *cfg_name = CFG_BT_PUBLIC_SIRK;	

	if (!sirkbuf){
		return -1;
	}

	memset(sirk, 0, SIRK_LEN);
	memset(sirkbuf, 0, sirkbuf_size);
	
	ret = bt_manager_property_get(cfg_name, sirk, (SIRK_LEN));
	if ((ret > 0) && (ret <= sirkbuf_size)) {
		memcpy(sirkbuf, sirk, ret);
		ret = 0;
		goto Exit;
	}

	cfg_name = CFG_BT_PRIVATE_SIRK;
	memset(sirk, 0, SIRK_LEN);
	
	ret = bt_manager_property_get(cfg_name, sirk, (SIRK_LEN));
	if ((ret > 0) && (ret <= sirkbuf_size)) {
		memcpy(sirkbuf, sirk, ret);
		ret = 0;
		goto Exit;
	}else{
		uint8_t mac_str[13];
		uint8_t mac[6];
		bt_manager_bt_mac(mac_str);		
		hex2bin(mac_str, 12, mac, 6);

		memcpy(sirk, sirk_priv_pre,4);	
		memcpy(sirk+4, mac,6);	
		memcpy(sirk+10, mac,6);	
		bt_manager_property_set_factory(cfg_name, sirk, SIRK_LEN);
		if(SIRK_LEN <= sirkbuf_size){
			memcpy(sirkbuf, sirk, SIRK_LEN);
		}
		ret = 0;
	}
	
Exit:
	bt_manager_print_hex("get sirk:", sirk, SIRK_LEN);
	return ret;

}

/*retval: 0 unneed restart leaudio, 1 need restart leaudio*/
int bt_manager_le_audio_set_public_sirk(char* sirkbuf, int sirkbuf_size)
{
	int ret = 0;
	uint8_t sirk[SIRK_LEN];
	uint8_t *cfg_name = CFG_BT_PUBLIC_SIRK;
	
	if (!sirkbuf){
		return -1;
	}

	memset(sirk, 0, SIRK_LEN);
	ret = bt_manager_property_get(cfg_name, sirk, (SIRK_LEN));
	if ((ret > 0) && (ret <= sirkbuf_size)) {
		if (memcmp(sirk, sirkbuf, ret) == 0){
			ret = 0;
			goto Exit;
		}
	}

	if(SIRK_LEN <= sirkbuf_size){
		bt_manager_property_set_factory(cfg_name, sirkbuf, SIRK_LEN);
		ret = 1;
	}else{
		ret = -1;
		SYS_LOG_INF("fail set %s, %d", cfg_name, ret);				
	}

Exit:
	SYS_LOG_INF("ret:%d", ret);
	bt_manager_print_hex("set sirk", sirkbuf, SIRK_LEN);
	return ret;
}

/*retval: 0 unneed restart leaudio, 1 need restart leaudio*/
int bt_manager_le_audio_get_public_sirk(char* sirkbuf, int sirkbuf_size)
{
	int ret = 0;
	uint8_t sirk[SIRK_LEN];
	uint8_t *cfg_name = CFG_BT_PUBLIC_SIRK;	

	if (!sirkbuf){
		return -1;
	}

	memset(sirk, 0, SIRK_LEN);
	memset(sirkbuf, 0, sirkbuf_size);
	
	ret = bt_manager_property_get(cfg_name, sirk, (SIRK_LEN));
	if ((ret > 0) && (ret <= sirkbuf_size)) {
		memcpy(sirkbuf, sirk, ret);
		ret = 0;
		goto Exit;
	}else{
		if (btif_tws_get_dev_role() != BTSRV_TWS_MASTER) {
			ret = -1;
			SYS_LOG_INF("Can't get %s, %d", cfg_name, ret);							
			goto Exit;
		}
	
		uint8_t mac_str[13];
		uint8_t mac[6];
		bt_manager_bt_mac(mac_str);		
		hex2bin(mac_str, 12, mac, 6);

		memcpy(sirk, sirk_publ_pre,4);	
		memcpy(sirk+4, mac,6);	
		memcpy(sirk+10, mac,6);	
		bt_manager_property_set_factory(cfg_name, sirk, SIRK_LEN);
		if(SIRK_LEN <= sirkbuf_size){
			memcpy(sirkbuf, sirk, SIRK_LEN);
		}
		ret = 1;
	}
Exit:
	bt_manager_print_hex("get publ sirk:", sirk, SIRK_LEN);
	return ret;
}

/*retval: 0 unneed restart leaudio, 1 need restart leaudio*/
int bt_manager_le_audio_set_rank(uint8_t rank)
{
	int ret = 0;
	uint8_t _rank = 0;
	uint8_t *cfg_name = CFG_BT_LEA_RANK;
	
	ret = bt_manager_property_get(cfg_name, &_rank, sizeof(uint8_t));
	if (ret > 0) {
		if (rank == _rank){
			ret = 0;
			goto Exit;
		}
	}
	bt_manager_property_set_factory(cfg_name, &rank, sizeof(uint8_t));
	ret = 1;
Exit:
	SYS_LOG_INF("set rank:%d, ret:%d", rank,ret);
	return ret;
}

int bt_manager_le_audio_get_rank_and_size(uint8_t* rank, uint8_t* size)
{
	int ret = 0;
	uint8_t _rank = 0;
	uint8_t _size = 0;
	uint8_t *cfg_name = CFG_BT_LEA_RANK;
	
	ret = bt_manager_property_get(cfg_name, &_rank, sizeof(uint8_t));
	if (ret > 0) {
		_size = 2;
		ret = 0;
	}else{
#if 0
		bt_manager_tws_pair_config_t *cfg_tws = bt_manager_get_tws_pair_config();
		if(cfg_tws->tws_device_channel_l_r != TWS_DEVICE_CHANNEL_NONE){
			_rank = (cfg_tws->tws_device_channel_l_r == TWS_DEVICE_CHANNEL_L)?1:2;
			ret = 0;
		}else
#endif
		{
			_rank = 1;
			ret = 1;			
		}
		_size = 2;//1; FIXME
	}

	SYS_LOG_INF("rank:%d, size:%d", _rank, _size);
	
	if (rank) *rank = _rank;
	if (size) *size = _size;

	return ret;
}



int bt_manager_le_audio_dir_adv_param_init(bt_addr_le_t *peer)
{
	struct bt_le_adv_param param = {0};

	param.id = BT_ID_DEFAULT;
	if(!peer){
		param.interval_min = BT_GAP_ADV_FAST_INT_MIN_2;
		param.interval_max = BT_GAP_ADV_FAST_INT_MAX_2;
	}else{
		param.interval_min = BT_GAP_ADV_FAST_INT_MIN_1;
		param.interval_max = BT_GAP_ADV_FAST_INT_MAX_1;
	}
	param.options = BT_LE_ADV_OPT_CONNECTABLE;

	if (peer){
		param.options |= BT_LE_ADV_OPT_DIR_MODE_LOW_DUTY;
		param.peer = peer;
		char addr_str[BT_ADDR_LE_STR_LEN];
		bt_addr_le_to_str(peer, addr_str, sizeof(addr_str));
		SYS_LOG_INF("directed ADV, peer:%s, ", addr_str);
	}

	return bt_manager_le_audio_adv_param_init(&param);
}

/*
 retval£º
 0: have valid peer addr, 
 1: peer addr is 00:00:00:00:00:00, 
 others:Failure.
 */
int bt_manager_le_audio_get_peer_addr(bt_addr_le_t* peer)
{
	int ret = 0;
	uint8_t *cfg_name = CFG_BT_LEA_PEER_ADDR;
	if (!peer){
		return -1;
	}

	bt_addr_le_t tmp_peer;

	memset(peer, 0, sizeof(bt_addr_le_t));
	ret = bt_manager_property_get(cfg_name, (char*)peer, sizeof(bt_addr_le_t));
	if ((ret > 0) && (ret <= sizeof(bt_addr_le_t))) {
		memset(&tmp_peer, 0, sizeof(bt_addr_le_t));		
		if (memcmp((char*)peer, (char*)&tmp_peer, sizeof(bt_addr_le_t)) == 0){
			ret = 1;
		}else{		
			ret = 0;
		}
	}else{
		ret = -1;
	}
	return ret;

}

/*retval:0 new peer saved, 1: peer has been saved before*/
int bt_manager_le_audio_save_peer_addr(bt_addr_le_t* peer)
{
	uint8_t *cfg_name = CFG_BT_LEA_PEER_ADDR;
	char addr_str[BT_ADDR_LE_STR_LEN];
	bt_addr_le_t tmp_peer;
	
	if (!peer){
		return -1;
	}
	bt_addr_le_to_str(peer, addr_str, sizeof(addr_str));
	if (bt_manager_le_audio_get_peer_addr(&tmp_peer) >= 0){
		if (memcmp((char*)peer, (char*)&tmp_peer, sizeof(bt_addr_le_t)) ==0){
			SYS_LOG_INF("peer:%s has been saved before", addr_str);			
			return 1;
		}
	}

	bt_manager_property_set(cfg_name, (char*)peer, sizeof(bt_addr_le_t));
	SYS_LOG_INF("peer:%s ", addr_str);
	return 0;
}


int bt_manager_le_audio_base_init(void)
{
	memset(&le_audio, 0, sizeof(struct le_audio_runtime));
	return 0;
}


int bt_manager_umr_stream_info(struct bt_audio_chan *chan,
				struct bt_audio_chan_info *info)
{
	struct bt_audio_channel *channel;

	if (!chan || !info) {
		return -EINVAL;
	}

	channel = find_channel(chan->handle, chan->id);
	if (!channel) {
		SYS_LOG_ERR("no chan, handle:%d, id:%d ",chan->handle,chan->id);
		return -ENODEV;
	}

	os_sched_lock();

	info->format = channel->format;
	info->channels = channel->channels;
	info->octets = channel->octets;
	info->sample = channel->sample;
	info->interval = channel->interval;
	info->kbps = channel->kbps;
	info->sdu = channel->sdu;
	info->locations = channel->locations;
	info->contexts = channel->audio_contexts;

	info->target_latency = channel->target_latency;
	info->duration = channel->duration;
	info->max_latency = channel->max_latency;
	info->delay = channel->delay;
	info->rtn = channel->rtn;
	info->phy = channel->phy;
	info->framing = channel->framing;
	
	info->cig_sync_delay = channel->cig_sync_delay;
	info->cis_sync_delay = channel->cis_sync_delay;
	info->rx_delay = channel->rx_delay;
	info->m_bn = channel->m_bn;
	info->m_ft = channel->m_ft;
	
	info->audio_handle = channel->cis_audio_handle;
	os_sched_unlock();

	return 0;
}



int bt_manager_umr_stream_dir(uint16_t handle, uint8_t id)
{
	struct bt_audio_channel *chan;

	chan = find_channel(handle, id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	SYS_LOG_INF("%d", chan->dir);

	return chan->dir;
}

int bt_manager_umr_stream_state(uint16_t handle, uint8_t id)
{
	struct bt_audio_channel *chan;

	chan = find_channel(handle, id);
	if (!chan) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	SYS_LOG_INF("%d %d %d\n", handle, id, chan->state);

	return chan->state;
}


/*
 * Media Control
 */
int bt_manager_umr_media_play(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_play(audio_conn->handle);
	}

	return -EINVAL;

}

int bt_manager_umr_media_stop(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_stop(audio_conn->handle);
	}

	return -EINVAL;

}

int bt_manager_umr_media_pause(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_pause(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_media_play_next(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_play_next(audio_conn->handle);
	}

	return -EINVAL;
}


int bt_manager_umr_media_play_previous(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_play_prev(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_media_fast_forward(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_fast_forward(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_media_fast_rewind(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_media_fast_rewind(audio_conn->handle);
	}

	return -EINVAL;
}


int bt_manager_umr_media_get_status(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return BT_MEDIA_STATUS_PAUSED;
	}
	
	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return audio_conn->media_state;
	}

	return BT_MEDIA_STATUS_PAUSED;
}

static uint16_t get_le_call_status(struct bt_audio_conn *audio_conn)
{
	struct bt_audio_call_inst *call;
	uint16_t status = BT_CALL_STATUS_NONE;
	uint8_t count;

	os_sched_lock();

	if (sys_slist_is_empty(&audio_conn->ct_list)) {
		goto exit;
	}

	count = 0;
	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->ct_list, call, node) {
		count++;
	}

	if (count == 1) {
		call = SYS_SLIST_PEEK_HEAD_CONTAINER(&audio_conn->ct_list, call, node);
		switch (call->state) {
		case BT_CALL_STATE_INCOMING:
			status = BT_CALL_STATUS_INCOMING;
			break;
		case BT_CALL_STATE_DIALING:
		case BT_CALL_STATE_ALERTING:
			status = BT_CALL_STATUS_OUTGOING;
			break;
		case BT_CALL_STATE_ACTIVE:
			status = BT_CALL_STATUS_ONGOING;
			break;
		/* FIXME: what if held */
		default:
			break;
		}
	} else if (count > 1) {
		status = BT_CALL_STATUS_3WAYIN;
	}

exit:
	os_sched_unlock();

	return status;
}

/* find first slave call by state */
static struct bt_audio_call_inst *find_slave_call(struct bt_audio_conn *audio_conn,
				uint8_t state)
{
	struct bt_audio_call_inst *call;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->ct_list, call, node) {
		if (call->state == state) {
			os_sched_unlock();
			return call;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bt_audio_call_inst *find_fisrt_slave_call(struct bt_audio_conn *audio_conn)
{
	struct bt_audio_call_inst *call;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&audio_conn->ct_list, call, node) {
		os_sched_unlock();
		return call;
	}

	os_sched_unlock();

	return NULL;
}


int bt_manager_umr_call_get_status(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return BT_CALL_STATUS_NONE;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return get_le_call_status(audio_conn);
	}

	return BT_CALL_STATUS_NONE;
}




int bt_manager_umr_call_accept(void)
{
	struct bt_audio_call_inst *call_inst;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_call tmp;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -ENODEV;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		/* FIXME: find a incoming call? */
		call_inst = find_slave_call(audio_conn, BT_CALL_STATE_INCOMING);
		if (!call_inst) {
			return -ENODEV;
		}

		tmp.handle = call_inst->handle;
		tmp.index = call_inst->index;
		return btif_audio_call_accept(&tmp);
	}

	return -EINVAL;
}



/* Terminate the call*/
int bt_manager_umr_call_terminate(void)
{
	struct bt_audio_call_inst *call_inst;
	struct bt_audio_conn *audio_conn;
	struct bt_audio_call tmp;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -ENODEV;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		/* FIXME: find a active call? */
		call_inst = find_slave_call(audio_conn, BT_CALL_STATE_ACTIVE);
		if (!call_inst) {
			/* FIXME: find the first call? */
			call_inst = find_fisrt_slave_call(audio_conn);
		}

		if (!call_inst) {
			return -ENODEV;
		}

		tmp.handle = call_inst->handle;
		tmp.index = call_inst->index;
		return btif_audio_call_terminate(&tmp);
	}

	return -EINVAL;
}





int bt_manager_umr_volume_set(uint8_t value)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		bt_manager_update_system_volume(BT_AUDIO_STREAM_LE_MUSIC, value);
		btif_audio_volume_set(audio_conn->handle, value);

	}
	return 0;
}


int bt_manager_umr_volume_up(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_up(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_volume_down(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_down(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_volume_mute(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_mute(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_volume_unmute(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_unmute(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_volume_unmute_up(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_unmute_up(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_volume_unmute_down(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_volume_unmute_down(audio_conn->handle);
	}

	return -EINVAL;
}



int bt_manager_umr_mic_mute(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_mic_mute(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_mic_unmute(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_mic_unmute(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_mic_mute_disable(void)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_mic_mute_disable(audio_conn->handle);
	}

	return -EINVAL;
}

int bt_manager_umr_mic_gain_set(uint8_t gain)
{
	struct bt_audio_conn *audio_conn;

	audio_conn = find_active_slave();
	if (!audio_conn) {
		return -EINVAL;
	}

	if (audio_conn->type == BT_GAP_CONN_TYPE_LE) {
		return btif_audio_mic_gain_set(audio_conn->handle, gain);
	}

	return -EINVAL;
}

bool bt_manager_le_audio_is_connected(void)
{
	struct le_audio_runtime *lea_ctx = le_audio_get_context();
	if (!lea_ctx) {
		return false;
	}
	return lea_ctx->le_audio_connected ? true : false;
}

int bt_manager_le_audio_set_connect(bool connected)
{
	struct le_audio_runtime *lea_ctx = le_audio_get_context();
	if (!lea_ctx) {
		return -EINVAL;
	}

	uint8_t cis_link_background = 0;

	lea_ctx->le_audio_connected = connected ? 1 : 0;

	if (!lea_ctx->le_audio_is_foreground_dev){
		if (connected){
			cis_link_background = true;
		}
	}

	SYS_LOG_INF("%d, %d", connected, cis_link_background);
	return btif_audio_set_cis_link_background(cis_link_background);
}

int bt_manager_le_audio_set_foreground_dev(bool enable)
{
	struct le_audio_runtime *lea_ctx = le_audio_get_context();
	if (!lea_ctx) {
		return -EINVAL;
	}
	uint8_t cis_link_background = 0;

	lea_ctx->le_audio_is_foreground_dev = enable ? 1 : 0;

	if (enable)
	{
		btif_tws_set_leaudio_active(1);
	}else{
		btif_tws_set_leaudio_active(0);
		if (lea_ctx->le_audio_connected){
			cis_link_background = true;
		}
	}

	SYS_LOG_INF("%d, %d", enable, cis_link_background);
	btif_audio_set_cis_link_background(cis_link_background);

	return 0;
}

