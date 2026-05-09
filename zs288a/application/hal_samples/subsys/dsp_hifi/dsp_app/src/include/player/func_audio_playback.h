#ifndef __FUNC_AUDIO_PLAYBACK_H__
#define __FUNC_AUDIO_PLAYBACK_H__

#include <stdint.h>

typedef struct {
    uint32_t vol_level;
    int32_t left_volume;
    int32_t right_volume;
} audio_playback_volume_t;

typedef enum {
    FUNC_AUDIO_PLAYB_CONFIG_VOLUME = 0,
} func_audio_playback_cmd_e;

#endif

