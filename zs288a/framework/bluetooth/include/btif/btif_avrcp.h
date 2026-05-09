#ifndef __BTIF_AVRCP_H__
#define __BTIF_AVRCP_H__

#include "bt_status.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief define the avrcp event, it will notify application
 */
typedef enum {
	BTSRV_AVRCP_EVT_CONNECT_CFM,               /**< Connect AVRCP connection success or fail as accept, the struct is @ref btsrv_avrcp_evt_connect_cfm_t.*/ 
	BTSRV_AVRCP_EVT_CONNECT_IND,               /**< Connect AVRCP connection success or fail as accept, the struct is @ref btsrv_avrcp_evt_connect_cfm_t.*/ 
	BTSRV_AVRCP_EVT_DISCONNECT_IND,            /**< Disconnect AVRCP connection success or fail, the struct is @ref btsrv_avrcp_evt_disconnect_ind_t.*/
	BTSRV_AVRCP_EVT_CMD_CFM,                   /**< send pass cmd success or fail, the struct is @ref btsrv_avrcp_evt_cmd_cfm_t.*/
	BTSRV_AVRCP_EVT_CMD_IND,                   /**< Receive pass cmd from remote, the struct is @ref btsrv_avrcp_evt_cmd_ind_t.*/
	BTSRV_AVRCP_EVT_REGISTER_NOTIFICATION_IND, /**< register the event from remote, the struct is @ref btsrv_avrcp_evt_reg_notification_ind_t.*/
	BTSRV_AVRCP_EVT_REGISTER_NOTIFICATION_CFM, /**< register the event to remote success or fail, the struct is @ref btsrv_avrcp_evt_reg_notification_cfm_t.*/
	BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND,         /**< receive the event from remote, the struct is @ref btif_avrcp_evt_notify_changes_ind_t.*/
	BTSRV_AVRCP_EVT_NOTIFY_CHANGE_CFM,         /**< send the event to remote success or fail, the struct is @ref btsrv_avrcp_evt_notify_change_cfm_t.*/
	BTSRV_AVRCP_EVT_SET_ABS_VOLUME_CFM,        /**< send the absolute volume to remote success or fail, the struct is @ref btsrv_avrcp_evt_set_abs_volume_cfm_t.*/
	BTSRV_AVRCP_EVT_SET_ABS_VOLUME_IND,        /**< receive the absolute volume, the struct is @ref btsrv_avrcp_evt_set_abs_volume_ind_t.*/
	BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM,      /**< get the element attribute from remote, the struct is @ref btsrv_avrcp_get_element_attrs_t.*/
	BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM,       /**< get the current play status information, the struct is @ref btsrv_avrcp_evt_get_play_status_cfm_t.*/
} btsrv_avrcp_evt_t;

/**
 * @brief define the avrcp support event. struct is @ref btsrv_avrcp_evt_notify_change_ind_t
 */
typedef enum {
	BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED = 0x01,  /**< event id for playback status change, the struct is @ref btsrv_avrcp_event_id_playback_status_change_t.*/
	BTSRV_AVRCP_EVENT_ID_TRACK_CHANGED = 0x02,            /**< event id for track change, the struct is @ref btsrv_avrcp_event_id_track_change_t.*/
	BTSRV_AVRCP_EVENT_ID_PLAYBACK_POS_CHANGED = 0x05,     /**< event id for playback pos change, the struct is @ref btsrv_avrcp_event_id_playback_pos_change_t.*/
	BTSRV_AVRCP_EVENT_ID_BATT_STATUS_CHANGED = 0x06,      /**< event id for battery status change, the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
	BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED = 0x0d,           /**< event id for volume change, the struct is @ref btsrv_avrcp_event_id_vol_change_t.*/
} btsrv_avrcp_event_id_t;

/**
 * @brief make the @ref btsrv_avrcp_event_id_t event id to evt mask for btsrv_avrcp_init_t.
 */
#define BTSRV_AVRCP_EVT_ID_2_MASK(evt_id)\
	(0x01 << evt_id)

/**
 * @brief define the avrcp support play status. struct is @ref btsrv_avrcp_event_id_playback_status_change_t
 */
typedef enum {
	BTSRV_AVRCP_PLAY_STATUS_STOPPED = 0x00,     /**< playback stoped*/
	BTSRV_AVRCP_PLAY_STATUS_PLAYING = 0x01,     /**< playback is playing.*/
	BTSRV_AVRCP_PLAY_STATUS_PAUSED = 0x02,      /**< playback paused.*/
	BTSRV_AVRCP_PLAY_STATUS_FWD_SEEK = 0x03,    /**< playback seek.*/
	BTSRV_AVRCP_PLAY_STATUS_REV_SEEK = 0x04,    /**< playback previce seek.*/
	BTSRV_AVRCP_PLAY_STATUS_PENDING = 0xFE,     /**< playback is pending.*/
	BTSRV_AVRCP_PLAY_STATUS_ERROR = 0xFF,       /**< playback error occor.*/
}btsrv_avrcp_play_status_t;

/**
 * @brief define the avrcp support battery status, sent by the CT to TG. struct is @ref btsrv_avrcp_event_id_batt_status_change_t
 */
typedef enum {
	BTSRV_AVRCP_BATT_STATUS_NORMAL = 0,       /**< Battery operation is in normal state, the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
	BTSRV_AVRCP_BATT_STATUS_WARNING = 1,      /**< unable to operate soon. Specified when battery going down, the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
	BTSRV_AVRCP_BATT_STATUS_CRITICAL = 2,     /**< cannot operate any more. Specified when battery going down., the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
	BTSRV_AVRCP_BATT_STATUS_EXTERNAL = 3,     /**< Connecting to external power supply, the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
	BTSRV_AVRCP_BATT_STATUS_FAULL_CHARGE = 4, /**< when the device is completely charged., the struct is @ref btsrv_avrcp_event_id_batt_status_change_t.*/
} btsrv_avrcp_batt_status_t;

/**
 * @brief define the avrcp support command. struct is @ref btsrv_avrcp_evt_cmd_cfm_t or btsrv_avrcp_evt_cmd_ind_t
 */
typedef enum {
	BTSRV_AVRCP_CMD_PLAY,              /**< command Play.*/
	BTSRV_AVRCP_CMD_PAUSE,             /**< command Pause.*/
	BTSRV_AVRCP_CMD_STOP,              /**< command Stop.*/
	BTSRV_AVRCP_CMD_FORWARD,           /**< command Forward.*/
	BTSRV_AVRCP_CMD_BACKWARD,          /**< command Backward.*/
	BTSRV_AVRCP_CMD_VOLUMEUP,          /**< command Volume up.*/
	BTSRV_AVRCP_CMD_VOLUMEDOWN,        /**< command Volume down.*/
	BTSRV_AVRCP_CMD_MUTE,              /**< command Mute.*/
	BTSRV_AVRCP_CMD_FAST_FORWARD_START, /**< command Fast Forward start.*/
	BTSRV_AVRCP_CMD_FAST_FORWARD_STOP,  /**< command Fast Forward stop.*/
	BTSRV_AVRCP_CMD_FAST_BACKWARD_START,/**< command Fast backward start.*/
	BTSRV_AVRCP_CMD_FAST_BACKWARD_STOP, /**< command Fast backward stop.*/
	BTSRV_AVRCP_CMD_REPEAT_SINGLE,      /**< command Repeat Signle.*/
	BTSRV_AVRCP_CMD_REPEAT_ALL_TRACK,   /**< command Repeat all.*/
	BTSRV_AVRCP_CMD_REPEAT_OFF,         /**< command Repeat Off.*/
	BTSRV_AVRCP_CMD_SHUFFLE_ON,         /**< command Shuffle On.*/
	BTSRV_AVRCP_CMD_SHUFFLE_OFF         /**< command Shuffle off.*/
} btsrv_avrcp_cmd_t;

/**
 * @brief define the avrcp button status. struct is @ref btsrv_avrcp_evt_cmd_cfm_t or btsrv_avrcp_evt_cmd_ind_t
 */
typedef enum {
	BTSRV_AVRCP_BUTTON_STATUS_PUSH = 0,          /**< Button Push down.*/
	BTSRV_AVRCP_BUTTON_STATUS_RELEASE = 1,       /**< Button Release.*/
} btsrv_avrcp_button_status_t;

/**
 * @brief define the Media Attribute id. struct is @ref btif_avrcp_get_element_attributes
 */
typedef enum {
	BTSRV_AVRCP_MEIDA_ATTR_ID_TITLE  = 0x01,                      /**< Text field representing the title, song name or content description coded per specified character set..*/       
	BTSRV_AVRCP_MEIDA_ATTR_ID_ARTIST = 0x02,                      /**< Text field representing artist(s), performer(s) or group coded per specified character set..*/
	BTSRV_AVRCP_MEIDA_ATTR_ID_ALBUM  = 0x03,                      /**< Text field representing the itle of the recording (source) from which the audio in the file is taken*/
	BTSRV_AVRCP_MEIDA_ATTR_ID_TRACK_NUM = 0x04,                   /**< Numeric ASCII string containing the order number of the audio-file on its original recording..*/
	BTSRV_AVRCP_MEIDA_ATTR_ID_TOTAL_NUM_TRACKS = 0x05,            /**< Numeric ASCII string containing the total number of tracks or elements on the original recording.*/
	BTSRV_AVRCP_MEIDA_ATTR_ID_GENRE = 0x06,                       /**< Text field representing the category of the composition characterized by a particular style..*/
	BTSRV_AVRCP_MEIDA_ATTR_ID_PLAYING_TIME = 0x07                 /**< Numeric ASCII string containing the length of the audio file in milliseconds..*/
} btsrv_avrcp_media_attr_id_t;

/**
 * @brief Make Media Attribute id to mask. struct is @ref btif_avrcp_get_element_attributes
 */
#define BTSRV_AVRCP_ATTR_ID_2_MASK(attr_id)\
	(0x01 << attr_id)

/**
 * @brief This struct is used for notify play status change evt. struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	btsrv_avrcp_play_status_t status;           /**< Playback status @ref btsrv_avrcp_play_status_t.*/
} btsrv_avrcp_event_id_playback_status_change_t;

/**
 * @brief This struct is used for notify playback pos change evt. struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	uint32_t pos_ms;      /**< Playback time by ms.*/
} btsrv_avrcp_event_id_playback_pos_change_t;

/**
 * @brief This struct is used for notify play track change evt. struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	uint64_t id;        /**< track id.*/
} btsrv_avrcp_event_id_track_change_t;

/**
 * @brief This struct is used for notify battery change evt. struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	btsrv_avrcp_batt_status_t status;    /**< Battery Status @ref btsrv_avrcp_batt_status_t.*/
} btsrv_avrcp_event_id_batt_status_change_t;

/**
 * @brief This struct is used for notify volume change evt. struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	uint8_t volume;          /**< volume value, rang 0 to 127.*/
} btsrv_avrcp_event_id_vol_change_t;

/**
 * @brief This struct is used for notify avrcp registered event had changed . struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	btsrv_avrcp_event_id_t evt;                                            /**< Event Id @ref btsrv_avrcp_event_id_t.*/
	union {
		btsrv_avrcp_event_id_playback_status_change_t playback_status;     /**< Event Playback status @ref btsrv_avrcp_event_id_playback_status_change_t.*/
		btsrv_avrcp_event_id_playback_pos_change_t pos;                    /**< Event Playback Pos @ref btsrv_avrcp_event_id_playback_pos_change_t.*/
		btsrv_avrcp_event_id_track_change_t track;                         /**< Event track change @ref btsrv_avrcp_event_id_track_change_t.*/
		btsrv_avrcp_event_id_batt_status_change_t batt_status;             /**< Event battery change @ref btsrv_avrcp_event_id_batt_status_change_t.*/
		btsrv_avrcp_event_id_vol_change_t volume;                          /**< Event volume change @ref btsrv_avrcp_event_id_vol_change_t.*/
	};
} btsrv_avrcp_event_id_info_t;

/**
 * @brief This struct is used for notify avrcp registered event had changed . struct is @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef btsrv_avrcp_event_id_info_t btsrv_avrcp_evt_notify_change_ind_t;

/**
 * @brief Define the callback type to handle the event @ref btsrv_avrcp_evt_t.
 * @param[in] acl_handle the acl link handle.
 * @param[in] evt the AVRCP event @ref btsrv_avrcp_evt_t.
 * @param[in] params param of the AVRCP event.
 * @return the result of callback @ref bt_status_t
 */
typedef int (*btsrv_avrcp_evt_callback)(uint16_t acl_handle, btsrv_avrcp_evt_t evt, void* data);

/**
 * @brief This struct is used config AVRCP function.  @ref btif_avrcp_start
 */
typedef struct {
	uint32_t reg_evt_mask;                        /**< Config the event will register @ref btsrv_avrcp_event_id_vol_change_t.*/        
	/*** evt id default status**/
	btsrv_avrcp_event_id_vol_change_t volume;
	bool sync_volume;    /*TG sync volume to CT, only sync_volume = true, the volume is valid*/
} btsrv_avrcp_init_t;

/**
 * @brief This struct is used for avrcp event.  @ref btsrv_avrcp_evt_t
 */
typedef struct {
	bt_status_t status;          /**< the status of the event @ref bt_status_t.*/
} btsrv_avrcp_evt_cfm_t;

/**
 * @brief This struct is used for avrcp event.  @ref btsrv_avrcp_evt_t
 */
typedef struct {
	bt_status_t status;          /**< the status of the event @ref bt_status_t.*/
} btsrv_avrcp_evt_ind_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_CONNECT_CFM or @ref BTSRV_AVRCP_EVT_CONNECT_IND
 */
typedef struct {
	bt_status_t status;             /**< the status of the event @ref bt_status_t.*/
	uint32_t reged_evt_id_mask;     /**< has registered event mask @ref btsrv_avrcp_event_id_t.*/
} btsrv_avrcp_evt_connect_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_CONNECT_IND.
 */
typedef btsrv_avrcp_evt_connect_t btsrv_avrcp_evt_connect_ind_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_CONNECT_CFM.
 */
typedef btsrv_avrcp_evt_connect_t btsrv_avrcp_evt_connect_cfm_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_DISCONNECT_IND.
 */
typedef btsrv_avrcp_evt_ind_t btsrv_avrcp_evt_disconnect_ind_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_CMD_CFM @ref btif_avrcp_send_command.
 */
typedef btsrv_avrcp_evt_cfm_t btsrv_avrcp_evt_cmd_cfm_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_CMD_IND.
 */
typedef struct {
	bt_status_t status;                          /**< the status of the event @ref bt_status_t.*/
	btsrv_avrcp_cmd_t cmd;                       /**< the command type @ref btsrv_avrcp_cmd_t.*/
	btsrv_avrcp_button_status_t button_status;   /**< the button status @ref btsrv_avrcp_button_status_t.*/
} btsrv_avrcp_evt_cmd_ind_t;

/**
 * @brief This struct is used for avrcp event @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_CFM
 */
typedef btsrv_avrcp_evt_cfm_t btsrv_avrcp_evt_notify_change_cfm_t;

/**
 * @brief This struct is used for avrcp event the remote registered to local @ref BTSRV_AVRCP_EVT_REGISTER_NOTIFICATION_IND
 */
typedef struct {
	bt_status_t status;               /**< the status of the event @ref bt_status_t.*/
	btsrv_avrcp_event_id_t evt_id;    /**< the registered event id @ref btsrv_avrcp_event_id_t.*/
} btsrv_avrcp_evt_reg_notification_ind_t;

/**
 * @brief This struct is used for avrcp event the local registered to remote @ref BTSRV_AVRCP_EVT_REGISTER_NOTIFICATION_CFM
 */
typedef struct {
	bt_status_t status;                                 /**< the status of the event @ref bt_status_t.*/
	btsrv_avrcp_event_id_t evt_id;                      /**< the registered event id @ref btsrv_avrcp_event_id_t.*/  
} btsrv_avrcp_evt_reg_notification_cfm_t;

/**
 * @brief This struct is used for avrcp event status change @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	bt_status_t status;                                /**< the status of the event @ref bt_status_t.*/
	btsrv_avrcp_event_id_info_t evt_info;              /**< the event status changed @ref btsrv_avrcp_event_id_info_t.*/ 
} btsrv_avrcp_evt_notify_changed_ind_t;

/**
 * @brief This struct is used for avrcp event play status change @ref BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND
 */
typedef struct {
	bt_status_t status;                                /**< the status of the event @ref bt_status_t.*/
	btsrv_avrcp_play_status_t play_status;             /**< the play status value @ref btsrv_avrcp_play_status_t.*/
	uint32_t song_len;                                 /**< The total length of the playing song in milliseconds.*/
	uint32_t song_pos;                                 /**< The current position of the playing in milliseconds elapsed*/
} btsrv_avrcp_evt_get_play_status_cfm_t;

/**
 * @brief This struct is used for set absolute volume confirm evt @ref BTSRV_AVRCP_EVT_SET_ABS_VOLUME_CFM
 */
typedef struct {
	bt_status_t status;                                /**< the status of the event @ref bt_status_t.*/
	uint8_t volume;                                    /**< the volume value range 0 to 127.*/
} btsrv_avrcp_evt_set_abs_volume_cfm_t;

/**
 * @brief This struct is used for set absolute volume indication from remote device evt @ref BTSRV_AVRCP_EVT_SET_ABS_VOLUME_IND
 */
typedef btsrv_avrcp_evt_set_abs_volume_cfm_t btsrv_avrcp_evt_set_abs_volume_ind_t;

/**
 * @brief This struct is used for metadata attribute.
 */
typedef struct {
	uint32_t id;              /**< Unique identifier to identify an element on TG.*/
	uint16_t character_id;    /**< Specifies the character set ID to be displayed on CT.*/
	uint16_t len;             /**< Length of the value of the attribute.*/
	uint8_t* data;            /**< Attribute Name in specified character set.*/
} btsrv_avrcp_attr_info_t;

#define BTSRV_AVRCP_MAX_ATTRIBUTE_NUM 8

/**
 * @brief This struct is used for metadata attribute information, the max size of @ref btsrv_avrcp_attr_info_t is @ref BTSRV_AVRCP_MAX_ATTRIBUTE_NUM.
 * The actual size @ref count, the other data is invalid.
 */
typedef struct {
	uint8_t count;                                                 /**<  The actual size attrs.*/
	btsrv_avrcp_attr_info_t attrs[BTSRV_AVRCP_MAX_ATTRIBUTE_NUM];  /**<  The attributes arry, the valid size ref@ count.*/
} btsrv_avrcp_get_element_attrs_t;


/**
 * @brief This function enable the BT service AVRCP funtion, It is a sync API.
 * @param[in] param The paramter to config the bt service and bt stack
 * @param[in] cb The callback of the uplayer to receive all the avrcp events @ref btsrv_avrcp_evt_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_avrcp_start(btsrv_avrcp_init_t* param, btsrv_avrcp_evt_callback cb);

/**
 * @brief Disable the BT service AVRCP funtion.
 * @param[none] No Param
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_avrcp_stop(void);

/**
 * @brief connect the avrcp connection. App will receive event @BTSRV_AVRCP_EVT_CONNECT_CFM
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_avrcp_connect(uint16_t acl_handle);

/**
 * @brief disconnect the avrcp connection. App will receive event @BTSRV_AVRCP_EVT_DISCONNECT_IND
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_avrcp_disconnect(uint16_t acl_handle);

/**
 * @brief send a avrcp command. App will receive event @BTSRV_AVRCP_EVT_CMD_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] the avrcp command @ref btsrv_avrcp_cmd_t.
 * @return the result of the function @ref bt_status_t.
 */
bt_status_t btif_avrcp_send_command(uint16_t acl_handle, btsrv_avrcp_cmd_t cmd);

/**
 * @brief set the local absolute volume to remote device. App will receive event @BTSRV_AVRCP_EVT_SET_ABS_VOLUME_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] volume the local absolume volume range 0 ~ 127.
 * @return the result of the function @ref bt_status_t.
 */
bt_status_t btif_avrcp_set_absolute_volume(uint16_t acl_handle, uint8_t volume);

/**
 * @brief get the current play status, it's a sync API. It equal to @ref BTSRV_AVRCP_EVENT_ID_PLAYBACK_STATUS_CHANGED in BTSRV_AVRCP_EVT_NOTIFY_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @return the play status @ref btsrv_avrcp_play_status_t.
 *         If the remote device don't support, the return value is BTSRV_AVRCP_PLAY_STATUS_ERROR. Please use @ref btif_avrcp_get_play_status.
 */
btsrv_avrcp_play_status_t btif_avrcp_get_current_play_status(uint16_t acl_handle);

/**
 * @brief get the play status. The event is @ref BTSRV_AVRCP_EVT_GET_PLAY_STATUS_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @return the result of the function @ref bt_status_t.
 */
bt_status_t btif_avrcp_get_play_status(uint16_t acl_handle);

/**
 * @brief sync the volume to remote, if it registered BTSRV_AVRCP_EVENT_ID_VOLUME_CHANGED.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] volume the local absolume volume range 0 ~ 127.
 * @return the result of the function @ref bt_status_t.
 */
bt_status_t btif_avrcp_sync_volume(uint16_t acl_handle, uint8_t volume);

/**
 * @brief get the metadata attribute, App will receive event @BTSRV_AVRCP_EVT_GET_ELEMENT_ATTR_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] media_attr_id_mask attribute mask which the app want to get. use @ref BTSRV_AVRCP_ATTR_ID_2_MASK make the id to mask.
 * @return the result of the function @ref bt_status_t.
 */
bt_status_t btif_avrcp_get_element_attributes(uint16_t acl_handle, uint32_t media_attr_id_mask);

#ifdef __cplusplus
}
#endif

#endif
