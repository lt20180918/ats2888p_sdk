/*
 * Copyright (c) 2016 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief le audio
 */

#ifndef _LE_AUDIO_APP_H
#define _LE_AUDIO_APP_H

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "leaudio"
#include <zephyr/logging/sys_log.h>
#endif

#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stream.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <audio_policy.h>
#include <volume_manager.h>
#include <media_player.h>
#include <audio_system.h>
#include <property_manager.h>
#include "bt_manager.h"
#include <bt_player_private.h>
#include "soc_dsp.h"

//#include <media_effect.h>

#define ENABLE_BT_DSP_XFER_BYPASS
//#define ENABLE_ANCHOR_POINT_INTR
//#define ENABLE_CAPTURE_APS_ADJUST

#ifdef CLKSRC_FIX_COREPLL
#define LEAUDIO_MEDIA_HIGH_FREQ_MHZ  COREPLL_FIX_FREQ
#else
#define LEAUDIO_MEDIA_HIGH_FREQ_MHZ  96
#endif

#define MAX_RECV_PKT_SIZE  256
#define MAX_SEND_PKT_SIZE  128

#ifdef CONFIG_SOC_SERIES_CUCKOO
#define CONFIG_DUMP_CRC_ERROR_PKT  0 //FIXME
#else
#define CONFIG_DUMP_CRC_ERROR_PKT  0
#endif

#ifdef CONFIG_SOC_SERIES_CUCKOO
#define LEAUDIO_AUDIOPLL_MODE      2 /*0-default,1-integer-N,2-fractional-N*/
#else
#define LEAUDIO_AUDIOPLL_MODE      0 /*0-default,1-integer-N,2-fractional-N*/
#endif

typedef enum
{
	SCENE_LE_MUSIC = 0,
	SCENE_LE_CALL,
}cur_scene_e;

struct leaudio_app_t
{
	struct thread_timer monitor_timer;

	uint16_t mic_mute : 1;

	uint16_t bt_source_started : 1; /* bt audio source started */
	uint16_t adc_to_bt_started : 1;

	uint16_t bt_sink_enabled : 1; /* bt audio sink enabled */
	uint16_t bt_to_dac_started : 1;

	uint16_t capture_player_load : 1;
	uint16_t capture_player_run : 1;

	uint16_t playback_player_load : 1;
	uint16_t playback_player_run : 1;

	/* Audio Sink: BT -> sink_stream -> playback_stream */
	media_player_t *playback_player;
	io_stream_t sink_stream;
	struct bt_audio_chan sink_chan;
	uint16_t sink_audio_handle;

	/* Audio Source: capture_stream -> source_stream -> BT */
	media_player_t *capture_player;
	io_stream_t source_stream;
	struct bt_audio_chan source_chan;
	uint16_t source_audio_handle;

	uint8_t dae_enalbe;
	//uint8_t cfg_dae_data[CFG_SIZE_BT_MUSIC_DAE_AL];
	//uint8_t multidae_enable;
	uint8_t current_scene;
	uint8_t current_dae;
	uint8_t dae_cfg_nums;
	uint8_t set_share_info_flag;
	struct dsp_share_info_s cis_share_info;
	io_stream_t recv_report_stream;
	io_stream_t send_report_stream;
	void * iso_trigger_info_buf;
	uint32_t playback_delay;
	uint32_t cig_sync_delay;
	uint32_t cis_sync_delay;
	uint32_t cis_rx_delay;
	uint8_t cis_m_bn;
	uint8_t cis_m_ft;
	uint8_t cur_scene;

	uint8_t wl_mic_multidae_enable;
	uint8_t wl_mic_current_dae;
	uint8_t wl_mic_dae_cfg_nums;

	//aadt_session_set_t aadt_session_set;
#ifdef CONFIG_TOOL
    struct thread_timer sys_cmd_process_timer;
#endif
};

struct leaudio_app_t *leaudio_get_app(void);

void leaudio_bt_event_proc(struct app_msg *msg);
void leaudio_media_event_proc(struct app_msg *msg);
void leaudio_volume_set(int vol, bool set_to_bt);


void leaudio_update_dae(void);
void leaudio_multi_dae_adjust(uint8_t dae_index);
void leaudio_wl_mic_multi_dae_adjust(uint8_t dae_index, void *cfg_wl_mic_dae_data);

int leaudio_init_capture(void);
int leaudio_start_capture(void);
int leaudio_stop_capture(void);
int leaudio_exit_capture(void);
int leaudio_init_playback(void);
int leaudio_start_playback(void);
int leaudio_stop_playback(void);
int leaudio_pre_stop_playback(void);
int leaudio_fadeout_playback(void);
int leaudio_exit_playback(void);

void leaudio_set_share_info(bool enable, bool update);

void leaudio_switch_mic_mute(void);

enum CFG_TYPE_LC3_MUSIC_2CH_BITRATE
{
    LC3_BITRATE_MUSIC_2CH_192KBPS = 0,  // 192kbps
    LC3_BITRATE_MUSIC_2CH_184KBPS,     	// 184kbps
	LC3_BITRATE_MUSIC_2CH_176KBPS,     	// 176kbps
	LC3_BITRATE_MUSIC_2CH_160KBPS,     	// 160kbps
	LC3_BITRATE_MUSIC_2CH_158KBPS,     	// 158kbps
	LC3_BITRATE_MUSIC_2CH_COUNT,		// 数目
};

enum CFG_TYPE_LC3_MUSIC_1CH_BITRATE
{
	LC3_BITRATE_MUSIC_1CH_96KBPS = 0,   // 96kbps
	LC3_BITRATE_MUSIC_1CH_80KBPS,   	// 80kbps
	LC3_BITRATE_MUSIC_1CH_78KBPS,     	// 78kbps
	LC3_BITRATE_MUSIC_1CH_COUNT,		// 数目
};

enum CFG_TYPE_LC3_CALL_1CH_BITRATE
{
	LC3_BITRATE_CALL_1CH_80KBPS = 0,    // 80kbps
	LC3_BITRATE_CALL_1CH_78KBPS,     	// 78kbps
	LC3_BITRATE_CALL_1CH_64KBPS,     	// 64kbps
	LC3_BITRATE_CALL_1CH_48KBPS,     	// 48kbps
	LC3_BITRATE_CALL_1CH_32KBPS,     	// 32kbps
	LC3_BITRATE_CALL_1CH_COUNT,			// 数目
};


/* profile datas */

/*unit is 0.1MHz*/
/*dimensional-1: lc3 interval, [0] 10ms, [1] 7.5ms*/
/*dimensional-2: lc3 bit width, [0] 16bits, [1] 24bits*/
/*dimensional-3: lc3 samplerate, [0] 48khz, [1] 32khz, [2] 24khz, [3] 16khz*/

/*dimensional-4: lc3 bitrate, [0] 192kbps, [1] 184kbps, [2] 176kbps, [3] 160kbps, [4] 158kbps*/
extern const uint16_t lc3_decode_run_mhz_dsp_music_2ch[2][2][1][LC3_BITRATE_MUSIC_2CH_COUNT];
/*dimensional-4: lc3 bitrate, [0] 80kbps, [1] 78kbps*/
extern const uint16_t lc3_decode_run_mhz_dsp_music_1ch[2][2][1][LC3_BITRATE_MUSIC_1CH_COUNT];
/*dimensional-4: lc3 bitrate, [0] 80kbps, [1] 78kbps, [2] 64kbps, [3] 48kbps, [4] 32kbps*/
extern const uint16_t lc3_decode_run_mhz_dsp_call_1ch[2][2][4][LC3_BITRATE_CALL_1CH_COUNT];
extern const uint16_t lc3_encode_run_mhz_dsp_call_1ch[2][2][4][LC3_BITRATE_CALL_1CH_COUNT];

/*unit is 0.1MHz*/
/*dimensional-1: lc3 samplerate, [0] 48khz, [1] 32khz, [2] 24khz, [3] 16khz*/
extern const uint16_t postdae_run_mhz_dsp_music_2ch[4];
extern const uint16_t postdae_run_mhz_dsp_music_1ch[4];
extern const uint16_t postdae_run_mhz_dsp_call_1ch[4];
extern const uint16_t predae_run_mhz_dsp_call_1ch[4];
/*dimensional-1: lc3 interval, [0] 10ms, [1] 7.5ms*/
/*dimensional-2: lc3 samplerate, [0] 48khz, [1] 32khz, [2] 24khz, [3] 16khz*/
extern const uint16_t preaec_dual_mic_run_mhz_dsp_call_1ch[2][4];
extern const uint16_t preaec_single_mic_run_mhz_dsp_call_1ch[2][4];

extern const uint16_t playback_system_run_mhz;
extern const uint16_t capture_system_run_mhz;


#endif /* _LE_AUDIO_APP_H */
