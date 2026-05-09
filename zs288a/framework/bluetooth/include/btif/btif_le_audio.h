/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */

#ifndef _BTIF_LE_AUDIO_H_
#define _BTIF_LE_AUDIO_H_

#include <acts_bluetooth/audio/common.h>
#include <acts_bluetooth/audio/ascs.h>
#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
#include <stream.h>
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

#include "btif_le_adv.h"
#include "btif_le_pa.h"
#include "btif_le_pa_sync.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */
int btif_audio_set_cis_link_background(bool enable);

struct bt_gaming_audio_role_config {
	uint8_t role_ugg : 1; /* Gaming Role Unicast Game Gateway */
	uint8_t role_ugt : 1; /* Gaming Role Unicast Game Terminal */
	uint8_t role_bgs : 1; /* Gaming Role Broadcast Game Sender */
	uint8_t role_bgr : 1; /* Gaming Role Broadcast Game Receiver */
};

struct bt_gaming_audio_feat_config {
	uint16_t ugg_feat_multiplex : 1; /* Support transmitting multiple LC3 codec frames per block in an SDU */
	uint16_t ugg_feat_96kbps_source : 1; /* 96 kbps source support */
	uint16_t ugg_feat_multisink : 1; /* Support for receiving at least two channels of audio, each in a separate CIS */
	uint16_t ugt_feat_source : 1; /* Source support */
	uint16_t ugt_feat_80kbps_source : 1; /* 80 kbps source support */
	uint16_t ugt_feat_sink : 1; /* Sink support */
	uint16_t ugt_feat_64kbps_sink : 1; /* 64 kbps sink support */
	uint16_t ugt_feat_multiplex : 1; /* Support for receiving multiple LC3 codec frames per block in an SDU */
	uint16_t ugt_feat_multisink : 1; /* Support for receiving at least two audio channels, each in a separate CIS */
	uint16_t ugt_feat_multisource : 1; /* Support for sending at least two audio channels, each in a separate CIS */
	uint16_t bgs_feat_96kbps : 1; /* 96 kbps support */
	uint16_t bgr_feat_multisink : 1; /* Support for receiving at least two audio channels, each in a separate BIS */
	uint16_t bgr_feat_multiplex : 1; /* Support for receiving multiple LC3 codec frames per block in an SDU */
};

struct bt_gaming_audio_config {
	struct bt_gaming_audio_role_config gmas_role; /* local role */
	struct bt_gaming_audio_feat_config feat; /* local gmas roles feat */
};

struct bt_audio_config {
	uint32_t num_master_conn : 3;	/* as a master, range: [0: 7] */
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

	uint32_t target_announcement : 1;

	/* whether support pacs_client */
	uint32_t pacs_cli_num : 1;
	/* whether support unicast_client */
	uint32_t uni_cli_num : 1;
	/* whether support volume_controller */
	uint32_t vol_cli_num : 1;
	/* whether support microphone_controller */
	uint32_t mic_cli_num : 1;
	/* whether support call_control_server */
	uint32_t call_srv_num : 1;
	/* whether support media_control_server */
	uint32_t media_srv_num : 1;
	/* whether support cas_set_coordinator */
	uint32_t cas_cli_num : 1;
	/* whether support broadcast_assistant */
	uint32_t bass_cli_num : 1;

	/* whether support pacs_server */
	uint32_t pacs_srv_num : 1;
	/* whether support unicast_server */
	uint32_t uni_srv_num : 1;
	/* whether support volume_controller */
	uint32_t vol_srv_num : 1;
	/* whether support microphone_device */
	uint32_t mic_srv_num : 1;
	/* whether support call_control_client */
	uint32_t call_cli_num : 1;
	/* whether support media_control_client */
	uint32_t media_cli_num : 1;
	/* whether support cas_set_member */
	uint32_t cas_srv_num : 1;
	/* whether support scan_delegator */
	uint32_t bass_srv_num : 1;

	/* whether support tmas_client */
	uint32_t tmas_cli_num : 1;

	/* whether support gmas_client */
	uint32_t gmas_cli_num : 1;

	/* support how many connections for unicast_client */
	uint32_t uni_cli_dev_num : 3;	/* [0 : 7] */
	/* support how many connections for unicast_server */
	uint32_t uni_srv_dev_num : 3;	/* [0 : 7] */

	/* support how many CIS channels, >= num_conn */
	uint32_t cis_chan_num : 5;	/* [0 : 31] */
	/* support how many ASEs for ASCS Server */
	uint32_t ascs_srv_ase_num : 5;	/* [0 : 31] */
	/* support how many ASEs for ASCS Client */
	uint32_t ascs_cli_ase_num : 5;	/* [0 : 31] */

	/* support how many connections for call_control_client */
	uint32_t call_cli_dev_num : 3;	/* [0 : 7] */
	/* support how many connections for pacs_client */
	uint32_t pacs_cli_dev_num : 3;	/* [0 : 7] */
	/* support how many connections for tmas_client */
	uint32_t tmas_cli_dev_num : 3;	/* [0 : 7] */
	/* support how many connections for cas_client */
	uint32_t cas_cli_dev_num : 3;	/* [0 : 7] */
	/* support how many connections for gmas_client */
	uint32_t gmas_cli_dev_num : 3;	/* [0 : 7] */

	/* support how many PAC Characteristic for server */
	uint32_t pacs_srv_pac_num : 3;	/* [0 : 7] */
	/* support how many PAC Characteristics for client */
	uint32_t pacs_cli_pac_num : 5;	/* [0 : 31] */
	/* support how many PAC records for client */
	uint32_t pacs_pac_num : 5;	/* [0 : 31] */

	/* support how many connections for volume_control_client */
	uint32_t vcs_cli_dev_num : 3;  /* [0 : 7] */
	/* support how many connections for microphone_control_client */
	uint32_t mic_cli_dev_num : 3;  /* [0 : 7] */
	/* support how many connections for media_control_client */
	uint32_t mcs_cli_dev_num : 3;  /* [0 : 7] */

	/* support how many connections for aics_server */
	uint32_t aics_srv_num : 3;  /* [0 : 7] */
	/* support how many connections for aics_client */
	uint32_t aics_cli_num : 5;  /* [0 : 31] */

	/* support how many connections for broadcast_assistant */
	uint32_t bass_cli_dev_num : 3;  /* [0 : 7] */

	// TODO: other number configurations, refers for btsrv_audio_mem.h
#if 1	// TODO: broadcast related!!!
#if 0
		BTSRV_BASS_CLI_PA,
#endif
	/* whether support broadcast_source */
	uint32_t broad_src_num : 1;
	/* whether support broadcast_sink */
	uint32_t broad_sink_num : 1;

	/* support how many instances for broadcast_source */
	uint32_t broad_src_dev_num : 3;	/* [0 : 7] */
	/* support how many instances for broadcast_sink */
	uint32_t broad_sink_dev_num : 3;	/* [0 : 7] */
	/* support how many BASE subgroups, >= num_broad */
	uint32_t broad_subgroup_num : 5;	/* [0 : 31] */	// TODO: enough???
	/* support how many BASE bis, >= num_broad */
	uint32_t broad_bis_num : 5;	/* [0 : 31] */	// TODO: enough???
	/* support how many BIS channels, >= num_broad */
	uint32_t bis_chan_num : 5;	/* [0 : 31] */
	/* support how many broad_info */
	uint32_t broad_info_num : 5;	/* [0 : 31] */
#endif

	/* if support remote keys */
	uint32_t remote_keys : 1;

	/* matching remote(s) with LE Audio test address(es) */
	uint32_t test_addr : 1;

	/* if enable master latency function */
	uint32_t master_latency : 1;

	/* if set_sirk is enabled  */
	uint32_t sirk_enabled : 1;
	/* if set_sirk is encrypted (otherwise plain) */
	uint32_t sirk_encrypted : 1;

	/*
	 * Work as a unicast relay node, it supports slave and master
	 * simutaneously. It will work as a unicast server to accept
	 * streams and work as a unicast client to relay the streams
	 * to other unicast servers.
	 */
	uint32_t relay : 1;

	/* if support encryption as master */
	uint32_t master_encryption : 1;

	/* master will not connect specific slaves by name */
	uint32_t disable_name_match : 1;

	/* current id, in order to support different functions */
	uint8_t keys_id;

	/* only works for cas_srv_num (set_member) */
	uint8_t set_size;
	uint8_t set_rank;
	uint8_t set_sirk[16];	/* depends on sirk_enabled */

	/* initial value, step, flags for volume renderer */
	uint8_t initial_volume;
	uint8_t volume_step;
	uint8_t volume_persisted : 1;
	uint8_t volume_muted : 1;
	uint8_t adv_enable_when_disconnect : 1;

	/* Gaming audio configuration*/
	uint8_t gmas_server : 1;
	struct bt_gaming_audio_config gmas_config;
};

/*
 * Bt Audio Codecs
 */
#define BT_AUDIO_CODEC_UNKNOWN   0x0
/* LE Audio */
#define BT_AUDIO_CODEC_LC3       0x1
/* BR Call */
#define BT_AUDIO_CODEC_CVSD      0x2
#define BT_AUDIO_CODEC_MSBC      0x3
/* BR Music */
#define BT_AUDIO_CODEC_AAC       0x4
#define BT_AUDIO_CODEC_SBC       0x5
/* BR Call */
#define BT_AUDIO_CODEC_LC3_SWB   0x06

#define BT_AUDIO_CODEC_LDAC      0xaa

/* Messages to report LE Audio events */
typedef enum {
	BTSRV_ACL_CONNECTED = 1,
	BTSRV_ACL_DISCONNECTED,
	BTSRV_CIS_CONNECTED,
	BTSRV_CIS_DISCONNECTED,
	BTSRV_AUDIO_STOPPED,

	/* ASCS */
	BTSRV_ASCS_CONFIG_CODEC = 10,
	BTSRV_ASCS_PREFER_QOS,
	BTSRV_ASCS_CONFIG_QOS,
	BTSRV_ASCS_ENABLE,
	BTSRV_ASCS_DISABLE,
	BTSRV_ASCS_UPDATE,
	BTSRV_ASCS_RECV_START,
	BTSRV_ASCS_RECV_STOP,
	BTSRV_ASCS_RELEASE,
	BTSRV_ASCS_ASES,	/* ASE topology */
	BTSRV_ASCS_CONNECT,
	BTSRV_ASCS_DISCONNECT,

	/* PACS */
	BTSRV_PACS_CAPS,	/* PACS capabilities */

	/* CIS */
	BTSRV_CIS_PARAMS,

	/* TBS */
	BTSRV_TBS_CONNECTED = 30,
	BTSRV_TBS_DISCONNECTED,
	BTSRV_TBS_INCOMING,
	BTSRV_TBS_DIALING,	/* outgoing */
	BTSRV_TBS_ALERTING,	/* outgoing */
	BTSRV_TBS_ACTIVE,
	BTSRV_TBS_LOCALLY_HELD,
	BTSRV_TBS_REMOTELY_HELD,
	BTSRV_TBS_HELD,
	BTSRV_TBS_ENDED,

	/* VCS */
	/* as a slave, report message initiated by a master */
	BTSRV_VCS_UP = 50,
	BTSRV_VCS_DOWN,
	BTSRV_VCS_VALUE,
	BTSRV_VCS_MUTE,
	BTSRV_VCS_UNMUTE,
	BTSRV_VCS_UNMUTE_UP,
	BTSRV_VCS_UNMUTE_DOWN,
	/* as a master, report message initiated by a slave */
	BTSRV_VCS_CLIENT_CONNECTED,
	BTSRV_VCS_CLIENT_UP,
	BTSRV_VCS_CLIENT_DOWN,
	BTSRV_VCS_CLIENT_VALUE,
	BTSRV_VCS_CLIENT_MUTE,
	BTSRV_VCS_CLIENT_UNMUTE,
	BTSRV_VCS_CLIENT_UNMUTE_UP,
	BTSRV_VCS_CLIENT_UNMUTE_DOWN,

	/* as a slave, report message initiated by a master */
	BTSRV_MICS_MUTE = 80,
	BTSRV_MICS_UNMUTE,
	BTSRV_MICS_GAIN_VALUE,
	/* as a master, report message initiated by a slave */
	BTSRV_MICS_CLIENT_CONNECTED,
	BTSRV_MICS_CLIENT_MUTE,
	BTSRV_MICS_CLIENT_UNMUTE,
	BTSRV_MICS_CLIENT_GAIN_VALUE,

	/* as a server, report message initiated by a client */
	BTSRV_MCS_SERVER_PLAY = 100,
	BTSRV_MCS_SERVER_PAUSE,
	BTSRV_MCS_SERVER_STOP,
	BTSRV_MCS_SERVER_FAST_REWIND,
	BTSRV_MCS_SERVER_FAST_FORWARD,
	BTSRV_MCS_SERVER_NEXT_TRACK,
	BTSRV_MCS_SERVER_PREV_TRACK,
	/* as a client, report message initiated by a server */
	BTSRV_MCS_CONNECTED,
	BTSRV_MCS_PLAY,
	BTSRV_MCS_PAUSE,
	BTSRV_MCS_STOP,

	/*temporary add: check whether support leaudio to void request LEA GATT server*/
	/*FIX redmi K50 pro: connected BLE and request MCS GATT server, but no respone, ATT timeout*/
	BTSRV_SUPPORT_LEAUDIO,

	/*
	 * Broadcast Audio
	 */
	/* broadcast source */
	BTSRV_BROAD_SRC_ADV_START = 130,
	BTSRV_BROAD_SRC_ADV_STOP,
	BTSRV_BROAD_SRC_ADV_DELETE,
	BTSRV_BROAD_SRC_PA_START,
	BTSRV_BROAD_SRC_PA_STOP,
	BTSRV_BROAD_SRC_PAWR_DATA_REQ,
	BTSRV_BROAD_SRC_PAWR_RSP_DATA_REPORT,
	BTSRV_BROAD_SRC_CONFIG = 140,
	BTSRV_BROAD_SRC_ENABLE,
	BTSRV_BROAD_SRC_UPDATE,
	BTSRV_BROAD_SRC_DISABLE,
	BTSRV_BROAD_SRC_RELEASE,
	BTSRV_BROAD_SRC_SENDDATA_EMPTY,
	BTSRV_BROAD_SRC_BIS_PARAMS,
	

	/* broadcast sink */
	BTSRV_BROAD_SINK_SYNC_ESTABLISH = 150,
	BTSRV_BROAD_SINK_SYNC_PAST_ESTABLISH,
	BTSRV_BROAD_SINK_SYNC_DATA_RECV_START,
	BTSRV_BROAD_SINK_SYNC_DATA_RECV_STOP,
	BTSRV_BROAD_SINK_SYNC_TERMINATE,
	BTSRV_BROAD_SINK_SYNC_PA_REPORT,
	BTSRV_BROAD_SINK_CONFIG = 160,
	BTSRV_BROAD_SINK_ENABLE,
	BTSRV_BROAD_SINK_UPDATE,
	BTSRV_BROAD_SINK_DISABLE,
	BTSRV_BROAD_SINK_RELEASE,
	// TODO: error handle message
	BTSRV_BROAD_SINK_BASE_CONFIG,
	BTSRV_BROAD_SINK_SYNC,
	BTSRV_BROAD_SINK_BIS_PARAMS,

	BTSRV_BIS_PARAMS = 170,

	/* broadcast assistant */
	BTSRV_BROAD_ASST_XXX = 180,

	/* scan delegator */
	BTSRV_SCAN_DELE_XXX = 200,
} btsrv_audio_event_e;

typedef void (*btsrv_audio_callback)(btsrv_audio_event_e event, void *data, int size);

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_adv_evt_start_ind_t *start_ind;
} btsrv_broad_src_adv_start_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_adv_evt_stop_ind_t *stop_ind;
} btsrv_broad_src_adv_stop_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_adv_evt_delete_ind_t *delete_ind;
} btsrv_broad_src_adv_delete_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_pa_evt_start_ind_t *start_ind;
} btsrv_broad_src_pa_start_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_pa_evt_stop_ind_t *stop_ind;
} btsrv_broad_src_pa_stop_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_pa_evt_pawr_data_req_t *data_req;
} btsrv_broad_src_pawr_data_req_t;

typedef struct {
	btsrv_le_adv_handle_t adv_handle;
	btsrv_le_pa_evt_pawr_rsp_data_report_ind_t *data_rep;
} btsrv_broad_src_pawr_rsp_data_report_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_establish_ind_t *establish_ind;
} btsrv_broad_sink_sync_establish_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_past_establish_ind_t *past_establish_ind;
} btsrv_broad_sink_sync_past_establish_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_data_recv_start_ind_t *status;
} btsrv_broad_sink_sync_data_recv_start_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_data_recv_stop_ind_t *status;
} btsrv_broad_sink_sync_data_recv_stop_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_terminate_ind_t *terminate_ind;
} btsrv_broad_sink_sync_terminate_t;

typedef struct {
	btsrv_le_pa_sync_handle_t sync_handle;
	btsrv_le_pa_sync_evt_pa_report_ind_t *pa_rep;
} btsrv_broad_sink_sync_pa_report_t;


/*
 * Bt Audio Direction
 *
 * 1. for client, BT_AUDIO_DIR_SINK means Audio Source role.
 * 2. for client, BT_AUDIO_DIR_SOURCE means Audio Sink role.
 * 3. for server, BT_AUDIO_DIR_SINK means Audio Sink role.
 * 4. for server, BT_AUDIO_DIR_SOURCE means Audio Source role.
 */
#define BT_AUDIO_DIR_SINK	0x0
#define BT_AUDIO_DIR_SOURCE	0x1

/* Framing Supported */
#define BT_AUDIO_UNFRAMED_SUPPORTED	0x00
#define BT_AUDIO_UNFRAMED_NOT_SUPPORTED	0x01

static inline bool bt_audio_unframed_supported(uint8_t framing)
{
	if (framing == BT_AUDIO_UNFRAMED_SUPPORTED) {
		return true;
	}

	return false;
}

/* Framing */
#define BT_AUDIO_UNFRAMED	0x00
#define BT_AUDIO_FRAMED	0x01


/* PHY & Preferred_PHY */
#define BT_AUDIO_PHY_1M	BT_BIT(0)
#define BT_AUDIO_PHY_2M	BT_BIT(1)
#define BT_AUDIO_PHY_CODED	BT_BIT(2)

/* Target_Latency */
#define BT_AUDIO_TARGET_LATENCY_LOW	0x01
#define BT_AUDIO_TARGET_LATENCY_BALANCED	0x02
#define BT_AUDIO_TARGET_LATENCY_HIGH	0x03

/* Target_PHY */
#define BT_AUDIO_TARGET_PHY_1M	0x01
#define BT_AUDIO_TARGET_PHY_2M	0x02
#define BT_AUDIO_TARGET_PHY_CODED	0x03

/* Packing */
#define BT_AUDIO_PACKING_SEQUENTIAL	0x00
#define BT_AUDIO_PACKING_INTERLEAVED	0x01

/* Supported Audio Capability of Server */
struct bt_audio_capability {
	uint8_t format;	/* codec format */
	/* units below: refers to codec.h */
	uint8_t durations;	/* frame_durations */
	uint8_t channels;	/* channel_counts */
	uint8_t frames;	/* max_codec_frames_per_sdu */
	uint16_t samples;
	uint16_t octets_min;	/* octets_per_codec_frame_min */
	uint16_t octets_max;	/* octets_per_codec_frame_max */
	uint16_t preferred_contexts;
};

/* Supported Audio Capabilities of Server */
struct bt_audio_capabilities {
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
	struct bt_audio_capability cap[0];
};

/* endpoint for br */
#define BT_AUDIO_ENDPOINT_MUSIC    	0
#define BT_AUDIO_ENDPOINT_CALL  	1

/* Stream/Endpoint mapping of Server */
struct bt_audio_endpoint {
	uint8_t id;	/* endpoint id; 0: invalid, range: [1, 255] */
	uint8_t dir : 1;	/* BT_AUDIO_DIR_SINK/SOURCE */
	/*
	 * NOTICE: BT_AUDIO_STREAM_IDLE and BT_AUDIO_STREAM_CODEC_CONFIGURED
	 * are useful only, others are useless!
	 */
	uint8_t state : 3;	/* Audio Stream state */
};

struct bt_audio_endpoints {
	uint16_t handle;
	uint8_t num_of_endp;
	struct bt_audio_endpoint endp[0];
};

/*
 * 1. used to report codec info configured by the client to the server.
 * 2. used to report codec info configured by the server to the client.
 * 3. used to set codec info by the client.
 */
struct bt_audio_codec {
	uint16_t handle;
	uint8_t id;
	uint8_t dir;
	uint8_t format;	/* codec format */
	uint8_t target_latency;
	uint8_t target_phy;
	uint8_t frame_duration;
	uint8_t blocks;	/* codec_frame_blocks_per_sdu */
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* octets_per_codec_frame */
	uint32_t locations;
};

/* Used to report preferred qos info of server */
struct bt_audio_preferred_qos {
	uint16_t handle;
	uint8_t id; /* endpoint id */
	uint8_t framing;
	uint8_t phy;
	uint8_t rtn;
	uint16_t latency;	/* max_transport_latency */
	uint32_t delay_min;	/* presentation_delay_min */
	uint32_t delay_max;	/* presentation_delay_max */
	uint32_t preferred_delay_min;	/* presentation_delay_min */
	uint32_t preferred_delay_max;	/* presentation_delay_max */
};

/*
 * Qos of Server
 *
 * variables with suffix "_m" means the direction is M_To_S,
 * variables with suffix "_s" means the direction is S_To_M.
 */
struct bt_audio_qos {
	uint16_t handle;

	/*
	 * case 1: id_m_to_s != 0 && id_s_to_m != 0, bidirectional
	 * case 2: id_m_to_s != 0 && id_s_to_m == 0, unidirectional
	 * case 3: id_m_to_s == 0 && id_s_to_m != 0, unidirectional
	 */
	uint8_t id_m_to_s;	/* sink endpoint id */
	uint8_t id_s_to_m;	/* source endpoint id */

	uint16_t max_sdu_m;
	uint16_t max_sdu_s;

	uint8_t phy_m;
	uint8_t phy_s;

	uint8_t rtn_m;
	uint8_t rtn_s;

	/* processing_time for this connection only, unit: us */
	uint32_t processing_m;
	uint32_t processing_s;

	/* presentation_delay for this connection only, unit: us */
	uint32_t delay_m;
	uint32_t delay_s;
};

/* Used to config qos actively by the client */
struct bt_audio_qoss {
	uint8_t num_of_qos;
	uint8_t sca;
	uint8_t packing;
	uint8_t framing;

	/* sdu_interval, unit: us */
	uint32_t interval_m;
	uint32_t interval_s;

	/* max_transport_latency, unit: ms */
	uint16_t latency_m;
	uint16_t latency_s;

	/*
	 * presentation_delay for all connections, unit: us
	 */
	/* mutual exclusive with qos->delay_m */
	uint32_t delay_m;
	/* mutual exclusive with qos->delay_s */
	uint32_t delay_s;

	/*
	 * processing_time for all connections, unit: us
	 */
	/* mutual exclusive with qos->processing_m */
	uint32_t processing_m;
	/* mutual exclusive with qos->processing_s */
	uint32_t processing_s;

	struct bt_audio_qos qos[0];	/* 1 for each bt_audio connection */
};

/* Used to report qos info configured by the client to the server */
struct bt_audio_qos_configured {
	uint16_t handle;
	uint8_t id;	/* endpoint id */
	uint8_t framing;
	/* sdu_interval, unit: us */
	uint32_t interval;
	/* presentation_delay, unit: us */
	uint32_t delay;
	/* max_transport_latency, unit: ms */
	uint16_t latency;
	uint16_t max_sdu;
	uint8_t phy;
	uint8_t rtn;
};

/* used to report the current audio stream state and info */
struct bt_audio_report {
	uint16_t handle;
	uint8_t id;	/* endpoint id */
	/* NOTICE: only for enable and update */
	uint16_t audio_contexts;
};

struct bt_audio_chan {
	uint16_t handle;	/* indicate the connection */
	uint8_t id;	/* endpoint id */
};


struct bt_audio_disconn_report {
	uint16_t handle;	
	uint8_t  reason;
};


typedef void (*bt_audio_trigger_cb)(uint16_t handle, uint8_t id,
				uint16_t audio_handle);

struct bt_audio_stream_cb {
	bt_audio_trigger_cb tx_trigger;
	bt_audio_trigger_cb tx_period_trigger;
	bt_audio_trigger_cb rx_trigger;
	bt_audio_trigger_cb rx_period_trigger;
	bt_audio_trigger_cb tws_sync_trigger;
};

struct bt_audio_params {
	uint16_t handle;	/* indicate the connection */
	uint8_t id;	/* endpoint id */
	uint8_t nse;
	uint8_t m_bn;
	uint8_t s_bn;
	uint8_t m_ft;
	uint8_t s_ft;
	uint32_t cig_sync_delay;
	uint32_t cis_sync_delay;
	uint32_t rx_delay;
	uint16_t audio_handle;	/* indicate the audio connection */
};

/*
 * Content control id
 */
struct bt_audio_stream_ccid {
	uint8_t ccid_count;
	uint8_t ccid_list[BT_ASCS_CCID_COUNT];
};

/*
 * Termination Reason
 */
#define BT_CALL_REASON_URI               0x00
#define BT_CALL_REASON_CALL_FAILED       0x01
#define BT_CALL_REASON_REMOTE_END        0x02
#define BT_CALL_REASON_SERVER_END        0x03
#define BT_CALL_REASON_LINE_BUSY         0x04
#define BT_CALL_REASON_NETWORK           0x05
#define BT_CALL_REASON_CLIENT_END        0x06
#define BT_CALL_REASON_NO_SERVICE        0x07
#define BT_CALL_REASON_NO_ANSWER         0x08
#define BT_CALL_REASON_UNSPECIFIED       0x09

#define BT_AUDIO_CALL_URI_LEN	24

struct bt_call_report_simple {
	uint16_t handle;
	uint8_t index;	/* call index */
};

/* used to report the current call state and info */
struct bt_call_report {
	uint16_t handle;
	uint8_t index;	/* call index */

	uint8_t reason;	/* termination reason */

	/*
	 * remote's uri, NULL if unnecessary, end with '\0' if valid
	 */
	uint8_t *uri;
};

struct bt_audio_call {
	/*
	 * For call gateway, "handle" will not be used to distinguish diffrent
	 * call (should use "index" instead), because for multiple terminals
	 * cases, all terminals share the same call list.
	 *
	 * For call terminal, "handle" will be used to distinguish diffrent
	 * call gateway, "index" will be used to distinguish diffrent call of
	 * the same call gateway.
	 */
	uint16_t handle;
	uint8_t index;	/* call index */
};

struct bt_attribute_info {
	uint32_t id;
	uint16_t character_id;
	uint16_t len;
	uint8_t *data;
} __packed;

#define BT_TOTAL_ATTRIBUTE_ITEM_NUM   5

struct bt_media_id3_info {
	uint16_t handle;
	uint8_t num_of_item;

	struct bt_attribute_info item[0];
};


struct bt_audio_media {
	uint16_t handle;
	uint8_t *name;
};

struct bt_media_report {
	uint16_t handle;
};

struct bt_volume_report {
	uint16_t handle;
	/* only for volume set */
	uint8_t value;
	uint8_t from_phone;
};

struct bt_audio_volume {
	uint16_t handle;
	uint8_t type;

	uint8_t value;
	uint8_t mute;
	uint32_t location;	/* 0: whole device */
	// TODO:
};

struct bt_mic_report {
	uint16_t handle;
	/* only for gain value */
	uint8_t gain;
};

struct bt_audio_microphone {
	uint16_t handle;
	uint8_t type;

	uint8_t mute;
	// TODO:
};

/* if the related handle (BT Connection) belongs to the same group */
struct bt_audio_group {
	uint8_t type;
	uint8_t num_of_handle;
	uint16_t handle[0];
};


struct bt_broadcast_info {
	uint32_t broadcast_id;	/* 24 bit */

	uint8_t sid;
	bt_addr_le_t addr;
	int8_t rssi;
	int8_t tx_power;
	uint16_t pa_interval;

	uint16_t appearance;

	uint16_t company_id;

	uint16_t uuid16;

	/*
	 * append '\0' is much more readable, especially when used to
	 * report to upper layer!
	 */
	uint8_t local_name[33];
	uint8_t broadcast_name[33];
	uint8_t program_info[33];

	uint8_t encryption : 1;
	uint8_t quality_standard : 1;
	uint8_t quality_high : 1;


	// in PBP language/contexts
	uint16_t contexts;
	uint32_t language;
};


typedef int (*bt_audio_vnd_rx_cb)(uint16_t handle, const uint8_t *buf,
				uint16_t len);

typedef void (*bt_audio_adv_cb)(void);



// TODO: support ext_adv/per_adv/big_control vendor cb

typedef int (*bt_broadcast_vnd_rx_cb)(uint32_t handle, const uint8_t *buf,
				uint16_t len);

typedef int (*bt_broadcast_scan_filter_cb)(struct bt_broadcast_info *info);


/* BT Audio Broadcast channel */
struct bt_broadcast_chan {
	uint32_t handle;	/* broadcast group handle (broadcast_id) */
	uint8_t id;	/* broadcast stream index (bis_index) */
};

typedef void (*bt_broadcast_trigger_cb)(uint32_t handle, uint8_t id,
				uint16_t audio_handle);

struct bt_broadcast_stream_cb {
	bt_broadcast_trigger_cb tx_trigger;
	bt_broadcast_trigger_cb tx_period_trigger;
	bt_broadcast_trigger_cb rx_trigger;
	bt_broadcast_trigger_cb rx_period_trigger;
	bt_broadcast_trigger_cb tws_sync_trigger;
};

/* BIS level codec */
struct bt_broadcast_bis {
#if 0
	uint8_t subgroup_index;	/* Not used by Broadcast Source */
#endif
	uint8_t bis_index;	/* Not used by Broadcast Source */
	uint8_t reserved;

	uint8_t frame_duration;	/* Frame_Duration */
	uint8_t blocks;	/* Codec_Frame_Blocks_Per_SDU */
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* Octets_Per_Codec_Frame */
	uint32_t locations;	/* Audio Locations */
};

/* Subgroup level codec */
struct bt_broadcast_subgroup {
#if 0
	/*
	 * NOTICE: For Broadcast Source, if broadcast_id == 0, bt_service
	 * will generate a random broadcast_id; else it means broadcast_id
	 * is set by user layer and all subgroups shall be same.
	 *
	 * For Broadcast Sink, it is used to report BASE.
	 */
	uint32_t broadcast_id;
#endif
	uint8_t num_bis;	/* BIS level */
	uint8_t format;	/* BT Audio Codecs */

	/*
	 * Not used in report for simplity
	 */
	uint8_t frame_duration;	/* Frame_Duration */
	uint8_t blocks;	/* Codec_Frame_Blocks_Per_SDU */
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* Octets_Per_Codec_Frame */
	uint32_t locations;	/* Audio Locations */

	uint32_t language;	/* Language types */
	uint16_t contexts;	/* Audio Context types */
	uint16_t reserved;

	struct bt_broadcast_bis bis[0];
};

struct bt_broadcast_base {
	uint32_t handle;	/* broadcast_id */
	uint32_t delay;	/* Presentation_Delay, unit: us */

	uint8_t num_subgroups;
	uint8_t reserved0;
	uint8_t reserved1;
	uint8_t reserved2;

	struct bt_broadcast_subgroup subgroup[0];
};

/* Used to config qos actively by the broadcast_source */
struct bt_broadcast_qos {
	uint8_t packing;
	uint8_t framing;
	uint8_t phy;
	uint8_t rtn;

	uint16_t max_sdu;

	/* max_transport_latency, unit: ms */
	uint16_t latency;

	/* sdu_interval, unit: us */
	uint32_t interval;

	/*
	 * presentation_delay, unit: us
	 */
	uint32_t delay;

	/*
	 * processing_time, unit: us
	 */
	uint32_t processing;
};

/* merge codec and qos configured, need to split? */
struct bt_braodcast_configured {
	uint32_t handle;
	uint8_t id;

	uint8_t framing;
	uint8_t phy;
	uint8_t rtn;	// TODO: irc
	// TODO: add pto, bn ???
	/* sdu_interval, unit: us */
	uint32_t interval;
	/* iso_interval, unit: us */
	uint32_t iso_interval;
	/** The number of new payloads in each BIS event */
	uint32_t bn;
	
	/* presentation_delay, unit: us */
	uint32_t delay;
	/* max_transport_latency, unit: ms */
	uint16_t latency;	// TODO: need?
	uint16_t max_sdu;

	uint8_t format;	/* codec format */
	uint8_t frame_duration;
	uint8_t blocks;	/* codec_frame_blocks_per_sdu */
	uint8_t reserved;
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* octets_per_codec_frame */
	uint32_t locations;
	btsrv_le_adv_handle_t adv_handle;
};

struct bt_broadcast_base_cfg_info {
	uint32_t broadcast_id;
    uint8_t num_bis;	/* total number of bis in all subgroups */
	/* available bis_indexes */
	uint32_t bis_indexes;	// TODO:
};

/* used to report the current audio stream state and info */
struct bt_broadcast_report {
	uint32_t handle;
	uint8_t id;	/* endpoint id */
	/* NOTICE: only for enable and update */
	uint16_t audio_contexts;
	uint8_t reason; /*bis disconn reason*/
};

struct bt_broadcast_source_big_param {
	uint16_t iso_interval;
	uint16_t max_pdu;
	uint8_t nse;
	uint8_t bn;
	uint8_t irc;
	uint8_t pto;
};

struct bt_broadcast_iso_params {
	uint32_t broadcast_id;	/* broadcast_id, indicate the connection */
	uint8_t  big_handle;	/* BIG_handle */
	uint16_t bis_handle;	/*bis_handle, indicate the audio connection */
	uint8_t  bis_index;	    /* bis_index, endpoint id */
	uint32_t latency;       /* BIG transport_latency */
	uint32_t sync_delay;    /* BIG sync delay */
};


/*
 * any value above 0xFFFFFF is invalid, so we can just use 0xFFFFFFFF to denote
 * invalid broadcast ID
 */
#define INVALID_BROADCAST_ID 0xFFFFFFFF

/** Broadcast Source create parameters */
struct bt_broadcast_source_create_param {
	/*
	 * broadcast_id: any value above 0xFFFFFF is invalid, which means
	 * bt_service will generate one!
	 */
	int32_t broadcast_id;

	/*
	 * handle: if adv handle is BTSRV_LE_ADV_INVALID_HANDLE(0),
	 * bt_service will create an adv & per adv.
	 */
	btsrv_le_adv_handle_t adv_handle;

	char *local_name;

	char *broadcast_name;

	char *program_info;

	struct bt_broadcast_qos *qos;

	/* Whether or not to encrypt the streams */
	bool encryption;

	/**
	 * @brief Broadcast code
	 *
	 * If the value is a string or a the value is less than 16 octets,
	 * the remaining octets shall be 0.
	 *
	 * Example:
	 *   The string "Broadcast Code" shall be
	 *   [42 72 6F 61 64 63 61 73 74 20 43 6F 64 65 00 00]
	 */
	uint8_t broadcast_code[16];

	uint16_t appearance;

	uint8_t num_subgroups;
	struct bt_broadcast_subgroup *subgroup;

	uint8_t past_enable;
	uint16_t acl_handle;
	/*
	 * Optional user layer specific extended advertising parameters
	 * for Broadcast Source.
	 *
	 * If not set, default parameter will be used.
	 * No need to set, if adv_handle exist.
	 */
	struct bt_le_adv_param *adv_param;

	/*
	 * Optional user layer specific periodic advertising parameters
	 * for Broadcast Source.
	 *
	 * If not set, default parameter will be used.
	 * No need to set, if adv_handle exist with per adv.
	 */
	btsrv_le_pa_param_t *pa_param;

	/*
	 * Optional user layer specific extended PAwR parameters
	 * for Broadcast Source.
	 *
	 * If not set, default parameter will be used.
	 * No need to set, if adv_handle exist with PAwR.
	 */
	btsrv_le_pawr_param_t *ext_pawr_param;


	/*
	 * Optional user layer specific extended advertising start parameters
	 * for Broadcast Source.
	 *
	 * If not set, default parameter will be used.
	 * No need to set, if adv_handle exist.
	 */
	struct bt_le_ext_adv_start_param *adv_start_param;

	/*
	 * Optional user layer specific BIG parameters for Broadcast Source.
	 * called before bt_manager_broadcast_source_enable().
	 *
	 * If not set, default parameter will be used.
	 */
	struct bt_broadcast_source_big_param *big_param;
};

#define BT_EXT_ADV_SID_UNICAST 1
#define BT_EXT_ADV_SID_BROADCAST 2
#define BT_EXT_ADV_SID_PAWR 3

int btif_audio_register_processer(void);
int btif_audio_init(struct bt_audio_config config, btsrv_audio_callback cb);
bt_status_t btif_audio_create_connect(bt_addr_le_t *addr);
int btif_audio_exit(void);
bt_status_t btif_audio_keys_clear(void);
int btif_audio_adv_param_init(struct bt_le_adv_param *param);
int btif_audio_scan_param_init(struct bt_le_scan_param *param);
int btif_audio_conn_create_param_init(struct bt_conn_le_create_param *param);
int btif_audio_conn_param_init(struct bt_le_conn_param *param);
int btif_audio_conn_idle_param_init(struct bt_le_conn_param *param);
int btif_audio_start(void);
int btif_audio_stop(void);
bt_status_t btif_audio_pause(void);
bt_status_t btif_audio_resume(void);
int btif_audio_pause_scan(void);
int btif_audio_resume_scan(void);
int btif_audio_pause_adv(void);
int btif_audio_resume_adv(void);
int btif_audio_update_adv_param(struct bt_le_adv_param *param);
int btif_audio_init_adv_data(struct bt_data *data, uint8_t count);
bt_status_t btif_audio_relay_control(bool enable);
bool btif_audio_stopped(void);
int btif_audio_server_cap_init(struct bt_audio_capabilities *caps);
bt_status_t btif_audio_stream_config_codec(struct bt_audio_codec *codec);
bt_status_t btif_audio_stream_prefer_qos(struct bt_audio_preferred_qos *qos);
bt_status_t btif_audio_stream_config_qos(struct bt_audio_qoss *qoss);
bt_status_t btif_audio_stream_bind_qos(struct bt_audio_qoss *qoss, uint8_t index);
bt_status_t btif_audio_stream_sync_forward(struct bt_audio_chan **chans,
				uint8_t num_chans);
bt_status_t btif_audio_stream_set_ccid(struct bt_audio_chan **chans,
				uint8_t num_chans, struct bt_audio_stream_ccid ccid);
bt_status_t btif_audio_stream_enable(struct bt_audio_chan **chans,
				uint8_t num_chans, uint32_t contexts);
bt_status_t btif_audio_stream_disble(struct bt_audio_chan **chans, uint8_t num_chans);

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
bt_status_t btif_audio_source_stream_set(struct bt_audio_chan **chans,
				uint8_t num_chans, io_stream_t stream,
				uint32_t locations);
bt_status_t btif_audio_sink_stream_set(struct bt_audio_chan *chan, io_stream_t stream);
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

bt_status_t btif_audio_sink_stream_start(struct bt_audio_chan **chans,
				uint8_t num_chans);
bt_status_t btif_audio_sink_stream_stop(struct bt_audio_chan **chans,
				uint8_t num_chans);
bt_status_t btif_audio_stream_update(struct bt_audio_chan **chans,
				uint8_t num_chans, uint32_t contexts);
bt_status_t btif_audio_stream_release(struct bt_audio_chan **chans,
				uint8_t num_chans);
bt_status_t btif_audio_stream_released(struct bt_audio_chan *chan);
bt_status_t btif_audio_stream_disconnect(struct bt_audio_chan **chans,
				uint8_t num_chans);
void *btif_audio_stream_bandwidth_alloc(struct bt_audio_qoss *qoss);
bt_status_t btif_audio_stream_bandwidth_free(void *cig_handle);
int btif_audio_stream_cb_register(struct bt_audio_stream_cb *cb);
bt_status_t btif_audio_stream_set_tws_sync_cb_offset(struct bt_audio_chan *chan,int32_t offset_from_syncdelay);
bt_status_t btif_audio_volume_up(uint16_t handle);
bt_status_t btif_audio_volume_down(uint16_t handle);
bt_status_t btif_audio_volume_set(uint16_t handle, uint8_t value);
bt_status_t btif_audio_volume_mute(uint16_t handle);
bt_status_t btif_audio_volume_unmute(uint16_t handle);
bt_status_t btif_audio_volume_unmute_up(uint16_t handle);
bt_status_t btif_audio_volume_unmute_down(uint16_t handle);
bt_status_t btif_audio_mic_mute(uint16_t handle);
bt_status_t btif_audio_mic_unmute(uint16_t handle);
int btif_mics_mute_get(uint16_t handle);
bt_status_t btif_audio_mic_mute_disable(uint16_t handle);
bt_status_t btif_audio_mic_gain_set(uint16_t handle, uint8_t gain);
bt_status_t btif_mcs_media_state_get(uint16_t handle);
bt_status_t btif_audio_media_play(uint16_t handle);
bt_status_t btif_audio_media_pause(uint16_t handle);
bt_status_t btif_audio_media_fast_rewind(uint16_t handle);
bt_status_t btif_audio_media_fast_forward(uint16_t handle);
bt_status_t btif_audio_media_stop(uint16_t handle);
bt_status_t btif_audio_media_play_prev(uint16_t handle);
bt_status_t btif_audio_media_play_next(uint16_t handle);
int btif_audio_conn_max_len(uint16_t handle);
bt_status_t btif_audio_vnd_register_rx_cb(uint16_t handle, bt_audio_vnd_rx_cb rx_cb);
int btif_audio_vnd_send(uint16_t handle, uint8_t *buf, uint16_t len);
int btif_audio_adv_cb_register(bt_audio_adv_cb start, bt_audio_adv_cb stop);
int btif_audio_start_adv(void);
int btif_audio_stop_adv(void);
bt_status_t btif_audio_call_originate(uint16_t handle, uint8_t *remote_uri);
bt_status_t btif_audio_call_accept(struct bt_audio_call *call);
bt_status_t btif_audio_call_hold(struct bt_audio_call *call);
bt_status_t btif_audio_call_retrieve(struct bt_audio_call *call);
bt_status_t btif_audio_call_terminate(struct bt_audio_call *call);

typedef void (*get_remote_lea_name_cb)(uint16_t handle, uint8_t err, const void *data, uint16_t length);

int btif_audio_get_remote_name(uint16_t handle, get_remote_lea_name_cb callback);

typedef enum {
	TBS_CHRC_PROVIDER_NAME = 0,
	TBS_CHRC_UCI,
	TBS_CHRC_TECHNOLOGY,
	TBS_CHRC_URI_SCHEMES,
	TBS_CHRC_SIGNAL_STRENGTH,
	TBS_CHRC_STRENGTH_REPORTING_INTERVAL,
	TBS_CHRC_CURRENT_CALLS,
	TBS_CHRC_CCID,
	TBS_CHRC_STATUS_FLAGS,
	TBS_CHRC_TARGET_URI,
	TBS_CHRC_CALL_STATE,
	TBS_CHRC_CCP,
	TBS_CHRC_CCP_OPTIONAL_OPCODES,
	TBS_CHRC_TERMINATION_REASON,
	TBS_CHRC_INCOMING_CALL,
	TBS_CHRC_FRIENDLY_NAME,
	TBS_CHRC_MAX_NUM,
} btsrv_tbs_chrc_type_e;
int btif_audio_call_read_tbs_chrc(struct bt_conn *conn, uint8_t chrc_type);
int btif_audio_call_set_strength_report_interval(struct bt_conn *conn, uint8_t interval, bool with_rsp);
int btif_audio_call_control_operation(struct bt_audio_call *call, uint8_t opcode);
int btif_audio_call_remote_originate(uint8_t *uri);
int btif_audio_call_remote_alerting(struct bt_audio_call *call);
int btif_audio_call_remote_accept(struct bt_audio_call *call);
int btif_audio_call_remote_hold(struct bt_audio_call *call);
int btif_audio_call_remote_retrieve(struct bt_audio_call *call);
int btif_audio_call_srv_terminate(struct bt_audio_call *call, uint8_t reason);
int btif_audio_call_srv_originate(uint8_t *uri);
int btif_audio_call_set_target_uri(struct bt_audio_call *call, uint8_t *uri);
int btif_audio_call_set_friendly_name(struct bt_audio_call *call, uint8_t *uri);
int btif_audio_call_set_provider(char *provider);
int btif_audio_call_set_technology(uint8_t technology);
int btif_audio_call_set_status_flags(uint8_t status);
int btif_audio_call_state_notify(void);
int btif_audio_call_srv_accept(struct bt_audio_call *call);
int btif_audio_call_srv_hold(struct bt_audio_call *call);
int btif_audio_call_srv_retrieve(struct bt_audio_call *call);

uint16_t btif_audio_get_local_tmas_role(void);
int btif_cas_set_rank(uint8_t rank);
int btif_cas_set_size(uint8_t size);
int btif_cas_set_lock(struct bt_conn *conn, uint8_t val);
int btif_cas_lock_notify(struct bt_conn *conn);
int btif_pacs_set_sink_loc(uint32_t locations);
int btif_audio_set_sirk(uint8_t type, uint8_t *sirk_value);
int btif_audio_update_rsi(uint8_t **rsi_out);
struct bt_audio_config * btif_audio_get_cfg_param(void);
uint8_t btif_audio_get_loc_gmas_role(void);


/*
 * LE Audio -- Broadcast start
 */

int btif_broadcast_scan_param_init(struct bt_le_scan_param *param);
bt_status_t btif_broadcast_scan_start(void);
bt_status_t btif_broadcast_scan_stop(void);
int btif_broadcast_source_create(struct bt_broadcast_source_create_param *param);
bt_status_t btif_broadcast_source_reconfig(uint32_t handle,
				struct bt_broadcast_qos *qos,
				uint8_t num_subgroups,
				struct bt_broadcast_subgroup *subgroup);
bt_status_t btif_broadcast_source_update(struct bt_broadcast_chan *chan,
				uint16_t contexts, uint32_t language);
bt_status_t btif_broadcast_source_enable(uint32_t handle);
bt_status_t btif_broadcast_source_disable(uint32_t handle);
bt_status_t btif_broadcast_source_release(uint32_t handle);
bt_status_t btif_broadcast_source_start_adv(uint32_t handle);
bt_status_t btif_broadcast_source_stop_adv(uint32_t handle);



#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btif_broadcast_source_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream);
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btif_broadcast_source_ext_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);
int btif_broadcast_source_per_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);

int btif_broadcast_sink_sync(uint32_t handle, uint32_t bis_indexes,
				const uint8_t broadcast_code[16]);
bt_status_t btif_broadcast_sink_release(uint32_t handle);

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btif_broadcast_sink_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream);
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btif_broadcast_sink_register_ext_rx_cb(bt_broadcast_vnd_rx_cb cb);
int btif_broadcast_sink_register_per_rx_cb(uint32_t handle,
				bt_broadcast_vnd_rx_cb cb);
int btif_broadcast_sink_sync_loacations(uint32_t loacations);
int btif_broadcast_filter_local_name(uint8_t *name);
int btif_broadcast_filter_broadcast_name(uint8_t *name);
int btif_broadcast_filter_broadcast_id(uint32_t id);
int btif_broadcast_filter_company_id(uint32_t id);
int btif_broadcast_filter_uuid16(uint16_t value);
int btif_broadcast_filter_rssi(int8_t rssi);/*rssi: -127 to +20 */
int btif_broadcast_register_scan_filter_cb(bt_broadcast_scan_filter_cb cb);

int btif_broadcast_set_sync_handle(btsrv_le_pa_sync_handle_t sync_handle);

int btif_broadcast_stream_cb_register(struct bt_broadcast_stream_cb *cb);
bt_status_t btif_broadcast_stream_set_media_delay(struct bt_broadcast_chan *chan,
				int32_t delay_us);
bt_status_t btif_broadcast_stream_set_tws_sync_cb_offset(struct bt_broadcast_chan *chan,
				int32_t offset_from_syncdelay);


bt_status_t btif_broadcast_past_subscribe(uint16_t handle);
bt_status_t btif_broadcast_past_unsubscribe(uint16_t handle);

bt_status_t btif_broadcast_pa_set_info_transfer(uint32_t handle);


//int bt_manager_broadcast_source_per_adv_param_init(struct bt_le_per_adv_param *param);

//int bt_manager_broadcast_source_start_param_init(struct bt_le_ext_adv_start_param *param);

/*
 * LE Audio -- Broadcast end
 */


/**
 * @} end defgroup bt_service_apis
 */

#endif /*_BTIF_LE_AUDIO_H_*/

