/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager.
*/

#ifndef __BT_MANAGER_LE_AUDIO_H__
#define __BT_MANAGER_LE_AUDIO_H__



/**
 * @brief LE Audio role configuration structure
 * 
 * Defines device capabilities for LE Audio Unicast/Broadcast roles.
 * Uses bitfields for compact representation of complex role combinations.
 * 
 * @usage Example 1 - Broadcast source and Broadcast sink:
 * struct bt_audio_role role = {
 *     .broadcast_source = 1,
 *     .broadcast_sink  = 1,
 * };
 */
struct bt_audio_role {
	/*
	 * call_gateway
	 * volume_controller
	 * microphone_controller
	 * media_device
	 * unicast_client
	 * broadcast_assistant
	 */
	/** Master role connections (0-7) */
	uint32_t num_master_conn : 3;

	/*
	 * call_terminal
	 * volume_renderer
	 * microphone_device
	 * media_controller
	 * unicast_server
	 * scan_delegator
	 * broadcast_sink
	 */
	/** Slave role connections (0-7) */
	uint32_t num_slave_conn : 3;

    /** BR/EDR coexistence support */
	uint32_t br : 1;

    /** Slave encryption capability */
	uint32_t encryption : 1;

 	/** Secure Connections requirement */
	uint32_t secure : 1;

	// Call roles
	uint32_t call_gateway : 1;
	uint32_t call_terminal: 1;

	// Volume roles
	uint32_t volume_controller : 1;
	uint32_t volume_renderer : 1;

	// Microphone roles
	uint32_t microphone_controller : 1;
	uint32_t microphone_device : 1;

	// Media roles
	uint32_t media_controller : 1;
	uint32_t media_device : 1;

	// Unicast roles
	uint32_t unicast_client : 1;
	uint32_t unicast_server : 1;

	/* group */
	uint32_t set_coordinator : 1;
	uint32_t set_member : 1;

	// Broadcast roles
	uint32_t broadcast_assistant : 1;
	uint32_t scan_delegator : 1;
	uint32_t broadcast_source : 1;
	uint32_t broadcast_sink : 1;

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

	/* Don't auto_enable adv when le audio disconnected */
	uint32_t adv_enable_when_disconnect : 1;

	/* When System ADV Exist several instances, need time division multiplexing */
	uint32_t adv_enable_by_TDM : 1;	

	 /** Set member configuration */
	uint8_t set_size;
	uint8_t set_rank;
	uint8_t set_sirk[16];	/* depends on sirk_enabled */
};



/**
 * @brief LE Audio capability container for dual-role devices
 * 
 * Aggregates both source and sink codec capabilities with context information.
 * Used for service discovery and codec negotiation in bidirectional audio scenarios.
 *
 * @usage Example - Headset with voice/music support:
 * struct bt_audio_capabilities_2 caps = {
 *     .handle = 0x0100,
 *     .source_cap_num = 1,
 *     .sink_cap_num = 1,
 *     .source_available_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL,
 *     .source_supported_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL;
 *	   .source_locations = BT_AUDIO_LOCATIONS_FL;
 *  
 *     .sink_available_contexts = BT_AUDIO_CONTEXT_MEDIA | BT_AUDIO_CONTEXT_CONVERSATIONAL,
 *     .sink_supported_contexts = BT_AUDIO_CONTEXT_MEDIA | BT_AUDIO_CONTEXT_CONVERSATIONAL;
 *	   .sink_locations = BBT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
 *  
 *     .cap = {
 *         [0] = { //Source capability (microphone) 
 *             .format = BT_AUDIO_CODEC_LC3,
 *             .durations = BT_SUPPORTED_FRAME_DURATION_10MS,
 *             .channels = BT_AUDIO_CHANNEL_COUNTS_1,
 *             .frames = 1,
 *             .sample = bt_supported_sampling_from_khz(16),
 *             .octets_min = 40,
 *             .octets_max = 120,
 *         },
 *         [1] = { // Sink capability (speaker)
 *             .format = BT_AUDIO_CODEC_LC3,
 *             .durations = BT_SUPPORTED_FRAME_DURATION_10MS, 
 *             .channels = BT_AUDIO_CHANNEL_COUNTS_1,
 *             .frames = 2,
 *             .sample = bt_supported_sampling_from_khz(48),
 *             .octets_min = 100,
 *             .octets_max = 155, 
 *         }
 *     }
 * };
 */
struct bt_audio_capabilities_2 {
	uint16_t handle;	/* for client to distinguish different server */

	/** Number of source codec configurations */
	uint8_t source_cap_num;
	/** Number of sink codec configurations */
	uint8_t sink_cap_num;

	/** Available audio contexts for source role (bitmask) */
	uint16_t source_available_contexts;
	/** Supported audio contexts for source role (bitmask) */	
	uint16_t source_supported_contexts;
	/** Spatial locations for source audio (bitmask) */	
	uint32_t source_locations;

	/** Available audio contexts for sink role (bitmask) */
	uint16_t sink_available_contexts;
	/** Supported audio contexts for sink role (bitmask) */	
	uint16_t sink_supported_contexts;
	/** Spatial locations for sink audio (bitmask) */
	uint32_t sink_locations;

	 /** Capability array (source first, then sink) */
	struct bt_audio_capability cap[2];
};

/**
 * @brief LE Audio Quality of Service (QoS) baseline configuration
 * 
 * Defines default QoS parameters for LE Audio streams. Used as foundation
 * for both unicast and broadcast scenarios.
 *
 * @usage Example - Low-latency media streaming:
 * struct bt_audio_preferred_qos_default qos = {
 *     .framing = BT_AUDIO_FRAMING_UNFRAMED,
 *     .phy = BT_AUDIO_PHY_2M,
 *     .rtn = 2,
 *     .latency = 15,        // 15ms max transport latency
 *     .delay_min = 10000,   // 10ms min presentation delay
 *     .delay_max = 40000    // 40ms max presentation delay
 * };
 */
struct bt_audio_preferred_qos_default {
    /** 
     * Frame boundary alignment:
     * - 0x00: Unframed
     * - 0x01: Framed
     */	
	uint8_t framing;

    /**
     * Transport PHY requirements:
     * - BT_AUDIO_PHY_1M
     * - BT_AUDIO_PHY_2M
     * - BT_AUDIO_PHY_CODED
     */	
	uint8_t phy;

    /** 
     * Retransmission attempts (0-16):
     * - Higher values improve reliability at cost of latency
     */	
	uint8_t rtn;

    /** 
     * Maximum transport latency (milliseconds):
     * - Range: 5ms - 4000ms
     */	
	uint16_t latency;	/* max_transport_latency */

	/** Absolute minimum presentation delay (microseconds) */
	uint32_t delay_min;	/* presentation_delay_min */

	/** Absolute maximum presentation delay (microseconds) */
	uint32_t delay_max;	/* presentation_delay_max */

	 /** Recommended minimum presentation delay (microseconds) */
	uint32_t preferred_delay_min;	/* presentation_delay_min */

	/** Recommended maximum presentation delay (microseconds) */
	uint32_t preferred_delay_max;	/* presentation_delay_max */
};

/**
 * @brief LE Audio unicast stream state machine
 * 
 * Tracks progress through the audio stream establishment sequence defined by
 * Bluetooth Core Specification 5.3+ for Unicast audio.
 *
 * IDLE → CODEC_CONFIGURED (via bt_manager_umr_stream_config_codec)
 * CODEC_CONFIGURED → QOS_CONFIGURED (via bt_manager_umr_stream_config_qos)
 * QOS_CONFIGURED → ENABLED (via bt_manager_umr_stream_enable)
 * ENABLED → STARTED (via bt_manager_umr_stream_start)
 * STARTED → DISABLED (via bt_manager_umr_stream_disable)
 * Any state → IDLE (via bt_manager_umr_stream_release)
 *  
 * @usage Example - Monitoring stream setup:
 * bt_audio_stream_state_e state = bt_manager_umr_stream_state(handle, id);
 * switch(state) {
 *     case BT_AUDIO_STREAM_CODEC_CONFIGURED:
 *         // Proceed with QoS configuration
 *         bt_manager_umr_stream_config_qos(...);
 *         break;
 *     case BT_AUDIO_STREAM_QOS_CONFIGURED:
 *         // Enable stream for playback
 *         bt_manager_umr_stream_enable(...);
 *         break;
 * }
 */
typedef enum bt_audio_stream_state{
	/** Initial state before codec configuration */
    BT_AUDIO_STREAM_IDLE =	0x0,
	/* the audio stream is codec configured, need to configure qos */
    BT_AUDIO_STREAM_CODEC_CONFIGURED =	0x1,
	/* the audio stream is qos configured, need to enable it */
	BT_AUDIO_STREAM_QOS_CONFIGURED = 0x2,
	/* the audio stream is enabled and wait for the sink to be ready */
	 BT_AUDIO_STREAM_ENABLED =	0x3,
	/* the audio stream is ready or is transporting */
	 BT_AUDIO_STREAM_STARTED = 0x4,
	/*
	 * the audio stream is disabled, but the stream may be working still,
	 * if the stream is stopped, it will transport to configured state.
	 */
	 BT_AUDIO_STREAM_DISABLED =	0x5,
}bt_audio_stream_state_e;

/* used to restore all current audio channels */
/**
 * @brief LE Audio channel state container for session restoration
 * 
 * Stores active audio channel configurations after by BT_UMR_STREAM_RESTORE event.
 *
 * @note: Triggers BT_UMR_STREAM_RESTORE event if bt_manager_umr_stream_restore
 * 
 * @usage Example
 * 
 * bt_manager_umr_stream_restore();
 * 
 * //tiggers BT_UMR_STREAM_RESTORE event, and restore all audio channels.
 * 
 * for (int i = 0; i < restore->count; i++) {
 *     struct bt_audio_chan_info info;
 *     bt_manager_umr_stream_info(&restore->chans[i], &info);
 *     // Reconfigure stream using saved parameters
 * }
 */
struct bt_audio_chan_restore {
	/** Number of active audio channels to restore */
	uint8_t count;

	/** Array of channel descriptors (runtime-determined size) */	
	struct bt_audio_chan chans[0];
};

/**
 * @brief LE Audio channel configuration container
 * 
 * Aggregates codec parameters and transport settings for both unicast
 * and broadcast audio streams. Used for stream inspection and validation.
 *
 * @usage Example - Debugging audio quality issues:
 * struct bt_audio_chan_info info;
 * bt_manager_umr_stream_info(chan, &info);
 * 
 * LOG_INF("Codec: %s, Sample: %dkHz, Bitrate: %dkbps",
 *         codec_format_to_str(info.format),
 *         info.sample,
 */  
struct bt_audio_chan_info {
	/** Codec format (LC3, LHDC, etc.) - BT_AUDIO_CODEC_* value */	
	uint8_t format;

	/** 
     * Audio channels (1-8):
     * - Mono: 1
     * - Stereo: 2 
     */
	uint8_t channels;	/* range: [1, 8] */

    /** 
     * Codec frame size per channel:
     * - LC3 @ 16kHz: 40 octets
     * - LC3 @ 48kHz: 155 octets 
     */	
	uint16_t octets;

    /** Sampling rate in kHz (16, 24, 32, 48, etc.) */	
	uint16_t sample;
	
    /** Calculated bitrate (kbps)*/	
	uint16_t kbps;

	/** ISO SDU size in bytes */	
	uint16_t sdu;

	/** Audio contexts bitmask (BT_AUDIO_CONTEXT_*) */	
	uint16_t contexts;
    
	/** Audio locations bitmask (BT_AUDIO_LOCATIONS_*) */
	uint32_t locations;

	/** SDU interval in microseconds (e.g. 10000us = 10ms) */
	uint32_t interval;

	/** Target latency in milliseconds */
	uint8_t target_latency;
	/** Frame duration in milliseconds (7 = 7.5ms) */
	uint8_t duration;

	/** Maximum transport latency (ms) */
	uint16_t max_latency;

	/** Presentation delay (μs) */
	uint32_t delay;

	/** Retransmission attempts (0-16) */
	uint8_t rtn;

	/** PHY mode (BT_AUDIO_PHY_*) */
	uint8_t phy;

	/** Framing mode (0=unframed, 1=framed) */
	uint8_t framing;

	/** CIG synchronization delay (μs) */
	uint32_t cig_sync_delay;

	/** CIS synchronization delay (μs) */
	uint32_t cis_sync_delay;

	/** Receiver ready delay (μs) */
	uint32_t rx_delay;

	/** Burst number (1-48) */
	uint8_t m_bn;

	/** Flush timeout (1-40) */
	uint8_t m_ft;

	/** indicate the audio connection handle */
	uint16_t audio_handle;
};



/**
 * @brief Initialize LE Audio subsystem with role configuration
 * 
 * Establishes device capabilities and prepares LE Audio stack resources.
 * Must be called before any LE Audio operations.
 *
 * @param role Pointer to role configuration structure defining:
 *             - Connection limits (master/slave)
 *             - Supported audio roles (call, media, broadcast etc)
 *             - Security requirements
 *             - Advanced features (relay, SIRK, latency control)
 *
 * @return 0 on success, others on failure
 *
 * @usage Basic initialization:
 * struct bt_audio_role config = {
 *     .num_slave_conn = 1,
 *     .unicast_server = 1,
 * };
 * bt_manager_lea_init(&config);
 * bt_manager_umr_start(); // Begin advertising
 */ 
int bt_manager_lea_init(struct bt_audio_role *role);


/**
 * @brief Deinitialize LE Audio subsystem and release resources
 * 
 * Performs clean shutdown of LE Audio stack components including:
 * - Stopping all advertising activities
 * - Disconnecting all LE Audio connections
 * - Releasing stream resources
 * - Clearing role configurations
 *
 * @return 0 on success, others on failure
 *
 * @usage Typical shutdown sequence:
 * bt_manager_umr_stop();      // Stop advertising first
 * bt_manager_lea_exit();     // Release LE Audio resources
 * bt_manager_deinit();       // General Bluetooth cleanup
 */
int bt_manager_lea_exit(void);

/**
 * @brief Initialize LE Audio server capabilities for Unicast Media Renderer (UMR)
 * 
 * Registers codec configurations and audio context support for both source 
 * (output) and sink (input) roles. Must be called after bt_manager_lea_init()
 * and before starting advertising.
 *
 * @param caps Pointer to capabilities structure containing:
 *             - Supported codec formats (LC3, LHDC, etc.)
 *             - Audio context bitmasks (conversational, media, etc.)
 *             - Spatial location support
 *             - Codec-specific parameters (frame sizes, sample rates)
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Headset with voice call support:
 * struct bt_audio_capabilities_2 caps = {
 *     .handle = 0x0100,
 *     .source_cap_num = 1,
 *     .sink_cap_num = 1,
 *     .source_available_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL,
 *     .sink_available_contexts = BT_AUDIO_CONTEXT_CONVERSATIONAL,
 *     .source_locations = BT_AUDIO_LOCATION_FRONT_LEFT,
 *     .sink_locations = BT_AUDIO_LOCATION_FRONT_LEFT,
 *     .cap = {
 *         [0] = { // Microphone capability
 *             .format = BT_AUDIO_CODEC_LC3,
 *             .durations = BT_SUPPORTED_FRAME_DURATION_10MS,
 *             .channels = 1,
 *             .sample = bt_supported_sampling_from_khz(16),
 *             .octets_min = 40,
 *             .octets_max = 120
 *         },
 *         [1] = { // Speaker capability
 *             .format = BT_AUDIO_CODEC_LC3,
 *             .durations = BT_SUPPORTED_FRAME_DURATION_10MS,
 *             .channels = 1,
 *             .sample = bt_supported_sampling_from_khz(48),
 *             .octets_min = 100,
 *             .octets_max = 155
 *         }
 *     }
 * };
 * bt_manager_umr_server_cap_init(&caps);
 */
int bt_manager_umr_server_cap_init(struct bt_audio_capabilities_2 *caps);


/**
 * @brief Configure LE Audio Unicast Media Renderer (UMR) QoS parameters
 * 
 * Establishes transport layer characteristics for audio streams based on role.
 * Must be called after capability initialization and before starting streams.
 *
 * @param source true for source role (microphone), false for sink (speaker)
 * @param qos Pointer to QoS structure containing:
 *            - Frame formatting requirements
 *            - PHY layer selection
 *            - Retransmission policy
 *            - Latency boundaries
 *            - Presentation delay constraints
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Voice call optimization:
 * struct bt_audio_preferred_qos_default qos = {
 *     .framing = BT_AUDIO_UNFRAMED_SUPPORTED,
 *     .phy = BT_AUDIO_PHY_2M,
 *     .rtn = 3,             // 3 retransmissions
 *     .latency = 20,        // 20ms max transport latency
 *     .delay_min = 15000,   // 15ms min presentation delay
 *     .delay_max = 35000    // 35ms max presentation delay
 * };
 * bt_manager_umr_server_qos_init(true, &qos); // Configure microphone path
 */
int bt_manager_umr_server_qos_init(bool source,
				struct bt_audio_preferred_qos_default *qos);



/**
 * @brief Start LE Audio Unicast Media Renderer (UMR) advertising
 * 
 * Initiates Bluetooth LE advertising with capabilities configured through:
 * - bt_manager_lea_init() - Role configuration
 * - bt_manager_umr_server_cap_init() - Codec capabilities
 * - bt_manager_umr_server_qos_init() - Transport parameters
 *
 * @return 0 on success, others on failure
 *
 * @usage Typical sequence:
 * bt_manager_lea_init(&role_config);
 * bt_manager_umr_server_cap_init(&codec_caps);
 * bt_manager_umr_server_qos_init(true, &qos_params); // For source role
 * bt_manager_umr_start(); // Begin discoverable advertising
 *
 * @note Advertising parameters:
 * - Uses connectable extended advertising (BT_LE_ADV_EXT_CONN)
 * - Includes full UMR service UUID in advertising data
 */
int bt_manager_umr_start(void);


/**
 * @brief Stop LE Audio Unicast Media Renderer (UMR) operations
 * 
 * Performs complete shutdown sequence for LE Audio unicast including:
 * - Stopping all advertising activities (both extended and periodic)
 * - Disconnecting all active LE Audio connections
 * - Releasing CIS/CIG resources
 * - Resetting stream state machines
 *
 * @return 0 on success, others on failuree
 *
 * @usage Typical shutdown sequence:
 * bt_manager_umr_stop();  // Stop advertising/connections
 * bt_manager_lea_exit();  // Release LE Audio resources
 */
int bt_manager_umr_stop(void);


/** get stream dir
	return BT_AUDIO_DIR_SINK or BT_AUDIO_DIR_SOURCE
*/
int bt_manager_umr_stream_dir(uint16_t handle, uint8_t id);

/** get stream state
	return bt_audio_stream_state_e
*/
int bt_manager_umr_stream_state(uint16_t handle, uint8_t id);

/*
 * get leAudio stream info
 *
 */
int bt_manager_umr_stream_info(struct bt_audio_chan *chan, struct bt_audio_chan_info *info);

int bt_manager_umr_set_name(uint8_t *name);
int bt_manager_umr_get_name(uint8_t *name_buffer, int name_buffer_len);
int bt_manager_umr_clear_paired_list(void);




/*
 * Notify the remote (Audio Source) that the local (Audio Sink) is ready to
 * receive/start the audio stream.
 *
 * Valid after stream is enabled
 */
int bt_manager_umr_stream_start(struct bt_audio_chan **chans,
				uint8_t num_chans);

/*
 * Notify the remote (Audio Source) that the local (Audio Sink) is going to
 * stop the audio stream.
 *
 * Valid after stream is disabled
 */
int bt_manager_umr_stream_stop(struct bt_audio_chan **chans, uint8_t num_chans);

int bt_manager_umr_stream_restore(void);

/*
 * start bt_audio slave adv, paired with bt_manager_audio_le_stop_adv()
 *
 * For LE Audio slave only, it will start adv. It is used to control adv
 * by the user layer.
 */
int bt_manager_umr_start_adv(void);
int bt_manager_umr_stop_adv(void);
int bt_manager_umr_adv_state(void);


/*
 * Media Control
 */
int bt_manager_umr_media_play(void);

int bt_manager_umr_media_stop(void);

int bt_manager_umr_media_pause(void);

int bt_manager_umr_media_play_next(void);

int bt_manager_umr_media_play_previous(void);

int bt_manager_umr_media_fast_forward(void);

int bt_manager_umr_media_fast_rewind(void);


/**
 * @brief get media status
 *
 * This routine provides to get media status .
 *
 * @return state of media status, see @bt_manager_media_status_e.
 */
int bt_manager_umr_media_get_status(void);

/*
 * Call Control
 */

/**
 * @brief get call status
 *
 * This routine provides to get call status .
 *
 * @return state of call status, see @bt_manager_call_status_e.
 */
int bt_manager_umr_call_get_status(void);


/* Accept the incoming call */
int bt_manager_umr_call_accept(void);

/* Terminate the call*/
int bt_manager_umr_call_terminate(void);


int bt_manager_umr_volume_set(uint8_t value);
int bt_manager_umr_volume_up(void);
int bt_manager_umr_volume_down(void);
int bt_manager_umr_volume_mute(void);
int bt_manager_umr_volume_unmute(void);
int bt_manager_umr_volume_unmute_up(void);
int bt_manager_umr_volume_unmute_down(void);


int bt_manager_umr_mic_mute(void);
int bt_manager_umr_mic_unmute(void);
int bt_manager_umr_mic_mute_disable(void);
int bt_manager_umr_mic_gain_set(uint8_t gain);





/**
 * @brief Broadcast Audio Subgroup Configuration (Auracast)
 * 
 * Defines codec parameters and stream characteristics for a subgroup within
 * a broadcast source. Each subgroup represents an independent audio stream
 * that can contain multiple Broadcast Isochronous Streams (BIS).
 *
 * @usage Example - Music streaming subgroup with stereo LC3:
 * struct bt_broadcast_subgroup_2 subgroup = {
 *     .num_bis = 2,
 *     .format = BT_AUDIO_CODEC_LC3,
 *     .frame_duration = BT_FRAME_DURATION_10MS,
 *     .blocks = 1,
 *     .sample_rate = 48,
 *     .octets = 155,
 *     .locations = BT_AUDIO_LOCATION_FRONT_LEFT | BT_AUDIO_LOCATION_FRONT_RIGHT,
 *     .language = BT_LANGUAGE_ENGLISH,
 *     .contexts = BT_AUDIO_CONTEXT_MEDIA,
 *     .bis = {
 *         [0] = {.locations = BT_AUDIO_LOCATIONS_FL},
 *         [1] = {.locations = BT_AUDIO_LOCATIONS_FR}
 *     }
 * };
 */
struct bt_broadcast_subgroup_2 {
	/** Number of BIS in subgroup (1-2) */
	uint8_t num_bis;

	/** Codec format (BT_AUDIO_CODEC_LC3, etc.) */
	uint8_t format;

    /** 
     * Frame duration in milliseconds:
     * - 0x00: 7.5ms
     * - 0x01: 10ms 
     */	
	uint8_t frame_duration;	

 	/** Codec frames per SDU (1-255) */
	uint8_t blocks;

	/** Sampling rate in kHz (16, 24, 48, etc.) */
	uint16_t sample_rate;	/* unit: kHz */

	/** Codec frame size in octets */
	uint16_t octets;

 	/** Spatial audio locations (BT_AUDIO_LOCATION_*) */	
	uint32_t locations;

	/** 3-byte language code (BT_LANGUAGE_*) */
	uint32_t language;

	/** Audio context bitmask (BT_AUDIO_CONTEXT_*) */
	uint16_t contexts;

	/** BIS configurations */
	struct bt_broadcast_bis bis[2];
};

/** Broadcast Source create parameters */

/**
 * @brief Broadcast Source Creation Parameters (Auracast)
 * 
 * Configures a Bluetooth LE Audio broadcast source with multiple audio streams.
 * Used with bt_manager_bms_create() to establish broadcast capabilities.
 *
 * @usage Example - Music concert broadcast:
 * struct bt_broadcast_qos qos = {
 *     .framing = BT_AUDIO_UNFRAMED,
 *     .interval = 10000,  // 10ms interval
 *     .latency = 20,     // 20ms max latency
 * };
 * 
 * struct bt_broadcast_subgroup_2 subgroups[1] = { // Stereo subgroups };
 * 
 * struct bt_manager_bms_create_param param = {
 *     .broadcast_id = 0x123456,
 *     .local_name = "local name",
 *     .broadcast_name = "broadcast name",
 *     .qos = &qos,
 *     .encryption = true,
 *     .broadcast_code = {0x01, 0x23}, // 16-byte code
 *     .num_subgroups = 1,
 *     .subgroup = subgroups,
 *     .periodic_adv_interval = 1600 // 2s interval (1600 * 1.25ms)
 * };
 * bt_manager_bms_create(&param);
 */
struct bt_manager_bms_create_param {
    /** 
     * 24-bit broadcast identifier:
     * - Values >0xFFFFFF: System generates random ID
     * - Values ≤0xFFFFFF: Use custom ID (must be unique)
     */	
	int32_t broadcast_id;

	/** Local device name for advertising */
	char *local_name;

	/** Broadcast session name for discovery */
	char *broadcast_name;

    /** 
     * Quality of Service configuration:
     * - Framing mode
     * - Transport interval
     * - Latency requirements
     */	
	struct bt_broadcast_qos *qos;

    /** 
     * Stream encryption enable:
     * - true: Requires broadcast_code for decryption
     * - false: Open broadcast
     */
	bool encryption;

    /** 
     * 16-byte encryption key:
     * - All zeros = no encryption
     * - Partial strings null-padded
     */
	uint8_t broadcast_code[16];

	/** Number of audio subgroups (1-31) */
	uint8_t num_subgroups;

	/** Array of audio stream configurations */
	struct bt_broadcast_subgroup_2 *subgroup;

    /** 
     * Periodic advertising interval:
     * - Units: 1.25ms increments
     * - Range: 0x0006 (7.5ms) - 0xFFFF (81.91s)
     */
	uint16_t periodic_adv_interval;

    /** 
     * BIG (Bisync Isochronous Group) parameters:
     * - Leave NULL for default ISO transport settings
     */	 
	struct bt_broadcast_source_big_param *big_param;
};


/**
 * @brief Broadcast Audio Channel Information Container
 * 
 * Aggregates operational parameters and status of a broadcast audio stream
 * (BIS). Used with bt_manager_broadcast_stream_info() for inspection and
 * diagnostics.
 *
 * @usage Example - Monitoring stream quality:
 * struct bt_broadcast_chan_info info;
 * bt_manager_broadcast_stream_info(chan, &info);
 * 
 * SYS_LOG_INF("Stream %d: %s %dkHz, %d channels, %dkbps", 
 *            chan->id,
 *            codec_format_to_str(info.format),
 *            info.sample,
 *            info.channels,
 *            info.kbps);
 */
struct bt_broadcast_chan_info {
	/** Codec format (BT_AUDIO_CODEC_LC3, etc.) */
	uint8_t format;
	/** 
     * Audio channels (1-8):
     * - 1: Mono
     * - 2: Stereo
     * - 4: Quadraphonic
     */
	uint8_t channels;
	
	/** Codec frame size per channel (octets) */
	uint16_t octets;

	/** Sampling rate in kHz (16, 24, 48, etc.) */
	uint16_t sample;

	/** Calculated bitrate (kbps) */
	uint16_t kbps;

	/** ISO SDU size in bytes */
	uint16_t sdu;

	/** Audio contexts bitmask (BT_AUDIO_CONTEXT_*) */
	uint16_t contexts;

	/** Spatial locations bitmask (BT_AUDIO_LOCATION_*) */
	uint32_t locations;

	/** SDU interval in microseconds (e.g. 10000μs = 10ms) */
	uint32_t interval;

	/** Frame duration in milliseconds (7 = 7.5ms) */
	uint8_t duration;

	/** transport latency (μs) */
	uint16_t transport_latency;

	/** BIG sync delay (μs) */
	uint32_t sync_delay;

	/** Presentation delay (μs) */
	uint32_t presentation_delay;

	/** Retransmission attempts (0-16) */
	uint8_t rtn;

	/** PHY mode (BT_AUDIO_PHY_1M/2M/CODED) */
	uint8_t phy;

	/** Framing mode (0=unframed, 1=framed) */
	uint8_t framing;

	/** Burst Number (packets per ISO interval) */
	uint8_t bn;

	/** Broadcast Isochronous Group handle */	
	uint8_t  big_handle;
	
	/** Underlying audio transport handle */
	uint16_t audio_handle;	
};

/**
 * @brief Retrieve operational parameters of a broadcast audio stream (BIS)
 * 
 * Populates a bt_broadcast_chan_info structure with current stream characteristics
 * including codec configuration, transport parameters, and synchronization status.
 *
 * @param chan Pointer to broadcast channel identifier containing:
 *             - handle: Broadcast group ID
 *             - id: BIS index within group
 * @param info Output structure to receive stream parameters
 * 
 * @return 0 on success, others on failure
 * 
 * @usage Example - Monitor stream quality:
 * struct bt_broadcast_chan chan = {
 *     .handle = 0x123456,  // Broadcast ID
 *     .id = 1              // BIS index
 * };
 * struct bt_broadcast_chan_info info;
 * 
 * if (bt_manager_broadcast_stream_info(&chan, &info) == 0) {
 *     printf("Stream %d: %dkHz %dch LC3 @ %dkbps\n", 
 *            chan.id, info.sample, info.channels, info.kbps);
 * }
 */
int bt_manager_broadcast_stream_info(struct bt_broadcast_chan *chan,
				struct bt_broadcast_chan_info *info);


/**
 * @brief Create and configure a Broadcast Audio Source (Auracast)
 * 
 * Initializes a LE Audio broadcast source with specified parameters including:
 * - Advertising identity (name, broadcast ID)
 * - Audio stream configurations (subgroups)
 * - Transport layer settings (QoS, encryption)
 * - Periodic advertising parameters
 *
 * @param param Configuration structure containing:
 *             - Broadcast identification parameters
 *             - Array of audio subgroup configurations
 *             - Encryption settings and broadcast code
 *             - BIG transport layer parameters
 *
 * @return 0 on success, others on failure
 *
 * @note triggers BT_BMS_CONFIG Event
 * 
 * @usage Example - Museum audio guide broadcast:
 * struct bt_manager_bms_create_param param = {
 *     .local_name = "MuseumGuide",
 *     .broadcast_name = "Ancient Egypt Exhibit",
 *     .num_subgroups = 2,
 *     .subgroup = subgroups,
 *     .periodic_adv_interval = 3200 // 4s interval
 * };
 * bt_manager_bms_create(&param);
 * 
 * event_hander(event, void* rep)
 * {
 *   if (BT_BMS_CONFIG == event){
 * 		bt_manager_bms_enable(rep->handle); // Activate broadcast
 *   }
 * }
 * @note Critical requirements:
 * 1. Must call bt_manager_lea_init() first
 * 2. Subgroup array must remain valid until bt_manager_bms_release()
 * 3. Broadcast code must be 16 bytes (zero-padded if shorter)
 */ 
int bt_manager_bms_create(struct bt_manager_bms_create_param *param);

/**
 * @brief Activate a configured Broadcast Audio Source
 * 
 * Enables audio streaming and prepares ISO transport layer for a previously
 * created broadcast source. Must be called after successful bt_manager_bms_create().
 *
 * @param handle Broadcast source identifier obtained from BT_BMS_CONFIG event
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Activate museum guide broadcast:
 * bt_manager_bms_create(&param);
 * bt_manager_bms_enable(handle); 
 * bt_manager_bms_start_adv(handle); // Begin periodic advertising
 *
 * @note Triggers BT_BMS_ENABLE event when complete
 * @warning Must configure BIG parameters (if custom) before calling this
 */
int bt_manager_bms_enable(uint32_t handle);

/**
 * @brief Temporarily disable an active Broadcast Audio Source
 * 
 * Stops audio streaming while maintaining broadcast source configuration.
 * Preserves subgroup parameters and BIG transport settings for quick re-enablement.
 *
 * @param handle Broadcast source identifier obtained from BT_BMS_CONFIG event
 * @return 0 on success, others on failure
 *
 * @usage Example - Pausing museum guide during closing hours:
 * bt_manager_bms_disable(museum_handle);
 * // Broadcast stops but configuration remains
 * bt_manager_bms_enable(museum_handle); // Quick resume next morning
 *
 * @note Key effects:
 * 1. Stops ISO data transmission
 * 2. Stops periodic advertising and exteranl advertising
 * 3. Preserves encryption and codec configurations
 * 4. Triggers BT_BMS_DISABLE event on completion
 */
int bt_manager_bms_disable(uint32_t handle);

/**
 * @brief Permanently release a Broadcast Audio Source
 * 
 * Cleans up all resources associated with a broadcast source including:
 * - Stopping and removing advertising sets
 * - Releasing ISO transport layer resources
 * - Freeing subgroup configurations
 * - Invalidating broadcast handle
 *
 * @param handle Broadcast source identifier obtained from BT_BMS_CONFIG event
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Cleanup museum guide broadcast:
 * bt_manager_bms_stop_adv(handle);
 * bt_manager_bms_disable(handle);
 * bt_manager_bms_release(handle); // Resources freed
 *
 * @note Triggers BT_BMS_RELEASE event upon completion
 * @warning Irreversible operation - broadcast ID becomes invalid
 */
int bt_manager_bms_release(uint32_t handle);

/**
 * @brief Activate extended advertising for a Broadcast Audio Source
 * 
 * Initiates both extended advertising for a configured broadcast source.
 * Must be called after successful bt_manager_bms_enable().
 *
 * @param handle Valid broadcast source handle obtained from BT_BMS_CONFIG event
 * @return 0 on success, others on failure
 * @usage Example - Start museum guide advertising:
 * bt_manager_bms_enable(museum_handle);
 * bt_manager_bms_start_adv(museum_handle); // Begin discoverable advertising
 *
 * @note Advertising details:
 * 1. Uses extended advertising set configured during bt_manager_bms_create()
 * 2. Includes mandatory Basic Audio Announcement and Codec Specific datass
 * 3. In generally, bt_manager_bms_start_adv no need be called.
 */
int bt_manager_bms_start_adv(uint32_t handle);

/**
 * @brief Halt extend advertising for a Broadcast Audio Source
 * 
 * Stops extended advertising while maintaining broadcast configuration. 
 * Does not release resources and dose not disable audio streaming.
 * Periodic advertising still sending , bis iso still advertising.
 * If BMR has been sync BMS bis, still playing.
 *
 * @param handle Valid broadcast source handle obtained from BT_BMS_CONFIG event
 * @return 0 on success, others on failure
 *
 * @usage Example - Temporary extend advertising suspension:
 * bt_manager_bms_stop_adv(museum_handle);
 * 
 * bt_manager_bms_start_adv(museum_handle); // Resume advertising
 *
 * @note Key effects:
 * 1. Stops extended advertising
 * 2. Preserves BIG configuration and audio streams
 * 3. In TWS, when bmr has synced bms bis, bms called bt_manager_bms_stop_adv() to avoid the thirdparty playing.
 */
int bt_manager_bms_stop_adv(uint32_t handle);


/**
 * @brief Transmit vendor-specific extended advertising data
 * 
 * Sends custom payload through a broadcast source's extended advertising channel.
 * Used for proprietary data exchange before establishing periodic advertising sync.
 *
 * @param handle Valid broadcast source handle from BT_BMS_CONFIG event
 * @param buf    Buffer containing vendor-specific payload
 * @param len    Payload length (1-64 bytes)
 * @param type   Bluetooth SIG assigned data type:
 *              - 0x00 = BT_DATA_MANUFACTURER_DATA (default)
 *              - 0x16 = BT_DATA_SVC_DATA16
 *              - Other SIG-approved types
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Send device capability info:
 * uint8_t payload[3] = {VS_COMPANY_ID, 0x01, 0x80}; // CID + stereo support
 * bt_manager_bms_vnd_ext_adv_send(handle, payload, sizeof(payload), 0);
 *
 * @note Implementation details:
 * 1. Overwrites previous extended advertising payload
 * 2. Takes effect immediately on next advertising interval
 * 3. Shares advertising bandwidth with bms extended advertising channel
 */
int bt_manager_bms_vnd_ext_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);


/**
 * @brief Transmit vendor-specific periodic advertising data
 * 
 * Sends custom payload through a broadcast source's periodic advertising channel.
 * Used for proprietary data exchange between compatible broadcast sources and sinks.
 *
 * @param handle Valid broadcast source handle from BT_BMS_CONFIG event
 * @param buf    Buffer containing vendor-specific payload
 * @param len    Payload length (1-64 bytes)
 * @param type   Bluetooth SIG assigned data type:
 *              - 0x00 = BT_DATA_MANUFACTURER_DATA (default)
 *              - 0x16 = BT_DATA_SVC_DATA16
 *              - Other SIG-approved types
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Send battery level to paired sinks:
 * uint8_t payload[4] = {VS_COMPANY_ID, 0x01, 0x75, 0x3C}; // CID + battery 75%
 * bt_manager_bms_vnd_per_adv_send(handle, payload, sizeof(payload), 0);
 *
 * @note Implementation details:
 * 1. Queues data for next periodic advertising interval
 * 2. Maintains transmission order through internal FIFO
 * 3. Shares bandwidth with bms periodic advertising channel
 */ 
int bt_manager_bms_vnd_per_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type);



/**
 * @brief Broadcast Sink Configuration Parameters
 * 
 * Defines filtering criteria and synchronization policies for discovering
 * and connecting to LE Audio broadcast sources (Auracast).
 *
 * @usage Example - Museum guide sink configuration:
 * struct bt_manager_bmr_create_param param = {
 *     .filter_by_company_id = 1,
 *     .company_id = 0x00AABB,       // Museum's Bluetooth company ID
 *     .filter_by_rssi = 1,
 *     .rssi = -70,                // Only sync to strong signals
 *     .sync_locations = BT_AUDIO_LOCATION_FRONT_LEFT
 * };
 * bt_manager_bmr_start(&param);
 *
 * @note Configuration details:
 * 1. Bitfield filters enable corresponding criteria (1=active, 0=ignore)
 * 2. Spatial locations use BT_AUDIO_LOCATION_* bitmask definitions
 */
struct bt_manager_bmr_create_param {
	/** Use spatial location filtering for auto-sync */
	uint16_t sync_by_locations:1;

	/** Filter by local device name match */
	uint16_t filter_by_local_name:1;

	/** Filter by broadcast session name */
	uint16_t filter_by_broadcast_name:1;

	/** Filter by specific broadcast ID */
	uint16_t filter_by_broadcast_id:1;

	/** Filter by manufacturer company ID */
	uint16_t filter_by_company_id:1;

	/** Filter by 16-bit service UUID */
	uint16_t filter_by_uuid16:1;

	/** Filter by RSSI signal strength */
	uint16_t filter_by_rssi:1;

    /** 
     * Spatial locations bitmask (BT_AUDIO_LOCATION_*) for 
     * directional audio capture
     */
	uint32_t sync_locations;

	/** Local device name filter (UTF-8 string) */
	uint8_t* local_name;

	/** Broadcast session name filter */
	uint8_t* broadcast_name;

	/** Specific broadcast identifier (24-bit) */
	uint32_t broadcast_id;

	/** Manufacturer organization ID (Bluetooth SIG assigned) */
	uint32_t company_id;

	/** Service UUID filter */
	uint16_t uuid16;

	/** 
     * Minimum RSSI threshold (-127 to +20 dBm)
     * Used with filter_by_rssi flag
     */	
	uint8_t  rssi;

	/** 
     * callback Function for scan PBA info see@struct bt_broadcast_info
     * Used with upper custom filtering BMS 
     * return 0: Match
     */	
	bt_broadcast_scan_filter_cb scan_filter_cb;
};

/**
 * @brief Register callback for vendor-specific extended advertising reception
 * 
 * Sets up a handler to process custom payloads received through broadcast sink's
 * extended advertising channels. Used for proprietary data exchange with sources.
 *
 * @param cb Callback function with signature:
 *          int callback(uint32_t handle, const uint8_t *buf, uint16_t len)
 *          - handle: Broadcast source identifier
 *          - buf: Received payload buffer
 *          - len: Payload length (1-64 bytes)
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Process museum guide encryption data:
 * int ext_adv_cb(uint32_t handle, const uint8_t *buf, uint16_t len) {
 *     if (buf[0] == MUSEUM_COMPANY_ID) {
 *         memcpy(broadcast_code, buf+1, 16); // Extract encryption key
 *     }
 *     return 0;
 * }
 * bt_manager_bmr_register_ext_adv_rx_cb(ext_adv_cb);
 *
 * @note Callback context:
 * 1. Executes in Bluetooth Receive task context
 * 2. Buffer contents only valid during callback execution
 * 3. Handle correlates to BT_BMR_BASE_CONFIG events
 * @warning Must be called before bt_manager_bmr_start()
 */
int bt_manager_bmr_register_ext_adv_rx_cb(bt_broadcast_vnd_rx_cb cb);

/**
 * @brief Register callback for vendor-specific periodic advertising data reception
 * 
 * Sets up a handler to process custom payloads received through a broadcast sink's
 * periodic advertising synchronization. Used for proprietary data exchange after
 * establishing periodic sync.
 *
 * @param handle Valid broadcast sink handle obtained from BT_BMR_BASE_CONFIG event
 * @param cb     Callback function with signature:
 *               int callback(uint32_t handle, const uint8_t *buf, uint16_t len)
 *               - handle: Broadcast source identifier
 *               - buf: Received payload buffer
 *               - len: Payload length (1-64 bytes)
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Receive encrypted metadata:
 * int per_adv_cb(uint32_t handle, const uint8_t *buf, uint16_t len) {
 *     if (len >= 3 && buf[0] == 0x34 && buf[1] == 0x12) { // Vendor ID 0x1234
 *         memcpy(current_track_info, buf+2, len-2);
 *     }
 *     return 0;
 * }
 * bt_manager_bmr_register_periodic_adv_rx_cb(sink_handle, per_adv_cb);
 *
 * @note Implementation details:
 * 1. Callback executes in Bluetooth Receive task context
 * 2. Buffer contents only valid during callback execution
 * 3. Handle correlates to BT_BMR_BASE_CONFIG events
 * @warning Must be called after receive BT_BMR_BASE_CONFIG event
 */
int bt_manager_bmr_register_periodic_adv_rx_cb(uint32_t handle,
				bt_broadcast_vnd_rx_cb cb);

/**
 * @brief Initialize and start Broadcast Sink (BMR) operations
 * 
 * Begins scanning for LE Audio broadcast sources using configured filtering criteria.
 * Establishes base synchronization and prepares for periodic advertising reception.
 *
 * @param param Configuration structure containing:
 *            - Filtering criteria (name, company ID, RSSI, etc)
 *            - Spatial audio synchronization policy
 *            - Vendor-specific matching parameters
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Museum guide receiver:
 * struct bt_manager_bmr_create_param param = {
 *     .filter_by_company_id = 1,
 *     .company_id = 0x00AABB,
 *     .sync_locations = BT_AUDIO_LOCATION_FRONT_LEFT
 * };
 * bt_manager_bmr_start(&param);
 *
 * @note details:
 * 1. Scanning filter policy (name, company ID, RSSI, etc) success, Triggers BT_BMR_SYNC event.
 * 2. Create sync periodic advertising.
 * 2. Sync pa success, Triggers BT_BMR_CONFIG and BT_BMR_BASE_CONFIG event.
 * 3. ISO BIG sync connectd success, Triggers BT_BMR_ENABLE event.
 * @warning Requires bt_manager_lea_init() prior to calling
 */
int bt_manager_bmr_start(struct bt_manager_bmr_create_param* param);

/**
 * @brief Halt Broadcast Sink operations and release resources
 * 
 * Terminates all active broadcast sink activities including:
 * - Periodic advertising synchronization
 * - BIS audio stream reception
 * - Vendor-specific data scanning
 * 
 * @return 0 on success, others on failure
 *
 * @usage Example - Shutdown museum guide receiver:
 * bt_manager_bmr_stop();            // Then terminate sink operations
 * 
 * @note Key effects:
 * 1. Removes all periodic advertising syncs
 * 2. Releases BIG synchronization resources
 * 3. Clears vendor-specific callback registrations
 * 4. Triggers BT_BMR_RELEASE event on completion
 */
int bt_manager_bmr_stop(void);

/**
 * @brief Set broadcast code to synchronize with Broadcast Audio Stream (BIS)
 * 
 * If the broadcast source BIS encrypted, Must be called to set broadcast code 
 * after receiving BT_BMR_BASE_CONFIG event.
 *
 * @param handle Broadcast source handle from BT_BMR_BASE_CONFIG event
 * @param bis_indexes Bitmask of BIS indexes to sync (LSB = BIS 1)
 * @param broadcast_code 16-byte encryption code (NULL for unencrypted streams)
 *
 * @return 0 on success, others on failure
 *
 * @usage Example - Join museum guide audio streams:
 * // After BT_BMR_BASE_CONFIG event
 * uint32_t bis_mask = (1 << 0) | (1 << 1); // Sync BIS 1 and 2
 * const uint8_t code[16] = {0xAA, 0xBB...};
 * bt_manager_bmr_sync(museum_handle, bis_mask, code);
 *
 * @note Key functionality:
 * 1. Validates BIS index range (1-31)
 * 2. Configures ISO transport layer
 * 3. Enables audio stream reception
 *
 * @warning Broadcast code must match source's encryption settings
 */
int bt_manager_bmr_sync(uint32_t handle, uint32_t bis_indexes,
				const uint8_t broadcast_code[16]);



#endif /*__BT_MANAGER_LE_AUDIO_H__*/


