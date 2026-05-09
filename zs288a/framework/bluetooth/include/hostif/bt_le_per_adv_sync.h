/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for periodic advertising sync.
 * This header file could be included by application layer.
 */

#ifndef __BT_LE_PER_ADV_SYNC_H__
#define __BT_LE_PER_ADV_SYNC_H__

#include "bt_addr.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

/** Periodic advertising sync options */
/** Convenience value when no options are specified. */
#define BT_LE_PER_ADV_SYNC_OPT_NONE                         0x00000000
/**
 * @brief Use the periodic advertising list to sync with advertiser.
 * When this option is set, the address and SID of the parameters
 * are ignored.
 */
#define BT_LE_PER_ADV_SYNC_OPT_USE_PER_ADV_LIST             0x00000001
/**
 * @brief Disables periodic advertising reports.
 * No advertisement reports will be handled until enabled.
 */
#define BT_LE_PER_ADV_SYNC_OPT_REPORTING_INITIALLY_DISABLED 0x00000002
/** Filter duplicate Periodic Advertising reports */
#define BT_LE_PER_ADV_SYNC_OPT_FILTER_DUPLICATE             0x00000004
/** Sync with Angle of Arrival (AoA) constant tone extension */
#define BT_LE_PER_ADV_SYNC_OPT_DONT_SYNC_AOA                0x00000008
/** Sync with Angle of Departure (AoD) 1 us constant tone extension */
#define BT_LE_PER_ADV_SYNC_OPT_DONT_SYNC_AOD_1US            0x00000010
/** Sync with Angle of Departure (AoD) 2 us constant tone extension */
#define BT_LE_PER_ADV_SYNC_OPT_DONT_SYNC_AOD_2US            0x00000020
/** Do not sync to packets without a constant tone extension */
#define BT_LE_PER_ADV_SYNC_OPT_SYNC_ONLY_CONST_TONE_EXT     0x00000040
typedef uint32_t bt_le_per_adv_sync_opt_t;

struct bt_le_per_adv_sync_param {
	/**
	 * @brief Periodic Advertiser Address
	 *
	 * Only valid if not using the periodic advertising list
	 * (BT_LE_PER_ADV_SYNC_OPT_USE_PER_ADV_LIST)
	 */
	bt_addr_le_t addr;

	/**
	 * @brief Advertiser SID
	 *
	 * Only valid if not using the periodic advertising list
	 * (BT_LE_PER_ADV_SYNC_OPT_USE_PER_ADV_LIST)
	 */
	uint8_t sid;

	/** Bit-field of periodic advertising sync options. */
	bt_le_per_adv_sync_opt_t options;

	/**
	 * @brief Maximum event skip
	 *
	 * Maximum number of periodic advertising events that can be
	 * skipped after a successful receive.
	 * Range: 0x0000 to 0x01F3
	 */
	uint16_t skip;

	/**
	 * @brief Synchronization timeout (N * 10 ms)
	 *
	 * Synchronization timeout for the periodic advertising sync.
	 * Range 0x000A to 0x4000 (100 ms to 163840 ms)
	 */
	uint16_t timeout;
};

/** Periodic Advertising Sync Transfer options */
/** Convenience value when no options are specified. */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_NONE                         0x00000000
/**
 * @brief No Angle of Arrival (AoA).
 * Do not sync with Angle of Arrival (AoA) constant tone extension
 **/
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_SYNC_NO_AOA                  0x00000001
/**
 * @brief No Angle of Departure (AoD) 1 us.
 * Do not sync with Angle of Departure (AoD) 1 us
 * constant tone extension
 */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_SYNC_NO_AOD_1US              0x00000002
/**
 * @brief No Angle of Departure (AoD) 2.
 * Do not sync with Angle of Departure (AoD) 2 us
 * constant tone extension
 */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_SYNC_NO_AOD_2US              0x00000004
/** Only sync to packets with constant tone extension */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_SYNC_ONLY_CTE                0x00000008
/**
 * @brief Sync to received PAST packets but don't generate sync reports.
 * This option must not be set at the same time as
 * @ref BT_LE_PER_ADV_SYNC_TRANSFER_OPT_FILTER_DUPLICATES.
 */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_REPORTING_INITIALLY_DISABLED 0x00000010
/**
 * @brief Sync to received PAST packets and generate sync reports with duplicate filtering.
 * This option must not be set at the same time as
 * @ref BT_LE_PER_ADV_SYNC_TRANSFER_OPT_REPORTING_INITIALLY_DISABLED.
 */
#define BT_LE_PER_ADV_SYNC_TRANSFER_OPT_FILTER_DUPLICATES            0x00000020
typedef uint32_t bt_le_per_adv_sync_transfer_opt_t;

struct bt_le_per_adv_sync_transfer_param {
	/**
	 * @brief Maximum event skip
	 *
	 * The number of periodic advertising packets that can be skipped
	 * after a successful receive.
	 */
	uint16_t skip;

	/**
	 * @brief Synchronization timeout (N * 10 ms)
	 *
	 * Synchronization timeout for the periodic advertising sync.
	 * Range 0x000A to 0x4000 (100 ms to 163840 ms)
	 */
	uint16_t timeout;

	/** Periodic Advertising Sync Transfer options */
	bt_le_per_adv_sync_transfer_opt_t options;
};

struct bt_le_per_adv_sync_subevent_params {
	/** @brief Periodic Advertising Properties.
	 *
	 * Bit 6 is include TxPower, all others RFU.
	 *
	 */
	uint16_t properties;

	/** Number of subevents to sync to */
	uint8_t num_subevents;

	/** @brief The subevent(s) to synchronize with
	 *
	 * The array must have @ref num_subevents elements.
	 *
	 */
	uint8_t *subevents;
};

struct bt_le_per_adv_response_params {
	/** @brief The periodic event counter of the request the response is sent to.
	 *
	 * @ref bt_le_per_adv_sync_recv_info
	 *
	 * @note The response can be sent up to one periodic interval after
	 * the request was received.
	 *
	 */
	uint16_t request_event;

	/** @brief The subevent counter of the request the response is sent to.
	 *
	 * @ref bt_le_per_adv_sync_recv_info
	 *
	 */
	uint8_t request_subevent;

	/** The subevent the response shall be sent in */
	uint8_t response_subevent;

	/** The response slot the response shall be sent in */
	uint8_t response_slot;
};

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BT_LE_PER_ADV_SYNC_H__*/

