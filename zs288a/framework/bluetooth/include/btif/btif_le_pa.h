/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for LE periodic advertising.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_LE_PA_H__
#define __BTIF_LE_PA_H__

#include "btif_le_adv.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

/* subevent 0 is used by bt service, subevent 0-n can be used by app */
#define BTSRV_LE_PAWR_USER_NUM_SUBEVENTS    2
/* total number of subevents */
#define BTSRV_LE_PAWR_MAX_NUM_SUBEVENTS     (BTSRV_LE_PAWR_USER_NUM_SUBEVENTS + 1)
#define BTSRV_LE_PAWR_SUBEVENT_BUF_LEN      60
/* the start of the response slots in subevent */
#define BTSRV_LE_PAWR_RSP_SLOT_START        0

/* LE periodic advertising events */
enum {
	/* Indication that periodic advertising start successed or failed with err code */
	BTSRV_LE_PA_EVT_START_IND,
	/* Indication that periodic advertising stop successed or failed with err code */
	BTSRV_LE_PA_EVT_STOP_IND,
	/* Request the pawr subevent data */
	BTSRV_LE_PA_EVT_PAWR_DATA_REQ,
	/* Indication that the pawr response data report */
	BTSRV_LE_PA_EVT_PAWR_RSP_DATA_REPORT_IND,
};
typedef uint8_t btsrv_le_pa_event_t;

typedef bt_status_t btsrv_le_pa_evt_start_ind_t;

typedef bt_status_t btsrv_le_pa_evt_stop_ind_t;

typedef struct {
	/* pawr subevent that requests data */
	uint8_t subevent;
	/* data pointer for upper layer to set pawr subevent data */
	bt_le_ad_data_t *data_out;
} btsrv_le_pa_evt_pawr_data_req_t;

typedef struct {
	/* pawr subevent that response data report */
	uint8_t subevent;
	/* pawr subevent data that response data report */
	bt_le_ad_data_t *data;
} btsrv_le_pa_evt_pawr_rsp_data_report_ind_t;

/**
 * @brief LE periodic advertising event callback
 *
 * This callback notify the periodic advertising events.
 *
 * @param handle  The advertising set handle.
 * @param evt  The periodic advertising event.
 * @param param  The periodic advertising event parameters.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
typedef bt_status_t (*btsrv_le_pa_event_callback)(btsrv_le_adv_handle_t handle, btsrv_le_pa_event_t evt, void *param);

typedef struct {
	/**
	 * @brief Minimum Periodic Advertising Interval (N * 1.25 ms)
	 *
	 * Shall be greater or equal to BT_GAP_PER_ADV_MIN_INTERVAL and
	 * less or equal to interval_max.
	 */
	uint16_t interval_min;

	/**
	 * @brief Maximum Periodic Advertising Interval (N * 1.25 ms)
	 *
	 * Shall be less or equal to BT_GAP_PER_ADV_MAX_INTERVAL and
	 * greater or equal to interval_min.
	 */
	uint16_t interval_max;

	/** Bit-field of periodic advertising options */
	bt_le_per_adv_opt_t options;
}btsrv_le_pa_param_t;

typedef struct {
	/**
	 * @brief Number of subevents
	 *
	 * If zero, the periodic advertiser will be a broadcaster, without responses.
	 */
	uint8_t num_subevents;

	/**
	 * @brief Interval between subevents (N * 1.25 ms)
	 *
	 * Shall be between 7.5ms and 318.75 ms.
	 */
	uint8_t subevent_interval;

	/**
	 * @brief Time between the advertising packet in a subevent and the
	 * first response slot (N * 1.25 ms)
	 *
	 */
	uint8_t response_slot_delay;

	/**
	 * @brief Time between response slots (N * 0.125 ms)
	 *
	 * Shall be between 0.25 and 31.875 ms.
	 */
	uint8_t response_slot_spacing;

	/**
	 * @brief Number of subevent response slots
	 *
	 * If zero, response_slot_delay and response_slot_spacing are ignored.
	 */
	uint8_t num_response_slots;
}btsrv_le_pawr_param_t;

/**
 * @brief LE periodic advertising set parameters
 *
 * Set the parameters for the periodic advertising.
 *
 * @param handle  The advertising set handle.
 * @param pa_param  The basic parameters for the periodic advertising.
 * @param ext_pawr_param  The extended parameters for periodic advertising with response.
 * @param cb  The callback for periodic advertising to report the periodic advertising events.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_pa_set_param(btsrv_le_adv_handle_t handle, btsrv_le_pa_param_t *pa_param,
					btsrv_le_pawr_param_t *ext_pawr_param, btsrv_le_pa_event_callback cb);

/**
 * @brief LE periodic advertising start
 *
 * Start the periodic advertising.
 *
 * @param handle  The advertising set handle.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_pa_start(btsrv_le_adv_handle_t handle);

/**
 * @brief LE periodic advertising stop
 *
 * Stop the periodic advertising.
 *
 * @param handle  The advertising set handle.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_pa_stop(btsrv_le_adv_handle_t handle);

/**
 * @brief LE periodic advertising set data
 *
 * Set the periodic advertising data, cannot use for pawr.
 *
 * @param handle  The advertising set handle.
 * @param data  The AD type data for the periodic advertising.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_pa_set_data(btsrv_le_adv_handle_t handle, bt_le_ad_data_t *data);

/**
 * @brief LE periodic advertising send past information
 *
 * Send transfer information that is from the periodic advertising.
 *
 * @param handle  The advertising set handle.
 * @param acl_handle  The acl connection handle that will be transmitted.
 * @param service_data  The service data that use for periodic advertising identification.
 *
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_le_pa_send_past_info(btsrv_le_adv_handle_t handle, uint16_t acl_handle, uint16_t service_data);



/**
 * @} end defgroup bt_service_apis
 */

#ifdef __cplusplus
}
#endif

#endif /*__BTIF_LE_PA_H__*/



