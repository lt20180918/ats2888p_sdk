/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface define for br connection.
 * This header file could be included by application layer.
 */
#ifndef __BTIF_HFP_H__
#define __BTIF_HFP_H__

#include "bt_status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief define the HFP HF event, it will notify application
 */
typedef uint16_t btsrv_hfp_evt_t;
#define BTSRV_HFP_EVT_CONNECT_CFM                   (0)  /**< Connect HFP connection success or fail, the struct is @ref btsrv_hfp_evt_connect_cfm_t.*/
#define BTSRV_HFP_EVT_DISCONNECT_IND                (1)  /**< DIsconnect HFP connection success or fail, the struct is @ref btsrv_hfp_evt_disconnect_ind_t.*/
#define BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND        (2)  /**< Call status changed indication, the struct is @ref btsrv_hfp_evt_call_status_change_ind_t.*/
#define BTSRV_HFP_EVT_CALL_RING_IND                 (3)  /**< Call ring indication, the struct is @ref btsrv_hfp_evt_call_ring_ind_t.*/
#define BTSRV_HFP_EVT_PHONE_NUMBER_IND              (4)  /**< Phone Number update indication, the struct is @ref btsrv_hfp_evt_phone_num_ind_t.*/
#define BTSRV_HFP_EVT_HOLD_CALL_CFM                 (5)  /**< Hold call success or fail, the struct is @ref btsrv_hfp_evt_call_status_change_ind_t.*/
#define BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM  (6)  /**< Enable/disable voice recognition success or fail, the struct is @ref btsrv_hfp_evt_enable_voice_recognition_cfm_t.*/
#define BTSRV_HFP_EVT_VOICE_RECOGNITION_IND         (7)  /**< Enable/disable voice recognition indication init by AG, the struct is @ref btsrv_hfp_evt_voice_recognition_ind_t.*/
#define BTSRV_HFP_EVT_SYNC_MIC_GAIN_CFM             (8)  /**< Sync Micphone gain success or fail, the struct is @ref btsrv_hfp_evt_sync_mic_gain_cfm_t.*/
#define BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_CFM         (9)  /**< Sync speaker gain success or fail, the struct is @ref btsrv_hfp_evt_sync_speaker_gain_cfm_t.*/
#define BTSRV_HFP_EVT_SYNC_MIC_GAIN_IND             (10) /**< Sync Micphone gain indication init by AG, the struct is @ref btsrv_hfp_evt_sync_mic_gain_ind_t.*/
#define BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_IND         (11) /**< Sync speaker gain indication init by AG, the struct is @ref btsrv_hfp_evt_sync_speaker_gain_ind_t.*/
#define BTSRV_HFP_EVT_AUDIO_CONNECT_REQUEST_IND     (12) /**< Audio connect request indication, return BT_STATUS_SUCCESS is accept, otherwise reject, the struct is @ref btsrv_hfp_evt_audio_connect_req_ind_t.*/
#define BTSRV_HFP_EVT_AUDIO_CONNECT_IND             (13) /**< Audio connection complete indication, the struct is @ref btsrv_hfp_evt_audio_connect_ind_t */
#define BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND          (14) /**< Audio connection disconnect indication, the struct is @ref btsrv_hfp_evt_audio_disconnect_ind_t */
#define BTSRV_HFP_EVT_AUDIO_DATA_IND                (15) /**< Audio data received indication, the struct is @ref btsrv_hfp_evt_audio_data_ind_t */
#define BTSRV_HFP_EVT_VENDOR_CMD_CFM                (16) /**< Vendor command success or fail, the struct is @ref btsrv_hfp_evt_vendor_cmd_cfm_t */
#define BTSRV_HFP_EVT_VENDOR_CMD_RSP_IND            (17) /**< Vendor command response received indication, the struct is @ref btsrv_hfp_evt_vendor_cmd_rsp_ind*/

/**
 * @brief define the HFP HF support codec mask.
 */
typedef uint8_t btsrv_hfp_codec_mask_t;
#define BTSRV_HFP_CODEC_MASK_CVSD     (0x01)     /**< Support codec CVSD, bit 0.*/
#define BTSRV_HFP_CODEC_MASK_MSBC     (0x02)     /**< Support codec MSBC, bit 0.*/
#define BTSRV_HFP_CODEC_MASK_LC3_SWB  (0x04)     /**< Support codec LC3_SWB, bit 0.*/

/**
 * @brief define the HFP HF support feature.
 */
typedef uint8_t btsrv_hfp_feature_mask_t;
#define BTSRV_HFP_FEATURE_MASK_CODEC_NEGOIATION     (0x01)   /**< Support feature codec negoiation. bit 0*/
#define BTSRV_HFP_FEATURE_MASK_VOICE_RECOGNITION    (0x02)   /**< Support feature voice recognition. bit 1*/
#define BTSRV_HFP_FEATURE_MASK_VOICE_THREEWAY_CALL  (0x04)   /**< Support feature voice threeway call. bit 2*/
#define BTSRV_HFP_FEATURE_MASK_VOICE_VOLUME_CONTROL (0x08)   /**< Support feature voice volume control. bit 3*/
#define BTSRV_HFP_FEATURE_MASK_VOICE_ECNR           (0x10)   /**< Support feature Echo canceling (EC) and noise reduction (NR). bit 4*/

/**
 * @brief define the HFP HF Audio transfer direction.
 */
typedef enum {
	BTSRV_HFP_AUDIO_TRANSFER_TO_HFP = 0,           /**< Audio transfer to HF.*/
	BTSRV_HFP_AUDIO_TRANSFER_TO_AG,                /**< Audio transfer to AG.*/
} btsrv_hfp_audio_transfer_direction_t;

/**
 * @brief define the HFP HF Call status.
 */
typedef enum {
	BTSRV_HFP_CALL_STATUS_IDLE = 0,             /**< There is no any call.*/
	BTSRV_HFP_CALL_STATUS_INCOMING,             /**< Incomming call ongoing.*/
	BTSRV_HFP_CALL_STATUS_INCOMING_HOLD,        /**< Incomming call was hold.*/
	BTSRV_HFP_CALL_STATUS_OUTGOING,             /**< outgoing call was setup. may be init by HF or AG.*/
	BTSRV_HFP_CALL_STATUS_ALERTED,              /**< Outgoing call setup in alerting state.*/
	BTSRV_HFP_CALL_STATUS_ACTIVE,               /**< One Call is ongoing.*/
	BTSRV_HFP_CALL_STATUS_3WC_INCOMING,         /**< One Call in ongoing and incomming a new call, 3WC = three Way Call*/
	BTSRV_HFP_CALL_STATUS_3WC_OUTGOING,         /**< One Call in ongoing and outgoing a new call*/
	BTSRV_HFP_CALL_STATUS_3WC_HOLD_ACTIVE,      /**< One Call in ongoing and One was hold*/
	BTSRV_HFP_CALL_STATUS_MULTIPARTY,           /**< Multiparty call*/
} btsrv_hfp_call_status_t;

/**
 * @brief define the HFP HF Call Hold Operation code. @ref btif_hfp_call_hold
 */
typedef enum {
	BTSRV_HFP_CHLD_RELEASE_ACTIVE_ACCEPT_OTHER   = 1,    /**< Release active one and accept the other call. if idx index, release the call by index; otherwise release all*/
	BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER      = 2,    /**< Hold active one and accept the other call.*/
	BTSRV_HFP_CHLD_HOLD_ACTIVE_SWITCH            = 3,    /**< Switch the hold call and active call*/
	BTSRV_HFP_CHLD_HOLD_INCOMING                 = 4,    /**< Hold the incoming call*/
	BTSRV_HFP_CHLD_ADD_HOLD_TO_MULIPARTY         = 5,    /**< Add the hold call to multiparty call*/
	BTSRV_HFP_CHLD_BOTH_CONNECT_AND_CALL_TRANSFER= 6,    /**< Call Transfer*/
} btsrv_hfp_chld_op_t;

/**
 * @brief define the HFP HF vendor command response mask. @ref btif_hfp_send_vendor_cmd
 */
typedef enum {
	BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK = 0x01,          /**< Response result ok or fail*/
	BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE = 0x02,       /**< Response result with value, parser by upper layer*/
} btsrv_hfp_vendor_cmd_response_t;


/**
 * @brief This struct is used for event only with status.
 */
typedef struct {
	bt_status_t status;      /**< The action status. @ref bt_status_t*/
} btsrv_hfp_evt_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_CONNECT_CFM.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_connect_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_DISCONNECT_IND.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_disconnect_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM.
 */
typedef struct {
	bt_status_t status;     /**< Enable/disable success or fail.*/
	bool enable;            /**< HF Enable/disable voice recognition.*/
} btsrv_hfp_evt_enable_voice_recognition_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_VOICE_RECOGNITION_IND.
 */
typedef struct {
	bool enable;   /**< AG Enable/disable voice recognition.*/
} btsrv_hfp_evt_voice_recognition_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 */
typedef struct {
	btsrv_hfp_call_status_t call_status;  /**< Current call status. @ref btsrv_hfp_call_status_t.*/
} btsrv_hfp_evt_call_status_change_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_PHONE_NUMBER_IND.
 */
typedef struct {
	char* phone_num;  /**< Phone Number string with \0.*/
} btsrv_hfp_evt_phone_num_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_CALL_RING_IND.
 */
typedef struct {
	bool inband_ring;  /**< indication in-band ring or out-band ring.*/
}btsrv_hfp_evt_call_ring_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_HOLD_CALL_CFM.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_hold_call_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_VENDOR_CMD_CFM.
 */
typedef struct {
	bt_status_t status;     /**< Vendor command response @ref BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK.*/
	char* cmd;              /**< Command string input by @ref btif_hfp_send_vendor_cmd*/
} btsrv_hfp_evt_vendor_cmd_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_VENDOR_CMD_RSP_IND.
 */
typedef  struct{
	char* rsp_perfix;   /**< Response perfix string input by @ref btif_hfp_send_vendor_cmd with BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE*/
	char* value;        /**< Response value, parser by upper layer*/
 }btsrv_hfp_evt_vendor_cmd_rsp_ind;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_AUDIO_CONNECT_REQUEST_IND.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_audio_connect_req_ind_t;

/**
 * @brief This struct is used for codec information.
 */
typedef struct {
	btsrv_hfp_codec_mask_t codec;     /**< codec mask @ref btsrv_hfp_codec_mask_t*/ 
	uint8_t sampling_rate;            /**< codec sampling rate KHz*/
} btsrv_hfp_codec_info_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_AUDIO_CONNECT_IND.
 */
typedef struct{
	bt_status_t status;             /**< Audio Connection status @ref bt_status_t*/
	btsrv_hfp_codec_info_t codec;   /**< Audio codec information @ref btsrv_hfp_codec_info_t*/
} btsrv_hfp_evt_audio_connect_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_audio_disconnect_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_SYNC_MIC_GAIN_CFM.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_sync_mic_gain_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_CFM.
 */
typedef btsrv_hfp_evt_cfm_t btsrv_hfp_evt_sync_speaker_gain_cfm_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_SYNC_MIC_GAIN_IND.
 */
typedef struct {
	uint8_t mic_gain;    /**< micphone gain range 0 ~ 15*/
} btsrv_hfp_evt_sync_mic_gain_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_IND.
 */
typedef struct {
	uint8_t speaker_gain;   /**< speaker gain range 0 ~ 15*/
} btsrv_hfp_evt_sync_speaker_gain_ind_t;

/**
 * @brief This struct is used for event @ref BTSRV_HFP_EVT_AUDIO_DATA_IND.
 */
typedef struct {
	uint16_t len;   /**< Audio data len*/
	uint8_t* data;  /**< Point the data buffer*/
} btsrv_hfp_evt_audio_data_ind_t;

/**
 * @brief This struct is used for init HFP HF @ref btif_hfp_start.
 */
typedef struct {
	btsrv_hfp_feature_mask_t feature_mask;    /**< Support feature mask @ref btsrv_hfp_feature_mask_t */
	btsrv_hfp_codec_mask_t codec_mask;        /**< Support codec mask @ref btsrv_hfp_codec_mask_t*/
} btsrv_hfp_init_t;

/**
 * @brief Define the callback type to handle the event @ref btsrv_a2dp_evt_t.
 * @param[in] acl_handle the acl link handle.
 * @param[in] evt the HFP event @ref btsrv_hfp_evt_t.
 * @param[in] params param of the HFP event.
 * @return the result of callback @ref bt_status_t
 */
typedef bt_status_t (*btsrv_hfp_evt_callback)(uint16_t acl_handle, btsrv_hfp_evt_t evt, void* param);

/**
 * @brief Enable the BT service HFP funtion, Sync API.
 * @param[in] init_param The paramter to config the bt HFP service and bt stack
 * @param[in] cb The callback of the uplayer to receive all the hfp events @ref btsrv_hfp_evt_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_start(btsrv_hfp_init_t* init_param, btsrv_hfp_evt_callback hfp_cb);

/**
 * @brief Disable the BT service HFP funtion.
 * @param[none] No Param
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_stop(void);

/**
 * @brief connect the HFP connection, upper layer will receive event @ref BTSRV_HFP_EVT_CONNECT_CFM.
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_connect(uint16_t acl_handle);

/**
 * @brief disconnect the HFP connection. upper layer will receive event @ref BTSRV_HFP_EVT_DISCONNECT_IND.
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_disconnect(uint16_t acl_handle);

/**
 * @brief accept a incomming call. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] accept accept or reject the incomming call.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_accept_call(uint16_t acl_handle, bool accept);

/**
 * @brief hungup all the active or hold call. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_hangup_call(uint16_t acl_handle);

/**
 * @brief enable/disable voice recognition function by hf. upper layer will receive event @ref BTSRV_HFP_EVT_ENABLE_VOICE_RECOGNITION_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] enable  Enable/Disable voice recognition function.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_enable_voice_recognition(uint16_t acl_handle, bool enable);

/**
 * @brief Disable echo canceling (EC) and noise reduction (NR).
 * @param[in] acl_handle The device acl link handle.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_disable_nrec(uint16_t acl_handle);

/**
 * @brief setup a call by dail phone number. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] number phone number string.
 * @param[in] number_len phone number string length.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_dial_number(uint16_t acl_handle, const char* number, uint8_t number_len);

/**
 * @brief setup a call by dail last phone number. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_dial_last_number(uint16_t acl_handle);

/**
 * @brief setup a call by dail memory phone number index. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] idx Phone number index in memory.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_dial_memory(uint16_t acl_handle, uint16_t idx);

/**
 * @brief call hold action. upper layer will receive event @ref BTSRV_HFP_EVT_CALL_STATUS_CHANGE_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] op Op code for hold.
 * @param[in] index Only Op @ref BTSRV_HFP_CHLD_RELEASE_ACTIVE_ACCEPT_OTHER and BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER with index,
 *            start 1, 0 will be ignore this param.
 * @return the result of the function @ref bt_status_t
 */ 
bt_status_t btif_hfp_call_hold(uint16_t acl_handle, btsrv_hfp_chld_op_t op, uint8_t index);

/**
 * @brief Sync the micphone gain to AG. upper layer will receive event @ref BTSRV_HFP_EVT_SYNC_MIC_GAIN_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] volume volume gain, range 0 ~ 15.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_sync_mic_gain(uint16_t acl_handle, uint8_t volume);

/**
 * @brief Sync the speaker gain to AG. upper layer will receive event @ref BTSRV_HFP_EVT_SYNC_SPEAKER_GAIN_CFM.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] volume volume gain, range 0 ~ 15.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_sync_speaker_gain(uint16_t acl_handle, uint8_t volume);

/**
 * @brief Send vendor command to AG, and the response data will be parsered by upper layer. 
 *        upper layer will receive event @ref BTSRV_HFP_EVT_VENDOR_CMD_CFM or/and BTSRV_HFP_EVT_VENDOR_CMD_RSP_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] rsp_type If the vendor command will respnse value it must include BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE.
 * @param[in] cmd vendor command string.
 * @param[in] rsp_prefix If the vendor command will respnse value, It must input the response perfix string.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_send_vendor_cmd(uint16_t acl_handle, btsrv_hfp_vendor_cmd_response_t rsp_type, const char* cmd, const char* rsp_prefix);

/**
 * @brief Transfer audio to/from AG. upper layer will receive event @ref BTSRV_HFP_EVT_AUDIO_CONNECT_REQUEST_IND or 
 *        BTSRV_HFP_EVT_AUDIO_CONNECT_IND or BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] dir transfer direction.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_audio_transfer(uint16_t acl_handle, btsrv_hfp_audio_transfer_direction_t dir);

/**
 * @brief Disconnect audio connection. upper layer will receive event @ref BTSRV_HFP_EVT_AUDIO_DISCONNECT_IND.
 * @param[in] acl_handle The device acl link handle.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_audio_disconnect(uint16_t acl_handle);

/**
 * @brief Send audio data to AG. Sync API.
 * @param[in] acl_handle The device acl link handle.
 * @param[in] data audio data buffer.
 * @param[in] data audio data length.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_hfp_audio_send_data(uint16_t acl_handle, uint8_t* data, uint16_t len);

#ifdef __cplusplus
}
#endif
#endif
