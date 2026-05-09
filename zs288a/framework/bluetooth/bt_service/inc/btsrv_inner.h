/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service inner head file
 */

#ifndef _BTSRV_INNER_H_
#define _BTSRV_INNER_H_

#include "btsrv_config.h"
#include <acts_bluetooth/host_interface.h>
#include <btsrv_tws.h>

#include "bt_memory.h"
#include "bt_debug.h"
#include "bt_timer.h"

#include "btif_base.h"
#include "btif_dm.h"
#include "btif_br_conn.h"

#include "btif_hfp.h"
#include "btif_le_audio.h"
#include "btif_tws.h"

#define BT_MAC_LEN								(6)


/* For snoop tws sync info start */
enum {
	BTSRV_SYNC_TYPE_BASE,
	BTSRV_SYNC_TYPE_A2DP,
	BTSRV_SYNC_TYPE_AVRCP,
	BTSRV_SYNC_TYPE_HFP,
	BTSRV_SYNC_TYPE_SPP,
};

/* Sync info not always change but need large size */
struct btsrv_sync_stack_info_ack {
	bt_addr_t addr;
} __packed;

struct btsrv_sync_base_info_ext {
	uint8_t len;
  uint8_t data[]; /*node: type len data;type len data........*/
} __packed;

struct btsrv_sync_base_info {
	bt_addr_t addr;
	uint8_t security_changed:1;
	uint8_t controler_role:1;
	uint8_t sniff_mode:4;
	uint8_t device_name[CONFIG_MAX_BT_NAME_LEN + 1];
} __packed;

#if 0
struct btsrv_sync_paired_list_info {
	uint8_t pl_len;
    struct autoconn_info paired_list[BTSRV_SAVE_AUTOCONN_NUM];
} __packed;
#endif

struct btsrv_sync_reconnect_status_info {
	bt_addr_t addr;
} __packed;


struct btsrv_sync_a2dp_info {
	bt_addr_t addr;
	uint8_t callback_ev;		/* Event callback to bt manager */
	uint8_t a2dp_connected:1;
	uint8_t a2dp_active:1;
	uint8_t a2dp_priority;
	uint8_t format;
	uint8_t sample_rate;
	uint8_t cp_type;
	uint16_t a2dp_media_rx_cid;
} __packed;

struct btsrv_sync_hfp_info {
	bt_addr_t addr;
	uint8_t callback_ev;		/* Event callback to bt manager */
	uint8_t hfp_connected:1;
	uint8_t hfp_notify_phone_num:1;
	uint8_t hfp_active_state:3;
	uint8_t siri_state:3;
	uint8_t hfp_state:6;
	uint8_t sco_state:2;
	uint8_t active_call:1;
	uint8_t held_call:1;
	uint8_t incoming_call:1;
	uint8_t outgoing_call:1;
	uint8_t hfp_format;
	uint8_t hfp_sample_rate;
	int     btmgr_state;
}; //__packed;

enum {
	BTSRV_HFP_SYNC_ACK_NONE = 0,
	BTSRV_HFP_SYNC_ACK_CONNECTED = 1,
};

struct btsrv_sync_ack_hfp_info {
	bt_addr_t addr;
	uint8_t ack_evt;		/* Event callback to bt manager */
} __packed;

#define SYNC_HFP_CBEV_DATA_MAX_LEN	36
struct btsrv_sync_hfp_cbev_data_info {
	bt_addr_t addr;
	uint8_t callback_ev;
	uint8_t data_len;
	uint8_t buf[SYNC_HFP_CBEV_DATA_MAX_LEN];
} __packed;

struct btsrv_sync_spp_one {
	uint8_t spp_id;			/* spp_id from spp stack */
	uint8_t app_id;			/* app_id from spp manager */
	uint8_t connected:1;
	uint8_t active_connect:1;
	uint8_t conn_for_spp:1;		/* This spp info is for the conn, or not for the conn and disconnected  */
};

struct btsrv_sync_spp_info {
	bt_addr_t addr;
	struct btsrv_sync_spp_one info[CONFIG_MAX_SPP_CHANNEL];
} __packed;

/* For snoop tws sync info end */
void btsrv_get_local_mac(bt_addr_t *addr);

typedef enum {
	BTSRV_SCO_STATE_INIT,
	BTSRV_SCO_STATE_PHONE,
	BTSRV_SCO_STATE_HFP,
	BTSRV_SCO_STATE_DISCONNECT,
} btsrv_sco_state;

typedef enum {
	BTSRV_HFP_ROLE_HF =0,
	BTSRV_HFP_ROLE_AG,
} btsrv_hfp_role;

/* btsrv_hfp.c */
int btsrv_hfp_event_from_tws_cb(struct bt_conn *conn, btsrv_hfp_evt_t event);

int btsrv_hfp_get_dev_num(void);

/* btsrv_sco.c */
void btsrv_sco_acl_disconnect_clear_sco_conn(struct bt_conn *sco_conn);
void btsrv_sco_disconnect(struct bt_conn *sco_conn);
struct bt_conn *btsrv_sco_get_conn(void);
void btsrv_sco_set_first_pkt_clk(struct bt_conn *sco_conn, uint32_t clock);
uint32_t btsrv_sco_get_first_pkt_clk(struct bt_conn *sco_conn);

/* btsrv_hfp_ag.c */
int btsrv_hfp_ag_connect(struct bt_conn *conn);
int btsrv_hfp_ag_proc_event(struct bt_conn *conn, uint8_t event);

/* btsrv_hid.c */
void btsrv_hid_connect(struct bt_conn *conn);

/* btsrv_rdm.c */
typedef void (*rdm_connected_dev_cb)(struct bt_conn *base_conn, uint8_t tws_dev, void *cb_param);

bool btsrv_rdm_need_high_performance(void);
struct bt_conn *btsrv_rdm_find_conn_by_addr(bt_addr_t *addr);
struct bt_conn *btsrv_rdm_find_conn_by_hdl(uint16_t hdl);
struct bt_conn *btsrv_rdm_sync_find_conn_by_addr(bt_addr_t *addr);
void *btsrv_rdm_get_addr_by_conn(struct bt_conn *base_conn);
int btsrv_rdm_get_connected_dev(rdm_connected_dev_cb cb, void *cb_param);
int btsrv_rdm_get_connected_dev_cnt_by_type(int type);
//int btsrv_rdm_get_autoconn_dev(struct autoconn_info *info, int max_dev);
int btsrv_rdm_base_disconnected(struct bt_conn *base_conn);
int btsrv_rdm_add_dev(struct bt_conn *base_conn);
int btsrv_rdm_remove_dev(uint8_t *mac);
bool btsrv_rdm_is_connected(struct bt_conn *base_conn);
bool btsrv_rdm_is_hfp_connected(struct bt_conn *base_conn);
bool btsrv_rdm_is_spp_connected(struct bt_conn *base_conn);
bool btsrv_rdm_is_hid_connected(struct bt_conn *base_conn);
int btsrv_rdm_set_a2dp_connected(struct bt_conn *base_conn, bool connected);
struct bt_conn *btsrv_rdm_a2dp_get_active_dev(void);
struct bt_conn *btsrv_rdm_a2dp_get_second_dev(void);
int btsrv_rdm_a2dp_set_codec_info(struct bt_conn *base_conn, uint8_t format, uint8_t sample_rate, uint8_t cp_type);
int btsrv_rdm_a2dp_get_codec_info(struct bt_conn *base_conn, uint8_t *format, uint8_t *sample_rate, uint8_t *cp_type);
int btsrv_rdm_set_avrcp_connected(struct bt_conn *base_conn, bool connected);
void btsrv_rdm_set_avrcp_sync_vol_start_time(struct bt_conn *base_conn, uint32_t start_time);
uint32_t btsrv_rdm_get_avrcp_sync_vol_start_time(struct bt_conn *base_conn);

int btsrv_rdm_set_hfp_connected(struct bt_conn *base_conn, bool connected);
struct bt_conn *btsrv_rdm_hfp_get_actived_sco(void);

struct bt_conn *btsrv_rdm_get_base_conn_by_sco(struct bt_conn *sco_conn);

int btsrv_rdm_set_spp_connected(struct bt_conn *base_conn, bool connected);
int btsrv_rdm_set_pbap_connected(struct bt_conn *base_conn, bool connected);
int btsrv_rdm_set_map_connected(struct bt_conn *base_conn, bool connected);
int btsrv_rdm_set_hid_connected(struct bt_conn *base_conn, bool connected);
struct bt_conn *btsrv_rdm_hid_get_actived(void);
int btsrv_rdm_set_tws_role(struct bt_conn *base_conn, uint8_t role);
struct bt_conn *btsrv_rdm_get_tws_by_role(uint8_t role);
int btsrv_rdm_get_tws_role(struct bt_conn *base_conn);
int btsrv_rdm_get_dev_role(void);
struct bt_conn *btsrv_rdm_get_actived_phone(void);
int btsrv_rdm_set_snoop_role(struct bt_conn *base_conn, uint8_t role);
int btsrv_rdm_get_snoop_role(struct bt_conn *base_conn);
int btsrv_rdm_set_snoop_mode(struct bt_conn *base_conn, uint8_t mode);
int btsrv_rdm_get_snoop_mode(struct bt_conn *base_conn);
int btsrv_rdm_set_snoop_switch_lock(struct bt_conn *base_conn, uint8_t lock);
int btsrv_rdm_get_snoop_switch_lock(struct bt_conn *base_conn);
int btsrv_rdm_set_controler_role(struct bt_conn *base_conn, uint8_t role);
int btsrv_rdm_get_controler_role(struct bt_conn *base_conn);
int btsrv_rdm_set_link_time(struct bt_conn *base_conn, uint16_t link_time);
uint16_t btsrv_rdm_get_link_time(struct bt_conn *base_conn);
void btsrv_rdm_set_switch_sbc_state(struct bt_conn *base_conn, uint8_t state);
uint8_t btsrv_rdm_get_switch_sbc_state(struct bt_conn *base_conn);
void btsrv_rdm_set_a2dp_meida_rx_cid(struct bt_conn *base_conn, uint16_t cid);

int btsrv_rdm_sync_base_info(struct bt_conn *base_conn, void *local_info, void *remote_info);
int btsrv_rdm_sync_paired_list_info(void *local_info, void *remote_info, uint8_t max_cnt);
int btsrv_rdm_sync_a2dp_info(struct bt_conn *base_conn, void *local_info, void *remote_info);
int btsrv_rdm_sync_avrcp_info(struct bt_conn *base_conn, void *local_info, void *remote_info);
int btsrv_rdm_sync_hfp_info(struct bt_conn *base_conn, void *local_info, void *remote_info);
void *btsrv_rdm_get_sniff_info(struct bt_conn *base_conn);
int btsrv_rdm_get_connecting_dev(void);
void btsrv_rdm_set_tws_peer_ble_addr(uint8_t *addr, int len);
int btsrv_rdm_get_tws_peer_ble_addr(uint8_t *addr, int len );

int btsrv_rdm_init(void);
void btsrv_rdm_deinit(void);
void btsrv_rdm_dump_info(void);
uint32_t btsrv_rdm_get_sco_creat_time(struct bt_conn *base_conn);
void btsrv_rdm_set_sco_disconnect_wait(struct bt_conn *base_conn, uint8_t set);
uint8_t btsrv_rdm_get_sco_disconnect_wait(struct bt_conn *base_conn);

void btsrv_rdm_set_sco_snoop_disconnecting(struct bt_conn *base_conn, uint8_t set);
uint8_t btsrv_rdm_get_sco_snoop_disconnecting(struct bt_conn *base_conn);

/* btsrv_connect.c */
void btsrv_connect_paired_info_update(void);
void btsrv_notify_link_event(void *param, uint8_t event, uint8_t value);


int btsrv_connect_check_tws_paired_info(void);
int btsrv_connect_check_phone_paired_info(void);

void btsrv_connect_set_phone_controler_role(bt_addr_t *bd, uint8_t role);

void btsrv_connect_tws_role_confirm(void);
bool btsrv_connect_check_share_tws(void);

bool btsrv_connect_is_pending(void);

/* btsrv_scan.c */
void btsrv_scan_update_mode(bool immediate);
int btsrv_scan_init(void);
void btsrv_scan_deinit(void);
void btsrv_scan_dump_info(void);

/* btsrv_link_adjust.c */
int btsrv_link_adjust_set_tws_state(uint8_t adjust_state, uint16_t buff_size, uint16_t source_cache, uint16_t cache_sink);
int btsrv_link_adjust_tws_set_bt_play(bool bt_play);

/* btsrv_link_utilis.c */
bt_addr_t *GET_CONN_BT_ADDR(struct bt_conn *conn);
bool btsrv_is_snoop_conn(struct bt_conn *conn);

enum {
	MSG_BTSRV_CREATE_SCO_SNOOP,

	MSG_BTSRV_TWS_INIT,
	MSG_BTSRV_TWS_DEINIT,
	MSG_BTSRV_TWS_VERSION_NEGOTIATE,
	MSG_BTSRV_TWS_ROLE_NEGOTIATE,
	MSG_BTSRV_TWS_NEGOTIATE_SET_ROLE,
	MSG_BTSRV_TWS_CONNECTED,
	MSG_BTSRV_TWS_DISCONNECTED,
	MSG_BTSRV_TWS_DISCONNECTED_ADDR,
	MSG_BTSRV_TWS_START_PAIR,
	MSG_BTSRV_TWS_END_PAIR,
	MSG_BTSRV_TWS_DISCONNECT,
	MSG_BTSRV_TWS_RESTART,
	MSG_BTSRV_TWS_PROTOCOL_DATA,
	MSG_BTSRV_TWS_EVENT_SYNC,
	MSG_BTSRV_TWS_SCO_DATA,
	MSG_BTSRV_TWS_DO_SNOOP_CONNECT,
	MSG_BTSRV_TWS_DO_SNOOP_DISCONNECT,
	MSG_BTSRV_TWS_SNOOP_CONNECTED,
	MSG_BTSRV_TWS_SNOOP_DISCONNECTED,
	MSG_BTSRV_TWS_SNOOP_MODE_CHANGE,
	MSG_BTSRV_TWS_SNOOP_ACTIVE_LINK,
	MSG_BTSRV_TWS_SYNC_1ST_PKT_CHG,
	MSG_BTSRV_TWS_SWITCH_SNOOP_LINK,
	MSG_BTSRV_TWS_SNOOP_SWITCH_COMPLETE,
	MSG_BTSRV_TWS_UPDATE_VISUAL_PAIR,
	MSG_BTSRV_TWS_RSSI_RESULT,
	MSG_BTSRV_TWS_LINK_QUALITY_RESULT,
	MSG_BTSRV_TWS_PHONE_ACTIVE_CHANGE,
	MSG_BTSRV_TWS_SET_STATE,
	MSG_BTSRV_TWS_CLEAR_LIST_COMPLETE,
	MSG_BTSRV_TWS_DISABLE_VISABLE_PAIR_MODE,
	MSG_BTSRV_TWS_CLEAR_SHARE,
};

/* btsrv_cas.c */
int btsrv_cas_cli_read_lock(struct bt_conn *conn);
int btsrv_cas_cli_write_lock(struct bt_conn *conn, uint8_t is_lock);
int btsrv_csis_set_sirk(uint8_t type, uint8_t *sirk_value);
int btsrv_cas_set_rank(uint8_t rank);
int btsrv_cas_set_size(uint8_t size);
int btsrv_cas_set_lock(struct bt_conn *conn, uint8_t val);
int btsrv_cas_lock_notify(struct bt_conn *conn);

int btsrv_cas_srv_disconnect(struct bt_conn *conn);

/* btsrv_pacs.c */
void pacs_srv_cli_write_loc(struct bt_conn *conn, uint32_t locations, uint8_t is_sink);

/* btsrv_mcs.c */
int btsrv_mcs_read_track_duration(uint16_t handle);
int btsrv_mcs_read_track_position(uint16_t handle);
int btsrv_mcs_write_track_position(uint16_t handle, int32_t position);
int btsrv_mcs_write_media_control(uint16_t handle, uint8_t opcode);


/* types of BTSRV_MSG_ID_LEA_SET_PARAM */
enum {
	BTSRV_AUDIO_ADV_PARAM = 1,
	BTSRV_AUDIO_SCAN_PARAM,
	BTSRV_AUDIO_CONN_CREATE_PARAM,
	BTSRV_AUDIO_CONN_PARAM,
	BTSRV_AUDIO_CONN_IDLE_PARAM,
};

enum {
	BTSRV_AUDIO_OPERATION_NONE = 0,
	BTSRV_AUDIO_SET_SECURITY,
	BTSRV_AUDIO_EXCHG_MTU,
	BTSRV_AUDIO_DISCOVER_GATT,

	BTSRV_AUDIO_DISCOVER_PACS,
	BTSRV_AUDIO_CONFIG_PACS,
	BTSRV_AUDIO_WIRTE_PACS_SINK_LOC,
	BTSRV_AUDIO_WIRTE_PACS_SOURCE_LOC,

	BTSRV_AUDIO_DISCOVER_ASCS,
	BTSRV_AUDIO_CONFIG_ASCS,

	BTSRV_AUDIO_DISCOVER_TMAS,
	BTSRV_AUDIO_CONFIG_TMAS,

	BTSRV_AUDIO_DISCOVER_VCS,
	BTSRV_AUDIO_CONFIG_VCS,
	BTSRV_AUDIO_READ_VCS_STATE,

	BTSRV_AUDIO_DISCOVER_CAS_CSIS,
	BTSRV_AUDIO_CONFIG_CSIS,
	BTSRV_AUDIO_READ_CSIS_LOCK,
	BTSRV_AUDIO_CSIS_WRITE_LOCK,
	BTSRV_AUDIO_CSIS_WRITE_UNLOCK,

	BTSRV_AUDIO_DISCOVER_MICS,
	BTSRV_AUDIO_CONFIG_MICS,

	BTSRV_AUDIO_DISCOVER_MCS,
	BTSRV_AUDIO_CONFIG_MCS,
	BTSRV_AUDIO_DISCOVER_GMCS,

	BTSRV_AUDIO_DISCOVER_TBS,
	BTSRV_AUDIO_CONFIG_TBS,
	BTSRV_AUDIO_DISCOVER_GTBS,

	BTSRV_AUDIO_DISCOVER_GMAS,
	BTSRV_AUDIO_CONFIG_GMAS,
};

int btsrv_audio_server_operation(struct bt_conn *conn, uint16_t op, void *param);

int btsrv_audio_param_init(void *param, uint8_t type);

bool btsrv_audio_stopped(void);

int btsrv_audio_memory_configure(struct bt_audio_config config);

int btsrv_audio_memory_init(struct bt_audio_config config,
				btsrv_audio_callback cb, void *data, int size);

int btsrv_audio_start_adv(void);

int btsrv_audio_stop_adv(void);

int btsrv_audio_update_adv_param(struct bt_le_adv_param *param);

int btsrv_audio_init_adv_data(struct bt_data *adv_data, uint8_t count);

int btsrv_audio_create_connect(const bt_addr_le_t *addr);

int btsrv_audio_start(void);

int btsrv_audio_stop(void);

int btsrv_audio_pause_scan(void);

int btsrv_audio_resume_scan(void);

int btsrv_audio_adv_control(int pause);

int btsrv_audio_exit(void);

void *btsrv_ascs_bandwidth_alloc(struct bt_audio_qoss *qoss);

int btsrv_audio_conn_max_len(uint16_t handle);

int32_t btsrv_audio_vnd_write(struct bt_conn *conn,
				const struct bt_gatt_attr *attr, const void *buf,
				uint16_t len, uint16_t offset, uint8_t flags);

int btsrv_audio_vnd_send(uint16_t handle, uint8_t *buf, uint16_t len);

int btsrv_audio_get_remote_name(uint16_t handle, get_remote_lea_name_cb callback);

int btsrv_ascs_stream_cb_register(struct bt_audio_stream_cb *cb);

int btsrv_pacs_cap_init(struct bt_audio_capabilities *caps);

int pacs_srv_set_sink_loc(uint32_t locations);

int btsrv_audio_update_rsi(uint8_t **rsi_out);

struct bt_audio_config * btsrv_audio_get_cfg_param(void);

int btsrv_mics_mute_get(uint16_t handle);

uint16_t tmas_srv_get_local_tmas_role(void);

int btsrv_mcs_get_loc_ccid(void);

int btsrv_tbs_get_loc_ccid(void);

uint8_t gmas_srv_get_loc_role(void);

int call_cli_read_tbs_chrc(struct bt_conn *conn, uint8_t type);

int call_cli_set_strength_report_interval(struct bt_conn *conn, uint8_t interval, bool with_rsp);

int btsrv_tbs_cli_control_operation(struct bt_audio_call *call, uint8_t opcode);

int btsrv_tbs_remote_originate(uint8_t *uri);

int btsrv_tbs_remote_alerting(struct bt_audio_call *call);

int btsrv_tbs_remote_accept(struct bt_audio_call *call);

int btsrv_tbs_remote_hold(struct bt_audio_call *call);

int btsrv_tbs_remote_retrieve(struct bt_audio_call *call);

int btsrv_tbs_remote_terminate(struct bt_audio_call *call);

int btsrv_tbs_gateway_originate(uint8_t *uri);

int btsrv_tbs_gateway_terminate(struct bt_audio_call *call, uint8_t reason);

int tbs_srv_set_target_uri(struct bt_audio_call *call, uint8_t *uri);

int tbs_srv_set_friendly_name(struct bt_audio_call *call, uint8_t *uri);

int tbs_srv_set_provider(char *provider);

int tbs_srv_set_technology(uint8_t technology);

int tbs_srv_set_status_flags(uint8_t status);

int tbs_srv_call_state_notify(void);

int tbs_srv_accept(struct bt_audio_call *call);

int tbs_srv_hold(struct bt_audio_call *call);

int tbs_srv_retrieve(struct bt_audio_call *call);

struct btsrv_audio_stream_op {
	uint8_t num_chans;
	uint8_t reserved[3];
	struct bt_audio_chan *chans[0];
};

struct btsrv_audio_stream_op_contexts {
	uint32_t contexts;
	uint8_t num_chans;
	uint8_t reserved[3];
	struct bt_audio_chan *chans[0];
};

struct btsrv_audio_stream_op_ccid {
	struct bt_audio_stream_ccid ccid;
	uint8_t num_chans;
	uint8_t reserved[3];
	struct bt_audio_chan *chans[0];
};

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
struct btsrv_audio_stream_op_set {
	struct bt_audio_chan *chan;
	io_stream_t stream;
};

struct btsrv_audio_stream_op_set_loc {
	io_stream_t stream;
	uint32_t locations;
	uint8_t num_chans;
	uint8_t reserved[3];
	struct bt_audio_chan *chans[0];
};
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

struct btsrv_audio_stream_op_set_offset {
	struct bt_audio_chan chan;
	int32_t offset_from_syncdelay;
};

struct btsrv_audio_vnd_cb {
	bt_audio_vnd_rx_cb rx_cb;
	uint16_t handle;
};

struct btsrv_audio_adv_cb {
	bt_audio_adv_cb start;
	bt_audio_adv_cb stop;
};

int btsrv_audio_adv_cb_register(struct btsrv_audio_adv_cb *cb);

struct btsrv_audio_call_originate_op {
	uint16_t handle;
	uint8_t uri[BT_AUDIO_CALL_URI_LEN];
};

// TODO: support program_info
struct btsrv_broadcast_reconfig_param {
	uint32_t handle;
	struct bt_broadcast_qos qos;
	uint8_t num_subgroups;
	uint8_t codec_valid : 1;
	uint8_t qos_valid : 1;
	// TODO: what if codec/qos invalid
	uint8_t reserved[2];
	struct bt_broadcast_subgroup subgroup[0];
};

struct btsrv_broadcast_stream_op_set_offset {
	struct bt_broadcast_chan chan;
	int32_t offset_from_syncdelay;
};

struct btsrv_broadcast_stream_op_set_media_delay {
	struct bt_broadcast_chan chan;
	int32_t delay_us;
};

// TODO: works for a subgroup
// TODO: support program_info and so on ......
/* FIXME: support for 1 subgroup once, support multi-subgroup once? */
struct btsrv_broadcast_update_param {
#if 0
	uint32_t language;
	uint16_t contexts;
	uint8_t num_chans;
	uint8_t reserved;
	struct bt_broadcast_chan *chans[0];
#else
	uint32_t handle;
	uint8_t id;
	uint8_t reserved;
	uint16_t contexts;
	uint32_t language;
#endif
};

int btsrv_broadcast_source_create(struct bt_broadcast_source_create_param *param);
int btsrv_broadcast_source_disable(uint32_t handle);

int btsrv_broadcast_source_release(uint32_t handle);

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btsrv_broadcast_source_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream);
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btsrv_broadcast_source_ext_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);

int btsrv_broadcast_source_per_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);

int btsrv_broadcast_source_set_retransmit(struct bt_broadcast_chan *chan,uint8_t number);

int btsrv_broadcast_sink_sync(uint32_t handle, uint32_t bis_indexes,
				const uint8_t broadcast_code[16]);

int btsrv_broadcast_sink_release(uint32_t handle);

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btsrv_broadcast_sink_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream);
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btsrv_broadcast_sink_register_ext_rx_cb(bt_broadcast_vnd_rx_cb cb);

int btsrv_broadcast_sink_register_per_rx_cb(uint32_t handle,
				bt_broadcast_vnd_rx_cb cb);

int btsrv_broadcast_sink_sync_loacations(uint32_t loacations);

int btsrv_broadcast_filter_local_name(uint8_t *name);

int btsrv_broadcast_filter_broadcast_name(uint8_t *name);

int btsrv_broadcast_filter_broadcast_id(uint32_t id);

int btsrv_broadcast_filter_company_id(int32_t id);

int btsrv_broadcast_filter_uuid16(uint16_t value);

int btsrv_broadcast_filter_rssi(int8_t rssi);

int btsrv_broadcast_register_scan_filter_cb(bt_broadcast_scan_filter_cb cb);


int btsrv_broadcast_set_sync_handle(btsrv_le_pa_sync_handle_t sync_handle);

int btsrv_broadcast_stream_cb_register(struct bt_broadcast_stream_cb *cb);

int btsrv_broadcast_scan_param_init(struct bt_le_scan_param *param);

int btsrv_broadcast_is_connected(void);

struct btsrv_broadcast_sync_param {
	uint32_t handle;
	uint32_t bis_indexes;
	uint8_t broadcast_code[16];
};

#endif
