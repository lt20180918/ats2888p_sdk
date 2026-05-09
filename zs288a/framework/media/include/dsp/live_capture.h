
#ifndef SRC_APPLICATION_DSP_CMD_LIVE_CAPTURE_H_
#define SRC_APPLICATION_DSP_CMD_LIVE_CAPTURE_H_

#include <stdint.h>
#include <acts_ringbuf.h>
#include <dsp/dsp_hal_encoder.h>
#include <dsp/app_cmd.h>

enum {
    DSP_CMD_LIVE_CAPTURE_OPEN = DSP_CMD_LIVE_CAPTURE,
    DSP_CMD_LIVE_CAPTURE_PREPARE,
	DSP_CMD_LIVE_CAPTURE_START,
    DSP_CMD_LIVE_CAPTURE_STOP,
    DSP_CMD_LIVE_CAPTURE_CLOSE,
    DSP_CMD_LIVE_CAPTURE_SET_ENCODE_PARAM, //struct encoder_dspfunc_params
    DSP_CMD_LIVE_CAPTURE_SET_MONITOR, //command->sub_cmd
    DSP_CMD_LIVE_CAPTURE_SET_DEBUG_DUMP, //struct encoder_dspfunc_debug
    DSP_CMD_LIVE_CAPTURE_SET_VOLUME, // dsp_vol_t
};


typedef struct {
    struct acts_ringbuf inbuf;
    struct acts_ringbuf monitor_buf;
    struct acts_ringbuf *outbuf;
    uint32_t asrc_cache_len;
    uint16_t data_lost;
    uint16_t prepare:1;
    uint16_t start:1;
    uint16_t monitor_enable:1;
    uint16_t monitor_dac0_started:1;
    uint16_t sample_bits:6;
    uint16_t upload_start:1;
    uint16_t opened:1;
    uint16_t reserved_1:4;
    uint16_t reserved_2;

    int16_t aps_level; //ppm
    uint32_t max_buffer_time;
    uint32_t mcu_read_time;

    uint32_t reserved_3[1];
} app_live_capture_t;



#endif /* SRC_APPLICATION_DSP_CMD_LIVE_CAPTURE_H_ */
