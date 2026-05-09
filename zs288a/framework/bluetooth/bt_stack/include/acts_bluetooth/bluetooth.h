/** @file
 *  @brief Bluetooth subsystem core APIs.
 */

/*
 * Copyright (c) 2017 Nordic Semiconductor ASA
 * Copyright (c) 2015-2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef ZEPHYR_INCLUDE_BLUETOOTH_BLUETOOTH_H_
#define ZEPHYR_INCLUDE_BLUETOOTH_BLUETOOTH_H_

/**
 * @brief Bluetooth APIs
 * @defgroup bluetooth Bluetooth APIs
 * @{
 */
#include "bt_types.h"

#include <acts_bluetooth/le_adv.h>
#include <acts_bluetooth/le_scan.h>

#include <acts_bluetooth/gap.h>
#include <acts_bluetooth/addr.h>
#include <acts_bluetooth/bt_crypto.h>


#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Generic Access Profile
 * @defgroup bt_gap Generic Access Profile
 * @ingroup bluetooth
 * @{
 */

/* Actions add start */

#define L2CAP_BR_ACT_FIX_CID_001E	0x001E
#define L2CAP_BR_ACT_FIX_CID_001F	0x001F

enum {
	BT_SUPPORT_RFCOMM_BIT = BT_BIT(0),
	BT_SUPPORT_AVDTP_BIT = BT_BIT(1),

	BT_SUPPORT_HFP_HF_BIT = BT_BIT(10),
	BT_SUPPORT_HFP_AG_BIT = BT_BIT(11),
	BT_SUPPORT_A2DP_BIT = BT_BIT(12),
	BT_SUPPORT_AVRCP_BIT = BT_BIT(13),
	BT_SUPPORT_SPP_BIT = BT_BIT(14),
	BT_SUPPORT_HID_BIT = BT_BIT(15),
	BT_SUPPORT_A2DP_SOURCE_BIT = BT_BIT(16),

	BT_SUPPORT_BLE_BIT = BT_BIT(20),
};

#ifdef CONFIG_BT_RFCOMM
#define	BT_SUPPORT_RFCOMM_CAB	BT_SUPPORT_RFCOMM_BIT
#else
#define	BT_SUPPORT_RFCOMM_CAB	0
#endif

#ifdef CONFIG_BT_AVDTP
#define	BT_SUPPORT_AVDTP_CAB	BT_SUPPORT_AVDTP_BIT
#else
#define	BT_SUPPORT_AVDTP_CAB	0
#endif

#ifdef CONFIG_BT_HFP_HF
#define	BT_SUPPORT_HFP_HF_CAB	BT_SUPPORT_HFP_HF_BIT
#else
#define	BT_SUPPORT_HFP_HF_CAB	0
#endif

#ifdef CONFIG_BT_HFP_AG
#define	BT_SUPPORT_HFP_AG_CAB	BT_SUPPORT_HFP_AG_BIT
#else
#define	BT_SUPPORT_HFP_AG_CAB	0
#endif

#ifdef CONFIG_BT_A2DP
#define	BT_SUPPORT_A2DP_CAB	BT_SUPPORT_A2DP_BIT
#else
#define	BT_SUPPORT_A2DP_CAB	0
#endif

#ifdef CONFIG_BT_A2DP_SRC
#define BT_SUPPORT_A2DP_SRC_CAB BT_SUPPORT_A2DP_SOURCE_BIT
#else
#define BT_SUPPORT_A2DP_SRC_CAB 0
#endif

#ifdef CONFIG_BT_AVRCP
#define	BT_SUPPORT_AVRCP_CAB	BT_SUPPORT_AVRCP_BIT
#else
#define	BT_SUPPORT_AVRCP_CAB	0
#endif

#ifdef CONFIG_BT_HID
#define	BT_SUPPORT_HID_CAB	BT_SUPPORT_HID_BIT
#else
#define	BT_SUPPORT_HID_CAB	0
#endif

#define BT_SUPPORT_CAPABLE	( \
		BT_SUPPORT_RFCOMM_CAB | \
		BT_SUPPORT_AVDTP_CAB | \
		BT_SUPPORT_HFP_HF_CAB | \
		BT_SUPPORT_HFP_AG_CAB | \
		BT_SUPPORT_A2DP_CAB | \
		BT_SUPPORT_A2DP_SRC_CAB | \
		BT_SUPPORT_AVRCP_CAB | \
		BT_SUPPORT_HID_CAB)

/* Complete event callback function */
typedef void(*complete_event_cb)(uint8_t status, uint8_t *data, uint16_t len);

#ifdef CONFIG_BT_GATT_OVER_BR
/* box UUID: 0xFDDF */
#define BOX_SERIVCE_UUID	0xfddf
/* todo: should be 0x20dd ???*/
#define BOX_PRODUCT_ID		0x2050
#define BOX_MODEL_ID		0x01
#define BOX_COLOR_ID		0x01
#endif

struct bt_stack_config_link_param {
	uint8_t linkkey_miss_reject:1;
};

struct bt_stack_config_hfp_param {
	uint8_t hfp_sp_codec_neg:1;		/* Hfp support codec negotiation  */
	uint8_t hfp_sp_voice_recg:1;	/* Hfp support voice recognition  */
	uint8_t hfp_sp_3way_call:1;		/* Hfp support Three-way calling  */
	uint8_t hfp_sp_volume:1;		/* Hfp support Remote volume control  */
	uint8_t hfp_sp_ecnr:1;		/* Hfp support EC and/or NR  */
	uint8_t hfp_codec;
};

struct bt_stack_config_param {
	uint8_t max_pair_list_num:4;
	uint8_t bt_version;
	uint16_t bt_sub_version;
	uint32_t classOfDevice;
	uint16_t bt_device_id[4];
};

/* Actions add end */

/* advertiser identity address type */
enum {
	BT_ID_PUBLIC = 0x00,        /** For specifying the public identity. */
	BT_ID_STATIC_RANDOM = 0x01, /** For specifying the static random identity. */
};

/**
 * @def BT_ID_DEFAULT
 *
 * Convenience macro for specifying the default identity. This helps
 * make the code more readable, especially when only one identity is
 * supported.
 */
#if defined(CONFIG_BT_STATIC_RANDOM_ADDR)
#define BT_ID_DEFAULT BT_ID_STATIC_RANDOM
#else
#define BT_ID_DEFAULT BT_ID_PUBLIC
#endif

/* Don't require everyone to include conn.h */
struct bt_conn;

/* Don't require everyone to include iso.h */
struct bt_iso_biginfo;

/* Don't require everyone to include direction.h */
struct bt_df_per_adv_sync_iq_samples_report;


/**
 * @typedef bt_ready_cb_t
 * @brief Callback for notifying that Bluetooth has been enabled.
 *
 * @param err zero on success or (negative) error code otherwise.
 */
typedef void (*bt_ready_cb_t)(int err);

/**
 * @brief Enable Bluetooth
 *
 * Enable Bluetooth. Must be the called before any calls that
 * require communication with the local Bluetooth hardware.
 *
 * When @kconfig{CONFIG_BT_SETTINGS} is enabled, the application must load the
 * Bluetooth settings after this API call successfully completes before
 * Bluetooth APIs can be used. Loading the settings before calling this function
 * is insufficient. Bluetooth settings can be loaded with settings_load() or
 * settings_load_subtree() with argument "bt". The latter selectively loads only
 * Bluetooth settings and is recommended if settings_load() has been called
 * earlier.
 *
 * @param cb Callback to notify completion or NULL to perform the
 * enabling synchronously.
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_enable(bt_ready_cb_t cb);

/**
 * @brief Disable Bluetooth
 *
 * Disable Bluetooth. Can't be called before bt_enable has completed.
 *
 * Close and release HCI resources. Result is architecture dependent.
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_disable(void);

/**
 * @brief Check if Bluetooth is ready
 *
 * @return true when Bluetooth is ready, false otherwise
 */
bool bt_is_ready(void);

/**
 * @brief Set Bluetooth Device Name
 *
 * Set Bluetooth GAP Device Name.
 *
 * When advertising with device name in the advertising data the name should
 * be updated by calling @ref bt_le_adv_update_data or
 * @ref bt_le_ext_adv_set_data.
 *
 * @param name New name
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_set_name(const char *name);

/**
 * @brief Get Bluetooth Device Name
 *
 * Get Bluetooth GAP Device Name.
 *
 * @return Bluetooth Device Name
 */
const char *bt_get_name(void);

/**
 * @brief Get the currently configured identities.
 *
 * Returns an array of the currently configured identity addresses. To
 * make sure all available identities can be retrieved, the number of
 * elements in the @a addrs array should be CONFIG_BT_ID_MAX. The identity
 * identifier that some APIs expect (such as advertising parameters) is
 * simply the index of the identity in the @a addrs array.
 *
 * @note Deleted identities may show up as BT_LE_ADDR_ANY in the returned
 * array.
 *
 * @param addrs Array where to store the configured identities.
 * @param count Should be initialized to the array size. Once the function
 *              returns it will contain the number of returned identities.
 */
void bt_id_get(bt_addr_le_t *addrs, uint32_t *count);

/**
 * @brief Create a new identity.
 *
 * Create a new identity using the given address and IRK. This function
 * can be called before calling bt_enable(), in which case it can be used
 * to override the controller's public address (in case it has one). However,
 * the new identity will only be stored persistently in flash when this API
 * is used after bt_enable(). The reason is that the persistent settings
 * are loaded after bt_enable() and would therefore cause potential conflicts
 * with the stack blindly overwriting what's stored in flash. The identity
 * will also not be written to flash in case a pre-defined address is
 * provided, since in such a situation the app clearly has some place it got
 * the address from and will be able to repeat the procedure on every power
 * cycle, i.e. it would be redundant to also store the information in flash.
 *
 * Generating random static address or random IRK is not supported when calling
 * this function before bt_enable().
 *
 * If the application wants to have the stack randomly generate identities
 * and store them in flash for later recovery, the way to do it would be
 * to first initialize the stack (using bt_enable), then call settings_load(),
 * and after that check with bt_id_get() how many identities were recovered.
 * If an insufficient amount of identities were recovered the app may then
 * call bt_id_create() to create new ones.
 *
 * @param addr Address to use for the new identity. If NULL or initialized
 *             to BT_ADDR_LE_ANY the stack will generate a new random
 *             static address for the identity and copy it to the given
 *             parameter upon return from this function (in case the
 *             parameter was non-NULL).
 * @param irk  Identity Resolving Key (16 bytes) to be used with this
 *             identity. If set to all zeroes or NULL, the stack will
 *             generate a random IRK for the identity and copy it back
 *             to the parameter upon return from this function (in case
 *             the parameter was non-NULL). If privacy
 *             @kconfig{CONFIG_BT_PRIVACY} is not enabled this parameter must
 *             be NULL.
 *
 * @return Identity identifier (>= 0) in case of success, or a negative
 *         error code on failure.
 */
int bt_id_create(bt_addr_le_t *addr, uint8_t *irk);

/**
 * @brief Reset/reclaim an identity for reuse.
 *
 * The semantics of the @a addr and @a irk parameters of this function
 * are the same as with bt_id_create(). The difference is the first
 * @a id parameter that needs to be an existing identity (if it doesn't
 * exist this function will return an error). When given an existing
 * identity this function will disconnect any connections created using it,
 * remove any pairing keys or other data associated with it, and then create
 * a new identity in the same slot, based on the @a addr and @a irk
 * parameters.
 *
 * @note the default identity (BT_ID_DEFAULT) cannot be reset, i.e. this
 * API will return an error if asked to do that.
 *
 * @param id   Existing identity identifier.
 * @param addr Address to use for the new identity. If NULL or initialized
 *             to BT_ADDR_LE_ANY the stack will generate a new static
 *             random address for the identity and copy it to the given
 *             parameter upon return from this function (in case the
 *             parameter was non-NULL).
 * @param irk  Identity Resolving Key (16 bytes) to be used with this
 *             identity. If set to all zeroes or NULL, the stack will
 *             generate a random IRK for the identity and copy it back
 *             to the parameter upon return from this function (in case
 *             the parameter was non-NULL). If privacy
 *             @kconfig{CONFIG_BT_PRIVACY} is not enabled this parameter must
 *             be NULL.
 *
 * @return Identity identifier (>= 0) in case of success, or a negative
 *         error code on failure.
 */
int bt_id_reset(uint8_t id, bt_addr_le_t *addr, uint8_t *irk);

/**
 * @brief Delete an identity.
 *
 * When given a valid identity this function will disconnect any connections
 * created using it, remove any pairing keys or other data associated with
 * it, and then flag is as deleted, so that it can not be used for any
 * operations. To take back into use the slot the identity was occupying the
 * bt_id_reset() API needs to be used.
 *
 * @note the default identity (BT_ID_DEFAULT) cannot be deleted, i.e. this
 * API will return an error if asked to do that.
 *
 * @param id   Existing identity identifier.
 *
 * @return 0 in case of success, or a negative error code on failure.
 */
int bt_id_delete(uint8_t id);

/**
 * @brief Add a device to the periodic advertising list.
 *
 * Add peer device LE address to the periodic advertising list. This will make
 * it possibly to automatically create a periodic advertising sync to this
 * device.
 *
 * @param addr Bluetooth LE identity address.
 * @param sid  The advertising set ID. This value is obtained from the
 *             @ref bt_le_scan_recv_info in the scan callback.
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_le_per_adv_list_add(const bt_addr_le_t *addr, uint8_t sid);

/**
 * @brief Remove a device from the periodic advertising list.
 *
 * Removes peer device LE address from the periodic advertising list.
 *
 * @param addr Bluetooth LE identity address.
 * @param sid  The advertising set ID. This value is obtained from the
 *             @ref bt_le_scan_recv_info in the scan callback.
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_le_per_adv_list_remove(const bt_addr_le_t *addr, uint8_t sid);

/**
 * @brief Clear the periodic advertising list.
 *
 * Clears the entire periodic advertising list.
 *
 * @return Zero on success or (negative) error code otherwise.
 */
int bt_le_per_adv_list_clear(void);

/**
 * @brief Add device (LE) to filter accept list.
 *
 * Add peer device LE address to the filter accept list.
 *
 * @note The filter accept list cannot be modified when an LE role is using
 * the filter accept list, i.e advertiser or scanner using a filter accept list
 * or automatic connecting to devices using filter accept list.
 *
 * @param addr Bluetooth LE identity address.
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_whitelist_add(const bt_addr_le_t *addr);

/**
 * @brief Remove device (LE) from filter accept list.
 *
 * Remove peer device LE address from the filter accept list.
 *
 * @note The filter accept list cannot be modified when an LE role is using
 * the filter accept list, i.e advertiser or scanner using a filter accept list
 * or automatic connecting to devices using filter accept list.
 *
 * @param addr Bluetooth LE identity address.
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_whitelist_rem(const bt_addr_le_t *addr);

/**
 * @brief Clear filter accept list.
 *
 * Clear all devices from the filter accept list.
 *
 * @note The filter accept list cannot be modified when an LE role is using
 * the filter accept list, i.e advertiser or scanner using a filter accept
 * list or automatic connecting to devices using filter accept list.
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_whitelist_clear(void);

/**
 * @brief Set (LE) channel map.
 *
 * @param chan_map Channel map.
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_set_chan_map(uint8_t chan_map[5]);

/**
 * @brief get the all device that paired from paired list.
 *
 * @param dev_buf the buffer to store the device, it is a array.
 * @param buf_count the buffer number.
 *
 * @return the device stored in dev_buf.
 */
uint8_t bt_le_get_paired_devices(bt_addr_le_t dev_buf[], uint8_t buf_count);

/**
 * @brief get the all device as the type that paired from paired list.
 *
 * @param addr_type the device address type.
 * @param dev_buf the buffer to store the device, it is a array
 * @param buf_count the buffer number.
 *
 * @return the device stored in dev_buf.
 */
uint8_t bt_le_get_paired_devices_by_type(uint8_t addr_type, bt_addr_le_t dev_buf[], uint8_t buf_count);

/**
 * @brief Get the last paired device.
 *
 * @param dev buffer to store device.
 *
 * @return true is success, false is failed.
 */
bool bt_le_get_last_paired_device(bt_addr_le_t* dev);

/**
 * @brief clear the paired device.
 *
 * @param dev the device's paired info will be cleaned.
 *
 * @return true is success, false is failed.
 */
bool bt_le_clear_device(bt_addr_le_t* dev);

#if defined(CONFIG_BT_PRIVACY)
/**
 * @brief enable/disable the address resolution in the controller, after the new device paired it will enable auto.
 *
 * @param enable #BT_HCI_ADDR_RES_ENABLE, #BT_HCI_ADDR_RES_DISABLE
 *
 * @return 0 is success, otherwise is failed.
 */
int bt_le_address_resolution_enable(uint8_t enable);

/**
 * @brief set the length of time the Controller uses a Resolvable Private Address before a new
 *  resolvable private address is generated and starts being used.
 *
 * @param timeout applies to all resolvable private addresses generated by the Controller.
 *        measured in seconds, range is 0x0001 to 0x0E10 (1s to 1hour).
 *
 * @return 0 is success, otherwise is failed.
 */
int bt_le_set_rpa_timeout(uint16_t timeout);
#endif

/**
 * @brief Helper for parsing advertising (or EIR or OOB) data.
 *
 * A helper for parsing the basic data types used for Extended Inquiry
 * Response (EIR), Advertising Data (AD), and OOB data blocks. The most
 * common scenario is to call this helper on the advertising data
 * received in the callback that was given to bt_le_scan_start().
 *
 * @param ad        Advertising data as given to the bt_le_scan_cb_t callback.
 * @param func      Callback function which will be called for each element
 *                  that's found in the data. The callback should return
 *                  true to continue parsing, or false to stop parsing.
 * @param user_data User data to be passed to the callback.
 */
void bt_data_parse(struct net_buf_simple *ad,
		   bool (*func)(struct bt_data *data, void *user_data),
		   void *user_data);

/** LE Secure Connections pairing Out of Band data. */
struct bt_le_oob_sc_data {
	/** Random Number. */
	uint8_t r[16];

	/** Confirm Value. */
	uint8_t c[16];
};

/** LE Out of Band information. */
struct bt_le_oob {
	/** LE address. If privacy is enabled this is a Resolvable Private
	 *  Address.
	 */
	bt_addr_le_t addr;

	/** LE Secure Connections pairing Out of Band data. */
	struct bt_le_oob_sc_data le_sc_data;
};

/**
 * @brief Get local LE Out of Band (OOB) information.
 *
 * This function allows to get local information that are useful for
 * Out of Band pairing or connection creation.
 *
 * If privacy @kconfig{CONFIG_BT_PRIVACY} is enabled this will result in
 * generating new Resolvable Private Address (RPA) that is valid for
 * @kconfig{CONFIG_BT_RPA_TIMEOUT} seconds. This address will be used for
 * advertising started by @ref bt_le_adv_start, active scanning and
 * connection creation.
 *
 * @note If privacy is enabled the RPA cannot be refreshed in the following
 *       cases:
 *       - Creating a connection in progress, wait for the connected callback.
 *      In addition when extended advertising @kconfig{CONFIG_BT_EXT_ADV} is
 *      not enabled or not supported by the controller:
 *       - Advertiser is enabled using a Random Static Identity Address for a
 *         different local identity.
 *       - The local identity conflicts with the local identity used by other
 *         roles.
 *
 * @param[in]  id  Local identity, in most cases BT_ID_DEFAULT.
 * @param[out] oob LE OOB information
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_oob_get_local(uint8_t id, struct bt_le_oob *oob);

/**
 * @brief Get local LE Out of Band (OOB) information.
 *
 * This function allows to get local information that are useful for
 * Out of Band pairing or connection creation.
 *
 * If privacy @kconfig{CONFIG_BT_PRIVACY} is enabled this will result in
 * generating new Resolvable Private Address (RPA) that is valid for
 * @kconfig{CONFIG_BT_RPA_TIMEOUT} seconds. This address will be used by the
 * advertising set.
 *
 * @note When generating OOB information for multiple advertising set all
 *       OOB information needs to be generated at the same time.
 *
 * @note If privacy is enabled the RPA cannot be refreshed in the following
 *       cases:
 *       - Creating a connection in progress, wait for the connected callback.
 *
 * @param[in]  adv The advertising set object
 * @param[out] oob LE OOB information
 *
 * @return Zero on success or error code otherwise, positive in case
 * of protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_le_ext_adv_oob_get_local(struct bt_le_ext_adv *adv,
				struct bt_le_oob *oob);

/** @brief BR/EDR discovery result structure */
struct bt_br_discovery_result {
	/** Remote device address */
	bt_addr_t addr;

	/** RSSI from inquiry */
	int8_t rssi;

	/** Class of Device */
	uint8_t cod[3];

	/** Remote device name */
	uint8_t len;
	uint8_t *name;

	/* Remote device id */
	uint16_t device_id[4];
	uint8_t* eir_data;
};

/**
 * @typedef bt_br_discovery_cb_t
 * @brief Callback type for reporting BR/EDR discovery (inquiry)
 *        results.
 *
 * A callback of this type is given to the bt_br_discovery_start()
 * function and will be called at the end of the discovery with
 * information about found devices populated in the results array.
 *
 * @param results Storage used for discovery results
 */
typedef void bt_br_discovery_cb_t(struct bt_br_discovery_result *result);

/** BR/EDR discovery parameters */
struct bt_br_discovery_param {
	/** Maximum length of the discovery in units of 1.28 seconds.
	 *  Valid range is 0x01 - 0x30.
	 */
	uint8_t length;

	/* 0: Unlimited number of responses,
	 * Maximum number of responses from the Inquiry before the Inquiry is halted.
	 */
	uint8_t num_responses;

	/** True if limited discovery procedure is to be used. */
	bool limited;
};

/**
 * @brief Start BR/EDR discovery
 *
 * Start BR/EDR discovery (inquiry) and provide results through the specified
 * callback. When bt_br_discovery_cb_t is called it indicates that discovery
 * has completed. If more inquiry results were received during session than
 * fits in provided result storage, only ones with highest RSSI will be
 * reported.
 *
 * @param param Discovery parameters.
 * @param cb Callback to notify discovery results.
 *
 * @return Zero on success or error code otherwise, positive in case
 * of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_discovery_start(const struct bt_br_discovery_param *param,
			  bt_br_discovery_cb_t cb);

/**
 * @brief Stop BR/EDR discovery.
 *
 * Stops ongoing BR/EDR discovery. If discovery was stopped by this call
 * results won't be reported
 *
 * @return Zero on success or error code otherwise, positive in case of
 *         protocol error or negative (POSIX) in case of stack internal error.
 */
int bt_br_discovery_stop(void);

struct bt_br_oob {
	/** BR/EDR address. */
	bt_addr_t addr;
};

/**
 * @brief Get BR/EDR local Out Of Band information
 *
 * This function allows to get local controller information that are useful
 * for Out Of Band pairing or connection creation process.
 *
 * @param oob Out Of Band information
 */
int bt_br_oob_get_local(struct bt_br_oob *oob);


/**
 * @brief Enable/disable set controller in discoverable state.
 *
 * Allows make local controller to listen on INQUIRY SCAN channel and responds
 * to devices making general inquiry. To enable this state it's mandatory
 * to first be in connectable state.
 *
 * @param enable Value allowing/disallowing controller to become discoverable.
 *
 * @return Negative if fail set to requested state or requested state has been
 *         already set. Zero if done successfully.
 */
int bt_br_set_discoverable(bool enable);

/**
 * @brief Enable/disable set controller in connectable state.
 *
 * Allows make local controller to be connectable. It means the controller
 * start listen to devices requests on PAGE SCAN channel. If disabled also
 * resets discoverability if was set.
 *
 * @param enable Value allowing/disallowing controller to be connectable.
 *
 * @return Negative if fail set to requested state or requested state has been
 *         already set. Zero if done successfully.
 */
int bt_br_set_connectable(bool enable);

/**
 * @brief Clear pairing information.
 *
 * @param id    Local identity (mostly just BT_ID_DEFAULT).
 * @param addr  Remote address, NULL or BT_ADDR_LE_ANY to clear all remote
 *              devices.
 *
 * @return 0 on success or negative error value on failure.
 */
int bt_unpair(uint8_t id, const bt_addr_le_t *addr);

/** Information about a bond with a remote device. */
struct bt_bond_info {
	/** Address of the remote device. */
	bt_addr_le_t addr;
};

/**
 * @brief Iterate through all existing bonds.
 *
 * @param id         Local identity (mostly just BT_ID_DEFAULT).
 * @param func       Function to call for each bond.
 * @param user_data  Data to pass to the callback function.
 */
void bt_foreach_bond(uint8_t id, void (*func)(const struct bt_bond_info *info,
					   void *user_data),
		     void *user_data);

/* Actions add start */

struct br_linkkey_info {
	bt_addr_t addr;
	uint8_t linkkey[16];
};

enum {
	BT_CB_EVT_VS_ACL_SNOOP_LINK_COMPLETE 		= 0xFF01,		/* FF: vendor event, 07: vendor event number */
	BT_CB_EVT_VS_SNOOP_LINK_DISCONNECT 			= 0xFF02,
	BT_CB_EVT_VS_SCO_SNOOP_LINK_COMPLETE 		= 0xFF03,
	BT_CB_EVT_VS_SNOOP_SWITCH_COMPLETE			= 0xFF04,
	BT_CB_EVT_VS_SNOOP_MODE_CHANGE				= 0xFF05,
	BT_CB_EVT_VS_TWS_MATCH_REPORT 				= 0xFF07,
	BT_CB_EVT_VS_SNOOP_ACTIVE_LINK 				= 0xFF08,
	BT_CB_EVT_VS_SYNC_1ST_PKT_CHG				= 0xFF09,
	BT_CB_EVT_VS_TWS_SNOOP_EXIT_SNIFF			= 0xFF0A,
};

typedef void (*bt_evt_cb_func_t)(uint16_t event, void *param);

struct bt_cb_evt_vs_snoop_link_param {
	struct bt_conn *conn;
	uint32_t com_param;			/* common parameter */
	bt_addr_t *peer_bdaddr;		/* For link complete */
	bt_addr_t *local_bdaddr;	/* For acl link complete */
	uint8_t *link_key;			/* For acl link complete */
	uint8_t link_type;			/* For sync link complete */
	uint8_t codec_id;			/* For sync link complete */
	uint16_t packet_len;		/* For sync link complete */
};

/** @brief register evt callback function
 *
 * @param cb callback function
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_reg_evt_cb_func(bt_evt_cb_func_t cb);

/** @typedef bt_br_remote_name_cb_t
 *  @brief Callback type for reporting remote name.
 *
 *  @param addr remote bluetooth mac address.
 *  @param name remote bluetooth name.
 */
typedef void (*bt_br_remote_name_cb_t)(bt_addr_t *addr, uint8_t *name);

/** @brief request remote bluetooth name
 *
 * @param addr remote bluetooth mac address
 * @param cb callback function for report remote bluetooth name
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_br_remote_name_request(const bt_addr_t *addr, bt_br_remote_name_cb_t cb);

int bt_br_remote_name_request_cancel(const bt_addr_t *addr);


/** @brief Br set page timeout.
 *
 *  @param timeout_ms: page timeout.
 *
 *  @return Negative fail, Zero successfully.
 */
int bt_br_set_page_timeout(uint32_t timeout_ms);

/** @brief Direct set scan mode.
 *
 * Can't used bt_br_write_scan_enable and
 * bt_br_set_discoverable/bt_br_set_discoverable at same time.
 *
 *  @param scan: scan mode.
 *
 *  @return Negative if fail set to requested state or requested state has been
 *  already set. Zero if done successfully.
 */
int bt_br_write_scan_enable(uint8_t scan,complete_event_cb cb);

/** @brief BR write iac.
 *
 * @param limit_iac, true: use limit iac, false: use general iac.
 *
 *  @return Zero on success or error code otherwise, positive in case
 *  of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_write_iac(bool limit_iac);

/** @brief BR write page scan activity
 *
 * @param interval: page scan interval.
 * @param windown: page scan windown.
 *
 *  @return Zero on success or error code otherwise, positive in case
 *  of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_write_page_scan_activity(uint16_t interval, uint16_t windown);

/** @brief BR write inquiry scan activity
 *
 * @param interval: inquiry scan interval.
 * @param windown: inquiry scan windown.
 *
 *  @return Zero on success or error code otherwise, positive in case
 *  of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_write_inquiry_scan_activity(uint16_t interval, uint16_t windown);

/** @brief BR write inquiry scan type
 *
 * @param type: 0:Standard Scan, 1:Interlaced Scan
 *
 *  @return Zero on success or error code otherwise, positive in case
 *  of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_write_inquiry_scan_type(uint8_t type);

/** @brief BR write page scan type
 *
 * @param type: 0:Standard Scan, 1:Interlaced Scan
 *
 *  @return Zero on success or error code otherwise, positive in case
 *  of protocol error or negative (POSIX) in case of stack internal error
 */
int bt_br_write_page_scan_type(uint8_t type);

int bt_br_write_default_link_policy(uint16_t default_link_policy);

/** @brief BR read RSSI
 *
 * @param conn: Connection object.
 * @param cb: Result callback function.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_br_read_rssi(struct bt_conn *conn, complete_event_cb cb);

/** @brief BR read link quality
 *
 * @param conn: Connection object.
 * @param cb: Result callback function.
 *
 *  @return Zero on success or error code otherwise.
 */
int bt_br_read_link_quality(struct bt_conn *conn, complete_event_cb cb);

 /** @brief Initialize bt stack config hfp parameter
  *
  * @param param Config parameter
  *
  * @return Zero if done successfully, other indicator failed.
  */
int bt_init_config_hfp_param(struct bt_stack_config_hfp_param *param);

/** @brief Initialize bt stack config link parameter
 *
 * @param param Config parameter
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_init_config_link_param(struct bt_stack_config_link_param *param);

/** @brief Initialize bt stack config parameter
 *
 * @param param Config parameter
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_init_config_param(struct bt_stack_config_param *param);

/** @brief Set share bluetooth address
 *
 * @param set: Set or clear
 * @param mac: Address
 *
 * @return None.
 */
void bt_set_share_bd_addr(bool set, uint8_t *mac);

/** @brief Get bluetooth capable
 *
 * @return bluetooth capable.
 */
uint32_t bt_get_capable(void);

/** @brief Initialize class of devie
 *
 * @param classOfDevice clase of device to set
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_init_class_of_device(uint32_t classOfDevice);

/** @brief Initialize device id
 *
 * @param device id
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_init_device_id(uint16_t *did);

/** @brief write class of devie
 *
 * @param classOfDevice clase of device to set
 *
 * @return Zero if done successfully, other indicator failed.
 */
int bt_br_write_class_of_device(uint32_t class_of_device);

/** @brief Get bluetooth br name */
uint8_t bt_read_br_name(uint8_t *name, uint8_t len);

/** @brief Get bluetooth ble name */
uint8_t bt_read_ble_name(uint8_t *name, uint8_t len);
void bt_read_ble_mac(bt_addr_le_t *addr);
typedef void(*did_sdp_complete_cb)(struct bt_conn *conn,uint16_t vendor_id,uint16_t product_id);

int bt_did_discover(struct bt_conn *conn,did_sdp_complete_cb cb);

/** @brief CSB interface */
struct bt_hci_evt_sync_train_receive;

int bt_csb_set_broadcast_link_key_seed(uint8_t *seed, uint8_t len);
int bt_csb_set_reserved_lt_addr(uint8_t lt_addr);
int bt_csb_set_CSB_broadcast(uint8_t enable, uint8_t lt_addr, uint16_t interval_min, uint16_t interval_max);
int bt_csb_set_CSB_receive(uint8_t enable, struct bt_hci_evt_sync_train_receive *param, uint16_t timeout);
int bt_csb_write_sync_train_param(uint16_t interval_min, uint16_t interval_max, uint32_t trainTO, uint8_t service_data);
int bt_csb_start_sync_train(void);
int bt_csb_set_CSB_date(uint8_t lt_addr, uint8_t *data, uint8_t len);
int bt_csb_receive_sync_train(uint8_t *mac, uint16_t timeout, uint16_t windown, uint16_t interval);
int bt_csb_broadcase_by_acl(uint16_t handle, uint8_t *data, uint16_t len);

int bt_vs_adjust_link_time(struct bt_conn *conn, int16_t time);
int bt_vs_get_bt_clock(struct bt_conn *conn, uint32_t *bt_clk, uint16_t *bt_intraslot);
int bt_vs_set_tws_int_clock(struct bt_conn *conn, uint32_t bt_clk, uint16_t bt_intraslot);
int bt_vs_enable_tws_int(uint8_t enable);
int bt_vs_enable_acl_flow_control(struct bt_conn *conn, uint8_t enable);
int bt_vs_read_add_null_cnt(struct bt_conn *conn, uint16_t *cnt);
int bt_vs_set_tws_sync_int_time(struct bt_conn *conn, uint8_t index, uint8_t mode,
	uint32_t bt_clk, uint16_t bt_slot);
int bt_vs_set_tws_int_delay_play_time(struct bt_conn *conn, uint8_t index, uint8_t mode,
	uint8_t per_int, uint32_t bt_clk, uint16_t bt_slot);
int bt_vs_set_tws_int_clock_new(struct bt_conn *conn, uint8_t index, uint8_t mode, uint32_t clk,
	uint16_t slot, uint32_t per_clk, uint16_t per_slot);
int bt_vs_enable_tws_int_new(uint8_t enable, uint8_t index);
int bt_vs_read_bt_us_cnt(uint32_t *cnt);

int bt_vs_set_1st_sync_btclk(uint8_t send, struct bt_conn *conn, uint8_t enable);
int bt_vs_read_1st_sync_btclk(struct bt_conn *conn, uint32_t *bt_clk);
int bt_vs_create_acl_snoop_link(struct bt_conn *conn);
int bt_vs_disconnect_acl_snoop_link(struct bt_conn *conn);
int bt_vs_create_sync_snoop_link(struct bt_conn *conn);
int bt_vs_disconnect_sync_snoop_link(struct bt_conn *conn);
int bt_vs_set_tws_link(struct bt_conn *conn);
int bt_vs_write_bt_addr(bt_addr_t *addr);
int bt_vs_switch_snoop_link(struct bt_conn *conn, uint8_t ignore_tws_qos);
int bt_vs_set_snoop_pkt_timeout(uint8_t timeout);
int bt_vs_switch_le_link(struct bt_conn *conn);

#define TWS_MATCH_NAME_MAX_LEN   23

enum {
	TWS_MATCH_MODE_NAME = 0,  /* Tws pair match by name */
	TWS_MATCH_MODE_ID   = 1,  /* Tws pair match by device id */
};

struct tws_visual_mode_param {
	uint8_t enable;
	uint16_t interval;
	uint8_t connected_phone;
	uint8_t channel;		/* L/R channel */
	uint8_t match_mode;
	uint32_t pair_keyword;	/* 0: one device key pair, 1: tow device key pair */
	uint8_t match_len;
};
int bt_vs_set_tws_visual_mode(struct tws_visual_mode_param *param);

struct tws_pair_mode_param {
	bt_addr_t addr;
	uint8_t enable;
	uint8_t setup_link;
	uint16_t interval;
	uint16_t window;
	int8_t rssi_thres;
	uint8_t mask_addr;
	uint8_t connected_phone;
	uint8_t mask_phone;
	uint8_t channel;		/* L/R channel */
	uint8_t mask_channel;
	uint8_t match_mode;
	uint8_t mask_mode;
	uint32_t pair_keyword;
	uint8_t mask_keyword;
	uint8_t match_len;
};

int bt_vs_set_tws_pair_mode(struct tws_pair_mode_param *param);
int bt_vs_set_snoop_link_active(struct bt_conn *conn);
int bt_vs_set_snoop_link_inactive(struct bt_conn *conn);
int bt_vs_set_cis_link_background(uint8_t enable);

int bt_vs_get_snoop_link_active(void);
int bt_vs_set_apll_temp_comp(uint8_t enable);
int bt_vs_do_apll_temp_comp(void);
int bt_vs_set_set_le_audio_user_param(int *param, int array_size);
int bt_vs_read_bt_build_version(uint8_t* str_version, int len);
int bt_vs_le_set_master_latency(struct bt_conn *conn, uint16_t latency,
				uint8_t retry);
int bt_vs_le_set_br_bis_coexist(uint8_t enable);
int bt_vs_le_set_big_tws_timer(uint8_t handle, uint8_t enable, uint8_t timer_id, int32_t anchor_offset_us);
int bt_vs_le_set_big_user_irc(uint8_t hdl, uint8_t user_irc);
				
int bt_stack_sync_info_len(void);
bool bt_stack_ready_sync_info(struct bt_conn *conn);
void *bt_stack_get_sync_info(struct bt_conn *conn, void *info);
struct bt_conn *bt_stack_set_sync_info(void *info, uint16_t len);
int bt_le_stack_sync_info_len(void);
bool bt_le_stack_ready_sync_info(struct bt_conn *conn);
void *bt_le_stack_get_sync_info(struct bt_conn *conn, void *info);
struct bt_conn *bt_le_stack_set_sync_info(void *info, uint16_t len);
void bt_stack_dump_info(void);
void bt_read_ble_mac(bt_addr_le_t *addr);

int bt_write_br_name(const char* name, uint8_t name_len);

int bt_set_link_policy(uint16_t handle, int8_t enable);

/* Actions add end */

/**
 * @}
 */

#ifdef __cplusplus
}
#endif
/**
 * @}
 */

#endif /* ZEPHYR_INCLUDE_BLUETOOTH_BLUETOOTH_H_ */
