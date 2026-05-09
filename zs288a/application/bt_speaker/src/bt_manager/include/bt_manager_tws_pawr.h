/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager tws pawr api.
*/

#ifndef __BT_MANAGER_TWS_PAWR_H__
#define __BT_MANAGER_TWS_PAWR_H__


/* NOTE:
 * When the TWS is connected, the upper layer application is notified by BT_TWS_CONNECTED event.
 * When the TWS is disconnected, the upper layer application is notified by BT_TWS_DISCONNECTED event
 *
 */

/**
 * @brief TWS PAwR role definitions
 * 
 * Defines device roles in True Wireless Stereo system using Periodic Advertising with Responses
 */
typedef enum{
	TWS_PAWR_ROLE_NONE = 0,       /**< No established role */
	TWS_PAWR_ROLE_PRIMARY = 1,    /**< Primary device (broadcast transmitter) */
	TWS_PAWR_ROLE_SECONDARY = 2,  /**< Secondary device (broadcast receiver) */
} tws_pawr_role_e;

/**
 * @brief Initialize TWS PAwR subsystem
 * @param version_data Vendor-specific version information
 * @param version_data_len Length of version data (max 16 bytes)
 * @return 0 on success, negative error code on failure
 * 
 * @note This function should be called before any other TWS PAwR functions.
 */
int bt_manager_tws_pawr_init(uint8_t* version_data, uint8_t version_data_len);

/**
 * @brief Deinitialize TWS PAwR subsystem and clean up resources
 * 
 * Performs full cleanup of TWS PAwR components including:
 * 1. Stopping active advertisements/scans
 * 2. Resetting internal state machines
 * 3. Deleting timers and event handlers
 * 4. Clearing pairing information from memory
 * 5. Saving current role configuration to persistent storage
 *
 * @return 0 on success, negative error code 
 */
int bt_manager_tws_pawr_deinit(void);


/**
 * @brief Bitmask flags representing TWS device status features
 * 
 * Used in PAwR advertisements to indicate current device capabilities and state.
 * Combine values using bitwise OR when setting notification or filter features.
 */
typedef enum{
    /** 
     * @brief Device has active BR/EDR phone connection
     * - Affects discoverability in pair filtering
     */	
	TWS_FEATURE_BIT_PHONE_CONNECTED = (1<<0),

    /**
     * @brief Audio playback is active
     * - Set when A2DP/LE Audio stream is running
     * - Cleared on stream suspension/termination
     * - Used to prevent disruptive actions during playback
     */	
	TWS_FEATURE_BIT_AUDIO_PLAYING = (1<<1),

    // Reserved for future expansion
    // TWS_FEATURE_BIT_XXX = (1<<2),
} tws_feature_bit_e;

/**
 * @brief Configure TWS advertisement feature flags
 * @param feature Bitmask combining tws_feature_bit_e values to advertise
 * @return 0 on success, others on failure
 * 
 * @usage Typical scenarios:
 * 1. Phone connected + audio playing:
 *    bt_manager_tws_pawr_set_notify_feature(TWS_FEATURE_BIT_PHONE_CONNECTED | 
 *                                           TWS_FEATURE_BIT_AUDIO_PLAYING);
 *                                           
 * 2. Clear all features:
 *    bt_manager_tws_pawr_set_notify_feature(0);
 */
int bt_manager_tws_pawr_set_notify_feature(uint32_t feature);


/**
 * @brief Configure TWS pairing filter criteria
 *
 * @param feature: feature Bitmask of tws_feature_bit_e values to exclude
  * @return 0 on success, others on failure
 * 
 * @note Takes effect immediately on next scan cycle
 * @note Filter logic: Skip devices advertising ANY of these features
 * 
 * @usage Examples:
 * 1. Do not pair with phone connected devices:
 *    bt_manager_tws_pawr_set_filter_feature(TWS_FEATURE_BIT_PHONE_CONNECTED);
 *    
 * 2. Do not pair with devices that are connected to a phone or playing audio:
 *    bt_manager_tws_pawr_set_filter_feature(TWS_FEATURE_BIT_PHONE_CONNECTED |
 *                                           TWS_FEATURE_BIT_AUDIO_PLAYING);
 */
int bt_manager_tws_pawr_set_filter_feature(uint32_t feature);


/**
 * @brief Initiate TWS pairing process with specified role
 * 
 * @param role Required pairing behavior:
 * - TWS_PAWR_ROLE_NONE: Clear existing pairing info and alternate scanning/adv
 * - TWS_PAWR_ROLE_PRIMARY: Act as broadcast source (advertiser)
 * - TWS_PAWR_ROLE_SECONDARY: Act as receiver (scanner)
 * 
 * @return 0 on success, others on failure
 * 
 * @note Triggers BT_LINK_STATUS_TWS_PAIR_SERACH on success
 * @warning Stops any ongoing pairing attempt before starting new one
 */
int bt_manager_tws_pawr_start_pair(tws_pawr_role_e role);


/**
 * @brief Terminate active TWS pairing process
 * 
 * @return 0 on success, others on failure
 * 
 * @note Clear BT_LINK_STATUS_TWS_PAIR_SERACH
 * @warning May initiate TWS disconnection if pairing was active
 * 
 * @usage Typical scenarios:
 * 1. Cancel user-initiated pairing:
 *    bt_manager_tws_pawr_stop_pair();
 *    
 * 2. Automatic timeout handling:
 *    // Internal timer callback
 *    bt_manager_tws_pawr_stop_pair();
 */ 
int bt_manager_tws_pawr_stop_pair(void);

 /**
 * @brief Clear all TWS pairing information and reset state
 * 
 * This function provides a way to clear the pairing information stored in the TWS device. 
 * After calling this function, the device will no longer have any pairing information for 
 * the previously paired device, and will need to be re-paired if connection is desired.
 *
 * Mainly includes the following actions:
 * 1.disconnect tws connected.
 * 2.Clears from NVRAM:
 *   - Paired device addresses
 *   - Broadcast names
 *   - Role configuration
 * 
 * @return 0 on success, others failed
 * 
 * @note Triggers BT_TWS_DISCONNECTED event if connection was active
 * @warning Permanent operation - requires re-pairing for future connections
 * 
 * @usage Typical scenarios:
 * 1. Factory reset preparation:
 *    bt_manager_tws_pawr_clear_pair_info();
 *    
 * 2. User-initiated unpair:
 *    if(bt_manager_tws_pawr_is_connected()) {
 *        bt_manager_tws_pawr_disconnect();
 *    }
 *    bt_manager_tws_pawr_clear_pair_info();
 */
int bt_manager_tws_pawr_clear_pair_info(void);


/**
 * @brief Re-establish TWS connection using previous pairing information
 * 
 * Mainly includes the following actions:
 * 1.The connection action will only be performed if the previous TWS was successfully formed
 * 2.If it is the 'TWS_PAWR_ROLE_PRIMARY', sending broadcast packets .
 * 3.If it is the 'TWS_PAWR_ROLE_SECONDARY', scanning broadcast packets .
 * 
 * @return 0 on success, others failed
 * 
 * @usage Typical scenario:
 * // After reboot or temporary disconnection
 * if(bt_manager_tws_pawr_get_role() != TWS_PAWR_ROLE_NONE) {
 *     bt_manager_tws_pawr_reconnect();
 * }
 */
int bt_manager_tws_pawr_reconnect(void);

/**
 * @brief Initiate graceful TWS disconnection
 * 
 * @return 0 if disconnection process started successfully, even if not connected
 * 
 * @note Triggers BT_TWS_DISCONNECTED event upon successful disconnection
 * @warning Asynchronous operation - connection status should be monitored via events
 * 
 * @usage Typical scenario:
 * // User requests TWS disconnect
 * bt_manager_tws_pawr_disconnect();
 */
int bt_manager_tws_pawr_disconnect(void);


/**
 * @brief Send structured TWS command message via PAwR
 * 
 * @param cmd_type Application-defined command ID (0x00-0xFF)
 * @param cmd_data Command payload buffer
 * @param cmd_data_len Payload length (max 28 bytes)
 * 
 * @return 0 on success, others failed 
 * 
 * @note Triggers BT_TWS_EVENT on peer device with received data
 * 
 * @usage Example - Volume synchronization:
 * uint8_t vol_data = {current_volume};
 * bt_manager_tws_pawr_send_message(TWS_CMD_VOLUME_SYNC, &vol_data, 1);
 */ 
int bt_manager_tws_pawr_send_message(uint8_t cmd_type, uint8_t* cmd_data, uint8_t cmd_data_len);


/**
 * @brief Send unprocessed binary data via PAwR
 * 
 * @param data Raw byte buffer to transmit
 * @param data_len Buffer length (max 30 bytes)
 * 
 * @return 0 on success, others failed
 * 
 * @note Triggers BT_TWS_RAW_DATA event on peer with received buffer
 * 
 * @usage Example - Sensor data transmission:
 * uint8_t sensor_data[] = {0x01, 0x23, 0x45, 0x67};
 * bt_manager_tws_pawr_send_raw_data(sensor_data, sizeof(sensor_data));
 */ 
int bt_manager_tws_pawr_send_raw_data(uint8_t* data, uint8_t data_len);


/**
 * @brief Initiate TWS role transition between Primary<->Secondary
 * 
 * @param role Target role (TWS_PAWR_ROLE_PRIMARY or TWS_PAWR_ROLE_SECONDARY)
 * @return 0 on success, others failed
 * 
 * @note Triggers BT_TWS_DISCONNECTED event if switching from connected state
 * @warning Asynchronous operation - completes through state machine transitions
 * 
 * @usage Example - Convert secondary to primary:
 * bt_manager_tws_pawr_role_switch(TWS_PAWR_ROLE_PRIMARY);
 */ 
int bt_manager_tws_pawr_role_switch(tws_pawr_role_e role);

/**
 * @brief Check real-time TWS PAwR connection status
 * 
 * @return true if devices are actively communicating via TWS PAwR,
 *         false if disconnected or in pairing process
 * 
 * @note Reflects actual radio link status, not just pairing state
 * 
 * @usage Typical scenarios:
 * 1. Prevent duplicate connection attempts:
 *    if(!bt_manager_tws_pawr_is_connected()) {
 *        bt_manager_tws_pawr_start_pair(role);
 *    }
 *    
 * 2. Connection-dependent UI state:
 *    led_set(bt_manager_tws_pawr_is_connected() ? LED_BLUE : LED_RED);
 */ 
bool bt_manager_tws_pawr_is_connected(void);


/**
 * @brief Retrieve current/persistent TWS PAwR role configuration
 * 
 * @return One of:
 * - TWS_PAWR_ROLE_NONE: No active role (factory default)
 * - TWS_PAWR_ROLE_PRIMARY: Broadcast source role
 * - TWS_PAWR_ROLE_SECONDARY: Scanner role
 * 
 * @note Returns last configured role even when disconnected
 * @warning May differ from real-time connection status - use with bt_manager_tws_pawr_is_connected()
 * 
 * @usage Typical scenarios:
 * 1. Reconnection logic after reboot:
 *    if(bt_manager_tws_pawr_get_role() != TWS_PAWR_ROLE_NONE) {
 *        bt_manager_tws_pawr_reconnect();
 *    }
 */
int bt_manager_tws_pawr_get_role(void);

/**
 * @brief Retrieve TWS BMS broadcast name.
 * 
 * @param name Output buffer for broadcast name (null-terminated)
 * @param name_len Maximum capacity of the name buffer
 * @return 0 if valid name retrieved, others failed
 * 
 * @note Name format varies by implementation:
 *       1. MAC-derived: "A1B2C3D4E5F6" (12 chars + null)
 */ 
int bt_manager_tws_pawr_get_broadcast_name(uint8_t* name, int name_len);


/**
 * @brief Retrieve TWS BMS device local name.
 * 
 * @param name Output buffer for local name (null-terminated)
 * @param name_len Maximum capacity of the name buffer
 * @return 0 if valid name retrieved, others failed
 * 
 * @note Name sources in priority order:
 *       1. PAWR_NAME property from persistent storage
 *       2. Hardcoded default "pawr_actions"
 * 
 * @usage Example - Display device identity:
 * uint8_t name[32];
 * if(bt_manager_tws_pawr_get_local_name(name, sizeof(name)) == 0) {
 *     printf("TWS Identity: %s\n", name);
 * }
 */
int bt_manager_tws_pawr_get_local_name(uint8_t* name, int name_len);


#endif
