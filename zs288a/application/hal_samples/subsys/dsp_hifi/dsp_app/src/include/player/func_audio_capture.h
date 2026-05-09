#ifndef __FUNC_AUDIO_CAPTURE_H__
#define __FUNC_AUDIO_CAPTURE_H__

#include <stdint.h>

typedef struct {
    uint32_t vol_level;
    uint32_t adc_dig_gain;
    uint32_t mic_gain;
} audio_capture_volume_t;

typedef enum {
    FUNC_AUDIO_CAPT_CONFIG_VOLUME = 0,
} func_audio_capture_cmd_e;

#endif
