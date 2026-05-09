/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file BT service interface define for SPP profile.
 * This header file could be included by application layer.
 */

#ifndef __BTIF_SPP_H__
#define __BTIF_SPP_H__

#include <stdbool.h>
#include "bt_addr.h"
#include "bt_status.h"

/**
 * @defgroup bt_service_apis Bt Service APIs
 * @ingroup bluetooth_service_apis
 * @{
 */

/** The SPP UUID length that is const.*/
#define BTSRV_SPP_UUID_LEN        16

/** These SPP events should be notified to the upplayer.*/
#define BTSRV_SPP_EVENT_REGISTER_CFM          0x00 /**<Register a SPP server sucess or failed, the struct is @ref btsrv_spp_evt_register_cnf_t.*/
#define BTSRV_SPP_EVENT_CONNECT_CFM           0x01 /**<Connect a SPP connection sucess or failed,the struct is @ref btsrv_spp_evt_connect_cnf_t.*/
#define BTSRV_SPP_EVENT_DISCONNECT_IND        0x02 /**<Disconnect a SPP connection, the struct is @ref btsrv_spp_evt_disconnect_ind_t.*/
#define BTSRV_SPP_EVENT_RECEIVED_DATA_IND     0x03 /**<Receive a SPP data from the remote device, the struct is @ref btsrv_spp_evt_received_data_ind_t.*/
#define BTSRV_SPP_EVENT_SNOOP_CONNECTED_IND   0x04 /**<A snoop SPP connection was connected, the struct is @ref btsrv_spp_evt_snoop_connected_ind_t.*/
#define BTSRV_SPP_EVENT_SNOOP_DISCONNECT_IND  0x05 /**<A snoop SPP connection was disconnected, the struct is @ref btsrv_spp_evt_snoop_disconnect_ind_t.*/
typedef uint8_t btsrv_spp_event_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_REGISTER_CFM.
 */
typedef struct {
	uint8_t app_id;     /**< The app id for the spp connection.*/
	bt_status_t result; /**< The result for the event.*/
} btsrv_spp_evt_register_cnf_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_CONNECT_CFM.
 */
typedef struct {
	uint8_t app_id;     /**< The app id for the spp connection.*/
	bt_status_t result; /**< The result for the event.*/
	bt_addr_t addr;     /**< The remote bd address if connect success.*/
} btsrv_spp_evt_connect_cnf_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_DISCONNECT_IND.
 */
typedef struct {
	uint8_t app_id;     /**< The app id for the spp connection.*/
	bt_status_t result; /**< The result for the event.*/
} btsrv_spp_evt_disconnect_ind_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_RECEIVED_DATA_IND.
 */
typedef struct {
	uint8_t app_id;  /**< The app id for the spp connection.*/
	uint8_t *data;   /**< The received data buffer.*/
	uint32_t len;    /**< The received data length.*/
} btsrv_spp_evt_received_data_ind_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_SNOOP_CONNECTED_IND.
 */
typedef struct {
	uint8_t app_id;      /**< The app id for the spp connection.*/
	bool active_connect; /**< If the local device initial the SPP connection.*/
} btsrv_spp_evt_snoop_connected_ind_t;

/**
 * @brief the struct of the SPP event @ref BTSRV_SPP_EVENT_SNOOP_DISCONNECT_IND.
 */
typedef struct {
	uint8_t app_id; /**< The app id for the spp connection.*/
} btsrv_spp_evt_snoop_disconnect_ind_t;

/**
 * @brief the struct of the service to register a SPP server called by @ref btif_spp_register_service().
 */
typedef struct btsrv_spp_reg_param {
	uint8_t app_id;                   /**< The app id for the spp service assigned by the uplayer.*/
	uint8_t uuid[BTSRV_SPP_UUID_LEN]; /**< The UUID of the spp service.*/
} btsrv_spp_reg_param_t;

/**
 * @brief the struct of the parameters to connect a SPP connection to the remote device called by @ref btif_spp_connect().
 */
typedef struct btsrv_spp_connect_param {
	uint8_t app_id; /**< The app id for the spp connection assigned by the uplayer .*/
	bt_addr_t addr; /**< The remote bd address.*/
	uint8_t uuid[BTSRV_SPP_UUID_LEN]; /**< The UUID of the spp connection.*/
} btsrv_spp_connect_param_t;

/**
 * @brief The callback function type to handl all the spp events @ref btsrv_spp_event_t.
 * @param[in] event_id the SPP event @ref tsrv_spp_event_t.
 * @param[in] params param of the SPP event.
 * @return the result of callback @ref bt_status_t
 */
typedef bt_status_t (*btsrv_spp_evt_callback)(btsrv_spp_event_t event_id, void* params);

/**
 * @brief Enable the BT service SPP funtion.
 * @param[in] cb The callback of the uplayer to receive all the spp events @ref btsrv_spp_event_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_spp_start(btsrv_spp_evt_callback cb);

/**
 * @brief Disable the BT service SPP funtion.
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_spp_stop(void);

/**
 * @brief Register the SPP service for a SPP Server.
 * @param[in] param The parameters of the SPP service.
 * @return the operation result of the function, user should receive the event @ref BTSRV_SPP_EVENT_REGISTER_CFM
 *  to confirm if the service is registered sucess or fail.
 */
bt_status_t btif_spp_register_service(btsrv_spp_reg_param_t *param);

/**
 * @brief Register the SPP service for a SPP Server.
 * @param[in] app_id the SPP connection identifier.
 * @param[in] data The data be sent out.
 * @param[in] len the length of the data.
 * @return BT_STATUS_SUCCESS on success or error code otherwise.
 */
bt_status_t btif_spp_send_data(uint8_t app_id, uint8_t *data, uint32_t len);

/**
 * @brief Initial the SPP connection to the reomte device.
 * @param[in] param the SPP connection identifier.
 * @return the operation result of the function, user should receive the event @ref BTSRV_SPP_EVENT_CONNECT_CFM
 *  to known if the SPP connection is sucess or fail.
 */
bt_status_t btif_spp_connect(btsrv_spp_connect_param_t *param);

/**
 * @brief Disconnect the SPP connection to the reomte device.
 * @param[in] param the SPP connection identifier 
 * @return the operation result of the function, if the SPP is disconnected,
 * user should receive the event @ref BTSRV_SPP_EVENT_DISCONNECT_IND with the reason.
 */
bt_status_t btif_spp_disconnect(uint8_t app_id);

/**
 * @} end defgroup bt_service_apis
 */

#endif /*__BTIF_SPP_H__*/

