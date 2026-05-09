/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager.
*/

#ifndef __BT_MANAGER_H__
#define __BT_MANAGER_H__
#include <stream.h>

#include "btif_base.h"
#include "btif_dm.h"
#include "btif_br_conn.h"
#include "btif_a2dp.h"
#include "btif_avrcp.h"
#include "btif_hfp.h"
#include "btif_hfg.h"
#include "btif_spp.h"
#include "btif_hid.h"
#include "btif_did.h"
#include "btif_le_audio.h"
#include "btif_tws.h"

#include "bt_manager_config.h"
#include "bt_manager_br.h"
#include "bt_manager_ble.h"
#include "bt_manager_lea.h"
#include "bt_manager_pawr.h"
#include "bt_manager_tws_pawr.h"
#include "bt_manager_gatt_over_br.h"


/**
 * @defgroup bt_manager_apis Bt Manager APIs
 * @ingroup bluetooth_system_apis
 * @{
 */

 /** @brief Maximum length of phone number */
#define MAX_PHONE_NUM_LEN               (16)
/** @brief Maximum length for remote device names */
#define MAX_REMOTE_NAME_LEN        (30)
/** @brief Length of Bluetooth device address (BD_ADDR) */
#define BT_DEV_ADDR_LEN            (6)

/** @brief Bluetooth Low Energy connection type identifier */
#define BT_TYPE_LE  BT_GAP_CONN_TYPE_LE
/** @brief Bluetooth BR/EDR (Classic) connection type identifier */
#define BT_TYPE_BR  BT_GAP_CONN_TYPE_BR

/** @brief Audio context combination for call-related scenarios */
#define BT_AUDIO_CONTEXT_CALL	(BT_AUDIO_CONTEXT_CONVERSATIONAL | \
				BT_AUDIO_CONTEXT_RINGTONE)

#define SPP_UUID_LEN       BTSRV_SPP_UUID_LEN //16 bytes.

/** @brief Bluetooth audio stream types */
typedef enum{
    BT_AUDIO_STREAM_NONE     =   0,  /**< No active audio stream */
    BT_AUDIO_STREAM_BR_CALL  =   1,  /**< BR/EDR call audio */
    BT_AUDIO_STREAM_BR_MUSIC =   2,  /**< BR/EDR music audio */
    BT_AUDIO_STREAM_LE_CALL  =   3,  /**< LE Audio call */
    BT_AUDIO_STREAM_LE_MUSIC =	 4,  /**< LE Audio media */
	BT_AUDIO_STREAM_LE_TWS   =   5,  /**< LE TWS audio */  
}bt_audio_stream_e;

// Alias to Zephyr's standard bt_addr_t for compatibility
#define bd_address_t  bt_addr_t

/**
 * @brief Audio stream transition report structure
 * 
 * Used in BT_AUDIO_SWITCH events to notify about active audio stream changes
 * between different Bluetooth profiles and technologies.
 *
 * @param handle Bluetooth connection handle (0x0000-0x0EFF per spec)
 * @param stream Audio stream type from @ref bt_audio_stream_e enumeration:
 *              - 0: No active stream
 *              - 1: BR/EDR Call (HFP)
 *              - 2: BR/EDR Media (A2DP)
 *              - 3: LE Audio Call
 *              - 4: LE Audio Media
 *              - 5: LE TWS relay
 *
 * @code
 * // Example callback handling
 * void audio_switch_handler(struct bt_manager_stream_report *rep) {
 *     if(rep->stream == BT_AUDIO_STREAM_BR_CALL) {
 *         enable_voice_route(rep->handle);
 *     }
 * }
 * @endcode
 */
struct bt_manager_stream_report{
	uint16_t handle;  /**< Connection handle */
	uint8_t stream;   /**< Active audio stream type */
};

/**
 * @brief Audio volume change report structure
 * 
 * Used in BT_VOLUME_VALUE events to notify about volume changes across different
 * audio streams and control sources.
 *
 * @param handle    Bluetooth connection handle (0x0000-0x0EFF per spec)
 * @param volume    Current volume level (0-16)
 * @param from_phone Volume change origin: 
 *                 - 0: Local device adjustment
 *                 - 1: Remote phone initiated
 * @param stream_source Audio stream type from bt_audio_stream_e:
 *                    - 1: BR/EDR Call (HFP)
 *                    - 2: BR/EDR Media (A2DP)
 *                    - 3: LE Audio Call
 *                    - 4: LE Audio Media
 *
 * @code
 * // Example volume sync handler
 * void volume_handler(struct bt_manager_volume_report *rep) {
 *     if(rep->stream_source == BT_AUDIO_STREAM_BR_CALL) {
 *         set_voice_volume(rep->volume);
 *     }
 * }
 * @endcode
 */
struct bt_manager_volume_report {
	uint16_t handle;  /**< Connection handle */
	uint8_t volume;   /**< Volume level (0-16) */
	uint8_t from_phone; /**< Volume change origin */
	uint8_t stream_source; /**< Audio stream type */
};

/**
 * @brief Media control event report structure
 * 
 * Used in media control events (BT_MEDIA_PLAY/BT_MEDIA_PAUSE) to indicate
 * which connection triggered the media operation.
 *
 * @param handle Bluetooth connection handle (0x0000-0x0EFF per spec)
 *               - Identifies the source device for media commands
 *               - Matches ACL connection handles from stack
 *
 * @code
 * // Example event handler
 * void media_control_handler(uint8_t event, struct bt_manager_media_report *rep) {
 *     if(event == BT_MEDIA_PLAY) {
 *         start_playback(rep->handle);
 *     }
 * }
 * @endcode
 */
struct bt_manager_media_report {
	uint16_t handle;
};


/**
 * @brief Media metadata attribute container
 * 
 * @param id          Attribute type identifier:
 *                   - 0x00000001: Track Title
 *                   - 0x00000002: Artist Name
 *                   - 0x00000003: Album Name
 *                   - 0x00000006: Genre
 *                   - 0x00000007: Track Duration
 * @param character_id Text encoding format:
 *                   - 0x006A: UTF-8
 *                   - 0x006B: UTF-16
 * @param len         Length of attribute data in bytes
 * @param data        Pointer to raw attribute bytes
 *
 * Used in BT_MEDIA_UPDATE_ID3_INFO events to transport metadata through
 * Bluetooth profiles like AVRCP and LE Audio Media Control.
 */
struct bt_manager_attribute_info {
	uint32_t id;  
	uint16_t character_id;
	uint16_t len;
	uint8_t *data;
} __packed;

/**
 * @brief Bluetooth media metadata container
 * 
 * Used to transport ID3 tag information and other media metadata through
 * BT_MEDIA_UPDATE_ID3_INFO events.
 *
 * @param handle      12-bit connection handle (0x0000-0x0EFF) identifying stream
 * @param num_of_item Number of metadata attributes contained
 * @param item        Flexible array of attribute structures containing:
 *                    - Attribute ID (title, artist, album etc)
 *                    - Character set/encoding type
 *                    - Raw metadata payload
 *
 * @see bt_manager_attribute_info
 * @see BT_MEDIA_UPDATE_ID3_INFO event
 */
struct bt_manager_media_id3_info {
	uint16_t handle;
	uint8_t num_of_item;

	struct bt_manager_attribute_info item[0];
};

/**
 * @brief Media playback position report
 * 
 * @param handle  12-bit connection handle (0x0000-0x0EFF) identifying stream
 * @param pos_ms  Current playback time in milliseconds (0 = track start)
 *
 * Used in BT_MEDIA_UPDATE_PLAY_POS events to synchronize media playback position.
 */
struct bt_manager_media_play_pos {
	uint16_t handle;
	uint32_t pos_ms;       /**< Playback time by ms.*/
	uint32_t duration_ms;   /**< track total duration time by ms.*/
};



/**
 * @brief TWS (True Wireless Stereo) communication event report structure
 * 
 * Used reporting event between TWS earbuds through BT_TWS_EVENT。
 *
 * @param cmd_id    TWS command type (e.g. volume sync, play/pause states)
 * @param cmd_len   Length of command data (0-32 bytes)
 * @param cmd_data  Command payload
 *
 * @code
 * // Example volume synchronization handler
 * void tws_event_handler(uint8_t event, struct bt_manager_tws_report *rep) {
 *     if(event == BT_TWS_EVENT) {
 *         if (rep->cmd_id == TWS_CMD_VOLUME_UPDATE) {
 *             set_tws_volume(rep->cmd_data[0]);
 *         }
 *     }
 * }
 * 
 * @endcode
 */
struct bt_manager_tws_report {
	uint8_t  cmd_id;
	uint8_t  cmd_len;
	uint8_t  cmd_data[32];	
};

/**
 * @brief Bluetooth-synchronized Real-Time Clock report structure
 * 
 * Used in BT_RTC_TIME_UPDATE events to propagate time synchronization updates
 * from connected devices like smartphones. Matches common RTC implementations
 * with millisecond precision.
 *
 * @param tm_sec    Seconds 0-59
 * @param tm_min    Minutes 0-59  
 * @param tm_hour   Hours 0-23
 * @param tm_mday   Day of month 1-31
 * @param tm_mon    Month 1-12 (Jan-Dec)
 * @param tm_wday   Weekday 0-6 (Sun-Sat)
 * @param tm_year   Year (e.g. 2023)
 * @param tm_ms     Milliseconds 0-999
 *
 * @code
 * void rtc_update_handler(struct bt_manager_rtc_report *rtc) {
 *     struct tm sys_time = {
 *         .tm_year = rtc->tm_year - 1900,
 *         .tm_mon = rtc->tm_mon - 1,
 *         .tm_mday = rtc->tm_mday,
 *         .tm_hour = rtc->tm_hour,
 *         .tm_min = rtc->tm_min,
 *         .tm_sec = rtc->tm_sec
 *     };
 *     settimeofday(&sys_time, NULL);
 * }
 * @endcode
 */
struct bt_manager_rtc_report{
	uint8_t tm_sec;
	uint8_t tm_min;
	uint8_t tm_hour;
	uint8_t tm_mday;
	uint8_t tm_mon;
	uint8_t tm_wday;
	uint16_t tm_year;
	uint16_t tm_ms;
};

/**
 * @brief Bluetooth disconnection report structure
 * 
 * Provides detailed information about a disconnection event for both BR/EDR and LE links.
 *
 * @param handle  Connection handle (0x0000-0x0EFF per Bluetooth spec)
 * @param type    Connection type:
 *                - BT_TYPE_BR: BR/EDR (Classic)
 *                - BT_TYPE_LE: Low Energy
 * @param reason  HCI disconnect reason code:
 *                - 0x13: Remote User Terminated Connection
 *                - 0x08: Connection Timeout
 *                - 0x05: Authentication Failure
 *                - 0x3E: Pairing Not Allowed
 *                (Full list in Bluetooth Core Spec v5.3, Vol 2, Part D)
 *
 * @code
 * void disconnect_handler(struct bt_manager_discon_report *rep) {
 *     if(rep->type == BT_TYPE_BR) {
 *         if(rep->reason == 0x05) {
 *             show_auth_error();
 *             stop_reconnection_attempts();
 *         }
 *     }
 * }
 * @endcode
 */
struct bt_manager_discon_report {
	uint16_t handle;
	uint8_t  type;	
	uint8_t  reason;
};

/**
 * @brief Bluetooth connection establishment report
 * 
 * Provides critical information about newly established Bluetooth connections
 *
 * @param handle 12-bit connection handle (0x0000-0x0EFF) for internal tracking
 * @param type   Connection type:
 *                - BT_TYPE_BR: BR/EDR (Classic)
 *                - BT_TYPE_LE: Low Energy
 *
 * @code
 * void connection_handler(struct bt_manager_conn_report *rep) {
 *     if(rep->type == BT_TYPE_BR) {
 *         init_hfp_profile(rep->handle);
 *     } else if(rep->type == BT_TYPE_LE) {
 *         start_le_services(rep->handle);
 *     }
 * }
 * @endcode
 */
struct bt_manager_conn_report {
	uint16_t handle;
	uint8_t  type;
};


/**
 * @brief Bluetooth system event types
 * 
 * Comprehensive list of all Bluetooth-related system events with parameter specifications.
 * Used in the bt_manager_event_callback_t function signature.
 */
typedef enum {
    /** 
     * @brief Bluetooth subsystem initialization complete
     * @note No extra parameters - indicates stack is ready for operations
     */
	BT_READY = 1,

    /** 
     * @brief RTC clock synchronization update
     * @param extra Pointer to bt_manager_rtc_report structure
	 * @see bt_manager_rtc_report
     */	
	BT_RTC_TIME_UPDATE,

    /**
     * @brief TWS (True Wireless Stereo) command event
     * @param extra Pointer to bt_manager_tws_report structure containing:
     *              - cmd_id: TWS operation command (0x01-0xFF)
     *              - cmd_data: Command-specific parameters
     * @see bt_manager_tws_report
     */	
	BT_TWS_EVENT,

    /** 
     * @brief Raw TWS data transmission 
     * @param extra Pointer to raw byte array
     * @param extra_len Length of data (max 32 bytes)
     */
	BT_TWS_RAW_DATA,

	/** @brief TWS  connection established */	
	BT_TWS_CONNECTED,

	/** @brief TWS  connection lost */
	BT_TWS_DISCONNECTED,	

    /** 
     * @brief Base Bluetooth connection established
     * @param extra Pointer to bt_manager_conn_report structure
     * @see bt_manager_conn_report
     */
	BT_CONNECTED = 10, 

	/** 
     * @brief Bluetooth connection terminated
     * @param extra Pointer to bt_manager_discon_report structure
     * @see bt_manager_discon_report
     */
	BT_DISCONNECTED,

    // Audio Profile Events
    /**
     * @brief A2DP audio stream connected
     * @param extra 16-bit connection handle (0x0000-0x0EFF)
     */
	BT_A2DP_CONNECTED,
    /**
     * @brief A2DP audio stream disconnected 
     * @param extra 16-bit connection handle
     */	 
	BT_A2DP_DISCONNECTED,

    /**
     * @brief HFP voice connection established
     * @param extra 16-bit connection handle
     */
	BT_HFP_CONNECTED,
    /**
     * @brief HFP voice connection terminated
     * @param extra 16-bit connection handle
     */
	BT_HFP_DISCONNECTED,

    /** 
     * @brief LE Audio CIS stream established
     * @param extra 16-bit connection handle (0x0000-0x0EFF)
     */	
	BT_CIS_CONNECTED,
    /**
     * @brief CIS stream terminated
     * @param extra 16-bit connection handle
     */
	BT_CIS_DISCONNECTED,
	
    // Audio Stream Control Events
    /** @brief BR/EDR audio stream start 
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
     */
	BT_BR_STREAM_START = 30, 
	/** @brief BR/EDR audio stream stop
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
     */
	BT_BR_STREAM_STOP,

    // LE unicast media receiver Events	
    /** @brief QoS parameters configured 
	 * @param extra Pointer to bt_audio_qos_configured structure
     * @see bt_audio_qos_configured
     */
	BT_UMR_CONFIG_QOS,
    /** @brief LE Audio stream enabled
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
     */
	BT_UMR_STREAM_ENABLE, 
	/** @brief LE audio stream disabled 
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
	 */ 
	BT_UMR_STREAM_DISABLE,
    /** @brief LE audio stream started
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
     */
	BT_UMR_STREAM_START,
	/** @brief LE audio stream stopped
	 * @param extra Pointer to bt_audio_report structure
     * @see bt_audio_report
     */
	BT_UMR_STREAM_STOP,
	/** @brief LE audio stream released
	 * @param extra Pointer to bt_audio_report structure
     * @see struct bt_audio_report
     */
	BT_UMR_STREAM_RELEASE, 
    /** @brief Audio stream state restored */
	BT_UMR_STREAM_RESTORE,
 
	// Media Control Events
	/** @brief Track metadata update
	 * @param extra Pointer to bt_manager_media_id3_info structure
     * @see struct bt_manager_media_id3_info
     */
	BT_MEDIA_UPDATE_ID3_INFO,
	/** @brief Play media command
	 * @param extra Pointer to bt_manager_media_report structure
     * @see struct bt_manager_media_report
     */
	BT_MEDIA_PLAY,
	/** @brief Pause media command
	 * @param extra Pointer to bt_manager_media_report structure
     * @see struct bt_manager_media_report
     */
	BT_MEDIA_PAUSE,

	/** @brief Media playback position update event
	 * @param extra Pointer to bt_manager_media_play_pos structure
     * @see struct bt_manager_media_play_pos
	 * 
 	 * Triggered when:
	 * 1. Track position changes via user seeking
 	 * 2. Periodic position updates during playback
     */
	BT_MEDIA_UPDATE_PLAY_POS,	

    // Telephony Events
    /** @brief  Incoming call alert
	 * @param extra Pointer to bt_call_report structure
     * @see bt_call_report
     */	
	BT_CALL_INCOMING = 80,
	/** @brief Outgoing call initiated
	 * @param extra Pointer to bt_call_report structure
     * @see bt_call_report
	 */ 
	BT_CALL_DIALING,
	/** @brief  Remote party alerting
	 * @param extra Pointer to bt_call_report structure
     * @see bt_call_report
     */
	BT_CALL_ALERTING,
	/** @brief  Active call in progress
	 * @param extra Pointer to bt_call_report structure
     * @see bt_call_report
     */
	BT_CALL_ACTIVE,
	/** @brief Call held locally */
	BT_CALL_LOCALLY_HELD,
	/** @brief Call held remotely */
	BT_CALL_REMOTELY_HELD,
	/** @brief Call in held state */	
	BT_CALL_HELD,
	/** @brief Call terminated */
	BT_CALL_ENDED,
	/** @brief Voice assistant activated */    
	BT_CALL_SIRI_MODE,
	/** @brief Call 3-way in progress */
	BT_CALL_3WAYIN,
	/** @brief Call 3-way out in progress */
	BT_CALL_3WAYOUT,
	/** @brief Call 3-way hold in progress */
	BT_CALL_3WAYHOLD,
	/** @brief Call ring start */
	BT_CALL_RING_STATR_EVENT,
	/** @brief Call ring stop */
	BT_CALL_RING_STOP_EVENT,
	/** @brief Call SIRI start */
	BT_CALL_SIRI_START,
	/** @brief Call SIRI stop */
	BT_CALL_SIRI_STOP,	

    // Volume Control Events
    /** @brief Volume increase request */
	BT_VOLUME_UP = 120,
    /** @brief Volume decrease request */
	BT_VOLUME_DOWN,
    /** 
     * @brief Absolute volume level update
     * @param extra Pointer to bt_manager_volume_report
     * @see struct bt_manager_volume_report
     */	
	BT_VOLUME_VALUE,
    /** @brief Volume mute request */
	BT_VOLUME_MUTE,
    /** @brief Volume unmute request */
	BT_VOLUME_UNMUTE,
    /** @brief Volume increase with mute check */
	BT_VOLUME_UNMUTE_UP,
    /** @brief Volume decrease with mute check */
	BT_VOLUME_UNMUTE_DOWN,

    // Mic Control Events
    /** @brief Mic mute request */
	BT_MIC_MUTE = 150,
    /** @brief Mic unmute request */
	BT_MIC_UNMUTE,
    /** @brief Mic gain value update */
	BT_MIC_GAIN_VALUE,

	// Broadcast Audio Events
	/** @brief Broadcast source configured 
	 * @param extra Pointer to bt_braodcast_configured structure
     * @see bt_braodcast_configured
	*/
	BT_BMS_CONFIG = 170,
	/** @brief Broadcast source enabled 
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
     */
	BT_BMS_ENABLE,
	/** @brief Broadcast source disabled 
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
	 */
	BT_BMS_DISABLE,
	/** @brief Broadcast source released 
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
	 */
	BT_BMS_RELEASE,

	/** @brief Broadcast sink configured 
	 * @param extra Pointer to bt_braodcast_configured structure
     * @see bt_braodcast_configured
	 */
	BT_BMR_CONFIG = 180,
	/** @brief Broadcast sink enabled 
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
	*/
	BT_BMR_ENABLE,
	/** @brief Broadcast sink disabled
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
	 */
	BT_BMR_DISABLE,
	/** @brief Broadcast sink released
	 * @param extra Pointer to bt_broadcast_report structure
     * @see bt_broadcast_report
	 * @note The sink is released when the connection is terminated.
	 */
	BT_BMR_RELEASE,
	/** @brief Broadcast sink configuration base
	 * @param extra Pointer to bt_broadcast_base_cfg_info structure
     * @see bt_broadcast_base_cfg_info
	 * @note This event is used to call bt_manager_bmr_sync to set broadcast_code for encryption bis stream.
	 */
	BT_BMR_BASE_CONFIG,
	/** @brief Broadcast sink synchronization
	 * @param extra Pointer to 32bit handle
	 */
	BT_BMR_SYNC,

    /** 
     * @brief Audio context switch notification
     * @param extra Pointer to bt_manager_stream_report
     */
	BT_AUDIO_SWITCH = 0xF0, 
}bt_manager_event_type_e;



/**
 * @brief Media playback state indicators
 * 
 * Used to report current media session status through system events
 * like BT_MEDIA_PLAY/BT_MEDIA_PAUSE.
 */
typedef enum BT_MEDIA_STATUS {
    /**
     * @brief Media playback paused/stopped
     * - Set when: 
     *   - User presses pause
     *   - Audio stream suspends (BT_BR_STREAM_STOP)
     *   - Call interrupts music
     */	
    BT_MEDIA_STATUS_PAUSED                = 0x0001,

    /**
     * @brief Media actively playing
     * - Set when:
     *   - Audio stream starts (BT_BR_STREAM_START)
     *   - User resumes playback
     */
    BT_MEDIA_STATUS_PLAYING               = 0x0002,
}bt_manager_media_status_e;


/**
 * @brief Bluetooth telephony state bitflags
 * 
 * Used to track call states and features through HFP/HSP profiles.
 */
typedef enum BT_CALL_STATUS {
    /**
     * @brief No active call states
     */	
	BT_CALL_STATUS_NONE              = 0x0000,

    /**
     * @brief Incoming call alerting (ringing)
     * - Set by: BT_CALL_INCOMING event
     * - Cleared when: Call answered or rejected
     */	
	BT_CALL_STATUS_INCOMING          = 0x0001,

    /**
     * @brief Outgoing call initiated
     * - Set by: BT_CALL_DIALING event
     * - Cleared when: Call connects or fails
     */	
	BT_CALL_STATUS_OUTGOING          = 0x0002,

    /**
     * @brief Active call in progress
     * - Set by: BT_CALL_ACTIVE event
     * - Cleared when: Call terminates
     */	
	BT_CALL_STATUS_ONGOING           = 0x0004,

    /**
     * @brief Third party incoming during active call
     * - Set by: BT_CALL_3WAYIN event
     * - Indicates waiting call during existing conversation
     */	
	BT_CALL_STATUS_3WAYIN            = 0x0008,

    /**
     * @brief Third party outgoing during active call 
     * - Set by: BT_CALL_3WAYOUT event
     * - Indicates dialing second call while in conversation
     */	
	BT_CALL_STATUS_3WAYOUT			 = 0x0010,

    /**
     * @brief Call on hold in three-way scenario
     * - Set by: BT_CALL_3WAYHOLD event
     * - Indicates one call held while active with another
     */	
	BT_CALL_STATUS_3WAYHOLD			 = 0x0020,

    /**
     * @brief Voice assistant session active
     * - Set by: BT_CALL_SIRI_START event
     * - Mutes regular call audio for voice commands
     */	
	BT_CALL_STATUS_SIRI              = 0x0080,
}bt_manager_call_status_e;



/**
 * @brief SPP Connection Callbacks
 *
 * Used to handle SPP connection events and data reception
 */
typedef struct btmgr_spp_cb {
	void (*connect_failed)(uint8_t channel);///< SPP connection attempt failed
	void (*connected)(uint8_t channel, uint8_t *uuid);///< SPP connection established
	void (*disconnected)(uint8_t channel);///< SPP connection terminated
	void (*receive_data)(uint8_t channel, uint8_t *data, uint32_t len);///< Received SPP data
}bt_manager_spp_cb_t;


/**
 * @brief SPP/BLE Stream Connection Types
 */
typedef enum {
	/** no link type */
	NONE_CONNECT_TYPE,
	/** spp link */
	SPP_CONNECT_TYPE,
	/** ble link */
	BLE_CONNECT_TYPE,
}bt_manager_sppble_stream_connect_type_e;


/**
 * @brief SPP/BLE Stream Initialization Parameters
 */
typedef struct sppble_stream_init_param {
    uint8_t *spp_uuid;       ///< Classic SPP UUID (e.g. "1101")
    void *gatt_attr;         ///< BLE GATT Service Attribute structure
    uint8_t attr_size;       ///< Size of GATT attribute array
    void *tx_chrc_attr;      ///< BLE TX Characteristic attribute
    void *tx_attr;          ///< BLE TX Descriptor attribute
    void *tx_ccc_attr;      ///< BLE Client Characteristic Configuration
    void *rx_attr;          ///< BLE RX Characteristic attribute
    void (*connect_cb)(uint8_t connected, uint8_t connect_type); ///< Connection state callback
    int32_t read_timeout;   ///< Data receive timeout in milliseconds
    int32_t write_timeout;  ///< Data send timeout in milliseconds
    int32_t read_buf_size;  ///< Receive buffer size in bytes
} bt_manager_sppble_stream_init_param_t;

/**
 * @brief Bluetooth system event callback handler
 * 
 * @param event     Bluetooth event type from @bt_manager_event_type_e
 * @param extra     Event-specific data structure pointer. Must be cast to appropriate type:
 *                  - BT_CONNECTED: struct bt_manager_conn_report*
 *                  - BT_VOLUME_VALUE: struct bt_manager_volume_report*
 *                  - BT_TWS_EVENT: struct bt_manager_tws_report*
 * @param extra_len Length of extra data buffer in bytes
 * 
 * @return 0 if event handled successfully, negative for errors
 * 
 * @note Callback implementations must:
 *       1. Check extra_len matches expected size for the event
 *       2. Not modify the extra data buffer contents
 *       3. Handle events quickly (avoid blocking operations)
 */
typedef int (*bt_manager_event_callback_t)(uint8_t event, uint8_t* extra, uint32_t extra_len);


/**
 * @brief Initialize Bluetooth Manager subsystem
 * 
 * @param event_callback [in] Callback for receiving Bluetooth stack events.
 *                            Must handle all @bt_manager_event_type_e notifications.
 * 
 * @return 0 on successful initialization, negative error code otherwise
 * 
 * @note This will:
 *       1. Initialize Bluetooth controller and host stack
 *       2. Configure device name/class from persistent storage
 *       3. Start essential services (A2DP/HFP/SPP)
 *       4. Enable automatic reconnection handling
 * 
 * @warning Must be called before any other bt_manager_* functions
 */ 
int bt_manager_init(bt_manager_event_callback_t event_callback);

/**
 * @brief Deinitialize Bluetooth Manager subsystem
 * 
 * @note This will:
 * - Terminate all BR/EDR and LE connections
 * - Stop audio streaming
 * - Clear connection management timers
 * - Disable controller features
 * - Save persistent settings (volume levels, paired devices)
 * 
 * @warning This is irreversible - must call bt_manager_init() to restart
 */
void bt_manager_deinit(void);

/**
 * @brief Verify Bluetooth subsystem initialization status
 * 
 * This is a core API check used to validate if the Bluetooth controller
 * and protocol stack have completed initialization successfully.
 * 
 * @return true - Bluetooth stack is operational (after BT_READY event)
 * @return false - Stack not initialized or in transitional state
 * 
 * @note Should be checked before any Bluetooth operations. Return value
 *       flips to true after receiving BT_READY event through callback.
 * 
 * @see bt_manager_event_type_e::BT_READY
 * @see bt_manager_init()
 */
bool bt_manager_is_ready(void);


 /**
 * @brief Determine if Bluetooth subsystem allows entering low-power sleep
 * 
 * Checks critical Bluetooth states that would prevent system sleep:
 * 
 * @return true - System can enter low-power state (S3)
 * @return false - Bluetooth requires full power operation
 * 
 * Blocks sleep when:
 * 1. Test modes active (BQB/FCC/SRRC)
 * 2. BR/EDR links in non-idle state (active transfers/connections)
 * 3. BLE activities requiring constant operation (advertising/scanning)
 * 4. LE Audio stream active
 * 5. Automatic reconnection in progress
 * 6. Pairing mode active
 * 7. TWS earbud synchronization ongoing
 * 
 * @note Called by power management subsystem before entering sleep states
 * 
 * @code
 * void power_manager_check_sleep() {
 *  if(bt_manager_enter_sleep_is_allowed() && 
 *       other_subsystems_ready_for_sleep()) {
 *        enter_low_power_state();
 *    }
 * }
 * @endcode
 */
bool bt_manager_enter_sleep_is_allowed(void);



/**
 * @brief Retrieve Bluetooth controller MAC address
 * 
 * @param buffer[out]    Buffer to store 6-byte Bluetooth MAC address
 * @param buffer_len[in] Length of provided buffer (must be >= 6 bytes)
 * 
 * @return 0 on success, negative error code otherwise.
 * 
 * @note The MAC is stored in controller-specific byte order (typically little-endian).
 *       Use bt_addr_to_str() for human-readable formatting.
 * @code
 * uint8_t mac[6];
 * if (bt_manager_get_bt_mac(mac, sizeof(mac)) == 0) {
 *   char addr_str[BT_ADDR_STR_LEN];
 *   bt_addr_to_str((bt_addr_t *)mac, addr_str, sizeof(addr_str));
 *   printk("Bluetooth MAC: %s\n", addr_str);
 * }
 * @endcode
 */ 
int bt_manager_get_bt_mac(uint8_t *buffer, int buffer_len);


/**
 * @brief Diagnostic dump of Bluetooth Manager state
 * 
 * Prints detailed runtime status including:
 * - Connected device information (handles, profiles, roles)
 * - TWS earbud pairing status
 * - BR/EDR link state flags
 * - Audio stream playback status
 * - Service layer status (A2DP/HFP/SPP etc)
 * - Auto-reconnect module state
 * - Bluetooth stack internal status
 * 
 * Output is sent to system log and can be triggered via shell command
 * 
 * Typical debug output sections:
 * 1. Core Manager Status - connection counts and states
 * 2. Per-Device Breakdown - detailed profile connections
 * 3. Reconnection Engine - auto-reconnect state
 * 4. Service Layer - protocol implementations status
 * 5. Audio Subsystem - codec/streaming status
 * 6. BLE Status (if enabled) - Low Energy connections
 */
void bt_manager_dump_info(void);


/**
 * @brief Register SPP Service UUID with Callbacks
 *
 * @param uuid 16/32/128-bit service UUID in little-endian format:
 *            - Common SPP UUIDs:
 *              * 0x1101 (SPP)
 *              * 0x1105 (OBEX Object Push)
 *              * Custom 128-bit UUID
 * @param c    Callback structure for handling connection events and data
 *
 * @return 0 on success, negative error code on failure
 */
int bt_manager_spp_reg_uuid(uint8_t *uuid, struct btmgr_spp_cb *c);



/**
 * @brief Send SPP data through established channel
 *
 * @param chl   Channel ID from bt_manager_spp_connect() or spp_cb->connected()
 * @param data  Pointer to payload buffer
 * @param len   Length of payload (max 512 bytes)
 *
 * @return 0 excute successed , others failed
 * 
 * @note Data transmission uses RFCOMM credits for flow control.
 *       Ensure chl matches value from connected callback
 *
 * Usage example:
 * ```c
 * uint8_t active_channel;
 * static void spp_connected(uint8_t chl, uint8_t *uuid) {
 *     // Store channel ID for later use
 *     active_channel = chl;
 * }
 *
 * void send_data() {
 *     uint8_t data[] = {0x01, 0x02, 0x03};
 *     bt_manager_spp_send_data(active_channel, data, sizeof(data));
 * }
 * ```
 */
int bt_manager_spp_send_data(uint8_t chl, uint8_t *data, uint32_t len);


/**
 * @brief Initiate SPP connection to remote device
 *
 * @param bd      Target device Bluetooth address (MAC in little-endian format)
 * @param uuid    16/32/128-bit service UUID to connect to (e.g. SPP default 0x1101)
 * @param spp_cb  Connection event callbacks for this specific channel
 *
 * @return Channel ID (>0) on success, 0 on failure
 *
 * Usage example:
 * ```c
 * static uint8_t spp_uuid[] = {0x01, 0x11};
 *
 * static struct bt_manager_spp_cb client_cb = {
 *   .connected = spp_client_connected,
 *   .disconnected = spp_client_disconnected
 * };
 *
 * void connect_to_device(bt_addr_t *dev_addr) {
 *   uint8_t channel = bt_manager_spp_connect(dev_addr, spp_uuid, &client_cb);
 *   if(channel > 0) {
 *       // Store channel ID for later communication
 *   }
 * }
 * ```
 */
uint8_t bt_manager_spp_connect(bd_address_t *bd, uint8_t *uuid, struct btmgr_spp_cb *spp_cb);

/**
 * @brief Terminate SPP connection
 *
 * @param chl Channel ID from bt_manager_spp_connect() or connected callback
 *
 * @return 0 on success, others on failure
 *
 * Usage example:
 * ```c
 * static uint8_t active_channel;
 *
 * void disconnect_spp() {
 *     if (bt_manager_spp_disconnect(active_channel) == 0) {
 *         active_channel = 0;
 *     }
 * }
 * ```
 */
int bt_manager_spp_disconnect(uint8_t chl);


/**
 * @brief Create SPP/BLE data stream
 *
 * @param param Initialization parameters containing:
 *     - spp_uuid: Service UUID for Classic SPP (e.g. 0x1101)
 *     - gatt_attr: BLE GATT Service definition
 *     - tx/rx_attr: BLE characteristic/descriptor configurations
 *     - connect_cb: Connection state callback
 *     - Timeouts and buffer configurations
 *
 * @return io_stream_t handle or NULL on failure
 *
 * Typical usage:
 * ```c
 * struct sppble_stream_init_param param = {
 *     .spp_uuid = spp_uuid_1101,
 *     .gatt_attr = &spp_service,
 *     .tx_chrc_attr = &tx_char,
 *     .rx_attr = &rx_char,
 *     .connect_cb = sppble_connection_handler,
 *     .read_timeout = 500 // ms
 * };
 *
 * io_stream_t stream = bt_manager_sppble_stream_create(&param);
 *
 * // Use stream with standard I/O operations:
 * stream_write(stream, data, len);
 * stream_read(stream, buffer, sizeof(buffer));
 * ```
 */
io_stream_t bt_manager_sppble_stream_create(struct sppble_stream_init_param *param);


/**
 * @brief Get count of connected phone devices
 * 
 * Counts established BR/EDR connections with phone devices, excluding:
 * - TWS earbud connections
 * - LE Audio connections
 * - Test mode connections
 *
 * @return Number of active phone connections (0-2 based on dual phone support)
 * 
 * @note Actual maximum supported devices is determined by 
 *       bt_manager_config_connect_phone_num() configuration
 */
int bt_manager_get_connected_dev_num(void);



/**
 * @brief Configure media sharing between DSP and Bluetooth controller
 * 
 * Establishes shared memory regions for ISO audio channel data transport.
 * Used for advanced audio scenarios like broadcast audio (BMS/BMR).
 *
 * @param btc_id   Bluetooth controller ID (0=primary, 1=secondary)
 * @param data     Pointer to cis_dsp_share_config_t structure containing:
 *                 - Share type (broadcast/sync)
 *                 - ISO channel handles
 *                 - Packet buffer configurations
 *                 - Interrupt reporting settings
 * @param len      Length of configuration data (must be sizeof(cis_dsp_share_config_t))
 *
 * @return 0 on success, others on failure
 * 
 * @note Used internally by audio subsystems like Auracast BMS/BMR implementations
 * @warning Must match memory mappings between MCU and Bluetooth controller address spaces
 * @code
 * 
 * // Configure primary controller for broadcast audio
 * struct cis_dsp_share_config cfg;
 * memset(&cfg, 0, sizeof(cfg));
 * cfg.enable = true;
 * cfg.share_type = DSP_PASSTHROUGH_BIS_BROADCAST;
 * cfg.num_handles = 2;
 * 
 * // Map audio buffers
 * cfg.iso_share_inf.sendbuf = mcu_to_btmcu_address(audio_buffers.tx_buf);
 * cfg.iso_link_cfg[0].iso_handle = 0x0C1D;
 * cfg.iso_link_cfg[0].recv_pkt_size = 128;
 * 
 * bt_manager_set_media_share_info(0, (uint8_t *)&cfg, sizeof(cfg));
 * @endcode
 */ 
int bt_manager_set_media_share_info(uint8_t btc_id, uint8_t *data, uint16_t len);



/**
 * @brief Configure TWS synchronization timer for Broadcast Isochronous Group (BIG)
 * 
 * Manages anchor point timing for TWS earbud synchronization in broadcast audio scenarios.
 * Used to align audio playback between primary and secondary earbuds.
 *
 * @param handle          BIG handle identifier (0 = default broadcast group)
 * @param enable          1=Start timer, 0=Stop timer
 * @param timer_id        Timer instance (0=TWS_TIMER_0, 1=TWS_TIMER_1)
 * @param anchor_offset_us Synchronization offset from Bluetooth clock in microseconds
 * 
 * @return 0 on success, others failed
 */
int bt_manager_set_big_tws_timer(uint8_t handle, uint8_t enable, uint8_t timer_id, int32_t anchor_offset_us);


/**
 * @brief Get Bluetooth connection type for a connection handle
 * 
 * Identifies whether an audio stream uses Classic BR/EDR or Low Energy transport
 * 
 * @param handle  Connection handle identifier (typically from audio stream events)
 * 
 * @return Bluetooth transport type:
 *         - BT_TYPE_BR = Classic BR/EDR (A2DP/HFP)
 *         - BT_TYPE_LE = Low Energy (LE Audio/LC3)
 * 
 * @note Used internally for audio routing and protocol-specific processing
 */
uint8_t bt_manager_audio_get_type(uint16_t handle);


 /**
 * @brief Get the currently active audio stream type
 * 
 * Identifies which audio transport is currently being used for playback/communication.
 * This is critical for proper audio routing and volume level management.
 *
 * @return Active stream type from bt_audio_stream_e:
 *         - BT_AUDIO_STREAM_BR_CALL: Classic Bluetooth voice call (HFP)
 *         - BT_AUDIO_STREAM_BR_MUSIC: Classic Bluetooth media (A2DP)
 *         - BT_AUDIO_STREAM_LE_CALL: LE Audio voice call
 *         - BT_AUDIO_STREAM_LE_MUSIC: LE Audio media stream
 *         - BT_AUDIO_STREAM_LE_TWS: TWS synchronization audio
 *         - BT_AUDIO_STREAM_NONE: No active audio
 */
int bt_manager_get_current_audio_stream(void);


/**
 * @brief Switch audio focus between connected Bluetooth devices
 * 
 * Cycles active audio source between paired devices when multiple connections exist.
 * Primarily used for dual phone scenarios (e.g., personal + work devices).
 *
 * @return 0 if successful switch occurred, negative error code if:
 *         - Single/no devices connected
 *         - Active call in progress
 *         - Device role is TWS slave
 * 
 * @note Priorities:
 *       1. Maintains call continuity (won't switch during active calls)
 *       2. Preserves media playback state during transitions
 *       3. Updates AVRCP controller status for both devices
 */
int bt_manager_switch_active_device(void);


/**
 * @} end defgroup bt_manager_apis
 */
#endif

