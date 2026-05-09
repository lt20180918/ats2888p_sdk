
#ifndef SRC_INCLUDE_AUDIO_STREAMING_SOFTVOLUME_H_
#define SRC_INCLUDE_AUDIO_STREAMING_SOFTVOLUME_H_

#include <stdint.h>

typedef struct{
    uint16_t sample_rate;
    uint16_t channel:8;
    uint16_t mask:8;
    int32_t dst_da;
	int32_t cur_da;
	int32_t da_step_interval;
}volume_t;

//mask: which channel to process volume, 1 left channel, 2 right channel, 3 stereo
void soft_volume_init(volume_t *vol, uint16_t sample_rate_khz, uint16_t channel, uint16_t mask, int32_t soft_coef);
void soft_volume_set_coef(volume_t *vol, int32_t soft_coef);
void soft_volume_process(volume_t *vol, short *pcmbuf, int sample_pairs);

#endif /* SRC_INCLUDE_AUDIO_STREAMING_SOFTVOLUME_H_ */
