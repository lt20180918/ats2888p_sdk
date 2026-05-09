/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for LE advertising scan.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_LE_SCAN_H__
#define __BTIF_LE_SCAN_H__

#include "bt_addr.h"
#include "bt_le_scan.h"
#include "bt_status.h"
#include "bt_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

/* max scan user number */
#define BTSRV_LE_SCAN_MAX_USER_NUM                 4

#define BTSRV_LE_SCAN_INVALID_HANDLE               0
typedef uint8_t btsrv_le_scan_handle_t;

/** legacy Advertising PDU types */
#define BTSRV_LE_SCAN_ADV_TYPE_ADV_IND             0x00 /* Scannable and connectable advertising. */
#define BTSRV_LE_SCAN_ADV_TYPE_ADV_DIRECT_IND      0x01 /* Directed connectable advertising. */
#define BTSRV_LE_SCAN_ADV_TYPE_ADV_SCAN_IND        0x02 /* Non-connectable and scannable advertising. */
#define BTSRV_LE_SCAN_ADV_TYPE_ADV_NONCONN_IND     0x03 /* Non-connectable and non-scannable advertising. */
#define BTSRV_LE_SCAN_ADV_TYPE_SCAN_RSP            0x04 /* Additional advertising data requested by an active scanner. */
typedef uint8_t btsrv_le_scan_adv_type_t;

/** extended Advertising PDU properties */
#define BTSRV_LE_SCAN_EXT_ADV_PROP_CONNECTABLE     0x0001 /** Connectable advertising. */
#define BTSRV_LE_SCAN_EXT_ADV_PROP_SCANNABLE       0x0002 /** Scannable advertising. */
#define BTSRV_LE_SCAN_EXT_ADV_PROP_DIRECTED        0x0004 /** Directed advertising. */
#define BTSRV_LE_SCAN_EXT_ADV_PROP_SCAN_RESPONSE   0x0008 /** Additional advertising data requested by an active scanner. */
typedef uint16_t btsrv_le_scan_ext_adv_prop_t;

/*LE scan events*/
enum {
	/* Indication that advertising report */
	BTSRV_LE_SCAN_EVT_ADV_REPORT_IND,
	/* Indication that extended advertising report */
	BTSRV_LE_SCAN_EVT_EXT_ADV_REPORT_IND,
	/* Indication that the LE scan terminate */
	BTSRV_LE_SCAN_EVT_TERMINATE_IND,
};
typedef uint8_t btsrv_le_scan_event_t;

/* LE adv packet information */
typedef struct {
	/**
	 * @brief Advertiser LE address and type.
	 *
	 * If advertiser is anonymous then this address will be
	 * @ref BT_ADDR_LE_ANY.
	 */
	const bt_addr_le_t *addr;

	/** Advertising packet type. */
	btsrv_le_scan_adv_type_t adv_type;

	/** Strength of advertiser signal. */
	int8_t rssi;

	bt_le_ad_data_t *data;
} btsrv_le_scan_evt_adv_report_ind_t;

/* LE ext adv packet information */
typedef struct {
	/**
	 * @brief Advertiser LE address and type.
	 *
	 * If advertiser is anonymous then this address will be
	 * @ref BT_ADDR_LE_ANY.
	 */
	const bt_addr_le_t *addr;

	/** Advertising packet properties. */
	btsrv_le_scan_ext_adv_prop_t adv_props;

	/** Advertising Set Identifier. */
	uint8_t sid;

	/** Strength of advertiser signal. */
	int8_t rssi;

	/** Transmit power of the advertiser. */
	int8_t tx_power;

	/**
	 * @brief Periodic advertising interval.
	 *
	 * If 0 there is no periodic advertising.
	 */
	uint16_t interval;

	bt_le_ad_data_t *data;
}btsrv_le_scan_evt_ext_adv_report_ind_t;

typedef struct {
	/* LE scan terminate reason */
	bt_status_t reason;
} btsrv_le_scan_evt_terminate_ind_t;

/**
 * @brief LE scan event callback
 *
 * This callback notify LE scan events.
 *
 * @param evt  LE scan event.
 * @param param  LE scan event parameters.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
typedef bt_status_t (*btsrv_le_scan_event_callback)(btsrv_le_scan_event_t evt, void *param);

/**
 * @brief LE scan start
 *
 * Start LE scan.
 *
 * @param param  The parameters to initialize LE scan.
 * @param cb  The callback to be used to notify LE scan event.
 *
 * @return  btsrv le scan handle.
 */
btsrv_le_scan_handle_t btif_le_scan_start(const struct bt_le_scan_param *param, btsrv_le_scan_event_callback cb);

/**
 * @brief LE scan stop
 *
 * Stop LE scan.
 * @param handle  btsrv le scan handle.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_scan_stop(btsrv_le_scan_handle_t handle);

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BTIF_LE_SCAN_H__*/


