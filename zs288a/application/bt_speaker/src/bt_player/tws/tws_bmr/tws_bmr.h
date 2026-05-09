/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _BMR_APP_H
#define _BMR_APP_H

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "tws_bmr"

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
#include <audio_record.h>
#include <bt_player_private.h>

#ifdef CONFIG_PROPERTY
#include <property_manager.h>
#endif

#include "broadcast.h"

#include "soc_dsp.h"

#define ENABLE_BT_DSP_XFER_BYPASS

#define BMR_NUM_OF_BROAD_CHAN 2


#ifdef  CONFIG_BT_PAWR_BIS_SHARED_PA
#define BMR_STREAM_TYPE (AUDIO_STREAM_TWS_MIC)
#else
#define BMR_STREAM_TYPE (AUDIO_STREAM_TWS)
#endif

enum {
	/* bt play key message */
	MSG_BMR_PLAY_VOLUP = MSG_APP_MESSAGE_START,
	MSG_BMR_PLAY_VOLDOWN,
	MSG_BMR_PLAY_APP_EXIT,
};



struct bmr_broad_dev {
	uint32_t handle;

	sys_snode_t node;
};


struct tws_bmr_app_t {
	uint8_t player_load : 1;
	uint8_t player_run : 1;

	uint8_t rx_start : 1;

	uint8_t broadcast_sink_enabled : 1;

	uint8_t encryption : 1;

	uint8_t effect_type;
	/*
	 * playback of BIS: I2S_IN -> DSP -> BIS
	 */
	media_player_t *player;
	io_stream_t stream;
	struct bt_broadcast_chan broad_chan[BMR_NUM_OF_BROAD_CHAN];
	uint8_t num_of_broad_chan;

	sys_slist_t broad_dev_list;

	uint8_t broadcast_code[16];

	struct bt_broadcast_chan *chan;
	
	uint16_t sink_audio_handle[BMR_NUM_OF_BROAD_CHAN];

	uint8_t set_share_info_flag;
	struct dsp_share_info_s bis_share_info;
	io_stream_t recv_report_stream;
	io_stream_t send_report_stream;
};

struct tws_bmr_app_t *tws_bmr_get_app(void);

void tws_bmr_bt_event_proc(struct app_msg *msg);

void bmr_input_event_proc(struct app_msg *msg);
void tws_bmr_media_event_proc(struct app_msg *msg);

int tws_bmr_init_playback(void);
int tws_bmr_start_playback(void);
int tws_bmr_stop_playback(void);
int tws_bmr_exit_playback(void);

int bmr_sink_init(void);


#endif  /* _BMR_APP_H */

