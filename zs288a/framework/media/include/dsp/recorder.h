
#ifndef SRC_APPLICATION_DSP_CMD_RECORDER_H_
#define SRC_APPLICATION_DSP_CMD_RECORDER_H_

#include <stdint.h>
#include <acts_ringbuf.h>
#include <dsp/dsp_hal_encoder.h>
#include <dsp/app_cmd.h>

enum {
    DSP_CMD_RECORDER_OPEN = DSP_CMD_RECORDER,
    DSP_CMD_RECORDER_PREPARE,
	DSP_CMD_RECORDER_START,
    DSP_CMD_RECORDER_STOP,
    DSP_CMD_RECORDER_CLOSE,
    DSP_CMD_RECORDER_SET_ENCODE_PARAM, //struct encoder_dspfunc_params
    DSP_CMD_RECORDER_SET_NAV_PARAM, //struct encoder_dspfunc_nav_params
    DSP_CMD_RECORDER_SET_MIC_MUTE, //sub_cmd
    DSP_CMD_RECORDER_SET_DEBUG_DUMP, //struct encoder_dspfunc_debug
    DSP_CMD_RECORDER_SET_MIC_VOL, //dsp_vol_t
    DSP_CMD_RECORDER_FADE_IN, // command->sub_cmd
    DSP_CMD_RECORDER_FADE_OUT, // command->sub_cmd
};


typedef struct {
    struct encoder_data rec_data;
    struct encoder_dspfunc_info encoder_info;
    uint16_t data_lost;
    uint16_t prepare:1;
    uint16_t start:1;
    uint16_t mix_start:1;
    uint16_t mic_volume_pending:1;
    uint16_t reserved_1:12;
    int32_t mic_volume;

    uint32_t reserved_2[1];
} app_recorder_t;

#endif /* SRC_APPLICATION_DSP_CMD_RECORDER_H_ */
