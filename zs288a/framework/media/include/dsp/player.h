
#ifndef SRC_APPLICATION_DSP_CMD_PLAYER_H_
#define SRC_APPLICATION_DSP_CMD_PLAYER_H_

#include <stdint.h>
#include <acts_ringbuf.h>
#include <dsp/dsp_hal_decoder.h>
#include <dsp/app_cmd.h>

typedef enum {
    DSP_PLAYER_ERR_OK,
    DSP_PLAYER_ERR_NO_DATA,
    DSP_PLAYER_ERR_DATA_FULL,
} dsp_player_err_e;

enum {
    DSP_CMD_PLAYER_OPEN = DSP_CMD_PLAYER,
    DSP_CMD_PLAYER_PREPARE, // 1
	DSP_CMD_PLAYER_START, // 2
    DSP_CMD_PLAYER_STOP, // 3
    DSP_CMD_PLAYER_CLOSE, // 4
    DSP_CMD_PLAYER_SET_DECODER_PARAM, // 5, struct decoder_dspfunc_params
    DSP_CMD_PLAYER_SET_NAV_PARAM, // 6, media_nav_param_t
    DSP_CMD_PLAYER_SET_STREAM_END, // 7
    DSP_CMD_PLAYER_FADE_IN, // 8, command->sub_cmd
    DSP_CMD_PLAYER_FADE_OUT, // 9, command->sub_cmd
    DSP_CMD_PLAYER_SET_VOLUME, // A, dsp_playback_vol_t
    DSP_CMD_PLAYER_PAUSE, // B
    DSP_CMD_PLAYER_RESUME, // C
    DSP_CMD_PLAYER_SEEK, // D
    DSP_CMD_PLAYER_SET_DAE, // E
    DSP_CMD_PLAYER_SET_PLAYTIME, // F
    DSP_CMD_PLAYER_SET_DEBUG_DUMP, // 10, struct decoder_dspfunc_debug
    DSP_CMD_PLAYER_SET_URGENT_FADE_TIME, // 11, command->sub_cmd
    DSP_CMD_PLAYER_SET_USER_EQ, // 12, user_eq_para_t*
    DSP_CMD_PLAYER_SET_DYNAMIC_EQ, // 13, user_deq_para_t
    DSP_CMD_PLAYER_PSH_ENABLE, // 14, command->sub_cmd
    DSP_CMD_PLAYER_SET_PSH_LEVEL, // 15, command->sub_cmd, 5 ~ -5
	DSP_CMD_PLAYER_SET_PHASE_DEGREE, // 16, command->sub_cmd, 0 ~ 360
	DSP_CMD_PLAYER_GET_DAE_SUPPORT_MODULES, //17
	DSP_CMD_PLAYER_SET_DAE_UPDATE_FLOW, //18
	DSP_CMD_PLAYER_SET_DAE_USR_PARAM, //19
	DSP_CMD_PLAYER_GET_DAE_USR_PARAM, //1A
};

typedef struct {
    int32_t vol;
    int32_t vol_after_dae;
} dsp_playback_vol_t;

/* energy function parameters */
struct energy_dspfunc_params{
	RINGBUF_TYPE energy_buf;
};

typedef struct {
    struct decoder_data dec_data;
    struct decoder_dspfunc_info decoder_info;

    uint32_t sample_cnt_player; //播放器已经播放出去的样点数
    uint32_t cycles_player; //计算sample_cnt_player时的timer cycle数，用于mcu端计算实时的播放样点数
    uint16_t sample_cnt_ver:2;
    uint16_t sample_cnt_valid:1;

    uint16_t prepare:1;
    uint16_t start:1;
    uint16_t decoder_start:1;
    uint16_t player_mix:1;
    uint16_t err_code:2; //dsp_player_err_e
    uint16_t lost_cnt:7;
    int16_t sample_fix;

    int16_t aps_level; //ppm
    int16_t reserved_1;

    struct energy_dspfunc_params energy;
    uint32_t asrc_cache_len;

    int32_t pcm_det[4];
    uint32_t reserved_2[3];
} app_player_t;

#endif /* SRC_APPLICATION_DSP_CMD_PLAYER_H_ */
