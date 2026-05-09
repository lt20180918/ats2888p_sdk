
#ifndef SRC_INCLUDE_AUDIO_STREAMING_FADE_H_
#define SRC_INCLUDE_AUDIO_STREAMING_FADE_H_

#include <stdint.h>

typedef enum {
    FADE_STA_NONE = 0,
	FADE_STA_IN_FINISH = FADE_STA_NONE,
    FADE_STA_IN = 1,
    FADE_STA_OUT = 2,
	FADE_STA_OUT_FINISH = 3,
} fade_flag_e;

typedef struct {
    uint16_t fade_flag; //fade_flag_e
    uint16_t channels;
    int32_t fade_samples_total;
    int32_t fade_samples_index;
    int32_t fade_step;
    int32_t fade_step_next;
    void (* fade_process)(void *handle, int *pcm, uint32_t sample_pairs);
} media_fade_t;


void fade_init(media_fade_t *handle);
void fade_config(media_fade_t *handle, uint16_t sample_rate, uint16_t channels, uint16_t fade_mode, uint16_t fade_time, int width16);
void fade_process(media_fade_t *handle, int32_t *pcm, uint32_t sample_pairs);

static inline uint16_t fade_get_state(media_fade_t *handle)
{
    return handle->fade_flag;
}

#endif /* SRC_INCLUDE_AUDIO_STREAMING_FADE_H_ */
