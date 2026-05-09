/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _AURACAST_BMS_APP_H
#define _AURACAST_BMS_APP_H

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "auracast_bms"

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
#include "../auracast.h"


#define AURACAST_ISO_INTERVAL_7_5MS   6
#define AURACAST_ISO_INTERVAL_10MS    8
#define AURACAST_ISO_INTERVAL_15MS    12
#define AURACAST_ISO_INTERVAL_20MS    16
#define AURACAST_ISO_INTERVAL_30MS    24


#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
#define AURACAST_ISO_INTERVAL AURACAST_ISO_INTERVAL_7_5MS
#define AURACAST_BMS_STREAM_TYPE (AUDIO_STREAM_AURACAST_MIC)
#else
#define AURACAST_ISO_INTERVAL AURACAST_ISO_INTERVAL_20MS
#define AURACAST_BMS_STREAM_TYPE (AUDIO_STREAM_AURACAST)
#endif




#if  (AURACAST_ISO_INTERVAL == AURACAST_ISO_INTERVAL_7_5MS)
/* 96kbp 2ch 7.5ms iso_interval */
#define BROADCAST_NUM_BIS  1
#define BROADCAST_KBPS	192
#define BROADCAST_SDU	180
#define BROADCAST_OCTETS	90
#define BROADCAST_CH	2
#define BROADCAST_ISO_INTERVAL	6
#define BROADCAST_SDU_INTERVAL	7500
#define BROADCAST_PDU	180
#define BROADCAST_NSE	3
#define BROADCAST_BN	1
#define BROADCAST_IRC	3
#define BROADCAST_PTO	0
#define BROADCAST_LAT	8
#define BROADCAST_DURATION	BT_FRAME_DURATION_7_5MS
#define BROADCAST_PA_INTERVAL	72	// 90ms

#define BROADCAST_PACKING BT_AUDIO_PACKING_SEQUENTIAL
#elif (AURACAST_ISO_INTERVAL == AURACAST_ISO_INTERVAL_20MS)
/* 80kbp 1ch 20ms iso_interval */
#define BROADCAST_NUM_BIS  2
#define BROADCAST_KBPS	80
#define BROADCAST_SDU	100
#define BROADCAST_OCTETS	100
#define BROADCAST_CH	1
#define BROADCAST_ISO_INTERVAL	16
#define BROADCAST_SDU_INTERVAL	10000
#define BROADCAST_PDU	100
#define BROADCAST_NSE	8
#define BROADCAST_BN	2
#define BROADCAST_IRC	4
#define BROADCAST_PTO	0
#define BROADCAST_LAT	20
#define BROADCAST_DURATION	BT_FRAME_DURATION_10MS
#define BROADCAST_PA_INTERVAL	80	// 100ms

#define BROADCAST_PACKING BT_AUDIO_PACKING_INTERLEAVED
#endif/*CONFIG_BT_PAWR_BIS_SHARED_PA*/


#define BROADCAST_NUM_OF_BROAD_CHAN BROADCAST_NUM_BIS

#define BROADCAST_TRANSMIT_NUMBER (BROADCAST_NSE/BROADCAST_BN)




typedef struct auracast_bms {

	uint16_t capture_player_load : 1;
	uint16_t capture_player_run : 1;

	uint16_t restart : 1;

	uint16_t tx_start : 1;
	uint16_t tx_sync_start : 1;

	uint16_t broadcast_source_enabled : 1;

	uint16_t encryption : 1;
	uint8_t broadcast_retransmit_number;

	/*
	 * capture of BIS: BIS -> DSP -> DAC
	 */
	media_player_t *capture_player;
	io_stream_t stream;
	io_stream_t input_stream;
	struct bt_broadcast_chan broad_chan[BROADCAST_NUM_OF_BROAD_CHAN];
	struct bt_broadcast_chan *chan;
	uint8_t num_of_broad_chan;	

	uint8_t broadcast_code[16];
	struct bt_broadcast_qos* qos;

    uint8_t set_share_info_flag;
	struct dsp_share_info_s bis_share_info;
    io_stream_t recv_report_stream;
	io_stream_t send_report_stream;
	uint16_t audio_handle[BROADCAST_NUM_OF_BROAD_CHAN];
        struct thread_timer delay_start_bms_timer;

}auracast_bms_t;

auracast_bms_t *auracast_bms_get_info(void);

//int auracast_bms_source_init(void);
//int auracast_bms_source_exit(void);

int auracast_bms_init_capture(void);
int auracast_bms_start_capture(void);
int auracast_bms_stop_capture(void);
int auracast_bms_exit_capture(void);

int auracast_bms_handle_source_config(struct bt_braodcast_configured *rep);
int auracast_bms_handle_source_enable(struct bt_broadcast_report *rep);
int auracast_bms_handle_source_disable(struct bt_broadcast_report *rep);
int auracast_bms_handle_source_release(struct bt_broadcast_report *rep);

#endif  /* _AURACAST_BMS_APP_H */

