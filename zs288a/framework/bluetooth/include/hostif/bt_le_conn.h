/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for LE connection.
 * This header file could be included by application layer.
 */

#ifndef __BT_LE_CONN_H__
#define __BT_LE_CONN_H__

#include "bt_gap.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

#define	BT_CONN_LE_OPT_NONE    0x00000000 /** Convenience value when no options are specified. */
#define	BT_CONN_LE_OPT_CODED   0x00000001 /** Enable scanning on the LE Coded PHY. */
#define	BT_CONN_LE_OPT_NO_1M   0x00000002 /** Disable scanning on the LE 1M PHY. */
typedef uint32_t bt_conn_le_opt_t;

struct bt_conn_le_create_param {

	/** Bit-field of create connection options. */
	bt_conn_le_opt_t options;

	/** Scan interval (N * 0.625 ms) */
	uint16_t interval;

	/** Scan window (N * 0.625 ms) */
	uint16_t window;

	/** @brief Scan interval LE Coded PHY (N * 0.625 MS)
	 *
	 *	Set zero to use same as LE 1M PHY scan interval
	 */
	uint16_t interval_coded;

	/** @brief Scan window LE Coded PHY (N * 0.625 MS)
	 *
	 *	Set zero to use same as LE 1M PHY scan window.
	 */
	uint16_t window_coded;

	/** @brief Connection initiation timeout (N * 10 MS)
	 *
	 *	Set zero to use the default @option{CONFIG_BT_CREATE_CONN_TIMEOUT}
	 *	timeout.
	 *
	 *	@note Unused in @ref bt_conn_le_create_auto
	 */
	uint16_t timeout;
};

/** @brief Initialize create connection parameters
 *
 *	@param _options  Create connection options.
 *	@param _interval Create connection scan interval (N * 0.625 ms).
 *	@param _window	 Create connection scan window (N * 0.625 ms).
 */
#define BT_CONN_LE_CREATE_PARAM_INIT(_options, _interval, _window) \
{ \
	.options = (_options), \
	.interval = (_interval), \
	.window = (_window), \
	.interval_coded = 0, \
	.window_coded = 0, \
	.timeout = 0, \
}

/** Helper to declare create connection parameters inline
 *
 *	@param _options  Create connection options.
 *	@param _interval Create connection scan interval (N * 0.625 ms).
 *	@param _window	 Create connection scan window (N * 0.625 ms).
 */
#define BT_CONN_LE_CREATE_PARAM(_options, _interval, _window) \
	((struct bt_conn_le_create_param[]) { \
		BT_CONN_LE_CREATE_PARAM_INIT(_options, _interval, _window) \
	 })

/** Default LE create connection parameters.
 *	Scan continuously by setting scan interval equal to scan window.
 */
#define BT_CONN_LE_CREATE_CONN \
	BT_CONN_LE_CREATE_PARAM(BT_CONN_LE_OPT_NONE, \
				BT_GAP_SCAN_FAST_INTERVAL, \
				BT_GAP_SCAN_FAST_INTERVAL)

/** Default LE create connection using whitelist parameters.
 *	Scan window:   30 ms.
 *	Scan interval: 60 ms.
 */
#define BT_CONN_LE_CREATE_CONN_AUTO \
	BT_CONN_LE_CREATE_PARAM(BT_CONN_LE_OPT_NONE, \
				BT_GAP_SCAN_FAST_INTERVAL, \
				BT_GAP_SCAN_FAST_WINDOW)

/** Connection parameters for LE connections */
struct bt_le_conn_param {
	uint16_t interval_min;
	uint16_t interval_max;
	uint16_t latency;
	uint16_t timeout;
};

/** @brief Initialize connection parameters
 *
 *	@param int_min	Minimum Connection Interval (N * 1.25 ms)
 *	@param int_max	Maximum Connection Interval (N * 1.25 ms)
 *	@param lat		Connection Latency
 *	@param to		Supervision Timeout (N * 10 ms)
 */
#define BT_LE_CONN_PARAM_INIT(int_min, int_max, lat, to) \
{ \
	.interval_min = (int_min), \
	.interval_max = (int_max), \
	.latency = (lat), \
	.timeout = (to), \
}

/** Helper to declare connection parameters inline
 *
 *	@param int_min	Minimum Connection Interval (N * 1.25 ms)
 *	@param int_max	Maximum Connection Interval (N * 1.25 ms)
 *	@param lat		Connection Latency
 *	@param to		Supervision Timeout (N * 10 ms)
 */
#define BT_LE_CONN_PARAM(int_min, int_max, lat, to) \
	((struct bt_le_conn_param[]) { \
		BT_LE_CONN_PARAM_INIT(int_min, int_max, lat, to) \
	 })

/** Default LE connection parameters:
 *	  Connection Interval: 30-50 ms
 *	  Latency: 0
 *	  Timeout: 4 s
 */
#define BT_LE_CONN_PARAM_DEFAULT BT_LE_CONN_PARAM(BT_GAP_INIT_CONN_INT_MIN, \
						  BT_GAP_INIT_CONN_INT_MAX, \
						  0, 400)

struct bt_conn_le_create_synced_param {

  /** @brief Remote address
   *
   * The peer must be synchronized to the PAwR train.
   *
   */
  const bt_addr_le_t *peer;

  /** The subevent where the connection will be initiated. */
  uint8_t subevent;
};

/** Connection PHY information for LE connections */
struct bt_conn_le_phy_info {
	uint8_t tx_phy; /** Connection transmit PHY */
	uint8_t rx_phy; /** Connection receive PHY */
};

/** Connection PHY options */

#define BT_CONN_LE_PHY_OPT_NONE          0x0000 /** Convenience value when no options are specified. */
#define BT_CONN_LE_PHY_OPT_CODED_S2      0x0001 /** LE Coded using S=2 coding preferred when transmitting. */
#define BT_CONN_LE_PHY_OPT_CODED_S8      0x0002 /** LE Coded using S=8 coding preferred when transmitting. */
typedef uint16_t bt_conn_le_phy_opt_t;

/** Preferred PHY parameters for LE connections */
struct bt_conn_le_phy_param {
	bt_conn_le_phy_opt_t options;     /** Connection PHY options. */
	uint8_t  pref_tx_phy; /** Bitmask of preferred transmit PHYs */
	uint8_t  pref_rx_phy; /** Bitmask of preferred receive PHYs */
};

/** Initialize PHY parameters
 *
 * @param _pref_tx_phy Bitmask of preferred transmit PHYs.
 * @param _pref_rx_phy Bitmask of preferred receive PHYs.
 */
#define BT_CONN_LE_PHY_PARAM_INIT(_pref_tx_phy, _pref_rx_phy) \
{ \
	.options = BT_CONN_LE_PHY_OPT_NONE, \
	.pref_tx_phy = (_pref_tx_phy), \
	.pref_rx_phy = (_pref_rx_phy), \
}

/** Helper to declare PHY parameters inline
 *
 * @param _pref_tx_phy Bitmask of preferred transmit PHYs.
 * @param _pref_rx_phy Bitmask of preferred receive PHYs.
 */
#define BT_CONN_LE_PHY_PARAM(_pref_tx_phy, _pref_rx_phy) \
	((struct bt_conn_le_phy_param []) { \
		BT_CONN_LE_PHY_PARAM_INIT(_pref_tx_phy, _pref_rx_phy) \
	 })

/** Only LE 1M PHY */
#define BT_CONN_LE_PHY_PARAM_1M BT_CONN_LE_PHY_PARAM(BT_GAP_LE_PHY_1M, \
						     BT_GAP_LE_PHY_1M)

/** Only LE 2M PHY */
#define BT_CONN_LE_PHY_PARAM_2M BT_CONN_LE_PHY_PARAM(BT_GAP_LE_PHY_2M, \
						     BT_GAP_LE_PHY_2M)

/** Only LE Coded PHY. */
#define BT_CONN_LE_PHY_PARAM_CODED BT_CONN_LE_PHY_PARAM(BT_GAP_LE_PHY_CODED, \
							BT_GAP_LE_PHY_CODED)

/** All LE PHYs. */
#define BT_CONN_LE_PHY_PARAM_ALL BT_CONN_LE_PHY_PARAM(BT_GAP_LE_PHY_1M |   \
						      BT_GAP_LE_PHY_2M |   \
						      BT_GAP_LE_PHY_CODED, \
						      BT_GAP_LE_PHY_1M |   \
						      BT_GAP_LE_PHY_2M |   \
						      BT_GAP_LE_PHY_CODED)

/** Connection data length information for LE connections */
struct bt_conn_le_data_len_info {
	/** Maximum Link Layer transmission payload size in bytes. */
	uint16_t tx_max_len;
	/** Maximum Link Layer transmission payload time in us. */
	uint16_t tx_max_time;
	/** Maximum Link Layer reception payload size in bytes. */
	uint16_t rx_max_len;
	/** Maximum Link Layer reception payload time in us. */
	uint16_t rx_max_time;
};

/** Connection data length parameters for LE connections */
struct bt_conn_le_data_len_param {
	/** Maximum Link Layer transmission payload size in bytes. */
	uint16_t tx_max_len;
	/** Maximum Link Layer transmission payload time in us. */
	uint16_t tx_max_time;
};

/** Initialize transmit data length parameters
 *
 * @param  _tx_max_len  Maximum Link Layer transmission payload size in bytes.
 * @param  _tx_max_time Maximum Link Layer transmission payload time in us.
 */
#define BT_CONN_LE_DATA_LEN_PARAM_INIT(_tx_max_len, _tx_max_time) \
{ \
	.tx_max_len = (_tx_max_len), \
	.tx_max_time = (_tx_max_time), \
}

/** Helper to declare transmit data length parameters inline
 *
 * @param  _tx_max_len  Maximum Link Layer transmission payload size in bytes.
 * @param  _tx_max_time Maximum Link Layer transmission payload time in us.
 */
#define BT_CONN_LE_DATA_LEN_PARAM(_tx_max_len, _tx_max_time) \
	((struct bt_conn_le_data_len_param[]) { \
		BT_CONN_LE_DATA_LEN_PARAM_INIT(_tx_max_len, _tx_max_time) \
	 })

/** Default LE data length parameters. */
#define BT_LE_DATA_LEN_PARAM_DEFAULT \
	BT_CONN_LE_DATA_LEN_PARAM(BT_GAP_DATA_LEN_DEFAULT, \
				  BT_GAP_DATA_TIME_DEFAULT)

/** Maximum LE data length parameters. */
#define BT_LE_DATA_LEN_PARAM_MAX \
	BT_CONN_LE_DATA_LEN_PARAM(BT_GAP_DATA_LEN_MAX, \
				  BT_GAP_DATA_TIME_MAX)


#define BT_LE_CONN_IO_DISPLAY_ONLY           0x00
#define BT_LE_CONN_IO_DISPLAY_YESNO          0x01
#define BT_LE_CONN_IO_KEYBOARD_ONLY          0x02
#define BT_LE_CONN_IO_NO_INPUT_OUTPUT        0x03
#define BT_LE_CONN_IO_KEYBOARD_DISPLAY       0x04
typedef uint8_t bt_le_conn_io_capbilitiy_t;

#define BT_LE_CONN_OOB_NOT_PRESENT           0x00
#define BT_LE_CONN_OOB_PRESENT               0x01
typedef uint8_t bt_le_conn_oob_data_flag_t;

#define BT_LE_CONN_NO_BONDING                0x00
#define BT_LE_CONN_BONDING                   0x01
typedef uint8_t bt_le_conn_bonding_flag_t;

#define BT_LE_CONN_DIST_ENC_KEY              0x01
#define BT_LE_CONN_DIST_ID_KEY               0x02
#define BT_LE_CONN_DIST_SIGN                 0x04
#define BT_LE_CONN_DIST_LINK_KEY             0x08
typedef uint8_t bt_le_conn_dist_flag_t;

#define BT_LE_CONN_AUTH_NONE                 0x00
#define BT_LE_CONN_AUTH_BONDING              0x01
#define BT_LE_CONN_AUTH_MITM                 0x04
#define BT_LE_CONN_AUTH_SC                   0x08
#define BT_LE_CONN_AUTH_KEYPRESS             0x10
#define BT_LE_CONN_AUTH_CT2                  0x20
typedef uint8_t bt_le_conn_auth_flag_t;

typedef struct {
	bt_le_conn_io_capbilitiy_t cap;
	bt_le_conn_oob_data_flag_t oob;
} bt_le_conn_init_params_t;

struct bt_conn_pairing_feat {
	/** IO Capability, Core Spec. Vol 3, Part H, 3.5.1, Table 3.4 */
	bt_le_conn_io_capbilitiy_t io_capability;

	/** OOB data flag, Core Spec. Vol 3, Part H, 3.5.1, Table 3.5 */
	bt_le_conn_oob_data_flag_t oob_data_flag;

	/** AuthReq, Core Spec. Vol 3, Part H, 3.5.1, Fig. 3.3 */
	bt_le_conn_auth_flag_t auth_req;

	/** Maximum Encryption Key Size, Core Spec. Vol 3, Part H, 3.5.1 */
	uint8_t max_enc_key_size;

	/** Initiator Key Distribution/Generation, Core Spec. Vol 3, Part H,
	 *  3.6.1, Fig. 3.11
	 */
	bt_le_conn_dist_flag_t init_key_dist;

	/** Responder Key Distribution/Generation, Core Spec. Vol 3, Part H
	 *  3.6.1, Fig. 3.11
	 */
	bt_le_conn_dist_flag_t resp_key_dist;
};


/** Info Structure for OOB pairing */
struct bt_conn_oob_info {
	/** Type of OOB pairing method */
	enum {
		/** LE legacy pairing */
		BT_CONN_OOB_LE_LEGACY,

		/** LE SC pairing */
		BT_CONN_OOB_LE_SC,
	} type;

	union {
		/** LE Secure Connections OOB pairing parameters */
		struct {
			/** OOB data configuration */
			enum {
				/** Local OOB data requested */
				BT_CONN_OOB_LOCAL_ONLY,

				/** Remote OOB data requested */
				BT_CONN_OOB_REMOTE_ONLY,

				/** Both local and remote OOB data requested */
				BT_CONN_OOB_BOTH_PEERS,

				/** No OOB data requested */
				BT_CONN_OOB_NO_DATA,
			} oob_config;
		} lesc;
	};
};

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BT_LE_SCAN_H__*/




