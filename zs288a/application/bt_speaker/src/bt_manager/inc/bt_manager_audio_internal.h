#ifndef __BT_MANAGER_AUDIO_INNER_H__
#define __BT_MANAGER_AUDIO_INNER_H__

#include "btif_le_audio.h"


#define BT_ROLE_MASTER	0
#define BT_ROLE_SLAVE	1
#define BT_ROLE_BROADCASTER    2	/* BIS broadcaster */
#define BT_ROLE_RECEIVER       3	/* BIS sync receiver */


typedef enum {
	BTEV_CONNECTED = 0,
	BTEV_DISCONNECTED,
	
	BTEV_TWS_CONNECTED,
	BTEV_TWS_DISCONNECTED,

	BTEV_AUDIO_CONNECTED,
	BTEV_AUDIO_DISCONNECTED,
	

	BTEV_AUDIO_ASCS_CONNECTION,
	BTEV_AUDIO_ASCS_DISCONNECTION,
	
	/* for slave */
	BTEV_AUDIO_STREAM_CONFIG_CODEC = 30,
	/* for master */
	BTEV_AUDIO_STREAM_PREFER_QOS,
	BTEV_AUDIO_STREAM_CONFIG_QOS,
	/* param:see @struct bt_audio_report*/
	BTEV_AUDIO_STREAM_ENABLE,
	BTEV_AUDIO_STREAM_UPDATE,
	BTEV_AUDIO_STREAM_DISABLE,
	/* param:see @struct bt_audio_report*/
	BTEV_AUDIO_STREAM_START,
	/* param:see @struct bt_audio_report*/	
	BTEV_AUDIO_STREAM_STOP,
	BTEV_AUDIO_STREAM_RELEASE,

	/* for master */
	BTEV_AUDIO_DISCOVER_CAPABILITY,
	/* for master */
	BTEV_AUDIO_DISCOVER_ENDPOINTS,

	BTEV_AUDIO_PARAMS,

	/* restore audio stream */
	BTEV_AUDIO_STREAM_RESTORE,

	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_CONNECTED = 50,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_DISCONNECTED,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_TRACK_CHANGED,
	/* param:see @struct bt_manager_media_id3_info */
	BTEV_MEDIA_UPDATE_ID3_INFO,
	/* param:see @struct bt_media_id3_info */
	BTEV_MEDIA_UPDATE_PLAY_POS,	

	/* as a server, report message initiated by a client */
	/* param:see @struct bt_manager_media_report  */	
	BTEV_MEDIA_SERVER_PLAY = 60,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_PAUSE,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_STOP,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_FAST_REWIND,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_FAST_FORWARD,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_NEXT_TRACK,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_SERVER_PREV_TRACK,
	
	/* as a client, report message initiated by a server */
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_PLAY,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_PAUSE,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_STOP,
	/* param:see @struct bt_manager_media_report  */
	BTEV_MEDIA_FAKE_PAUSE,


	/* param:see @struct bt_call_report  */
	BTEV_CALL_CONNECTED = 80,
	BTEV_CALL_DISCONNECTED,
	BTEV_CALL_INCOMING,
	BTEV_CALL_DIALING,	/* outgoing */
	BTEV_CALL_ALERTING,	/* outgoing */
	BTEV_CALL_ACTIVE,
	BTEV_CALL_LOCALLY_HELD,
	BTEV_CALL_REMOTELY_HELD,
	BTEV_CALL_HELD,
	BTEV_CALL_ENDED,
	BTEV_CALL_SIRI_MODE,
	BTEV_CALL_3WAYIN,
	BTEV_CALL_3WAYOUT,
	BTEV_CALL_3WAYHOLD,
	BTEV_CALL_RING_STATR_EVENT,
	BTEV_CALL_RING_STOP_EVENT,
	BTEV_CALL_SIRI_START,
	BTEV_CALL_SIRI_STOP,	

	/* as a slave, report message initiated by a master */
	BTEV_VOLUME_UP = 120,
	BTEV_VOLUME_DOWN,
	/* param: see @struct bt_manager_volume_report*/
	BTEV_VOLUME_VALUE,
	BTEV_VOLUME_MUTE,
	BTEV_VOLUME_UNMUTE,
	BTEV_VOLUME_UNMUTE_UP,
	BTEV_VOLUME_UNMUTE_DOWN,
	/* as a master, report message initiated by a slave */
	BTEV_VOLUME_CLIENT_CONNECTED,
	BTEV_VOLUME_CLIENT_UP,
	BTEV_VOLUME_CLIENT_DOWN,
	BTEV_VOLUME_CLIENT_VALUE,
	BTEV_VOLUME_CLIENT_MUTE,
	BTEV_VOLUME_CLIENT_UNMUTE,
	BTEV_VOLUME_CLIENT_UNMUTE_UP,
	BTEV_VOLUME_CLIENT_UNMUTE_DOWN,

	/* as a slave, report message initiated by a master */
	BTEV_MIC_MUTE = 150,
	BTEV_MIC_UNMUTE,
	BTEV_MIC_GAIN_VALUE,
	/* as a master, report message initiated by a slave */
	BTEV_MIC_CLIENT_CONNECTED,
	BTEV_MIC_CLIENT_MUTE,
	BTEV_MIC_CLIENT_UNMUTE,
	BTEV_MIC_CLIENT_GAIN_VALUE,

	/*
	 * Broadcast Audio
	 */
	/* broadcast source */
	BTEV_BROADCAST_ADV_START = 160,
	BTEV_BROADCAST_ADV_STOP,
	BTEV_BROADCAST_ADV_DELETE,
	BTEV_BROADCAST_PA_START,
	BTEV_BROADCAST_PA_STOP,
	BTEV_BROADCAST_PAWR_DATA_REQ,
	BTEV_BROADCAST_PAWR_RSP_DATA_REPORT,

	BTEV_BROADCAST_SOURCE_CONFIG = 170,
	BTEV_BROADCAST_SOURCE_ENABLE,
	BTEV_BROADCAST_SOURCE_UPDATE,
	BTEV_BROADCAST_SOURCE_DISABLE,
	BTEV_BROADCAST_SOURCE_RELEASE,
	BTEV_BROADCAST_SOURCE_SENDDATA_EMPTY,
	BTEV_BROADCAST_SOURCE_ISO_PARAMS,

	/* broadcast sink */
	BTEV_BROADCAST_SYNC_ESTABLISH = 180,
	BTEV_BROADCAST_SYNC_PAST_ESTABLISH,
	BTEV_BROADCAST_SYNC_DATA_RECV_START,
	BTEV_BROADCAST_SYNC_DATA_RECV_STOP,
	BTEV_BROADCAST_SYNC_TERMINATE,
	BTEV_BROADCAST_SYNC_PA_REPORT,

	BTEV_BROADCAST_SINK_CONFIG = 190,
	BTEV_BROADCAST_SINK_ENABLE,
	BTEV_BROADCAST_SINK_UPDATE,
	BTEV_BROADCAST_SINK_DISABLE,
	BTEV_BROADCAST_SINK_RELEASE,
	BTEV_BROADCAST_SINK_BASE_CONFIG,
	BTEV_BROADCAST_SINK_SYNC,
	BTEV_BROADCAST_SINK_ISO_PARAMS,

	/* broadcast assistant */
	BTEV_BROADCAST_ASSISTANT_xxx = 200,

	/* scan delegator */
	BTEV_SCAN_DELEGATOR_xxx = 210,
}btmgr_inner_event_e;



/*
 * Call Control
 */
enum{
	BT_CALL_STATE_UNKNOWN   =      0x00,
	BT_CALL_STATE_INCOMING  =       0x01,
	BT_CALL_STATE_DIALING   =      0x02,	/* outgoing */
	BT_CALL_STATE_ALERTING  =      0x03,	/* outgoing */
	BT_CALL_STATE_ACTIVE  =        0x04,
	BT_CALL_STATE_LOCALLY_HELD  =  0x05,
	BT_CALL_STATE_REMOTELY_HELD =  0x06,
	/* locally and remotely held */
	BT_CALL_STATE_HELD   =         0x07,
	BT_CALL_STATE_SIRI   =         0x08,
};

struct bt_audio_call_info {
	uint8_t state;

	/*
	 * UTF-8 URI format: uri_scheme:caller_id such as tel:96110
	 *
	 * end with '\0' if valid, all-zeroed if invalid
	 */
	uint8_t remote_uri[BT_AUDIO_CALL_URI_LEN];
};


/*LEAUDIO MODE, BR Audio pause stratety*/
#define BR_PAUSE_STRATEGY_BY_AVRCP (1<<0)
#define BR_PAUSE_STRATEGY_BY_AVDTP (1<<1)

/* slave conn priority, larger means higer priority */
#define BT_AUDIO_PRIO_NONE	0
#define BT_AUDIO_PRIO_MEDIA_PAUSE (1 << 0) //media stream open, but avrcp pause
#define BT_AUDIO_PRIO_MEDIA	(1 << 1)
#define BT_AUDIO_PRIO_DONGLE_CALL (1 << 3)
#define BT_AUDIO_PRIO_CALL	(1 << 4)


/* maximum channels belongs to the same connection */
#define BT_AUDIO_CHAN_MAX	4

struct bt_audio_chan_restore_max {
	uint8_t count;
	struct bt_audio_chan chans[BT_AUDIO_CHAN_MAX];
};

struct bt_audio_kbps {
	uint16_t sample;
	/* NOTICE: sdu should be named frame_size */
	uint16_t sdu;
	/* NOTICE: interval should be named frame_duration */
	uint16_t interval;
	uint16_t kbps;
	uint8_t channels;
};



struct bt_audio_channel {
	sys_snode_t node;

	/*
	 * handle and id are enough to identify a audio stream in most cases,
	 * audio_handle is used in rare cases only, for example, get bt_clk.
	 */
	uint16_t audio_handle;
	uint8_t id;
	uint8_t dir;

	uint8_t state;	/* Audio Stream state */
	uint8_t format;
	uint8_t channels;	/* range: [1, 8] */
	uint8_t duration;	/* frame_duration; unit: ms, 7 means 7.5ms */
	uint32_t locations;	/* AUDIO_LOCATIONS_ */
	uint16_t kbps;
	uint16_t octets;
	uint16_t sdu;	/* max_sdu; unit: byte */
	uint8_t phy;
	uint8_t target_latency;
	uint32_t interval;	/* sdu_interval; unit: us */
	uint16_t sample;	/* sample_rate; unit: kHz */
	uint16_t audio_contexts;
	uint32_t delay;	/* presentation_delay */
	uint16_t max_latency;	/* max_transport_latency */
	uint8_t rtn;	/* retransmission_number */
	uint8_t framing;
	/* transport params: for LE Audio only now */
	uint8_t nse;
	uint8_t m_bn;
	uint8_t s_bn;
	uint8_t m_ft;
	uint8_t s_ft;
	uint32_t cig_sync_delay;
	uint32_t cis_sync_delay;
	uint32_t rx_delay;
	uint16_t cis_audio_handle;
};

struct bt_audio_call_inst {
	sys_snode_t node;

	uint16_t handle;
	uint8_t index;
	uint8_t state;

	/*
	 * UTF-8 URI format: uri_scheme:caller_id such as tel:96110
	 *
	 * end with '\0' if valid, all-zeroed if invalid
	 */
	uint8_t remote_uri[BT_AUDIO_CALL_URI_LEN];
};

struct bt_audio_conn {
	uint16_t handle;
	uint8_t type;	/* BT_TYPE_BR/BT_TYPE_LE */
	uint8_t role;	/* BT_ROLE_MASTER/BT_ROLE_SLAVE */
	bd_address_t addr;
	uint8_t prio;	/* BT_AUDIO_PRIO_CALL/BT_AUDIO_PRIO_MEDIA ... */

	uint8_t le_tws : 1;

    uint8_t is_br_tws:1;
    uint8_t is_lea:1;
	uint8_t cis_connected:1;

    uint8_t is_phone_dev:1;
	uint8_t prio_update :1;
	uint8_t fake_paused :1;
	uint8_t real_played :1;

	/* volume */
	uint32_t vol_cli_connected : 1;
	/* microphone */
	uint32_t mic_cli_connected : 1;

	uint16_t media_state;

	uint16_t a2dp_media_rx_cid;	

	/* for BR Audio only */
	uint16_t call_state;

	/* fake audio_contexts, for BR Audio only */
	uint16_t fake_contexts;

	sys_slist_t chan_list;	/* list of struct bt_audio_channel */

	/* for Call Terminal, the call list is attached to a connection */
	sys_slist_t ct_list;	/* list of struct bt_audio_call_inst */

	/* for LE master */
	struct bt_audio_endpoints *endps;
	struct bt_audio_capabilities *caps;

	sys_snode_t node;
};


struct bt_audio_runtime {
	uint8_t temporary_dis_lea_flag:1;
	uint8_t le_audio_pause_br_flag:1;
	uint8_t force_active_dev_type; /*BT_TYPE_BR:br;  BT_TYPE_LE:lea*/
	uint8_t le_audio_adv_enable;
	uint32_t le_audio_pause_br_timestamp;

	sys_slist_t conn_list;	/* list of struct bt_audio_conn */

	sys_slist_t broadcast_list;	/* list of struct bt_broadcast_conn */

	uint8_t broadcast_sink_enable : 1;
	uint8_t broadcast_sink_enabled : 1;

	int device_num;

	struct bt_audio_conn *active_slave;

	struct bt_audio_conn *inactive_slave;
	
	/* device which be interrupted by call  */	
	struct bt_audio_conn *interrupted_active_slave; 

	/*
	 * for Call Gateway, the call list is shared with all Call Terminals.
	 *
	 * NOTICE: support for LE Audio only for now.
	 */
	sys_slist_t cg_list;	/* list of struct bt_audio_call_inst */

	uint8_t  cur_active_stream;	/* current active stream */
	uint16_t cur_active_handle;	/* current active handle */

	uint8_t  take_over_flag;
};


struct bt_audio_runtime *bt_audio_get_context(void);

struct bt_audio_conn *find_conn(uint16_t handle);
struct bt_audio_channel *find_channel(uint16_t handle, uint8_t id);
struct bt_audio_conn *find_conn_by_prio(uint8_t type, uint8_t prio);

struct bt_audio_conn *find_active_slave(void);

int bt_manager_audio_get_role(uint16_t handle);
uint16_t bt_manager_audio_get_kbps(uint16_t sample, uint16_t sdu, uint16_t interval, uint8_t channels);


void bt_manager_audio_conn_event(int event, void *data, int size);
int bt_manager_audio_stream_event(int event, void *data, int size);
int bt_manager_audio_stream_fake(void *data, int size);

void bt_manager_media_event(int event, void *data, int size);

void bt_manager_call_event(int event, void *data, int size);

void bt_manager_volume_event(int event, void *data, int size);

void bt_manager_mic_event(int event, void *data, int size);


void bt_manager_broadcast_event(int event, void *data, int size);


int bt_manager_audio_conn_disconnect(uint16_t handle);



int bt_manager_audio_in_btcall(void);
int bt_manager_audio_in_btmusic(void);


int bt_manager_audio_update_volume(bd_address_t* addr, uint8_t vol);
bd_address_t* bt_manager_audio_lea_addr(void);

typedef int (*leaudio_device_callback_t)(uint16_t handle, uint8_t is_lea);
int bt_manager_audio_leaudio_dev_cb_register(leaudio_device_callback_t cb);


void bt_manager_audio_set_takeover_flag(uint8_t flag);
int bt_manager_audio_base_init(void);

int bt_manager_audio_disconnect_leaudio(void);
int bt_manager_audio_disconnect_inactive_audio_conn(void);

int bt_manager_audio_check_filter_for_leaudio(uint16_t handle);

int bt_manager_audio_le_audio_is_playing(void);
int bt_manager_audio_le_audio_is_connected(void);




void bt_manager_audio_dump_info(void);

int bt_manager_audio_support_leaudio(void);

#endif /*__BT_MANAGER_AUDIO_INNER_H__*/


