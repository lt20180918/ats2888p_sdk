/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt controller and dsp xfer bypass define
 */

#ifndef __MEDIA_BT_DSP_XFER_H__
#define __MEDIA_BT_DSP_XFER_H__

#include <os_common_api.h>
#include <msg_manager.h>
#include <stream.h>
#include <thread_timer.h>
#include <arithmetic.h>
#include <media_type.h>


typedef enum dsp_share_type_e {
    DSP_PASSTHROUGH_CIS = 0,
    DSP_PASSTHROUGH_BIS_BROADCAST,
    DSP_PASSTHROUGH_BIS_SYNC,
    DSP_PASSTHROUGH_SCO
} DSP_SHARE_TYPE_E;

typedef enum iso_rx_status_e {
    ISO_RECV_CORRECT = 0, /* receive correct */
    ISO_RECV_CRC_ERR,/* crc error */ 
    ISO_RECV_NO_PKT, /* no pkt */
    ISO_RECV_EMPTY_PKT, /* empty pkt, peer no data to local */
    ISO_RECV_NULL_PKT, /* null pkt, local will continue rx until flush or recv data pkt success */
    ISO_RECV_SCHEDULER, /* miss pkt due to scheduler conflict */
    ISO_RECV_OLD_PKT, /* recv old packet due to peer can't recv our ack pkt */
} ISO_RX_STATUS_E;

typedef enum iso_tx_type_e {
    ISO_SEND_DATA = 0, /* tx data packet */
    ISO_SEND_EMPTY, /* tx empty packet */
    ISO_SEND_NULL, /* tx null packet, send when dsp data not ready */
    ISO_SEND_SCHEDULER, /* miss tx due to scheduler conflict */
    ISO_SEND_DISALLOW, /* slave can't send packet when its sync miss */
    ISO_SEND_DATA_RETRAN, /* data packet retransmission */
    ISO_SEND_EMPTY_RETRAN, /* empty packet retransmission */
} ISO_TX_TYPE_E;

typedef enum iso_tx_rst_e {
    ISO_SEND_RST_NAK = 0, /* recv nak */
    ISO_SEND_RST_ACK, /* recv ack */
    ISO_SEND_RST_FLUSH, /* flush ack */
    ISO_SEND_RST_MISS, /* recv ack pkt miss */
    ISO_SEND_RST_SCHEDULER, /* miss recv ack due to scheduler conflict */
} ISO_TX_RST_E;


typedef struct rx_rpt_info_s {
    uint8_t rx_status : 3; /* current rx status, define by ISO_RX_STATUS_E */
    uint8_t rsv : 5; /* reserve for future use */
} RX_RPT_INFO_S;

typedef struct dsp_iso_rx_rpt_s {
    uint16_t data_hdl; /* the connection handle of data packet */
    uint16_t seq_no; /* packet sequence number generate by controller */

    uint32_t anchor_point_us; /* bt clock of iso interval anchor point when packet report */

    uint32_t recv_offset_us; /* timestamp relative to iso interval anchor point */

    uint8_t pow_size; /* packet size, the size of "DSP_ISO_RX_RPT_S + link_max_rtn * RX_RPT_INFO_S + padding */
    uint8_t recv_rtn; /* retransmission index when received the pkt */
    uint8_t iso_interval_delay; /* FT > 1 valid, 0 for no delay, 1 for delay 1 iso interval */
    uint8_t rfu_byte;

    RX_RPT_INFO_S rx_rpt_info[0]; /* the valid numbers of rx_rpt_info is define by recv_rtn */
} DSP_ISO_RX_RPT_S;


typedef struct tx_rpt_info_s {
    uint8_t status : 3; /* current tx status, define by ISO_TX_TYPE_E */
    uint8_t result : 3; /* current tx result, define by ISO_TX_RST_E */
    uint8_t rsv : 2; /* reserve for future use */
} TX_RPT_INFO_S;

typedef struct dsp_iso_tx_rpt_s {
    uint16_t data_hdl; /* the connection handle of data packet */
    uint16_t seq_no; /* packet sequence number generate by dsp */

    uint32_t anchor_point_us; /* bt clock of iso interval anchor point */

    uint32_t send_offset_us; /* timestamp relative to iso interval anchor point */

    uint8_t pow_size; /* packet size, the size of "DSP_ISO_TX_RPT_S + link_max_rtn * TX_RPT_INFO_S + padding */
    uint8_t send_rtn; /* retransmission index when sent the pkt */
    uint16_t rfu_byte;

    TX_RPT_INFO_S tx_rpt_info[0]; /* the valid numbers of tx_rpt_info is define by send_rtn */
} DSP_ISO_TX_RPT_S;

typedef struct dsp_iso_trigger_info_s {
	uint16_t data_hdl; /* the connection handle of data packet */
	uint16_t evt_no; /* iso current anchor point event number */
    uint32_t bt_timestamp_us; /* current bt clock when info tirgger */
    int32_t  offset_of_anchor_point; /* offset from trigger to the anchor point of evt_no */
    uint32_t reserved[5];
} DSP_ISO_TRIGGER_INFO_S;

typedef struct dsp_share_info_s {
    struct acts_ringbuf *recvbuf;            /* bt -> dsp */
                                             /* format: DSP_PKT_HDR_S + raw data + padding (to recv_pkt_size) */
    struct acts_ringbuf *sendbuf;            /* dsp -> bt, format: DSP_PKT_HDR_S + raw data + padding (to pow_size) */
    union {
        struct acts_ringbuf *recv_report_buf;       /* bt -> dsp, element is DSP_ISO_RX_RPT_S */
        DSP_ISO_TRIGGER_INFO_S *recv_trigger_info;  /* bt -> dsp */
    };
    struct acts_ringbuf *send_report_buf;    /* bt -> dsp, element is DSP_ISO_TX_RPT_S */
} DSP_SHARE_INFO_S;


typedef struct iso_cfg_s {
    uint16_t iso_handle; /* indicate which iso link will be config */
	uint16_t recv_pkt_size; /* define rx packet size, shall be bigger than "DSP_PKT_HDR_S + max raw data" */

    uint8_t recv_rpt_size; /* define rx report size, shall be bigger than "DSP_ISO_RX_RPT_S + num_max_rtn * RX_RPT_INFO_S" */
    uint8_t send_rpt_size; /* define tx report size, shall be bigger than "DSP_ISO_TX_RPT_S + num_max_rtn * TX_RPT_INFO_S" */

    uint8_t recv_pkt_intr_enable : 1; /* generate btcpu to dsp interrupt when send rx packet to dsp for 1, else for 0 */
	uint8_t send_rpt_intr_enable : 1; /* generate btcpu to dsp interrupt when send report to dsp for 1, else for 0 */
    uint8_t recv_pkt_bypass : 1; /* bypass send recv packet to dsp for 1, else for 0 */
    uint8_t send_pkt_bypass : 1; /* bypass fetch packet from dsp for 1, else for 0 */
    uint8_t recv_pkt_rpt_enable : 1; /* enable controller generate recv packet result report for 1, close for 0 */
    uint8_t send_pkt_rpt_enable : 1; /* enable controller generate send packet result report for 1, close for 0 */
    uint8_t anchor_point_intr_enable : 1; /* generate btcpu to dsp interrupt at just anchor point */
} ISO_CFG_S;

typedef struct dsp_share_cfg_s {
    DSP_SHARE_INFO_S iso_share_inf;
    
    uint8_t enable; /* 1: enable, DSP_SHARE_INFO_S shall be valid; 0: disable */
    uint8_t share_type; /* define by DSP_SHARE_TYPE_E */
    uint8_t num_handles; /* the number of iso_link_cfg contained in current */

    ISO_CFG_S iso_link_cfg[2]; /*FIXME?*/
} DSP_SHARE_CFG_S;


typedef struct dsp_pkt_hdr_s {
    uint16_t data_hdl; /* the connection handle of data packet */
    uint16_t pow_size; /* packet size, the size of "DSP_PKT_HDR_S + raw data + padding */

    uint16_t seq_no; /* packet sequence number generate by dsp or controller */
    uint8_t data_len; /* raw data length */
union {
    uint8_t rfu_byte;
    struct {
        uint8_t recv_pkt_status : 2; /* valid @ bt -> dsp; 0~3 meaning reference to ISO_RX_STATUS_E */
        uint8_t recv_temp_flag : 1; /* valid @ bt -> dsp; when bt sent crc error data to dsp befor recv current sequence packet finish, bt will set this bit */
        uint8_t rsv : 5;
    } rx_field;
};
} DSP_PKT_HDR_S;


#endif /* __MEDIA_BT_DSP_XFER_H__ */
