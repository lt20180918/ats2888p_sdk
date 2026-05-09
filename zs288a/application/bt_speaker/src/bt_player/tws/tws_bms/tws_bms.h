/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bms media
 */

#ifndef _BMS_MEDIA_H_
#define _BMS_MEDIA_H_

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "tws_bms"
#include <zephyr/logging/log.h>
#endif

#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <stream.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <volume_manager.h>
#include <media_player.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <bt_player_private.h>
#include "broadcast.h"



#define BROADCAST_ISO_INTERVAL_7_5MS   6
#define BROADCAST_ISO_INTERVAL_10MS    8
#define BROADCAST_ISO_INTERVAL_15MS    12
#define BROADCAST_ISO_INTERVAL_20MS    16
#define BROADCAST_ISO_INTERVAL_30MS    24
#define BROADCAST_DEFAULT_ISO_INTERVAL BROADCAST_ISO_INTERVAL_20MS


#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
#define BMS_ISO_INTERVAL BROADCAST_ISO_INTERVAL_7_5MS
#define BMS_STREAM_TYPE (AUDIO_STREAM_TWS_MIC)
#else
#define BMS_ISO_INTERVAL BROADCAST_ISO_INTERVAL_20MS
#define BMS_STREAM_TYPE (AUDIO_STREAM_TWS)
#endif


#if  (BMS_ISO_INTERVAL == BROADCAST_ISO_INTERVAL_7_5MS)
/* 96kbp 2ch 7.5ms iso_interval */
#define TWS_BROADCAST_NUM_BIS 1
#define TWS_BROADCAST_KBPS	192
#define TWS_BROADCAST_SDU	180
#define TWS_BROADCAST_OCTETS	90
#define TWS_BROADCAST_CH	2
#define TWS_BROADCAST_ISO_INTERVAL	6
#define TWS_BROADCAST_SDU_INTERVAL	7500
#define TWS_BROADCAST_PDU	180
#define TWS_BROADCAST_NSE	3
#define TWS_BROADCAST_BN	1
#define TWS_BROADCAST_IRC	3
#define TWS_BROADCAST_PTO	0
#define TWS_BROADCAST_LAT	8
#define TWS_BROADCAST_DURATION	BT_FRAME_DURATION_7_5MS
#define TWS_PA_INTERVAL	72	// 90ms

#define TWS_BROADCAST_PACKING BT_AUDIO_PACKING_SEQUENTIAL

#elif (BMS_ISO_INTERVAL == BROADCAST_ISO_INTERVAL_20MS)
/* 80kbp 1ch 20ms iso_interval */
#define TWS_BROADCAST_NUM_BIS  1
#define TWS_BROADCAST_KBPS	80
#define TWS_BROADCAST_SDU	100
#define TWS_BROADCAST_OCTETS	100
#define TWS_BROADCAST_CH	1
#define TWS_BROADCAST_ISO_INTERVAL	16
#define TWS_BROADCAST_SDU_INTERVAL	10000
#define TWS_BROADCAST_PDU	100
#define TWS_BROADCAST_NSE	8
#define TWS_BROADCAST_BN	2
#define TWS_BROADCAST_IRC	4
#define TWS_BROADCAST_PTO	0
#define TWS_BROADCAST_LAT	20
#define TWS_BROADCAST_DURATION	BT_FRAME_DURATION_10MS
#define TWS_PA_INTERVAL	80	// 100ms
#define TWS_BROADCAST_PACKING BT_AUDIO_PACKING_INTERLEAVED

#endif/*CONFIG_BT_PAWR_BIS_SHARED_PA*/



#define TWS_NUM_OF_BROAD_CHAN TWS_BROADCAST_NUM_BIS

#define TWS_BROADCAST_TRANSMIT_NUMBER (TWS_BROADCAST_NSE/TWS_BROADCAST_BN)


typedef struct bms {
#if 1
	uint16_t capture_player_load : 1;
	uint16_t capture_player_run : 1;

	uint16_t restart : 1;

	uint16_t tx_start : 1;
	uint16_t tx_sync_start : 1;

	uint16_t broadcast_source_enabled : 1;

	uint16_t encryption : 1;
	uint8_t broadcast_retransmit_number;

	media_player_t *capture_player;
	io_stream_t stream;
	io_stream_t input_stream;
	struct bt_broadcast_chan broad_chan[TWS_NUM_OF_BROAD_CHAN];
	struct bt_broadcast_chan *chan;
	uint8_t num_of_broad_chan;	

	uint8_t broadcast_code[16];
	struct bt_broadcast_qos* qos;

	uint8_t set_share_info_flag;
	struct dsp_share_info_s bis_share_info;
	io_stream_t recv_report_stream;
	io_stream_t send_report_stream;
	uint16_t audio_handle[TWS_NUM_OF_BROAD_CHAN];
#endif
}bms_t;

bms_t *bms_get_info(void);

int tws_bms_source_inited(void);
int bms_source_init(void);
int bms_source_exit(void);
int bms_init_capture(void);
int bms_start_capture(void);
int bms_stop_capture(void);
int bms_exit_capture(void);

int bms_handle_source_config(struct bt_braodcast_configured *rep);
int bms_handle_source_enable(struct bt_broadcast_report *rep);
int bms_handle_source_disable(struct bt_broadcast_report *rep);
int bms_handle_source_release(struct bt_broadcast_report *rep);

#endif				/* _BMS_MEDIA_H_ */
