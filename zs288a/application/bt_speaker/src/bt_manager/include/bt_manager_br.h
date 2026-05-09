/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager br.
*/

#ifndef __BT_MANAGER_BR_H__
#define __BT_MANAGER_BR_H__


/** 
 * Bluetooth BR link state bitmask enumeration
 * @note Multiple states can be active simultaneously through bitwise OR combinations
 */
typedef enum BT_LINK_STATUS {
	BT_LINK_STATUS_NONE            = 0,       /**< No active connection states */
	BT_LINK_STATUS_WAIT_CONNECT	   = (1<<0),  /**< Device is in connection standby mode */
	BT_LINK_STATUS_PAIR_MODE       = (1<<1),  /**< Pairing mode is active */
	BT_LINK_STATUS_CONNECTED       = (1<<2),  /**< At least one BR connection is active */
	BT_LINK_STATUS_RECONNECT	   = (1<<3),  /**< Automatic reconnection in progress */
	BT_LINK_STATUS_TWS_PAIR_SERACH = (1<<4),  /**< TWS earbud pairing discovery active */
	BT_LINK_STATUS_TWS_CONNECTED   = (1<<5),  /**< TWS earbud connection established */
}bt_manager_link_status_e;

/**
 * @brief Get current Bluetooth BR link status bitmask
 *
 * Returns a combination of BT_LINK_STATUS flags indicating current connection states.
 * The return value should be checked using bitwise AND operations with the status flags.
 * 
 * @note When device is in TWS PAWR secondary role, some status bits (WAIT_CONNECT, 
 *       PAIR_MODE, RECONNECT) will be automatically cleared
 * 
 * @return int Bitmask of active connection states from bt_manager_link_status_e.
 *         - Example: return value 0x05 (binary 00000101) indicates both 
 *           BT_LINK_STATUS_CONNECTED(0x04) and BT_LINK_STATUS_WAIT_CONNECT(0x01)
 *           are active
 *
 * @code
 * // Check if any BR connection exists
 * if (bt_manager_br_get_link_status() & BT_LINK_STATUS_CONNECTED) {
 *     // Handle connected state
 * }
 * @endcode
 */
int bt_manager_br_get_link_status(void);


/**
 * @brief Set Bluetooth BR device name
 *
 * @param name Pointer to UTF-8 encoded name string (max 31 usable characters + null terminator).
 *
 * @note Name will be truncated if exceeds 32 bytes.
 *
 * @return 0 on success, others on failure
 * 
 * @code
 * char deviceName[] = "MyDevice";
 * int result = bt_manager_br_set_name(deviceName);
 * if (result != 0) {
 *     // Handle error
 * }
 * @endcode
 */
int bt_manager_br_set_name(uint8_t *name);

/**
 * @brief bt manager get BR name
 *
 * @param name     : store br name buffer (will be null-terminated).
 * @param name_len : name buffer length (minimum 32 bytes recommended).
 *
 * @return 0 on success, others on failure
 * @code
 * uint8_t name_buf[32];
 * int result = bt_manager_br_get_name(name_buf, sizeof(name_buf));
 * 
 * if (result == 0) {
 *     printk("Current BR name: %s", name_buf);
 * } else {
 *     printk("Failed to get name (error:%d)", result);
 * }
 * 
 *  @endcode
 */
int bt_manager_br_get_name(uint8_t *name, int name_len);


/**
 * @brief Clear Bluetooth BR paired device list 
 *
 * @note Operation sequence:
 * 1. Disconnect all connected devices
 * 2. Clear pairing list from storage
 * 3. If `sp_clear_linkkey` in bt_manager_feature_config_t is set (1), 
 *    also clears secure link keys
 *
 * @return 0 on success, others on failure
 * 
 * @code
 * // Clear pairing list with linkkey preservation
 * int result = bt_manager_br_clear_paired_list();
 * if (result == 0) {
 *     printk("Pairing list cleared successfully");
 * } else {
 *     printk("Clear failed (error:%d)", result);
 * }
 * @endcode
 */
int bt_manager_br_clear_paired_list(void);


/**
 * @brief Force disconnect all connected BR devices
 *
 * Immediately terminates all active Bluetooth BR connections.
 * Does not affect paired device list or auto-reconnect configuration.
 *
 * @return 0 on success, others on failure
 *
 * @code
 * // Force disconnect during emergency shutdown
 * if (emergency_mode) {
 *     int result = bt_manager_br_disconnect_all_phones();
 *     if (result != 0) {
 *         handle_connection_cleanup_failure();
 *     }
 * }
 * @endcode
 */
int bt_manager_br_disconnect_all_phones(void);


/**
 * @brief Temporarily suspend all Bluetooth phone connections
 *
 * Performs an ordered shutdown of BR connections:
 * 1. Makes device non-discoverable and non-connectable
 * 2. Stops any ongoing reconnection attempts
 * 3. Stores current connected devices list
 * 4. Gracefully disconnects all active phone connections
 *
 * @note Use bt_manager_br_resume_phone() to restore connections
 * 
 * @return 0 Success, others failed
 *
 * @code
 * // Halt connections during critical audio operation
 * if (bt_manager_br_halt_phone() == 0) {
 *     // Perform low-latency audio processing
 *     bt_manager_br_resume_phone();
 * }
 * @endcode
 */
int bt_manager_br_halt_phone(void);

/**
 * @brief Restore previously suspended phone connections
 *
 * Re-establishes connections to devices recorded by bt_manager_br_halt_phone():
 * 1. Restores original discoverable/connectable state
 * 2. Initiates reconnection to stored devices
 * 3. Re-enables automatic reconnection logic
 *
 * @note Must be called after successful bt_manager_br_halt_phone()
 * 
 * @return 0 Success, others failed
 *
 * @code
 * // Typical usage pattern
 * if (bt_manager_br_halt_phone() == 0) {
 *     perform_low_latency_operation();
 *     bt_manager_br_resume_phone(); // Resume connections
 * }
 * @endcode.
 */
int bt_manager_br_resume_phone(void);

/**
 * @brief Configure Bluetooth BR visibility settings
 *
 * @param enable Master switch for visibility control 
 *              - true: Apply discoverable/connectable settings
 *              - false: Wheather to enable discoverable/connectable by bt_manager internal
 *                       prolicies(ignore discoverable and connectable settings)
 * @param discoverable Allow device to be discovered by other devices
 * @param connectable Allow devices to establish connections
 *
 * @note This will immediately update the device's advertising/scanning behavior
 *
 * @code
 * // Make device visible and connectable
 * bt_manager_br_set_visual(true, true, true);
 * 
 * @endcode
 */
void bt_manager_br_set_visual(bool enable,bool discoverable, bool connectable);


/**
 * @brief Initiate automatic reconnection to previously paired devices
 *
 * This routine will attempt to reconnect to the last connected devices stored in
 * the pairing list.
 *
 * @note Requires at least one valid paired device in the configuration list
 * @note reconnecting mode will automatically timeout after reconnection attempts times
 *       exceeded see @bt_manager_reconnect_config_t 
 * 
 * @return 0 Reconnection process started successfully, others on failure
 *
 * @code
 * // Start reconnect
 * int ret = bt_manager_br_start_reconnect();
 * if (ret) {
 *     printk("Reconnect start failed: %d", ret);
 * }
 * @endcode
 */
int bt_manager_br_start_reconnect(void);

/**
 * @brief Terminate ongoing Bluetooth auto-reconnection attempts
 * 
 * This routine immediately stops any active reconnection processes initiated by
 * bt_manager_br_start_reconnect(). Will not affect already established connections.
 *
 * @note Device must be in BT_LINK_STATUS_RECONNECT state for reconnecting

 * @return 0 Successfully stopped reconnection attempts, others on failure
 *
 * @code
 * // Stop reconnect attempts
 * int result = bt_manager_br_stop_reconnect();
 * if (result == 0) {
 *     printk("Reconnect stopped");
 * }
 * @endcode
 */
int bt_manager_br_stop_reconnect(void);

 /**
 * @brief Initiate Bluetooth BR pairing process
 * 
 * This function will:
 * 1. Enable discovery and connectable modes
 * 2. Clear existing pairing requests
 * 3. Manage connected devices:
 *    - If current connections exceed maximum supported devices (typically 2),
 *      disconnect the least recently used connected device
 *    - Maintain at least one active connection if possible
 * 4. Start pairing timeout timer (typically 2 minutes, see 'bt_manager_pair_config_t::pair_mode_duration_sec')

 * @note Pairing mode will automatically timeout after 'pair_mode_duration_sec' seconds
 * 
 * @return 0 on success, others on failure
 * 
 * @code
 * // Start pairing sequence
 * if (bt_manager_br_enter_pair_mode() != 0) {
 *     // Handle pairing initiation failure
 * }
 * @endcode
 */
int bt_manager_br_enter_pair_mode(void);


/**
 * @brief Terminate Bluetooth BR pairing mode
 * 
 * This will:
 * 1. Disable device discoverability
 * 2. Clear any pending pairing requests
 * 3. Restore normal connection behavior
 *
 * @note Safe to call even when not in pairing mode
 *
 * @return 0 on success, others on failure
 *
 * @code
 * // Timeout handler example
 * void pairing_timeout_handler() {
 *     if (bt_manager_br_end_pair_mode() == 0) {
 *         printk("Pairing mode exited");
 *     }
 * }
 * @endcode
 */
int bt_manager_br_end_pair_mode(void);


/**
 * @brief Create BR SCO source stream for audio transmission
 * 
 * @param chans Pointer to audio channel configuration array. 
 *              For mono: Single channel
 *              For stereo: Two consecutive channels
 * 
 * @return io_stream_t Valid stream handle on success
 * @return NULL If failed
 * 
 * @code
 * struct bt_audio_chan chans;
 * chans.handle = 0x?;
 * chans.id = ?;
 * io_stream_t stream = bt_manager_br_source_stream_create(&chans);
 * 
 * if (stream) {
 *     // Use stream for audio output
 * }
 * @endcode
 */
io_stream_t bt_manager_br_source_stream_create(struct bt_audio_chan *chans);


/**
 * @brief Configure audio sink stream for br a2dp/sco reception
 * 
 * @param chan Target audio channel to associate with the stream
 * @param stream Valid I/O stream handle for audio data reception
 * 
 * @return 0 on success, others on failure
 * 
 * @code
 * struct bt_audio_chan audio_chan;
 * io_stream_t stream = create_audio_stream();
 * 
 * if (bt_manager_br_sink_stream_set(&audio_chan, stream) == 0) {
 *     // Stream ready to receive A2DP/SCO audio data
 * }
 * @endcode
 */
int bt_manager_br_sink_stream_set(struct bt_audio_chan *chan, io_stream_t stream);

/**
 * @brief Restore A2DP stream playing
 * 
 * This function will:
 * 1. Triggers BT_BR_STREAM_START event if phone still playing
 *
 * @return 0 on success, others on failure
 *
 * @code
 * // After Bluetooth reconnect:
 * if(bt_manager_br_get_link_status() & BT_LINK_STATUS_CONNECTED) {
 *     bt_manager_a2dp_stream_restore();
 * }
 * @endcode
 */
int bt_manager_a2dp_stream_restore(void);


/**
 * @brief Get current A2DP media playback status
 *
 * @return Media status from bt_manager_media_status_e:
 *         - BT_MEDIA_STATUS_PLAYING: Audio stream active
 *         - BT_MEDIA_STATUS_PAUSED: Stream paused/stopped
 *
 * @note Considers both A2DP stream state and AVRCP pause status
 * @code
 * switch(bt_manager_a2dp_get_status()) {
 *     case BT_MEDIA_STATUS_PLAYING:
 *         // Handle playback
 *         break;
 *     case BT_MEDIA_STATUS_PAUSED:
 *         // Handle pause state
 *         break;
 * }
 * @endcode
 */
int bt_manager_a2dp_get_status(void);

/**
 * @brief Get current A2DP audio codec format ID
 *
 * This routine provides to get codec format for the active A2DP connection.
 *
 * @return  Codec format:
 *         - 0x4: AAC
 *         - 0x5: SBC
 *         - others: failed
 * 
 * @code
 * // Check if current codec is AAC
 * if(bt_manager_a2dp_get_format() == 0x02) {
 *     init_aac_decoder();
 * }
 * @endcode
 */
int bt_manager_a2dp_get_format(void);

/**
 * @brief Get current A2DP audio sampling rate
 *
 * Retrieves the sample rate of the active A2DP stream in kHz. This value
 * is negotiated during the A2DP connection setup.
 *
 * @return Sampling rate in kHz (44=44.1kHz, 48=48kHz, 32=32kHz, etc)
 *         Defaults to 44.1kHz if no active connection
 * 
 * @code
 * int sr = bt_manager_a2dp_get_sample_rate();
 * if(sr == 48) {
 *     // Handle 48kHz audio processing
 * }
 * @endcode
 */
int bt_manager_a2dp_get_sample_rate(void);

/**
 * @brief Send AVRCP play command to resume audio playback
 * 
 * This will:
 * 1. Send PLAY operation through AVRCP Controller profile
 * 2. Trigger streaming resume if paused locally
 *
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Resume playback when paused
 * if(bt_manager_a2dp_get_status() == BT_MANAGER_MEDIA_PAUSED) {
 *     int ret = bt_manager_avrcp_play();
 *     if(ret != 0) {
 *         // Handle command failure
 *     }
 * }
 * @endcode
 */
int bt_manager_avrcp_play(void);


/**
 * @brief Send AVRCP pause command to suspend audio playback
 * 
 * This will:
 * 1. Send PAUSE operation through AVRCP Controller profile
 * 2. Maintain stream connection while halting audio data flow
 *
 * @note Pausing one device may allow another connected device to resume playback
 *       based on priority rules
 *
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Pause playback when active
 * if(bt_manager_a2dp_get_status() == BT_MANAGER_MEDIA_PLAYING) {
 *     int ret = bt_manager_avrcp_pause();
 *     if(ret != 0) {
 *         // Handle command failure
 *     }
 * }
 * @endcode
 */
int bt_manager_avrcp_pause(void);

/**
 * @brief Toggle play/pause state through AVRCP profile
 * 
 * This will:
 * 1. Send PLAY if current state is PAUSED/STOPPED
 * 2. Send PAUSE if currently playing
 * 3. Handle automatic state tracking with @bt_manager_a2dp_get_status
 *
 * @return 0 Command successfully queued, others on failure
 * 
 * @code
 * // Toggle playback with physical button
 * void play_button_handler(void) {
 *     if(bt_manager_avrcp_playpause() != 0) {
 *         // Handle toggle failure
 *     }
 * }
 * @endcode
 */
int bt_manager_avrcp_playpause(void);

/**
 * @brief Send AVRCP "Next Track" command to remote device
 * 
 * Requests the connected AVRCP controller to advance to next media item in queue.
 * Requires active AVRCP connection and remote support for navigation commands.
 *
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Skip to next song when button pressed
 * void next_button_handler(void) {
 *     int status = bt_manager_avrcp_play_next();
 *     if(status != 0) {
 *         SYS_LOG_WRN("FAILED to send NEXT command");
 *     }
 * }
 * @endcode
 */
int bt_manager_avrcp_play_next(void);

/**
 * @brief Send AVRCP "Previous Track" command to media player
 * 
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Skip to previous track
 * if(bt_manager_avrcp_play_previous() == 0) {
 *     show_previous_track_animation();
 * }
 * @endcode
 */
int bt_manager_avrcp_play_previous(void);

/**
 * @brief Control AVRCP fast forward playback
 * 
 * Manages fast forward media scanning through AVRCP pass-through commands.
 * 
 * @param start Control mode (true=Begin fast forward, false=End fast forward)
 * 
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Begin fast forward
 * bt_manager_avrcp_fast_forward(true);
 * 
 * // After 5 seconds, stop fast forward
 * k_sleep(K_SECONDS(5));
 * bt_manager_avrcp_fast_forward(false);
 * @endcode
 */
int bt_manager_avrcp_fast_forward(bool start);


/**
 * @brief Control AVRCP fast backward playback (rewind)
 * 
 * @param start true: Begin rewinding, false: Stop rewinding
 * 
 * @return 0 Command successfully queued, others on failure
 *
 * @code
 * // Start rewinding and stop after 2 seconds
 * bt_manager_avrcp_fast_backward(true);
 * k_sleep(K_SECONDS(2));
 * bt_manager_avrcp_fast_backward(false);
 * @endcode
 */
int bt_manager_avrcp_fast_backward(bool start);


/**
 * @brief Synchronize local volume level to connected AVRCP remote device
 * 
 * @param vol Volume level to sync (0-16, will be clamped to valid range)
 * 
 * @return 0 Command successfully queued, others on failure
 * 
 * @note Requires established AVRCP controller connection. 
 * 
 * @code
 * // Sync volume level 5/16 to connected device
 * bt_manager_avrcp_sync_vol_to_remote(5);
 * @endcode
 */
int bt_manager_avrcp_sync_vol_to_remote(uint32_t vol);

/**
 * @brief Get current play position in milliseconds
 * 
 * @return 0 Command successfully queued, others on failure
 * 
 * @note by 'BT_MEDIA_UPDATE_PLAY_POS' event notify current play position
 * 		see@stuct bt_manager_media_play_pos
 */
int bt_manager_avrcp_get_play_position(void);

/**
 * @brief Get current HFP audio codec format ID
 *
 * This routine provides to get codec format for the active HFP connection.
 *
 * @return  Codec format:
 *         - 0x2: CVSD(8kHz)
 *         - 0x3: mSBC (16kHz)
 *         - others: Invalid/No active connection
 * 
 * @code
 * // Check if current codec is mSBC
 * if(bt_manager_hfp_get_format() == 0x03) {
 *     init_wideband_processing();
 * }
 * @endcode
 */
int bt_manager_hfp_get_format(void);

/**
 * @brief Get current HFP audio sampling rate
 * 
 * Retrieves the negotiated SCO connection sample rate in kHz for hands-free calls.
 *
 * @return Sampling rate in kHz:
 *         - 8: CVSD (8kHz narrowband)
 *         - 16: mSBC (16kHz wideband)
 *         - others: Invalid/No active connection
 * 
 * @code
 * int sr = bt_manager_hfp_get_sample_rate();
 * if(sr == 16) {
 *     enable_wideband_processing();
 * }
 * @endcode
 */
int bt_manager_hfp_get_sample_rate(void);


/**
 * @brief Get current HFP call state
 * 
 * Retrieves the current Handsfree Profile call status from the active connection.
 * 
 * @return One of these call states see @bt_manager_call_status_e:
 *         - 0x00: BT_CALL_STATUS_NONE (No active call)
 *         - 0x01: BT_CALL_STATUS_INCOMING (Ringing)
 *         - 0x02: BT_CALL_STATUS_OUTGOING (Dialing)
 *         - 0x04: BT_CALL_STATUS_ONGOING (Call in progress)
 *         - 0x08: BT_CALL_STATUS_3WAYIN (three way Call)
 *         - 0x10: BT_CALL_STATUS_3WAYOUT (three way Call)
 *         - 0x20: BT_CALL_STATUS_3WAYHOLD (three way Call on hold)
 *         - 0x80: BT_CALL_STATUS_SIRI (Voice assistant active)
 * 
 */
int bt_manager_hfp_get_status(void);


/**
 * @brief Redial last outgoing phone number via HFP
 * 
 * Accesses the device's call history to redial the most recently dialed number.
 * Requires:
 * 1. Active HFP connection in Hands-Free role
 * 2. Valid call history entry
 * 3. No active call in progress
 *
 * @return 0 Successfully initiated redial, others on failure
 *
 * @code
 * // Redial last number on button press
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_NONE) {
 *     int status = bt_manager_hfp_dial_last_number();
 *     if(status == 0) {
 *         led_blink(PATTERN_DIALING);
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_dial_last_number(void);

/**
 * @brief Accept incoming call via HFP
 * 
 * Answers an incoming call when in BT_CALL_STATUS_INCOMING state.
 * Requires:
 * 1. Active HFP connection
 * 2. Valid incoming call (ringing state)
 * 3. No active call in progress
 *
 * @return 0 Call accepted successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_INCOMING) {
 *     int ret = bt_manager_hfp_accept_call();
 *     if(ret == 0) {
 *         start_call_timer();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_accept_call(void);

/**
 * @brief Reject incoming call via HFP
 * 
 * Declines an incoming call when in BT_CALL_STATUS_INCOMING state.
 * Requires:
 * 1. Active HFP connection
 * 2. Valid incoming call (ringing state)
 *
 * @return 0 Call rejected successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_INCOMING) {
 *     int ret = bt_manager_hfp_reject_call();
 *     if(ret == 0) {
 *         stop_ringtone();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_reject_call(void);

/**
 * @brief Terminate active call via HFP
 * 
 * Ends currently active call when in BT_CALL_STATUS_ONGOING state.
 * Requires:
 * 1. Active HFP connection
 * 2. Existing call in progress
 *
 * @return 0 Call terminated successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_ONGOING) {
 *     int ret = bt_manager_hfp_hangup_call();
 *     if(ret == 0) {
 *         stop_call_timer();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_hangup_call(void);

/**
 * @brief Terminate secondary call in multi-call scenario via HFP
 * 
 * Ends a non-active call (typically on hold) while maintaining primary call.
 * Requires:
 * 1. Active HFP connection
 * 2. Existing multi-call scenario (3-way call)
 * 3. At least two active calls
 *
 * @return 0 Secondary call terminated successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_is_exist_3way() > 0) {
 *     int status = bt_manager_hfp_hangup_another_call();
 *     if(status == 0) {
 *         update_call_ui(SINGLE_CALL_ACTIVE);
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_hangup_another_call(void);

/**
 * @brief Hold active call and answer waiting call via HFP
 * 
 * Places current active call on hold and answers incoming call in 3-way scenario.
 * Requires:
 * 1. Active HFP connection
 * 2. Existing active call
 * 3. Waiting incoming call
 * 4. 3-way call support enabled (sp_hfp_3way_call = 1)
 *
 * @return 0 Call switched successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_is_exist_3way() > 0) {
 *     int status = bt_manager_hfp_holdcur_answer_call();
 *     if(status == 0) {
 *         update_call_ui(ACTIVE_CALL_HELD);
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_holdcur_answer_call(void);

/**
 * @brief Terminate active call and accept waiting call via HFP
 * 
 * Ends current call in progress and answers incoming call in 3-way scenario.
 * Requires:
 * 1. Active HFP connection
 * 2. Existing active call (BT_CALL_STATUS_ONGOING)
 * 3. Waiting incoming call (BT_CALL_STATUS_INCOMING)
 * 4. 3-way call support enabled (sp_hfp_3way_call = 1)
 *
 * @return 0 Call switched successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_is_exist_3way() == 2) {
 *     int ret = bt_manager_hfp_hangupcur_answer_call();
 *     if(ret == 0) {
 *         switch_audio_to_new_call();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_hangupcur_answer_call(void);

/**
 * @brief Initiate voice assistant session via HFP
 * 
 * Activates device's voice assistant feature by establishing SCO connection
 * and configuring HFP call status. Requires:
 * 1. Active HFP connection
 * 2. No active calls (BT_CALL_STATUS_NONE)
 * 3. Voice assistant support enabled (sp_hfp_siri = 1)
 *
 * @return 0 Voice assistant activated, others on failure
 *
 * @code
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_NONE && 
 *    bt_manager_config->sp_hfp_siri) {
 *     int ret = bt_manager_hfp_start_siri();
 *     if(ret == 0) {
 *         enable_voice_interface();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_start_siri(void);

/**
 * @brief Deactivate voice assistant session via HFP
 * 
 * Terminates active voice assistant mode by:
 * 1. Disconnecting SCO connection if established
 * 2. Resetting HFP status to BT_CALL_STATUS_NONE
 * 3. Clearing SIRI-specific flags
 *
 * Requires:
 * 1. Active HFP connection
 * 2. Voice assistant session in progress (status = BT_CALL_STATUS_SIRI)
 *
 * @return 0 Voice assistant terminated successfully, others on failure
 *
 * @code
 * if(bt_manager_hfp_get_status() == BT_CALL_STATUS_SIRI) {
 *     int ret = bt_manager_hfp_stop_siri();
 *     if(ret == 0) {
 *         reset_voice_processing();
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_stop_siri(void);


/**
 * @brief Synchronize volume level to connected phone via HFP
 * 
 * Requires:
 * 1. HFP connection
 * 2. Volume range 0-16
 * 3. HFP volume synchronization support enabled (sp_hfp_vol_sync  = 1)
 *
 * @param vol Volume level to sync (0-16 scale)
 * @return 0 Volume synchronized successfully, others on failure
 *
 * @code
 * uint8_t current_vol = get_system_volume();
 * int ret = bt_manager_hfp_sync_vol_to_remote(current_vol);
 * if(ret == 0) {
 *     update_volume_indicator(current_vol);
 * }
 * @endcode
 */
int bt_manager_hfp_sync_vol_to_remote(uint32_t vol);

/**
 * @brief switch sound source through between call endpoints
 *
 * This routine provides to sswitch sound source HFP profile .
 * 
 * Switches active audio path between:
 * 1. Hands-Free Unit (HF) and Audio Gateway (AG) in HFP
 * 2. Multiple ongoing calls in 3-way conference
 * 
 * @return 0 excute successed , others failed
 */
int bt_manager_hfp_switch_sound_source(void);

/**
 * @brief Control SCO connection permissions
 * 
 * Manages whether the device accepts/rejects incoming SCO connections 
 *
 * @param allowed True to enable SCO connections, false to disable
 * 
 * @return 0 Successfully updated SCO permissions, others on failure
 *
 * @code
 * // allow SCO connections setup
 * bt_manager_allow_sco_connect(true);
 * 
 * // Disable SCO connections setup
 * bt_manager_allow_sco_connect(false);
 * @endcode
 */
int bt_manager_allow_sco_connect(bool allowed);

/**
 * @brief Check three-way call status across connected devices
 *
 * Determines if any active three-way conference call exists in either:
 * 1. Single device conference (3-way via one connected phone)
 * 2. Cross-device conference (merged calls from two phones)
 *
 * Requires:
 * - Active HFP connection(s)
 * - Enabled three-way feature (sp_hfp_3way_call = 1)
 *
 * @return 0 No active three-way calls
 * @return 1 Three-way active on single device
 * @return 2 Three-way merged across two devices
 *
 * @code
 * int call_status = bt_manager_hfp_is_exist_3way();
 * if(call_status > 0) {
 *     show_conference_ui(call_status);
 * }
 * @endcode
 */
int bt_manager_hfp_is_exist_3way(void);

/**
 * @brief Transmit custom AT command to HFP-connected device
 *
 * Sends vendor-specific or standard AT commands through established HFP RFCOMM channel.
 * The command will be automatically formatted with CR terminator (0x0D).
 *
 * Requires:
 * 1. Valid ASCII command (1-128 bytes, excluding terminator)
 *
 * @param command Null-terminated AT command string (e.g. "AT+VIP=1")
 * @param active_call Context selector:
 *                    0 - Send to default/primary call context
 *                    1 - Send to active call in multi-party scenario
 *
 * @return 0 Command queued for transmission, others on failure
 *
 * @code
 * // Send voice recognition activation command
 * uint8_t cmd[] = "AT+BVRA=1";
 * int ret = bt_manager_hfp_send_at_command(cmd, 1);
 * if (ret == 0) {
 *     start_voice_recognition();
 * }
 * @endcode
 */
int bt_manager_hfp_send_at_command(uint8_t *command,uint8_t active_call);

/**
 * @brief Report device battery level to HFP handsfree
 * 
 * Sends battery status update to connected HFP devices using:
 * 1. Supported only when sp_hfp_bat_report=1 in config
 *
 * @param bat_val Battery level (0-100 percentage)
 * @return 0 Successfully reported, others on failure
 *
 * @code
 * if(bt_manager_config->sp_hfp_bat_report) {
 *     uint8_t level = calculate_battery_percentage();
 *     int ret = bt_manager_hfp_battery_report(level);
 *     if(ret == 0) {
 *         update_battery_ui(level);
 *     }
 * }
 * @endcode
 */
int bt_manager_hfp_battery_report(uint8_t bat_val);

/**
 * @brief Trigger camera shutter via HID interrupt channel
 * 
 * Sends HID report ID 0x02 to connected host using:
 * 1. HID interrupt channel for low-latency
 * 2. Report format compliant with HID Camera Control specification
 *
 * Requires:
 * 1. Active HID connection supporting camera controls
 * 2. HID host in camera mode
 *
 * @return 0 Photo command sent successfully, others on failure
 *
 * @code
 * int ret = bt_manager_hid_take_photo();
 * if(ret == 0) {
 *     SYS_LOG_INF("Shutter triggered");
 * }
 * @endcode
 * 
 */
int bt_manager_hid_take_photo(void);

#endif

