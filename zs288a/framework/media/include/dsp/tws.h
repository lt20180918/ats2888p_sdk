
#ifndef SRC_APPLICATION_DSP_CMD_TWS_H_
#define SRC_APPLICATION_DSP_CMD_TWS_H_

#include <stdint.h>
#include <dsp/dsp_hal_encoder.h>
#include <dsp/app_cmd.h>

enum {
    DSP_CMD_TWS_OPEN = DSP_CMD_TWS,
    DSP_CMD_TWS_PREPARE,
	DSP_CMD_TWS_START,
    DSP_CMD_TWS_STOP,
    DSP_CMD_TWS_CLOSE,
    DSP_CMD_TWS_SET_ENCODE_PARAM, //struct encoder_dspfunc_params
    DSP_CMD_TWS_SET_NAV_PARAM, //struct encoder_dspfunc_nav_params
    DSP_CMD_TWS_SET_MIC_MUTE, //sub_cmd
    DSP_CMD_TWS_SET_DEBUG_DUMP, //struct encoder_dspfunc_debug
};


typedef struct {
    struct encoder_data rec_data;
    struct encoder_dspfunc_info encoder_info;
    uint16_t data_lost;
    uint16_t prepare:1;
    uint16_t start:1;
    uint16_t channels:4;
    uint16_t stream_type:4;
    uint16_t reserved_1:6;

    uint32_t reserved_2[1];
} app_tws_t;



#endif /* SRC_APPLICATION_DSP_CMD_TWS_H_ */
