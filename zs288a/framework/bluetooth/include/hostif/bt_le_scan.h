/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for adv scan.
 * This header file could be included by application layer.
 */

#ifndef __BT_LE_SCAN_H__
#define __BT_LE_SCAN_H__

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

#define BT_LE_SCAN_OPT_NONE               0x00000000 /** Convenience value when no options are specified. */
#define BT_LE_SCAN_OPT_FILTER_DUPLICATE   0x00000001 /** Filter duplicates. */
#define BT_LE_SCAN_OPT_FILTER_ACCEPT_LIST 0x00000002 /** Filter using filter accept list. */
#define BT_LE_SCAN_OPT_CODED              0x00000004 /** Enable scan on coded PHY (Long Range).*/
#define BT_LE_SCAN_OPT_NO_1M              0x00000008 /* Disable scan on 1M phy, Requires @ref BT_LE_SCAN_OPT_CODED. */
typedef uint32_t bt_le_scan_opt_t;

#define BT_LE_SCAN_TYPE_PASSIVE    0x00 /** Scan without requesting additional information from advertisers. */
#define BT_LE_SCAN_TYPE_ACTIVE     0x01 /** Scan and request additional information from advertisers. */
typedef uint8_t bt_le_scan_type_t;

/** LE scan parameters */
struct bt_le_scan_param {
	/** Scan type (BT_LE_SCAN_TYPE_ACTIVE or BT_LE_SCAN_TYPE_PASSIVE) */
	bt_le_scan_type_t  type;

	/** Bit-field of scanning options. */
	bt_le_scan_opt_t options;

	/** Scan interval (N * 0.625 ms) */
	uint16_t interval;

	/** Scan window (N * 0.625 ms) */
	uint16_t window;

	/**
	 * @brief Scan timeout (N * 10 ms)
	 *
	 * Application will be notified by the scan timeout callback.
	 * Set zero to disable timeout.
	 */
	uint16_t timeout;

	/**
	 * @brief Scan interval LE Coded PHY (N * 0.625 MS)
	 *
	 * Set zero to use same as LE 1M PHY scan interval.
	 */
	uint16_t interval_coded;

	/**
	 * @brief Scan window LE Coded PHY (N * 0.625 MS)
	 *
	 * Set zero to use same as LE 1M PHY scan window.
	 */
	uint16_t window_coded;
};

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BT_LE_SCAN_H__*/

