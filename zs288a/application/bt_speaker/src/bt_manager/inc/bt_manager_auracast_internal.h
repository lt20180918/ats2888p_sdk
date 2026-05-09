#ifndef __BT_MANAGER_AURACAST_INTERNAL_H__
#define __BT_MANAGER_AURACAST_INTERNAL_H__

/*
 * BT Auracast broadcast audio
 */

/*
 * BT Broadcast Stream state
 */
#define BT_BROADCAST_STREAM_IDLE	0x0
#if 0
/* the broadcast audio stream is codec configured, need to configure qos */
#define BT_BROADCAST_STREAM_CODEC_CONFIGURED	0x1
/* the broadcast audio stream is qos configured, need to enable it */
#define BT_BROADCAST_STREAM_QOS_CONFIGURED	0x2
/* the broadcast audio stream is is ready or is transporting */
#define BT_BROADCAST_STREAM_STREAMING	0x3
#else
/* the broadcast audio stream is codec/qos configured, need to enable it */
#define BT_BROADCAST_STREAM_CONFIGURED	0x1
/* the broadcast audio stream is is ready or is transporting */
#define BT_BROADCAST_STREAM_STREAMING	0x2
#endif



struct bt_broadcast_channel {
	sys_snode_t node;

	/*
	 * handle and id are enough to identify a audio stream in most cases,
	 * audio_handle is used in rare cases only, for example, get bt_clk.
	 */
	uint16_t audio_handle;
	uint8_t id;
	uint8_t big_handle;

	uint8_t state;	/* BT Broadcast Stream state */
	uint8_t format;
	uint8_t channels;	/* range: [1, 8] */
	uint8_t duration;	/* frame_duration; unit: ms, 7 means 7.5ms */
	uint32_t locations;	/* AUDIO_LOCATIONS_ */
	uint16_t kbps;
	uint16_t octets;
	uint16_t sdu;	/* max_sdu; unit: byte */
	uint8_t phy;
#if 0
	uint8_t target_latency;
#endif

	/* NOTE: QoS is common for all BIS, need to optimize it?! */
	uint32_t interval;	/* sdu_interval; unit: us */
	uint16_t sample;	/* sample_rate; unit: kHz */
	uint16_t audio_contexts;
	uint32_t presentation_delay;	/* presentation_delay; unit: us */
	uint16_t transport_latency;	/* transport_latency; unit: us */
	uint16_t sync_delay;	/* BIG sync delay; unit: us*/
	uint8_t rtn;	/* retransmission_number */
	uint8_t framing;
	uint8_t bn;	/** The number of new payloads in each BIS event */
};

struct bt_broadcast_conn {
	uint32_t handle;
	uint8_t role;	/* BT_ROLE_MASTER/BT_ROLE_SLAVE */

	// TODO: need?
	uint8_t prio;	/* BT_AUDIO_PRIO_MEDIA ... */
	uint8_t is_stopping : 1;

	sys_slist_t chan_list;	/* list of struct bt_broadcast_channel */

	sys_snode_t node;
};

bool bt_manager_in_auracast(void);

#endif
