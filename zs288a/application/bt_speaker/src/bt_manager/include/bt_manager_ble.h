/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt ble manager.
*/

#ifndef __BT_MANAGER_BLE_H__
#define __BT_MANAGER_BLE_H__
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/gatt.h>

#include "btif_le_scan.h"

/**
 * @defgroup bt_manager_ble_apis Bt Manager Ble APIs
 * @ingroup bluetooth_system_apis
 * @{
 */

 /**
 * @brief BLE Advertising State Flags
 * 
 * Bitmask enumeration for tracking advertising state changes
 */
typedef enum{
	ADV_STATE_BIT_DISABLE = 0,
	ADV_STATE_BIT_ENABLE  = (1<<0),
	ADV_STATE_BIT_UPDATE  = (1<<1),
}ble_manager_advertising_state_e;


/**
 * @brief BLE Advertising Parameters
 * 
 * Configures parameters for BLE advertising operations
 */
typedef struct ble_advertising_params_t
{
    /** 
     * Minimum advertising interval (unit: 0.625ms)
     * Valid range: 0x0020 (20ms) to 0x4000 (10.24s)
     */
	uint16_t  advertising_interval_min;
    /** 
     * Minimum advertising interval (unit: 0.625ms)
     * Valid range: 0x0020 (20ms) to 0x4000 (10.24s)
     */	
	uint16_t  advertising_interval_max;
} ble_manager_advertising_params_t;

/** ble register manager structure */
typedef struct ble_reg_manager {
	void (*link_cb)(uint8_t *mac, uint8_t connected);
	struct bt_gatt_service gatt_svc;
	sys_snode_t node;
}ble_manager_register_t;


/**
 * @brief Initialize BLE Manager
 * 
 * @return 0 excute successed , others failed

 * @note Must be called before any other BLE operations
 */ 
int bt_manager_ble_init(void);

/**
 * @brief Deinitialize BLE Manager
 *
 * @return  N/A
 */
void bt_manager_ble_deinit(void);

 /**
 * @brief Set BLE Device Name
 * 
 * Configures the Bluetooth Low Energy device name that will be:
 * - Used in advertising packets
 * - Visible to scanning devices
 * - Stored in device configuration
 *
 * @param name Pointer to UTF-8 encoded name string (NULL-terminated)
 *             Maximum 32 bytes including NULL terminator
 * 
 * @return 0 excute successed , others failed
 */
int bt_manager_ble_set_name(uint8_t *name);

 /**
 * @brief Retrieve BLE Device Name
 * 
 * Gets the currently configured Bluetooth Low Energy device name
 * 
 * @param name       Output buffer for name (UTF-8, NULL-terminated)
 * @param name_len   Length of provided buffer (minimum 32 bytes required)
 * 
 * @return 0 excute successed , others failed
 * 
 * @note Will copy up to (name_len-1) bytes and ensure NULL termination
 */
int bt_manager_ble_get_name(uint8_t *name, int name_len);


/**
 * @brief Get BLE Connection MTU Size
 * 
 * Retrieves the negotiated Maximum Transmission Unit (MTU) size for
 * a specific BLE connection.
 * 
 * @param addr Pointer to target device address (NULL for current connection)
 * 
 * @return uint16_t MTU value in bytes:
 * - Range: 23-517 bytes (typical BLE MTU range)
 * - Default: 23 bytes (BLE ATT default)
 * 
 * @note MTU size is negotiated during connection establishment
 */
uint16_t bt_manager_ble_get_mtu(bt_addr_t* addr);

/**
 * @brief Retrieve BLE Device Address
 * 
 * Gets the Bluetooth address of a connected device
 * 
 * @param conn  Bluetooth connection handle
 * @param addr  Output buffer for Bluetooth address
 * 
 * @return 0 excute successed , others failed
 */
int bt_manager_ble_get_addr(struct bt_conn *conn, bt_addr_t* addr);


/**
 * @brief Terminate BLE Connection
 * 
 * Actively disconnects an established BLE connection with a peer device
 * 
 * @param addr Pointer to target device Bluetooth address
 *            - Specific address: Terminate matching connection
 *            - NULL: Disconnect all BLE connections
 */
void bt_manager_ble_disconnect(bt_addr_t* addr);


/**
 * @brief Check BLE Connection Status
 * 
 * Queries the current BLE connection state across all active links
 * 
 * @return int Connection status:
 * - 0: No active BLE connections
 * - >0: Number of active BLE connections
 * 
 * @note 
 * 1. Count includes both central and peripheral roles
 * 2. Safe to call from any thread context
 * 3. Returned count is instantaneous and may change immediately after return
 */ 
int bt_manager_ble_is_connected(void);

/**
 * @brief Send BLE GATT Data
 * 
 * Transmits data through BLE GATT characteristics/descriptors
 * 
 * @param addr       Target device address
 * @param chrc_attr  GATT characteristic attribute to use
 * @param des_attr   GATT descriptor attribute (optional)
 * @param data       Data payload to send
 * @param len        Data length (0-512 bytes)
 * 
 * @return 0 excute successed , others failed
 * 
 * @note
 * 1. Uses notifications if characteristic has NOTIFY property
 * 2. Uses indicates if characteristic has INDICATE property
 * 3. Handles data fragmentation automatically
 */ 
int bt_manager_ble_send_data(bt_addr_t* addr, struct bt_gatt_attr *chrc_attr,
					struct bt_gatt_attr *des_attr, uint8_t *data, uint16_t len);

/**
 * @brief Register BLE Service Structure
 * 
 * Registers a complete GATT service definition with the BLE stack.
 * 
 * @param ble_mgr Pointer to service registration structure containing:
 *                - link_cb: Connection state callback (optional)
 *                - gatt_svc: BT_GATT_SERVICE style service definition
 *                - node: Internal management field (initialize to {0})
 */ 
void bt_manager_ble_service_reg(struct ble_reg_manager *ble_mgr);



 /**
 * @brief Configure BLE Advertising Parameters
 * 
 * @param params Pointer to advertising parameters structure containing:
 *              - advertising_interval_min: Minimum interval (unit: 0.625ms)
 *              - advertising_interval_max: Maximum interval (unit: 0.625ms)
 * 
 * @return 0: set success, other: set failedn
 * 
 * @note
 * 1. Valid interval range: 0x0020 (20ms) to 0x4000 (10.24s)
 * 2. Max interval must be ≥ min interval
 * 3. Takes effect on next advertising start
 */
int bt_manager_ble_set_adv_params(struct ble_advertising_params_t *params);

 /**
 * @brief Configure BLE Advertising Data
 * 
 * Sets advertising data and scan response data according to Bluetooth Core Specification
 * 
 * @param ad_data       Advertising data buffer (format per BT Core Spec)
 * @param ad_data_len   Length of advertising data (0-31 bytes)
 * @param sd_data       Scan response data buffer (optional)
 * @param sd_data_len   Length of scan response data (0-31 bytes)
 * 
 * @return  0: set success, other: set failed
 * 
 * @note
 * 1. Advertising data format must include valid AD structures
 * 2. Scan response is only used in scannable advertising modes
 * 3. Clears previous advertising data when called
 * 4. Should be called before advertising enable
 */
int bt_manager_ble_set_adv_data(uint8_t *ad_data, uint8_t ad_data_len, uint8_t *sd_data, uint8_t sd_data_len);


/**
 * @brief Control BLE Advertising State
 * 
 * Enables or disables BLE advertising according to current configuration
 * 
 * @param enable Control flag:
 *              - 0: Stop all active advertising
 *              - 1: Start advertising using configured parameters and data
 * 
 * @return 0: set success, other: set failed
 * 
 * @note
 * 1. Requires valid advertising parameters (set_adv_params) and data (set_adv_data)
 * 2. Disabling stops both legacy and extended advertising
 
 */ 
int bt_manager_ble_set_adv_enable(uint8_t enable);

/**
 * @brief BLE scan result callback type
 * 
 * @param evt Scan event type from btsrv_le_scan_event_t enumeration:
 *            - BTSRV_LE_SCAN_EVT_ADV_REPORT_IND       Legacy advertising report
 *            - BTSRV_LE_SCAN_EVT_EXT_ADV_REPORT_IND  Extended advertising report
 *            - BTSRV_LE_SCAN_EVT_TERMINATE_IND       Scan termination event
 * @param param Event-specific parameter pointer:
 *            - For ADV_REPORT_IND events: points to btsrv_le_scan_evt_adv_report_ind_t structure
 *            - For EXT_ADV_REPORT_IND events: points to btsrv_le_scan_evt_ext_adv_report_ind_t structure
 *            - For TERMINATE_IND event: points to btsrv_le_scan_evt_terminate_ind_t structure
 * @return bt_status_t Processing status code, should return BT_STATUS_SUCCESS if handled successfully
 */
typedef bt_status_t (*ble_scan_result_cb)(btsrv_le_scan_event_t evt, void *param);


/** @brief  Starts BLE device discovery
 *
 *  Start LE scanning with given parameters and provide results through
 *  the specified callback.
 *
 * @param scan_type      BT_HCI_LE_SCAN_PASSIVE (0) - Listen only
 *                       BT_HCI_LE_SCAN_ACTIVE  (1) - Send scan requests
 * @param options        Bitmask of scanning options:
 *                       BT_LE_SCAN_OPT_NONE(0)  - no options are specified
 *                       BT_LE_SCAN_OPT_FILTER_DUPLICATE (1) - Skip duplicates
 *                       BT_LE_SCAN_OPT_FILTER_ACCEPT_LIST (2) - Whitelist only
 *  @param interval_ms   Scan interval in milliseconds (7.5ms - 10.24s)
 *  @param window_ms     Scan window in milliseconds (<= interval_ms)
 *  @param cb            Callback for received scan reports
 *
 *  @return 0 on success , others on failure
 */
int bt_manager_ble_start_scan(uint8_t scan_type, uint32_t options,
										uint16_t interval_ms, uint16_t window_ms, ble_scan_result_cb cb);

/** @brief Stop (LE) scanning.
 *
 *  Stops ongoing LE scanning.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_manager_ble_stop_scan(void);

/** @brief le add whitelist address.
 *
 *  @param addr_type Device type.
 *  @param addr Device address.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_manager_ble_add_whitelist(uint8_t addr_type, uint8_t *addr);

/** @brief le remove whitelist address.
 *
 *  @param addr_type Device type.
 *  @param addr Device address.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_manager_ble_remove_whitelist(uint8_t addr_type, uint8_t *addr);

/** @brief le clear whitelist.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_manager_ble_clear_whitelist(void);


/*google fast pair api*/
int bt_manager_gfp_init(void);
int bt_manager_gfp_deinit(void);
int bt_manager_gfp_account_key_clear(void);
int bt_manager_gfp_account_data_get(unsigned char* data);


/**
 * @} end defgroup bt_manager_ble_apis
 */
#endif  // __BT_MANAGER_BLE_H__
