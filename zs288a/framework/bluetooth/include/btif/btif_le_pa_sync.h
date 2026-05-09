/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for LE periodic advertising sync.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_LE_PA_SYNC_H__
#define __BTIF_LE_PA_SYNC_H__

#include <stdbool.h>

#include "bt_le_per_adv_sync.h"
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

#define BTSRV_LE_PAWR_MAX_RSP_DATA_LEN     60

/* Configure max number of the periodic advertising sync */
#define BTSRV_LE_PA_SYNC_MAX               CONFIG_BT_PER_ADV_SYNC_MAX

/* Configure max number of the periodic advertising sync user callback */
#define BTSRV_LE_PA_SYNC_CB_MAX            ((BTSRV_LE_PA_SYNC_MAX) + (2))

/* Invalid LE periodic advertising sync handle */
#define BTSRV_LE_INVALID_PA_SYNC_HANDLE    0

typedef uint8_t btsrv_le_pa_sync_handle_t;

enum {
	/* The periodic advertising sync type for normal periodic advertising(PA) */
	BTSRV_LE_PA_SYNC_TYPE_NORMAL,
	/* The periodic advertising sync type for periodic advertising with response(PAwR) */
	BTSRV_LE_PA_SYNC_TYPE_PAWR,
};
typedef uint8_t btsrv_le_pa_sync_type_t;

/* LE Periodic advertising (include normal PA & PAwR) sync events */
enum {
	/* Indication that periodic advertising sync establish successed */
	BTSRV_LE_PA_SYNC_EVT_ESTABLISH_IND,
	/* Indication that periodic advertising sync establish successed by sync transfer */
	BTSRV_LE_PA_SYNC_EVT_PAST_ESTABLISH_IND,
	/* Indication that periodic advertising sync start to receive data report */
	BTSRV_LE_PA_SYNC_EVT_DATA_RECV_START_IND,
	/* Indication that periodic advertising sync stop to receive data report */
	BTSRV_LE_PA_SYNC_EVT_DATA_RECV_STOP_IND,
	/* Indication that periodic advertising sync terminate */
	BTSRV_LE_PA_SYNC_EVT_TERMINATE_IND,
	/* Indication that periodic advertising sync data report */
	BTSRV_LE_PA_SYNC_EVT_PA_REPORT_IND,
	/* Indication that periodic advertising sync BIG information report */
	BTSRV_LE_PA_SYNC_EVT_BIG_INFO_REPORT_IND,
};
typedef uint8_t btsrv_le_pa_sync_event_t;

/* Periodic advertising sync established information for normal PA*/
typedef struct {
	/** Advertiser LE address and type. */
	const bt_addr_le_t *addr;

	/** Advertiser SID */
	uint8_t sid;

	/** Periodic advertising interval (N * 1.25 ms) */
	uint16_t interval;

	/** Advertiser PHY */
	uint8_t phy;

	/** True if receiving periodic advertisements, false otherwise. */
	bool recv_enabled;
} btsrv_le_pa_sync_evt_establish_info_t;

/* Periodic advertising sync established information for PAwR*/
typedef struct {
	btsrv_le_pa_sync_evt_establish_info_t *info;

	/** Number of subevents */
	uint8_t num_subevents;

	/** Subevent interval (N * 1.25 ms) */
	uint8_t subevent_interval;

	/** Response slot delay (N * 1.25 ms) */
	uint8_t response_slot_delay;

	/** Response slot spacing (N * 1.25 ms) */
	uint8_t response_slot_spacing;
} btsrv_le_pa_sync_evt_pawr_establish_info_t;

typedef struct {
	/* Periodic advertising sync type (normal PA or PAwR) */
	btsrv_le_pa_sync_type_t type;

	/**
	 * @brief The periodic advertising sync established information
	 *
	 * Will use btsrv_le_pa_sync_evt_establish_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_NORMAL.
	 * Will use btsrv_le_pa_sync_evt_pawr_establish_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_PAWR.
	 */
	void *establish_info;
} btsrv_le_pa_sync_evt_establish_ind_t;

/* Periodic advertising sync established information for normal PA by transferred */
typedef struct {
	btsrv_le_pa_sync_evt_establish_info_t *info;
	/**
	 * @brief Service Data provided by the peer when sync is transferred
	 *
	 * Will always be 0 when the sync is locally created.
	 */
	uint16_t service_data;

	/**
	 * @brief Peer that transferred the periodic advertising sync
	 *
	 * Will always be 0xffff when the sync is locally created.
	 *
	 */
	uint16_t acl_handle;
} btsrv_le_pa_sync_evt_past_establish_info_t;

/* Periodic advertising sync established information for PAwR by transferred */
typedef struct {
	btsrv_le_pa_sync_evt_pawr_establish_info_t *info;
	/**
	 * @brief Service Data provided by the peer when sync is transferred
	 *
	 * Will always be 0 when the sync is locally created.
	 */
	uint16_t service_data;

	/**
	 * @brief Peer that transferred the periodic advertising sync
	 *
	 * Will always be 0xffff when the sync is locally created.
	 *
	 */
	uint16_t acl_handle;
} btsrv_le_pa_sync_evt_pawr_past_establish_info_t;

typedef struct {
	/* Periodic advertising sync type (normal PA or PAwR) */
	btsrv_le_pa_sync_type_t type;

	/**
	 * @brief The periodic advertising sync established information by periodic advertising sync info transfer
	 *
	 * Will use btsrv_le_pa_sync_evt_past_establish_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_NORMAL.
	 * Will use btsrv_le_pa_sync_evt_pawr_past_establish_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_PAWR.
	 */
	void *establish_info;
} btsrv_le_pa_sync_evt_past_establish_ind_t;

typedef struct {
	/** Status of periodic advertising termination */
	bt_status_t status;

	/** Cause of periodic advertising termination */
	bt_status_t reason;
	/**
	 * @brief Peer that transferred the periodic advertising sync
	 *
	 * Will always be 0xffff when the sync is locally created.
	 *
	 */
	uint16_t acl_handle;
} btsrv_le_pa_sync_evt_terminate_ind_t;

typedef bt_status_t btsrv_le_pa_sync_evt_data_recv_start_ind_t;

typedef bt_status_t btsrv_le_pa_sync_evt_data_recv_stop_ind_t;

/* Periodic advertising sync report information for normal PA */
typedef struct {
	/** Advertiser LE address and type. */
	const bt_addr_le_t *addr;

	/** Advertiser SID */
	uint8_t sid;

	/** The TX power of the advertisement. */
	int8_t tx_power;

	/** The RSSI of the advertisement excluding any CTE. */
	int8_t rssi;

	/** The Constant Tone Extension (CTE) of the advertisement (@ref bt_df_cte_type) */
	uint8_t cte_type;
} btsrv_le_pa_sync_evt_pa_report_info_t;

/* Periodic advertising sync report information for PAwR */
typedef struct {
	btsrv_le_pa_sync_evt_pa_report_info_t *info;

	uint16_t periodic_event_counter;

	/** The subevent where the subevent indication was received. */
	uint8_t subevent;
} btsrv_le_pa_sync_evt_pawr_report_info_t;

typedef struct {
	/* Periodic advertising sync type (normal PA or PAwR) */
	btsrv_le_pa_sync_type_t type;

	/**
	 * @brief The periodic advertising sync report information
	 *
	 * Will use btsrv_le_pa_sync_evt_pa_report_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_NORMAL.
	 * Will use btsrv_le_pa_sync_evt_pawr_report_info_t when the type is BTSRV_LE_PA_SYNC_TYPE_PAWR.
	 */
	void *info;

	/* Periodic advertising sync reported data */
	bt_le_ad_data_t *data;
} btsrv_le_pa_sync_evt_pa_report_ind_t;

/**
 * @brief LE periodic advertising sync event callback
 *
 * This callback notify the periodic advertising sync events.
 *
 * @param handle  The periodic advertising sync handle.
 * @param evt  The periodic advertising sync event.
 * @param param  The periodic advertising sync event parameters.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
typedef bt_status_t (*btsrv_le_pa_sync_event_callback)(btsrv_le_pa_sync_handle_t handle, btsrv_le_pa_sync_event_t evt, void *param);

/**
 * @brief LE periodic advertising sync event callback register
 *
 * Callback register for periodic advertising sync event callback.
 *
 * @param cb  The periodic advertising sync callback.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_register_callback(btsrv_le_pa_sync_event_callback cb);

/**
 * @brief LE periodic advertising sync event callback unregister
 *
 * Callback unregister for periodic advertising sync event callback.
 *
 * @param cb  The periodic advertising sync callback.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_unregister_callback(btsrv_le_pa_sync_event_callback cb);

/**
 * @brief LE periodic advertising sync create
 *
 * Create a periodic advertising sync.
 *
 * @param param  The periodic advertising sync parameters.
 *
 * @return  Periodic advertising sync handle.
 */
btsrv_le_pa_sync_handle_t btif_le_pa_sync_create(struct bt_le_per_adv_sync_param *param);

/**
 * @brief LE periodic advertising sync data receive start
 *
 * The periodic advertising sync start to receive data.
 *
 * @param handle  The periodic advertising sync handle.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_data_recv_start(btsrv_le_pa_sync_handle_t handle);

/**
 * @brief LE periodic advertising sync data receive stop
 *
 * The periodic advertising sync stop to receive data.
 *
 * @param handle  The periodic advertising sync handle.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_data_recv_stop(btsrv_le_pa_sync_handle_t handle);

/**
 * @brief LE periodic advertising sync terminate
 *
 * Terminate the periodic advertising sync.
 *
 * @param handle  The periodic advertising sync handle.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_terminate(btsrv_le_pa_sync_handle_t handle);

/**
 * @brief periodic advertising sync with response sync subevent
 *
 * Sync the subevent for periodic advertising sync with response, cannot use for normal PA sync.
 *
 * @param handle  The periodic advertising sync handle.
 * @param param  The periodic advertising sync subevent parameters.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pawr_sync_subevent(btsrv_le_pa_sync_handle_t handle,
				struct bt_le_per_adv_sync_subevent_params *param);

/**
 * @brief LE periodic advertising sync with response send response data
 *
 * Send response data for periodic advertising sync with response, cannot use for normal PA sync.
 *
 * @param handle  The periodic advertising sync handle.
 * @param param  The response parameters for periodic advertising sync with response.
 * @param data  The response AD type data for periodic advertising sync with response.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pawr_send_rsp_data(btsrv_le_pa_sync_handle_t handle,
			    struct bt_le_per_adv_response_params *param, bt_le_ad_data_t *data);

/**
 * @brief LE periodic advertising sync send past information
 *
 * Send transfer information that is from the periodic advertising sync.
 *
 * @param handle  The periodic advertising sync handle.
 * @param acl_handle  The acl connection handle that will be transmitted.
 * @param service_data  The service data that use for periodic advertising identification.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_send_past_info(btsrv_le_pa_sync_handle_t handle, uint16_t acl_handle, uint16_t service_data);

/**
 * @brief LE periodic advertising sync transfer create
 *
 * Create periodic advertising sync transfer(PASTs) and allow other devices to transfer periodic advertising syncs.
 *
 * @param param  The periodic advertising sync transfer parameters.
 * @param acl_handle  The acl connection handle to set the parameters for. If 0xffff default
 *                parameters for all connections will be set.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_past_create(struct bt_le_per_adv_sync_transfer_param *param, uint16_t acl_handle);

/**
 * @brief LE periodic advertising sync transfer create cancel
 *
 * Cancel the periodic advertising sync transfer(PASTs) create.
 *
 * @param acl_handle  The acl connection handle to remove the PAST parameters. If 0xffff default
 *                parameters for all connections will be remove.
 *
 * @return Zero on success or error code otherwise.
 */
bt_status_t btif_le_pa_sync_past_create_cancel(uint16_t acl_handle);

/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BTIF_LE_PA_SYNC_H__*/



