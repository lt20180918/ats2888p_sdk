/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service message header file
 */

#ifndef __BTSRV_MESSAGE_H__
#define __BTSRV_MESSAGE_H__

#include "bt_types.h"
#include "bt_status.h"

/** @brief bt service message moudule */
#define BTSRV_MSG_MODULE_BASE         0x00
#define BTSRV_MSG_MODULE_CONNECT      0x01
#define BTSRV_MSG_MODULE_A2DP         0x02
#define BTSRV_MSG_MODULE_AVRCP        0x03
#define BTSRV_MSG_MODULE_HFP          0x04
#define BTSRV_MSG_MODULE_HFG          0x05
#define BTSRV_MSG_MODULE_SCO          0x06
#define BTSRV_MSG_MODULE_SPP          0x07
#define BTSRV_MSG_MODULE_PBAPC        0x08
#define BTSRV_MSG_MODULE_HID          0x09
#define BTSRV_MSG_MODULE_DID          0x0a
#define BTSRV_MSG_MODULE_TWS          0x0b
#define BTSRV_MSG_MODULE_MAPC         0x0c
#define BTSRV_MSG_MODULE_LEA          0x0d
#define BTSRV_MSG_MODULE_LE_ADV       0x0e
#define BTSRV_MSG_MODULE_LE_PA        0x0f
#define BTSRV_MSG_MODULE_LE_PA_SYNC   0x10
#define BTSRV_MSG_MODULE_TEST         0x11
#define BTSRV_MSG_MODULE_NUM          (BTSRV_MSG_MODULE_TEST + 1)
typedef uint8_t btsrv_message_module_t;


/** @brief BT service message id */
/** BT service base message id range: 0x0000~0x00FF */
#define BTSRV_MSG_ID_BASE_BASE                             0x0000  /** The start of message id range for BASE. */
#define BTSRV_MSG_ID_BASE_START                            BTSRV_MSG_ID_BASE_BASE /**< Init BT Service and BT Stack.*/
#define BTSRV_MSG_ID_BASE_STACK_READY                      0X0001                 /**< BT Stack ready.*/
#define BTSRV_MSG_ID_BASE_SUSPEND                          0x0002                 /**< Suspend BT service.*/
#define BTSRV_MSG_ID_BASE_STOP                             0x0003                 /**< Stop BT service and BT Stack.*/
#define BTSRV_MSG_ID_BASE_FLUSH_NVRAM_REQ                  0x0004                 /**< Request to flash NVRAM.*/
#define BTSRV_MSG_ID_BASE_DUMP_CNTX                        0x0005                 /**< dump btsrv cntx.*/
#define BTSRV_MSG_ID_BASE_END                              0x00FF  /** The end of message id range for BASE. */
/** BT service BR connection message id range: 0x0100~0x01FF */
#define BTSRV_MSG_ID_CONN_BASE                             0x0100  /** The start of message id range for BR connection. */
#define BTSRV_MSG_ID_CONNECT_TO                            BTSRV_MSG_ID_CONN_BASE /** 0x0100*/
#define BTSRV_MSG_ID_DISCONNECT                            0x0101
#define BTSRV_MSG_ID_READY                                 0x0102
#define BTSRV_MSG_ID_REQ_FLUSH_NVRAM                       0x0103
#define BTSRV_MSG_ID_CONNECTED                             0x0104
#define BTSRV_MSG_ID_CONNECTED_FAILED                      0x0105
#define BTSRV_MSG_ID_SECURITY_CHANGED                      0x0106
#define BTSRV_MSG_ID_ROLE_CHANGE                           0x0107
#define BTSRV_MSG_ID_MODE_CHANGE                           0x0108
#define BTSRV_MSG_ID_DISCONNECTED                          0x0109
#define BTSRV_MSG_ID_DISCONNECTED_REASON                   0x010A
#define BTSRV_MSG_ID_GET_NAME_FINISH                       0x010B
#define BTSRV_MSG_ID_CLEAR_LIST_CMD                        0x010C
#define BTSRV_MSG_ID_CLEAR_AUTO_INFO                       0x010D
#define BTSRV_MSG_ID_DISCONNECT_DEVICE                     0x010E
#define BTSRV_MSG_ID_ALLOW_SCO_CONNECT                     0x010F
#define BTSRV_MSG_ID_CLEAR_SHARE_TWS                       0x0110
#define BTSRV_MSG_ID_ADJUST_LINK_TIME                      0x0111
#define BTSRV_MSG_ID_CONNREQ_ADD_MONITOR                   0x0112
#define BTSRV_MSG_ID_SET_LEAUDIO_CONNECTED                 0x0113
#define BTSRV_MSG_ID_REMOTE_LINKKEY_MISS                   0x0114
#define BTSRV_MSG_ID_UPDATE_DEVICE_NAME                    0x0115
#define BTSRV_MSG_ID_CANCEL_CONNECT                        0x0116
#define BTSRV_MSG_ID_CONNECT_STOP                          0x0117
#define BTSRV_MSG_ID_ENABLE_SCAN_CMPL                      0x0118
#define BTSRV_MSG_ID_ENABLE_SCAN                           0x0119
#define BTSRV_MSG_ID_ENABLE_INQUIRY                        0x011A
#define BTSRV_MSG_ID_DISABLE_INQUIRY                       0x011B
#define BTSRV_MSG_ID_READ_REMOTE_NAME                      0x011C
#define BTSRV_MSG_ID_READ_REMOTE_NAME_CANCEL               0x011D
#define BTSRV_MSG_ID_SWITCH_ROLE                           0x011E
#define BTSRV_MSG_ID_PASSKEY_DISPLAY                       0x011F
#define BTSRV_MSG_ID_PASSKEY_ENTRY                         0x0120
#define BTSRV_MSG_ID_PAIRING_CONFIRM                       0x0122
#define BTSRV_MSG_ID_PINCODE_ENTRY                         0x0123
#define BTSRV_MSG_ID_PAIRING_COMPLETE                      0x0124
#define BTSRV_MSG_ID_PAIRING_FAIL                          0x0125
#define BTSRV_MSG_ID_ENABLE_SNIFF                          0x0126
#define BTSRV_MSG_ID_USER_CONFIRM_RESPONSE                 0x0127
#define BTSRV_MSG_ID_PASSKEY_CONFIRM_RESPONSE              0x0128
#define BTSRV_MSG_ID_SETUP_QOS                             0x0129
#define BTSRV_MSG_ID_DISCONNECT_BY_TYPE                    0x012A
#define BTSRV_MSG_ID_GLOABL_SNIFF_ENABLE                   0x012B
#define BTSRV_MSG_ID_CONN_END                              0x01FF  /** The end of message id range for BR connection. */
/** BT service A2DP message id range: 0x0200~0x02FF*/
#define BTSRV_MSG_ID_A2DP_BASE                             0x0200  /** The start of message id range for A2DP. */
#define BTSRV_MSG_ID_A2DP_START                            BTSRV_MSG_ID_A2DP_BASE /** 0x0200*/
#define BTSRV_MSG_ID_A2DP_STOP                             0x0201
#define BTSRV_MSG_ID_A2DP_SET_CODEC_AVALIABLE              0x0202
#define BTSRV_MSG_ID_A2DP_CONNECT_TO                       0x0203
#define BTSRV_MSG_ID_A2DP_DISCONNECT                       0x0204
#define BTSRV_MSG_ID_A2DP_CONNECTED                        0x0205
#define BTSRV_MSG_ID_A2DP_DISCONNECTED                     0x0206
#define BTSRV_MSG_ID_A2DP_MEDIA_STATE_CB                   0x0207
#define BTSRV_MSG_ID_A2DP_SET_CODEC_CB                     0x0208
#define BTSRV_MSG_ID_A2DP_SEND_DELAY_REPORT                0x0209
#define BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT                 0x020A

#define BTSRV_MSG_ID_A2DP_USER_STREAM_START                0x020B //temporary add 
#define BTSRV_MSG_ID_A2DP_USER_STREAM_SUSPEND              0x020C //temporary add

#define BTSRV_MSG_ID_A2DP_END                              0x02FF  /** The end of message id range for A2DP. */
/** BT service AVRCP message id range: 0x0300~0x03FF*/
#define BTSRV_MSG_ID_AVRCP_BASE                            0x0300  /** The start of message id range for AVRCP. */
#define BTSRV_MSG_ID_AVRCP_START                           BTSRV_MSG_ID_AVRCP_BASE  /** 0x0300*/
#define BTSRV_MSG_ID_AVRCP_STOP                            0x0301
#define BTSRV_MSG_ID_AVRCP_CONNECT_TO                      0x0302
#define BTSRV_MSG_ID_AVRCP_DISCONNECT                      0x0303
#define BTSRV_MSG_ID_AVRCP_CONNECTED                       0x0304
#define BTSRV_MSG_ID_AVRCP_DISCONNECTED                    0x0305
#define BTSRV_MSG_ID_AVRCP_GET_CAPBILITIES_CFM             0x0306
#define BTSRV_MSG_ID_AVRCP_NOTIFY_CB                       0x0307
#define BTSRV_MSG_ID_AVRCP_PASS_CTRL_CB                    0x0308
#define BTSRV_MSG_ID_AVRCP_SEND_CMD                        0x0309
#define BTSRV_MSG_ID_AVRCP_SYNC_VOLUME                     0x030A
#define BTSRV_MSG_ID_AVRCP_GET_ID3_INFO                    0x030B
#define BTSRV_MSG_ID_AVRCP_SET_ABSOLUTE_VOLUME             0x030C
#define BTSRV_MSG_ID_AVRCP_GET_ELEMENT_ATTR                0x030D
#define BTSRV_MSG_ID_AVRCP_CTRL_CB                         0x030E
#define BTSRV_MSG_ID_AVRCP_SEND_PASS_CMD                   0x030F
#define BTSRV_MSG_ID_AVRCP_CT_SET_ABSOLUTE_VOLUE           0x0310

#define BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS                 0x0312
#define BTSRV_MSG_ID_AVRCP_GET_PLAY_STATUS_CFM             0x0313

#define BTSRV_MSG_ID_AVRCP_END                             0x03FF  /** The end of message id range for AVRCP. */
/** BT service HFP message id range: 0x0400~0x04FF*/
#define BTSRV_MSG_ID_HFP_BASE                              0x0400  /** The start of message id range for HFP. */
#define BTSRV_MSG_ID_HFP_START                             BTSRV_MSG_ID_HFP_BASE /** 0x0400*/
#define BTSRV_MSG_ID_HFP_STOP                              0x0401
#define BTSRV_MSG_ID_HFP_CONNECT_TO                        0x0402
#define BTSRV_MSG_ID_HFP_CONNECTED                         0x0403
#define BTSRV_MSG_ID_HFP_DISCONNECTED                      0x0404
#define BTSRV_MSG_ID_HFP_STACK_EVENT                       0x0405
#define BTSRV_MSG_ID_HFP_SPEAKER_VOLUME_CHANGE             0x0406
#define BTSRV_MSG_ID_HFP_PHONE_NUM                         0x0407
#define BTSRV_MSG_ID_HFP_CODEC_INFO                        0x0408
#define BTSRV_MSG_ID_HFP_SIRI_STATE                        0x0409
#define BTSRV_MSG_ID_SCO_START                             0x040A
#define BTSRV_MSG_ID_SCO_STOP                              0x040B
#define BTSRV_MSG_ID_SCO_DISCONNECT                        0x040C
#define BTSRV_MSG_ID_SCO_CONNECTED                         0x040D
#define BTSRV_MSG_ID_SCO_DISCONNECTED                      0x040E
#define BTSRV_MSG_ID_CREATE_SCO_SNOOP                      0x040F
#define BTSRV_MSG_ID_HFP_SWITCH_SOUND_SOURCE               0x0410
#define BTSRV_MSG_ID_HFP_HF_DIAL_NUM                       0x0411
#define BTSRV_MSG_ID_HFP_HF_DIAL_LAST_NUM                  0x0412
#define BTSRV_MSG_ID_HFP_HF_DIAL_MEMORY                    0x0413
#define BTSRV_MSG_ID_HFP_HF_VOLUME_CONTROL                 0x0414
#define BTSRV_MSG_ID_HFP_HF_ACCEPT_CALL                    0x0415
#define BTSRV_MSG_ID_HFP_HF_BATTERY_REPORT                 0x0416
#define BTSRV_MSG_ID_HFP_HF_REJECT_CALL                    0x0417
#define BTSRV_MSG_ID_HFP_HF_HANGUP_CALL                    0x0418
#define BTSRV_MSG_ID_HFP_HF_HANGUP_ANOTHER_CALL            0x0419
#define BTSRV_MSG_ID_HFP_HF_HOLDCUR_ANSWER_CALL            0x041A
#define BTSRV_MSG_ID_HFP_HF_HANGUPCUR_ANSWER_CALL          0x041B
#define BTSRV_MSG_ID_HFP_HF_ENABLE_VOICE_RECOGNITION       0x041C
#define BTSRV_MSG_ID_HFP_HF_DISABLE_NREC                   0x041D
#define BTSRV_MSG_ID_HFP_HF_SEND_AT_COMMAND                0x041E
#define BTSRV_MSG_ID_HFP_GET_TIME                          0x0420
#define BTSRV_MSG_ID_HFP_TIME_UPDATE                       0x0421
#define BTSRV_MSG_ID_HFP_EVENT_FROM_TWS                    0x0422
#define BTSRV_MSG_ID_HFP_RING_INDICATION                   0x0423
#define BTSRV_MSG_ID_HFP_SWITCH_ACTIVE_DEV                 0x0424
#define BTSRV_MSG_ID_AUDIO_TRANSFER                        0x0425
#define BTSRV_MSG_ID_HFP_HF_SYNC_MIC_GAIN                  0x0426
#define BTSRV_MSG_ID_HFP_HF_SYNC_SPEAKER_GAIN              0x0427
#define BTSRV_MSG_ID_HFP_HF_CALL_HOLD_OP                   0x0428
#define BTSRV_MSG_ID_HFP_MIC_VOLUME_CHANGE                 0x0429
#define BTSRV_MSG_ID_HFP_DISCONNECT                        0x042A
#define BTSRV_MSG_ID_HFP_CMD_COMPLETE                      0x042B
#define BTSRV_MSG_ID_HFP_VENDOR_CMD_RSP                    0x042C


#define BTSRV_MSG_ID_HFP_END                               0x04FF  /** The end of message id range for HFP. */
/** BT service HFP AG message id range: 0x0500~0x05FF*/
#define BTSRV_MSG_ID_HFG_BASE                              0x0500  /** The start of message id range for HFP AG. */
#define BTSRV_MSG_ID_HFG_START                             BTSRV_MSG_ID_HFG_BASE  /** 0x0500*/
#define BTSRV_MSG_ID_HFG_STOP                              0x0501
#define BTSRV_MSG_ID_HFG_CONNECTED                         0x0502
#define BTSRV_MSG_ID_HFG_DISCONNECTED                      0x0503
#define BTSRV_MSG_ID_HFG_UPDATE_INDICATOR                  0x0504
#define BTSRV_MSG_ID_HFG_SEND_EVENT                        0x0505
#define BTSRV_MSG_ID_HFG_END                               0x05FF  /** The end of message id range for HFP AG. */
/** BT service SPP message id range: 0x0600~0x06FF*/
#define BTSRV_MSG_ID_SPP_BASE                              0x0600  /** The start of message id range for SPP. */
#define BTSRV_MSG_ID_SPP_START                             BTSRV_MSG_ID_SPP_BASE  /** 0x0600*/
#define BTSRV_MSG_ID_SPP_STOP                              0x0601
#define BTSRV_MSG_ID_SPP_REGISTER                          0x0602
#define BTSRV_MSG_ID_SPP_CONNECT                           0x0603
#define BTSRV_MSG_ID_SPP_DISCONNECT                        0x0604
#define BTSRV_MSG_ID_SPP_CONNECT_FAILED                    0x0605
#define BTSRV_MSG_ID_SPP_CONNECTED                         0x0606
#define BTSRV_MSG_ID_SPP_DISCONNECTED                      0x0607
#define BTSRV_MSG_ID_SPP_END                               0x06FF  /** The end of message id range for SPP. */
/** BT service PBAPC client message id range: 0x0700~0x07FF*/
#define BTSRV_MSG_ID_PBAPC_BASE                            0x0700  /** The start of message id range for PBAPC client. */
#define BTSRV_MSG_ID_PBAPC_CONNECT_FAILED                  BTSRV_MSG_ID_PBAPC_BASE  /** 0x0700*/
#define BTSRV_MSG_ID_PBAPC_CONNECTED                       0x0701
#define BTSRV_MSG_ID_PBAPC_DISCONNECTED                    0x0702
#define BTSRV_MSG_ID_PBAPC_GET_PB_SIZE                     0x0703
#define BTSRV_MSG_ID_PBAPC_GET_PB_SIZE_RESULT              0x0704
#define BTSRV_MSG_ID_PBAPC_GET_PB                          0x0705
#define BTSRV_MSG_ID_PBAPC_ABORT_GET                       0x0706
#define BTSRV_MSG_ID_PBAPC_CONNECT                         0x0707
#define BTSRV_MSG_ID_PBAPC_DISCONNECT                      0x0708
#define BTSRV_MSG_ID_PBAPC_END                             0x07FF  /** The end of message id range for PBAPC client. */
/** BT service HID message id range: 0x0800~0x08FF*/
#define BTSRV_MSG_ID_HID_BASE                              0x0800  /** The start of message id range for HID. */
#define BTSRV_MSG_ID_HID_START                             BTSRV_MSG_ID_HID_BASE  /** 0x0800*/
#define BTSRV_MSG_ID_HID_STOP                              0x0801
#define BTSRV_MSG_ID_HID_CONNECTED                         0x0802
#define BTSRV_MSG_ID_HID_DISCONNECTED                      0x0803
#define BTSRV_MSG_ID_HID_EVENT_CB                          0x0804
#define BTSRV_MSG_ID_HID_REGISTER                          0x0805
#define BTSRV_MSG_ID_HID_CONNECT                           0x0806
#define BTSRV_MSG_ID_HID_DISCONNECT                        0x0807
#define BTSRV_MSG_ID_HID_SEND_CTRL_DATA                    0x0808
#define BTSRV_MSG_ID_HID_SEND_INTR_DATA                    0x0809
#define BTSRV_MSG_ID_HID_SEND_RSP                          0x080A
#define BTSRV_MSG_ID_HID_UNPLUG                            0x080B
#define BTSRV_MSG_ID_HID_END                               0x08FF  /** The end of message id range for HID. */
/** BT service DID message id range: 0x0900~0x09FF*/
#define BTSRV_MSG_ID_DID_BASE                              0x0900  /** The start of message id range for DID. */
#define BTSRV_MSG_ID_DID_REGISTER                          BTSRV_MSG_ID_DID_BASE  /** 0x0900*/
#define BTSRV_MSG_ID_DID_DISCOVER                          0x0901
#define BTSRV_MSG_ID_DID_DISCOVER_COMPLETE                 0x0902
#define BTSRV_MSG_ID_DID_END                               0x09FF  /** The end of message id range for DID. */
/** BT service TWS message id range: 0x0A00~0x0AFF*/
#define BTSRV_MSG_ID_TWS_BASE                              0x0A00  /** The start of message id range for TWS. */
#define BTSRV_MSG_ID_TWS_INIT                              BTSRV_MSG_ID_TWS_BASE  /** 0x0A00*/
#define BTSRV_MSG_ID_TWS_DEINIT                            0x0A01
#define BTSRV_MSG_ID_TWS_VERSION_NEGOTIATE                 0x0A02
#define BTSRV_MSG_ID_TWS_ROLE_NEGOTIATE                    0x0A03
#define BTSRV_MSG_ID_TWS_NEGOTIATE_SET_ROLE                0x0A04
#define BTSRV_MSG_ID_TWS_CONNECTED                         0x0A05
#define BTSRV_MSG_ID_TWS_DISCONNECTED                      0x0A06
#define BTSRV_MSG_ID_TWS_DISCONNECTED_ADDR                 0x0A07
#define BTSRV_MSG_ID_TWS_START_PAIR                        0x0A08
#define BTSRV_MSG_ID_TWS_END_PAIR                          0x0A09
#define BTSRV_MSG_ID_TWS_DISCONNECT                        0x0A0A
#define BTSRV_MSG_ID_TWS_RESTART                           0x0A0B
#define BTSRV_MSG_ID_TWS_PROTOCOL_DATA                     0x0A0C
#define BTSRV_MSG_ID_TWS_EVENT_SYNC                        0x0A0D
#define BTSRV_MSG_ID_TWS_SCO_DATA                          0x0A0E
#define BTSRV_MSG_ID_TWS_DO_SNOOP_CONNECT                  0x0A0F
#define BTSRV_MSG_ID_TWS_DO_SNOOP_DISCONNECT               0x0A10
#define BTSRV_MSG_ID_TWS_SNOOP_CONNECTED                   0x0A11
#define BTSRV_MSG_ID_TWS_SNOOP_DISCONNECTED                0x0A12
#define BTSRV_MSG_ID_TWS_SNOOP_MODE_CHANGE                 0x0A13
#define BTSRV_MSG_ID_TWS_SNOOP_ACTIVE_LINK                 0x0A14
#define BTSRV_MSG_ID_TWS_SYNC_1ST_PKT_CHG                  0x0A15
#define BTSRV_MSG_ID_TWS_SWITCH_SNOOP_LINK                 0x0A16
#define BTSRV_MSG_ID_TWS_SNOOP_SWITCH_COMPLETE             0x0A17
#define BTSRV_MSG_ID_TWS_UPDATE_VISUAL_PAIR                0x0A18
#define BTSRV_MSG_ID_TWS_RSSI_RESULT                       0x0A19
#define BTSRV_MSG_ID_TWS_LINK_QUALITY_RESULT               0x0A1A
#define BTSRV_MSG_ID_TWS_PHONE_ACTIVE_CHANGE               0x0A1B
#define BTSRV_MSG_ID_TWS_SET_STATE                         0x0A1C
#define BTSRV_MSG_ID_TWS_CLEAR_LIST_COMPLETE               0x0A1D
#define BTSRV_MSG_ID_TWS_DISABLE_VISABLE_PAIR_MODE         0x0A1E
#define BTSRV_MSG_ID_TWS_ROLE_CHANGE                       0x0A1F
#define BTSRV_MSG_ID_TWS_END                               0x0AFF  /** The end of message id range for TWS. */
/** BT service MAP Client message id range: 0x0B00~0x0BFF*/
#define BTSRV_MSG_ID_MAPC_BASE                             0x0B00  /** The start of message id range for MAP Client. */
#define BTSRV_MSG_ID_MAPC_CONNECT                          BTSRV_MSG_ID_MAPC_BASE  /** 0x0B00*/
#define BTSRV_MSG_ID_MAPC_DISCONNECT                       0x0B01
#define BTSRV_MSG_ID_MAPC_SET_FOLDER                       0x0B02
#define BTSRV_MSG_ID_MAPC_GET_FOLDERLISTING                0x0B03
#define BTSRV_MSG_ID_MAPC_GET_MESSAGESLISTING              0x0B04
#define BTSRV_MSG_ID_MAPC_GET_MESSAGE                      0x0B05
#define BTSRV_MSG_ID_MAPC_ABORT_GET                        0x0B06
#define BTSRV_MSG_ID_MAPC_CONNECT_FAILED                   0x0B07
#define BTSRV_MSG_ID_MAPC_CONNECTED                        0x0B08
#define BTSRV_MSG_ID_MAPC_DISCONNECTED                     0x0B09
#define BTSRV_MSG_ID_MAPC_END                              0x0BFF  /** The end of message id range for MAP Client. */
/** BT service LE Audio message id range: 0x0C00~0x0CFF*/
#define BTSRV_MSG_ID_LEA_BASE                              0x0C00  /** The start of message id range for LE Audio. */
#define BTSRV_MSG_ID_LEA_START                             BTSRV_MSG_ID_LEA_BASE  /** 0x0C00*/
#define BTSRV_MSG_ID_LEA_STOP                              0x0C01
#define BTSRV_MSG_ID_LEA_EXIT                              0x0C02
#define BTSRV_MSG_ID_LEA_CONNECT                           0x0C03
#define BTSRV_MSG_ID_LEA_PREPARE                           0x0C04
#define BTSRV_MSG_ID_LEA_DISCONNECT                        0x0C05
#define BTSRV_MSG_ID_LEA_CIS_CONNECT                       0x0C06
#define BTSRV_MSG_ID_LEA_CIS_DISCONNECT                    0x0C07
#define BTSRV_MSG_ID_LEA_CIS_RECONNECT                     0x0C08
#define BTSRV_MSG_ID_LEA_PAUSE                             0x0C09
#define BTSRV_MSG_ID_LEA_RESUME                            0x0C0A
#define BTSRV_MSG_ID_LEA_RELAY_CONTROL                     0x0C0B
#define BTSRV_MSG_ID_LEA_ADV_TERMINATE                     0x0C0C
#define BTSRV_MSG_ID_LEA_CREATE_CONNECT                    0x0C0D
#define BTSRV_MSG_ID_LEA_ASCS_CONNECT                      0x0C0E
#define BTSRV_MSG_ID_LEA_ASCS_DISCONNECT                   0x0C0F
#define BTSRV_MSG_ID_LEA_SRV_CAP_INIT                      0x0C10
#define BTSRV_MSG_ID_LEA_STREAM_CONFIG_CODEC               0x0C11
#define BTSRV_MSG_ID_LEA_STREAM_PREFER_QOS                 0x0C12
#define BTSRV_MSG_ID_LEA_STREAM_CONFIG_QOS                 0x0C13
#define BTSRV_MSG_ID_LEA_STREAM_SET_CCID                   0x0C14
#define BTSRV_MSG_ID_LEA_STREAM_ENABLE                     0x0C15
#define BTSRV_MSG_ID_LEA_STREAM_DISBLE                     0x0C16
#define BTSRV_MSG_ID_LEA_STREAM_SET                        0x0C17
#define BTSRV_MSG_ID_LEA_STREAM_START                      0x0C18
#define BTSRV_MSG_ID_LEA_STREAM_STOP                       0x0C19
#define BTSRV_MSG_ID_LEA_STREAM_UPDATE                     0x0C1A
#define BTSRV_MSG_ID_LEA_STREAM_RELEASE                    0x0C1B
#define BTSRV_MSG_ID_LEA_STREAM_DISCONNECT                 0x0C1C
#define BTSRV_MSG_ID_LEA_STREAM_CB_REGISTER                0x0C1D
#define BTSRV_MSG_ID_LEA_STREAM_SET_TWS_SYNC_CB_OFFSET     0x0C1E
#define BTSRV_MSG_ID_LEA_STREAM_SOURCE_SET                 0x0C1F
#define BTSRV_MSG_ID_LEA_STREAM_SYNC_FORWARD               0x0C20
#define BTSRV_MSG_ID_LEA_STREAM_BANDWIDTH_ALLOC            0x0C21
#define BTSRV_MSG_ID_LEA_STREAM_BANDWIDTH_FREE             0x0C22
#define BTSRV_MSG_ID_LEA_STREAM_BIND_QOS                   0x0C23
#define BTSRV_MSG_ID_LEA_STREAM_RELEASED                   0x0C24
#define BTSRV_MSG_ID_LEA_VOLUME_UP                         0x0C25
#define BTSRV_MSG_ID_LEA_VOLUME_DOWN                       0x0C26
#define BTSRV_MSG_ID_LEA_VOLUME_SET                        0x0C27
#define BTSRV_MSG_ID_LEA_VOLUME_MUTE                       0x0C28
#define BTSRV_MSG_ID_LEA_VOLUME_UNMUTE                     0x0C29
#define BTSRV_MSG_ID_LEA_VOLUME_UNMUTE_UP                  0x0C2A
#define BTSRV_MSG_ID_LEA_VOLUME_UNMUTE_DOWN                0x0C2B
#define BTSRV_MSG_ID_LEA_MIC_MUTE                          0x0C2C
#define BTSRV_MSG_ID_LEA_MIC_UNMUTE                        0x0C2D
#define BTSRV_MSG_ID_LEA_MIC_MUTE_DISABLE                  0x0C2E
#define BTSRV_MSG_ID_LEA_MIC_GAIN_SET                      0x0C2F
#define BTSRV_MSG_ID_LEA_MEDIA_PLAY                        0x0C30
#define BTSRV_MSG_ID_LEA_MEDIA_PAUSE                       0x0C31
#define BTSRV_MSG_ID_LEA_MEDIA_STOP                        0x0C32
#define BTSRV_MSG_ID_LEA_MEDIA_FAST_REWIND                 0x0C33
#define BTSRV_MSG_ID_LEA_MEDIA_FAST_FORWARD                0x0C34
#define BTSRV_MSG_ID_LEA_MEDIA_PLAY_PREV                   0x0C35
#define BTSRV_MSG_ID_LEA_MEDIA_PLAY_NEXT                   0x0C36
#define BTSRV_MSG_ID_LEA_MEDIA_GET_MCS_STATE               0x0C37
#define BTSRV_MSG_ID_LEA_SET_PARAM                         0x0C38
#define BTSRV_MSG_ID_LEA_VND_CB_REGISTER                   0x0C39
#define BTSRV_MSG_ID_LEA_KEYS_CLEAR                        0x0C3A
#define BTSRV_MSG_ID_LEA_ADV_CB_REGISTER                   0x0C3B
#define BTSRV_MSG_ID_LEA_CALL_ORIGINATE                    0x0C3C
#define BTSRV_MSG_ID_LEA_CALL_ACCEPT                       0x0C3D
#define BTSRV_MSG_ID_LEA_CALL_HOLD                         0x0C3E
#define BTSRV_MSG_ID_LEA_CALL_RETRIEVE                     0x0C3F
#define BTSRV_MSG_ID_LEA_CALL_TERMINATE                    0x0C40
#define BTSRV_MSG_ID_LEA_BRDCST_SCAN_START                 0x0C41
#define BTSRV_MSG_ID_LEA_BRDCST_SCAN_STOP                  0x0C42
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_CREATE                 0x0C43
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_RECONFIG               0x0C44
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_ENABLE                 0x0C45
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_UPDATE                 0x0C46
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_DISABLE                0x0C47
#define BTSRV_MSG_ID_LEA_BRDCST_SRC_RELEASE                0x0C48
#define BTSRV_MSG_ID_LEA_BRDCST_SNK_SYNC_PA                0x0C49
#define BTSRV_MSG_ID_LEA_BRDCST_SNK_SYNC                   0x0C4A
#define BTSRV_MSG_ID_LEA_BRDCST_SNK_STOP                   0x0C4B
#define BTSRV_MSG_ID_LEA_BRDCST_SNK_DELETE                 0x0C4C
#define BTSRV_MSG_ID_LEA_BRDCST_SNK_RELEASE                0x0C4D
#define BTSRV_MSG_ID_LEA_BRDCST_PAST_SUBSCRIBE             0x0C4E
#define BTSRV_MSG_ID_LEA_BRDCST_PAST_UNSUBSCRIBE           0x0C4F
#define BTSRV_MSG_ID_LEA_BRDCST_PA_SET_INFO_TRANSFER       0x0C50
#define BTSRV_MSG_ID_LEA_BRDCST_SET_TWS_SYNC_CB_OFFSET     0x0C51
#define BTSRV_MSG_ID_LEA_BRDCST_SET_MEDIA_DELAY            0x0C52
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_SCAN_START            0x0C53
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_SCAN_STOP             0x0C54
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_ADD_SRC               0x0C55
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_MOD_SRC               0x0C56
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_REM_SRC               0x0C57
#define BTSRV_MSG_ID_LEA_BRDCST_ASST_SET_CODE              0x0C58
#define BTSRV_MSG_ID_LEA_BRDCST_DELE_XXX                   0x0C59
#define BTSRV_MSG_ID_LEA_BRDCST_ADV_START                  0x0C5A
#define BTSRV_MSG_ID_LEA_BRDCST_ADV_STOP                   0x0C5B
#define BTSRV_MSG_ID_LEA_END                               0x0CFF  /** The end of message id range for LE Audio. */
/** BT service ADV message id range: 0x0D00~0x0DFF*/
#define BTSRV_MSG_ID_LE_ADV_BASE                           0x0D00
#define BTSRV_MSG_ID_LE_ADV_START                          BTSRV_MSG_ID_LE_ADV_BASE
#define BTSRV_MSG_ID_LE_ADV_STOP                           0x0D01
#define BTSRV_MSG_ID_LE_ADV_UPDATE_PARAM                   0x0D02
#define BTSRV_MSG_ID_LE_ADV_DELETE                         0x0D03
#define BTSRV_MSG_ID_LE_ADV_END                            0x0DFF  /** The end of message id range for ADV. */
/** BT service Periodic ADV message id range: 0x0E00~0x0EFF*/
#define BTSRV_MSG_ID_LE_PA_BASE                            0x0E00
#define BTSRV_MSG_ID_LE_PA_START                           BTSRV_MSG_ID_LE_PA_BASE
#define BTSRV_MSG_ID_LE_PA_STOP                            0x0E01
#define BTSRV_MSG_ID_LE_PA_END                             0x0EFF  /** The end of message id range for Periodic ADV. */
/** BT service Periodic ADV sync message id range: 0x0F00~0x0FFF*/
#define BTSRV_MSG_ID_LE_PA_SYNC_BASE                       0x0F00
#define BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_START            BTSRV_MSG_ID_LE_PA_SYNC_BASE
#define BTSRV_MSG_ID_LE_PA_SYNC_DATA_RECV_STOP             0x0F01
#define BTSRV_MSG_ID_LE_PA_SYNC_TERMINATE                  0x0F02
#define BTSRV_MSG_ID_LE_PA_SYNC_EVT_TERMINATE_IND          0x0F03
#define BTSRV_MSG_ID_LE_PA_SYNC_END                        0x0FFF  /** The end of message id range for Periodic ADV sync. */
/** BT service Others misc message id range: 0xFE00~0xFEFF*/
#define BTSRV_MSG_ID_MISC_BASE                             0xFE00  /** The start of message id range for Misc. */
#define BTSRV_MSG_ID_MISC_DUMP_INFO                        BTSRV_MSG_ID_MISC_BASE   /** 0xFE00*/
#define BTSRV_MSG_ID_MISC_UPDATE_QOS                       0xFE01
#define BTSRV_MSG_ID_MISC_END                              0xFEFF  /** The end of message id range for Misc. */
/** BT service test message id range: 0xFF00~0xFFFE*/
#define BTSRV_MSG_ID_TEST_BASE                             0xFF00  /** The start of message id range for Test. */
#define BTSRV_MSG_ID_TEST_SEND_NO_DATA                     BTSRV_MSG_ID_TEST_BASE   /** 0xFF00*/
#define BTSRV_MSG_ID_TEST_SEND_DATA                        0xFF01
#define BTSRV_MSG_ID_TEST_END                              0xFFFE  /** The end of message id range for Test. */
/** BT service invalid id.*/
#define BTSRV_MSG_ID_INVALID                               0xFFFF
typedef uint16_t btsrv_message_id_t;

/** @brief Define the prototype for user to register the bt service message handler. 
 *
 *  @param[in] id bt service message ID define as #btsrv_message_id_t.
 *  @param[in] data recevied message's data buffer.
 *  @param[in] len the lenght of recevied message's data buffer.
 *
 *  @return #bt_status_t.
 */
typedef bt_status_t (*btsrv_message_handler_t)(btsrv_message_id_t id, uint8_t* data, uint8_t len);


/** @brief Register bt service message handler function
 *
 *  Register bt service message handler for user to .
 *
 *  @param[in] module the module for message handler.
  * @param[in] cb message handler structure.
 *
 *  @return #bt_status_t.
 */
bt_status_t btsrv_message_handler_register(btsrv_message_module_t module, btsrv_message_handler_t cb);


/** @brief Allocate bt service message data buffer.
 *
 *  User should allocate data buffer required in #btsrv_message_send().
 *
 *  @param[in] data_len the length for data buffer.
 *
 *  @return pointer value in case of success or NULL in case of error.
 */
uint8_t* btsrv_message_alloc(uint8_t data_len);


/** @brief Free the bt service message data buffer.
 *
 *  User should free message data buffer if send fail in #btsrv_message_send().
 *
 *  @param[in] data data recevied message's data buffer.
 *
 *  @return void.
 */
void btsrv_message_free(uint8_t* data);


/** @brief Send the bt service message.
 *
 *  @param[in] module the received bt service message module.
 *  @param[in] id the bt service message ID.
 *  @param[in] data data buffer to be sent, it should be allocate by #btsrv_message_alloc().
 *  @param[in] len data length of data buffer to sent.
 *
 *  @return #bt_status_t.
 */
bt_status_t btsrv_message_send(btsrv_message_module_t module, btsrv_message_id_t id, uint8_t* data, uint8_t len);

/** @brief Dispatch the received message to the right owner, used by the OS received function.
 *
 *  @param[in] message buffer.
 *
 *  @return #bt_status_t.
 */
bt_status_t btsrv_message_receive_dispatch(void* msg);

#endif /*__BTSRV_MESSAGE_H__*/

