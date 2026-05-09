
#ifndef SRC_APPLICATION_DSP_CMD_LIVE_PLAYER_H_
#define SRC_APPLICATION_DSP_CMD_LIVE_PLAYER_H_

#include <stdint.h>
#include <acts_ringbuf.h>
#include <dsp/dsp_hal_decoder.h>
#include <dsp/app_cmd.h>


enum {
    DSP_CMD_LIVE_PLAYER_OPEN = DSP_CMD_LIVE_PLAYER,
    DSP_CMD_LIVE_PLAYER_PREPARE, // 1
	DSP_CMD_LIVE_PLAYER_START, // 2
    DSP_CMD_LIVE_PLAYER_STOP, // 3
    DSP_CMD_LIVE_PLAYER_CLOSE, // 4
    DSP_CMD_LIVE_PLAYER_SET_DECODER_PARAM, // 5, struct decoder_dspfunc_params
    DSP_CMD_LIVE_PLAYER_FADE_IN, // 6, command->sub_cmd
    DSP_CMD_LIVE_PLAYER_FADE_OUT, // 7, command->sub_cmd
    DSP_CMD_LIVE_PLAYER_SET_VOLUME, // 8, dsp_playback_vol_t
    DSP_CMD_LIVE_PLAYER_SET_URGENT_FADE_TIME, // 9, command->sub_cmd
};

typedef struct {
    struct acts_ringbuf *inbuf;
    struct acts_ringbuf outbuf;
    uint16_t data_lost;
    uint16_t prepare:1;
    uint16_t start:1;
    uint16_t sample_bits:6;
    uint16_t err_code:2; //dsp_player_err_e
    uint16_t opened:1;
    uint16_t reserved_1:5;
    uint16_t reserved_2;

    int16_t aps_level; //ppm
    //uint32_t max_buffer_time;
    //uint32_t mcu_read_time;

    uint32_t reserved_3[1];
} app_live_player_t;

#endif /* SRC_APPLICATION_DSP_CMD_LIVE_PLAYER_H_ */
