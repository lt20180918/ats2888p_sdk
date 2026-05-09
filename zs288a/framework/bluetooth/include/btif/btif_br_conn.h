/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */

#ifndef _BTIF_BR_CONN_H_
#define _BTIF_BR_CONN_H_

#include "bt_addr.h"
#include "bt_status.h"
#include "bt_gap.h"
#include "bt_data.h"
/**
 * @defgroup Bt br connection APIs
 * @ingroup btif_br_conn
 * @{
 */

/**
 * @brief define the br connection event, it will notify application
 */
typedef enum {
	BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM = 0,     /**< Enable/Disable inquiry success or fail, the struct is @ref btsrv_br_conn_evt_inquiry_enable_cfm_t.*/ 
	BTSRV_BR_CONN_EVT_INQUIRY_RESULT_IND,         /**< Inquiry result indication, the struct is @ref btsrv_br_inquiry_evt_result_ind_t.*/
	BTSRV_BR_CONN_EVT_INQUIRY_COMPLETE_IND,       /**< Inquiry complete indication, the struct is @ref btsrv_br_inquiry_evt_complete_ind_t.*/
	BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM,            /**< Enable/Disable scan success or fail, the struct is @ref btsrv_br_evt_scan_cfm_t.*/
	BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM,       /**< Read remote device name success or fail, the struct is @ref btsrv_br_evt_read_remote_name_cfm_t.*/
	BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CANCEL_CFM,/**< Cancel Read remote device name success or fail, the struct is @ref btsrv_br_conn_evt_read_remote_name_cancel_cfm_t.*/
	BTSRV_BR_CONN_EVT_CONNECT_CFM,                /**< Create connection to remote device success or fail, the struct is @ref btsrv_br_conn_evt_connect_cfm_t.*/
	BTSRV_BR_CONN_EVT_CONNECT_REQ_IND,            /**< Remote connect request indication, if return BT_STATUS_SUCCESS == accept, other reject. the struct is @ref btsrv_br_conn_evt_connect_req_ind_t.*/
	BTSRV_BR_CONN_EVT_DISCONNECT_IND,             /**< Connection disconnected indication, the struct is @ref btsrv_br_evt_disconnect_ind_t.*/
	BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM,         /**< Cancel Create connection success or fail, the struct is @ref btsrv_br_conn_evt_connect_cancel_cfm_t.*/
	BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND,            /**< Device role change indication, the struct is @ref btsrv_br_conn_evt_role_change_ind_t.*/
	BTSRV_BR_CONN_EVT_LINK_KEY_REQ_IND,           /**< Link key request indication, the struct is @ref btsrv_br_conn_evt_link_key_req_ind_t.*/
	BTSRV_BR_CONN_EVT_LINK_KEY_NOTIFY_IND,        /**< Generate the link key indication, app may be stored it, the struct is @ref btsrv_br_conn_evt_link_key_notify_ind_t.*/
	BTSRV_BR_CONN_EVT_SECURITY_CHANGED_IND,       /**< Connection security changed indication, the struct is @ref btsrv_br_conn_evt_security_changed_ind_t.*/
	BTSRV_BR_CONN_EVT_SSP_USER_CONFIRM_IND,       /**< SSP Procedure, user confirm the remote device indication. It will use @ref btif_br_conn_user_confirm_response to response . the struct is @ref btsrv_br_conn_evt_user_confirm_req_ind_t.*/
	BTSRV_BR_CONN_EVT_SSP_PASSKEY_REQ_IND,        /**< SSP Procedure, Request user input the passkey indication. It will use @ref btif_br_conn_passkey_confirm_response to response . the struct is @ref btsrv_br_conn_evt_passkey_req_ind_t.*/
	BTSRV_BR_CONN_EVT_SSP_PASSKEY_NOTIFY_IND,     /**< SSP Procedure, Passkey notify indication. struct is @ref btsrv_br_conn_evt_passkey_notify_ind_t.*/
	BTSRV_BR_CONN_EVT_SSP_PIN_CODE_REQ_IND,       /**< SSP Procedure, Request user input the PIN Code indication. It will use @ref btif_br_conn_pin_code_confirm_response to response. struct is @ref btsrv_br_conn_evt_pin_code_req_ind_t.*/
	BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND,           /**< SSP Procedure complete indication. struct is @ref btsrv_br_conn_evt_ssp_complete_ind_t.*/
	BTSRV_BR_CONN_EVT_SNIFF_ENABLE_CFM,           /**< Sniff enable/disable success or fail by connection. struct is @ref btsrv_br_conn_evt_sniff_enable_cfm_t.*/
	BTSRV_BR_CONN_EVT_GLOBAL_SNIFF_ENABLE_CFM,    /**< Global Sniff enable/disable success or fail. struct is @ref btsrv_br_conn_evt_global_sniff_enable_cfm_t.*/
	BTSRV_BR_CONN_EVT_SET_CONN_TIMEOUT_CFM,       /**< Set the Connection timeout success or fail, only master can receive the event. struct is @ref btsrv_br_conn_evt_set_conn_timeout_cfm_t.*/
	BTSRV_BR_CONN_EVT_QOS_SETUP_COMPLETE_CFM,     /**< Set Qos setup complete. struct is @ref btsrv_br_conn_evt_qos_setup_complete_cfm_t.*/
} btsrv_br_conn_evt_t;

/**
 * @brief define the br connection device type.
 */
typedef enum  {
	BTSRV_BR_CONN_DEVICE_ALL,    /**< all device, include phone and tws.*/
	BTSRV_BR_CONN_DEVICE_PHONE,  /**< Just phone device.*/
	BTSRV_BR_CONN_DEVICE_TWS,    /**< Just tws device.*/
}btsrv_br_conn_type_t;

/**
 * @brief define the br connection scan type.
 */
typedef enum {
	BTSRV_BR_SCAN_TYPE_STANDARD = 0,   /**< Standard Scan (default).*/
	BTSRV_BR_SCAN_TYPE_INTERLACED,     /**< Interlaced Scan.*/
} btsrv_br_conn_scan_type_t;

/**
 * @brief define the br connection profile mask.
 */
typedef enum {
	BTSRV_BR_CONN_PROFILE_MASK_HFP         = 0x01,   /**< Profile HFP HF bit 0.*/
	BTSRV_BR_CONN_PROFILE_MASK_A2DP        = 0x02,   /**< Profile A2DP bit 1.*/
	BTSRV_BR_CONN_PROFILE_MASK_AVRCP       = 0x04,   /**< Profile AVRCP bit 2.*/
	BTSRV_BR_CONN_PROFILE_MASK_SPP         = 0x08,   /**< Profile SPP bit 3.*/
	BTSRV_BR_CONN_PROFILE_MASK_PBAPC       = 0x10,   /**< Profile PBAP Client bit 4.*/
	BTSRV_BR_CONN_PROFILE_MASK_MAPC        = 0x20,   /**< Profile MAP Client bit 5.*/
	BTSRV_BR_CONN_PROFILE_MASK_HID         = 0x40,   /**< Profile HID bit 6.*/
} btsrv_br_conn_profile_mask_t;

/**
 * @brief This struct is used for set scan param. @ref btif_br_conn_scan_enable.
 */
typedef struct {
	bt_gap_scan_t inquiry_scan_type;   /**< Inquiry scan disable/enable. @ref bt_gap_scan_t*/
	uint16_t inquiry_scan_window;      /**< Inquiry scan window. inquiry_scan_window * 0.625ms, inquiry_scan_window range 0x11 to 0x1000, The Inquiry_Scan_Window shall be less than or equal to the Inquiry_Scan_Interval.*/
	uint16_t inquiry_scan_interval;    /**< Inquiry scan interval. inquiry_scan_interval * 0.625ms, inquiry_scan_window range 0x12 to 0x1000, The Inquiry_Scan_Window shall be less than or equal to the Inquiry_Scan_Interval.*/

	bt_gap_scan_t page_scan_type;      /**< Page scan disable/enable. @ref bt_gap_scan_t*/
	uint16_t page_scan_window;         /**< Page scan window. page_scan_window * 0.625ms, inquiry_scan_window range 0x11 to 0x1000, The page_scan_window shall be less than or equal to the page_scan_interval.*/
	uint16_t page_scan_interval;       /**< Page scan interval. page_scan_interval * 0.625ms, page_scan_interval range 0x11 to 0x1000, The page_scan_window shall be less than or equal to the page_scan_interval.*/
} btsrv_br_conn_scan_param_t;

/**
 * @brief This struct is used for set inquiry param @ref btif_br_conn_inquiry_enable.
 */
typedef struct {
	uint8_t  length;         /**< Maximum amount of time (Range 0x01 to 0x30) specified before the Inquiry is halted, time is 1.28 * length. */
	uint8_t  num_rsp;        /**< Maximum number of responses from the Inquiry before the Inquiry is halted, 0 is unlimited number of responses. */
} btsrv_br_conn_inquiry_param_t;

/**
 * @brief This struct is used for configure sniff param @ref btif_br_conn_global_sniff_enable and @ref btsrv_br_conn_init_t.
 */
typedef struct {
	uint16_t idle_time;   /**< Idle time(ms) before entry sniff .*/
	uint16_t interval;    /**< used to specify the requested acceptable periods in Sniff mode.*/
} btsrv_br_conn_sniff_param_t;

/**
 * @brief This struct is used for configure qos param @ref btif_br_conn_setup_qos.
 */
typedef struct  {
	bt_gap_service_type_t type;    /**< Qos type @ref  bt_gap_service_type_t.*/
	uint32_t token_rate;           /**< Token Rate in octets per second.*/
	uint32_t peak_bandwidth;       /**< Peak Bandwidth in octets per second.*/
	uint32_t latency;              /**< Latency in microseconds.*/
	uint32_t delay_variation;      /**< Delay Variation in microseconds.*/
}btsrv_br_conn_qos_param_t;

/**
 * @brief define the br connection support feature by mask.
 */
#define BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF          0x01      /**< Feature sniff enable/disable, bit 0.*/
#define BTSRV_BR_CONN_FEATURE_SWITCH_ROLE           0x02      /**< Feature switch role enable/disable, bit 1.*/
#define BTSRV_BR_CONN_FEATURE_LINKKEY_MISS_REJECT   0x04      /**< Feature reject and disconnect the connection when paired device connected, bit 2.*/
typedef uint32_t btsrv_br_conn_feature_t;

/**
 * @brief This struct is used for init br connect @ref btif_br_conn_start.
 */
typedef struct {
	uint8_t max_conn_num;             /**< Max connection support.*/ 
	uint8_t max_phone_num;            /**< Max Phone support.*/ 
	uint32_t connection_timeout;      /**< Max Connection timeout(ms), only master will be set.*/ 
	bt_gap_io_capbilitiy_t cap;       /**< Local device Input/out capbilitiy, @ref bt_gap_io_capbilitiy_t.*/ 
	btsrv_br_conn_feature_t feature;  /**< Support support, @ref btsrv_br_conn_feature_t.*/ 
	btsrv_br_conn_sniff_param_t sniff;/**< Sniff param, @ref btsrv_br_conn_sniff_param_t.*/ 
} btsrv_br_conn_init_t;

/**
 * @brief This struct is used link key information @ref BTSRV_BR_CONN_EVT_LINK_KEY_NOTIFY_IND.
 */
typedef struct {
	bt_addr_t* addr;                  /**< The peer device mac address @ref bt_addr_t.*/ 
	bt_gap_link_key_type_t key_type;  /**< The link key type @ref bt_gap_link_key_type_t.*/
	uint8_t  key_len;                 /**< The link key len of key.*/
	uint8_t* key;                     /**< The Point to link key buffer, length is key_len.*/
} btsrv_br_conn_link_key_t;


/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM.
 */
typedef struct {
	bt_status_t status;     /**< The action status. @ref bt_status_t*/
	bt_gap_scan_t enable;   /**< The action type. @ref bt_gap_scan_t.*/
} btsrv_br_conn_evt_scan_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_INQUIRY_RESULT_IND.
 */
typedef struct {
	bt_addr_t* addr;      /**< The inquiried device mac address @ref bt_addr_t.*/ 
	int8_t rssi;          /**< The RSSI parameter is measured during the FHS packet returned by each responding Peripheral*/
	uint8_t cod[3];       /**< Class of Device for the device. */
	uint8_t data_count;   /**< The data size of @ref struct bt_data*/
	struct bt_data* data; /**< The Point to the data buffer, the arry size is data_count*/
} btsrv_br_conn_evt_inquiry_result_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_INQUIRY_COMPLETE_IND.
 */
typedef struct {
	bt_status_t status;  /**< The action status. @ref bt_status_t*/
} btsrv_br_conn_evt_inquiry_complete_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM.
 */
typedef struct {
	bt_status_t status;  /**< The action status. @ref bt_status_t*/
} btsrv_br_conn_evt_inquiry_enable_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM.
 */
typedef struct {
	bt_status_t status;  /**< The read remote name status. @ref bt_status_t*/
	bt_addr_t* addr;     /**< The device mac address, which be read name*/
	uint8_t len;         /**< The name length of read */
	uint8_t* name;       /**< Point to the name buffer*/
} btsrv_br_conn_evt_read_remote_name_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CANCEL_CFM.
 */
typedef struct {
	bt_status_t status; /**< The cancel read remote device address status. @ref bt_status_t*/
	bt_addr_t* addr;    /**< Remote device mac address*/
} btsrv_br_conn_evt_read_remote_name_cancel_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_CONNECT_REQ_IND.
 */
typedef struct {
	bt_addr_t* addr;   /**< Remote device mac address*/
} btsrv_br_conn_evt_connect_req_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_CONNECT_CFM.
 */
typedef struct {
	bt_status_t status;  /**< Connect status. only status is BT_STATUS_SUCCESS the acl_handle is valid*/
	uint16_t acl_handle; /**< The device acl handle, only status is BT_STATUS_SUCCESS the acl_handle is valid, after this event, will use it to action with service*/
	bt_addr_t* addr;     /**< Remote device mac address*/
} btsrv_br_conn_evt_connect_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM.
 */
typedef struct {
	bt_status_t status; /**< The cancel connect request status. @ref bt_status_t*/
	bt_addr_t* addr;    /**< Remote device mac address*/
} btsrv_br_conn_evt_connect_cancel_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_DISCONNECT_IND.
 */
typedef struct {
	bt_status_t status;   /**< The disconnect status. @ref bt_status_t*/
	uint16_t acl_handle;  /**< device acl handle. */
} btsrv_br_conn_evt_disconnect_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND.
 */
typedef struct {
	bt_status_t status;  /**< The role change status. @ref bt_status_t*/
	uint16_t acl_handle; /**< device acl handle. */
	bt_gap_role_t role;  /**< the current role. @ref bt_gap_role_t*/
} btsrv_br_conn_evt_role_change_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SNIFF_ENABLE_CFM.
 */
typedef struct {
	bt_status_t status;   /**< The sniff enable status. @ref bt_status_t*/
	uint16_t acl_handle;  /**< device acl handle. */
} btsrv_br_conn_evt_sniff_enable_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SET_CONN_TIMEOUT_CFM.
 */
typedef struct {
	bt_status_t status;   /**< The set connection timeout status. @ref bt_status_t*/
	uint16_t acl_handle;  /**< device acl handle. */
} btsrv_br_conn_evt_set_conn_timeout_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_LINK_KEY_REQ_IND.
 */
typedef struct {
	bt_addr_t* addr;    /**< Remote device mac address*/
} btsrv_br_conn_evt_link_key_req_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_LINK_KEY_NOTIFY_IND.
 */
typedef btsrv_br_conn_link_key_t btsrv_br_conn_evt_link_key_notify_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SECURITY_CHANGED_IND.
 */
typedef struct {
	bt_status_t status;    /**< The status. @ref bt_status_t*/
	uint16_t acl_handle;   /**< device acl handle. */
} btsrv_br_conn_evt_security_changed_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND.
 */
typedef struct {
	bt_addr_t* addr;   /**< The request user confirm device address. @ref bt_addr_t. */
} btsrv_br_conn_evt_user_confirm_req_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SSP_PASSKEY_REQ_IND.
 */
typedef struct {
	bt_addr_t* addr; /**< The request passkey device address. @ref bt_addr_t. */
} btsrv_br_conn_evt_passkey_req_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SSP_PASSKEY_NOTIFY_IND.
 */
typedef struct {
	bt_addr_t* addr;      /**< The remote device address, which send passkey. @ref bt_addr_t. */
	uint32_t num_value;   /**< Numeric value (passkey) entered by user. Valid values are decimal 000000 to 999999.*/
} btsrv_br_conn_evt_passkey_notify_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SSP_PIN_CODE_REQ_IND.
 */
typedef struct {
	bt_addr_t* addr;  /**< The request pin code device address. @ref bt_addr_t. */
} btsrv_br_conn_evt_pin_code_req_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND.
 */
typedef struct {
	bt_status_t status; /**< SSP status  @ref bt_addr_t*/
	bool bond;          /**< device is bondable */
	bt_addr_t* addr;    /**< The device address. @ref bt_addr_t. */
} btsrv_br_conn_evt_ssp_complete_ind_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_QOS_SETUP_COMPLETE_CFM.
 */
typedef struct {
	bt_status_t status;               /**< Qos setup status  @ref bt_addr_t*/
	uint16_t acl_handle;              /**< Device acl handle. */
	btsrv_br_conn_qos_param_t param;  /**< Setup qos paramter, @ref btsrv_br_conn_qos_param_t. */
} btsrv_br_conn_evt_qos_setup_complete_cfm_t;

/**
 * @brief This struct is used event paramter @ref BTSRV_BR_CONN_EVT_GLOBAL_SNIFF_ENABLE_CFM.
 */
typedef struct {
	bt_status_t status;  /**< Enable global sniff status  @ref bt_addr_t*/
} btsrv_br_conn_evt_global_sniff_enable_cfm_t;

/**
 * @brief Define the callback type to handle the event @ref btsrv_br_conn_evt_t.
 * @param[in] evt the A2DP event @ref btsrv_br_conn_evt_t.
 * @param[in] params param of the br_connect event.
 * @return the result of callback @ref bt_status_t
 */
typedef bt_status_t (*btsrv_br_evt_callback)(btsrv_br_conn_evt_t evt, void* param);

/**
 * @brief Enable the BT service BR/EDR funtion. Sync API.
 * @param[in] param The paramter to config the bt service and bt stack
 * @param[in] cb The callback of the uplayer to receive all the br_connect events @ref btsrv_br_conn_evt_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_start(btsrv_br_conn_init_t* param, btsrv_br_evt_callback cb);

/**
 * @brief Disable the BT service BR/EDR funtion.
 * @param[none] No Param
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_stop();

/**
 * @brief Enable/Disable scan funtion. upper layer will received evt @ref BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM
 * @param[in] scan type @ref bt_gap_scan_t.
 * @param[in] param the scan param @ref btsrv_br_conn_scan_param_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_scan_enable(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param);

/**
 * @brief Enable inquiry funtion. upper layer will received evt @ref BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM
 * @param[in] param the inquiry param @ref btsrv_br_conn_inquiry_param_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_inquiry_enable(btsrv_br_conn_inquiry_param_t* param);

/**
 * @brief Disable inquiry funtion. upper layer will received evt @ref BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM
 * @param[none] .
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_inquiry_disable(void);

/**
 * @brief Read the remote device name. upper layer will received evt @ref BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM
 * @param[in] addr remote device mac device.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_read_remote_name(bt_addr_t* addr);

/**
 * @brief Cancel read the remote device name. upper layer will received evt @ref BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CANCEL_CFM
 * @param[in] addr remote device mac device.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_read_remote_name_cancel(bt_addr_t* addr);

/**
 * @brief Create connection with the remote device by addr. upper layer will received evt @ref BTSRV_BR_CONN_EVT_CONNECT_CFM
 * @param[in] addr remote device mac device.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_connect(bt_addr_t* addr);

/**
 * @brief Cancel create connection with the remote device by addr. upper layer will received evt @ref BTSRV_BR_CONN_EVT_CONNECT_CANCEL_CFM
 * @param[in] addr remote device mac device.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_connect_cancel(bt_addr_t* addr);

/**
 * @brief disconnect exist connection. upper layer will received evt @ref BTSRV_BR_CONN_EVT_DISCONNECT_IND
 * @param[in] acl_handle remote device handle.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_disconnect(uint16_t acl_handle);

/**
 * @brief init a role sitch procedure, upper layer will received evt @ref BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND
 * @param[in] acl_handle remote device handle.
 * @param[in] role the target role, the local device want to switch. @ref bt_gap_role_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_switch_role(uint16_t acl_handle, bt_gap_role_t role);

/**
 * @brief get the current role @ref bt_gap_role_t. Sync API.
 * @param[in] acl_handle remote device handle.
 * @return the current device role @ref bt_gap_role_t
 */
bt_gap_role_t btif_br_conn_get_role(uint16_t acl_handle);

/**
 * @brief Enable/Disable the all connection sniff state. all link will use it include current connection and future connection.
 *        upper layer will received evt @ref BTSRV_BR_CONN_EVT_GLOBAL_SNIFF_ENABLE_CFM.
 * @param[in] enable enable/disable global sniff.
 * @param[in] sniff the sniff param, only enable is true, this param will be used. if this param is null, it will use @ref btsrv_br_conn_init_t
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_global_sniff_enable(bool enable, btsrv_br_conn_sniff_param_t* sniff);

/**
 * @brief Enable/Disable the one connection sniff state by acl_handle.upper layer will received evt @ref BTSRV_BR_CONN_EVT_SNIFF_ENABLE_CFM.
 * @param[in] acl_handle remote device handle.
 * @param[in] enable enable/disable global sniff.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_sniff_enable(uint16_t acl_handle, bool enable);

/**
 * @brief set connection timeout by acl_handle.only master can init this procedure. upper layer will received evt @ref BTSRV_BR_CONN_EVT_SNIFF_ENABLE_CFM.
 * @param[in] acl_handle remote device handle.
 * @param[in] timeout  range 1 ~0xFFFF  == 0.625ms ~ 40.9s.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_set_connection_timeout(uint16_t acl_handle, uint16_t timeout);

/**
 * @brief response the user confirm request event @ref BTSRV_BR_CONN_EVT_SSP_USER_CONFIRM_IND. upper layer will received evt @ref BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND
 * @param[in] addr device address which request user confirm  by @ref BTSRV_BR_CONN_EVT_SSP_USER_CONFIRM_IND.
 * @param[in] accept accept or reject the requst.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_user_confirm_response(bt_addr_t* addr, bool accept);

/**
 * @brief response the passkey confirm request event @ref BTSRV_BR_CONN_EVT_SSP_PASSKEY_REQ_IND. upper layer will received evt @ref BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND
 * @param[in] addr device address which request user confirm  by @ref BTSRV_BR_CONN_EVT_SSP_PASSKEY_REQ_IND.
 * @param[in] value passkey value, range 000000 ~ 999999.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_passkey_confirm_response(bt_addr_t* addr, uint32_t value);

/**
 * @brief response the passkey confirm request event @ref BTSRV_BR_CONN_EVT_SSP_PIN_CODE_REQ_IND. upper layer will received evt @ref BTSRV_BR_CONN_EVT_SSP_COMPLETE_IND
 * @param[in] addr device address which request user confirm  by @ref BTSRV_BR_CONN_EVT_SSP_PIN_CODE_REQ_IND.
 * @param[in] len  the pin_code buffer length.
 * @param[in] len  point the pin_code buffer address.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_pin_code_confirm_response(bt_addr_t* addr, uint8_t len, uint8_t* pin_code);

/**
 * @brief disconnect exist connection by device type @ref btsrv_br_conn_type_t. upper layer will received evt @ref BTSRV_BR_CONN_EVT_DISCONNECT_IND
 * @param[in] type connection type  by @ref btsrv_br_conn_type_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_disconnect_by_type(btsrv_br_conn_type_t type);

/**
 * @brief get the exist connection number by device type @ref btsrv_br_conn_type_t. Sync API.
 * @param[in] type connection type  by @ref btsrv_br_conn_type_t.
 * @return the connected device number.
 */
uint8_t btif_br_conn_get_connected_device_num(btsrv_br_conn_type_t type);

/**
 * @brief get profile connection state by the exist connection @ref btsrv_br_conn_type_t. Sync API.
 * @param[in] acl_handle remote device handle.
 * @return the profile mask @ref btsrv_br_conn_profile_mask_t, if the bit is 1 means this profile is connected.
 */
btsrv_br_conn_profile_mask_t btif_br_conn_get_connected_profile_state(uint16_t acl_handle);

/**
 * @brief setup connection qos. upper layer will received evt @ref BTSRV_BR_CONN_EVT_QOS_SETUP_COMPLETE_CFM
 * @param[in] acl_handle remote device handle.
 * @param[in] param the qos param which want to use.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_setup_qos(uint16_t acl_handle, btsrv_br_conn_qos_param_t* param);

/**
 * @brief check the service is idle state. Sync API.
 * @param[none]
 * @return true is idle, false is busy.
 */
bool btif_br_conn_link_is_idle(void);

/**
 * @brief get the connection type. Sync API.
 * @param[in] acl_handle remote device handle.
 * @return the connection type @ref bt_gap_conn_type_t.
 */
bt_gap_conn_type_t btif_br_conn_get_type(uint16_t acl_handle);

/**
 * @brief adjust controller schedule prioroty, the controller will keep hight priority in time schedule .
 * @param[in] acl_handle remote device handle.
 * @param[in] time Scheduling cycle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_br_conn_adjust_link_time(uint16_t acl_handle, uint16_t time);
/**
 * @} end defgroup bt_service_apis
 */

#endif /*_BTIF_BR_CONN_H_*/

