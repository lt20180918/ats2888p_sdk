

#include <string.h>
#include <dsp/media_softvolume.h>

void soft_volume_process(volume_t *vol, short *pcmbuf, int sample_pairs)
{
    if(!vol->da_step_interval && (vol->dst_da == (1 << 30))) {
        return;
    }
    if(vol->mask == 2) { //only process right channel
        pcmbuf++;
    }

	for (; sample_pairs > 0; sample_pairs--) {
		*pcmbuf = (short)(((int64_t)*pcmbuf * (int64_t)vol->cur_da) >> 30);
        if(vol->mask == 3) {
            *(pcmbuf + 1) = (short)(((int64_t)*(pcmbuf + 1) * (int64_t)vol->cur_da) >> 30);
        }
        pcmbuf += vol->channel;

        if(vol->da_step_interval) {
            vol->cur_da += vol->da_step_interval;
            if(vol->da_step_interval > 0) {
                if(vol->cur_da >= vol->dst_da) {
                    vol->cur_da = vol->dst_da;
                    vol->da_step_interval = 0;
                    //DSP_PUTS("vup end\n");
                }
            } else {
                if(vol->cur_da <= vol->dst_da) {
                    vol->cur_da = vol->dst_da;
                    vol->da_step_interval = 0;
                    //DSP_PUTS("vdown end\n");
                }
            }
        }
	}
}

void soft_volume_set_coef(volume_t *vol, int32_t soft_coef)
{
    if(vol->dst_da == soft_coef) {
        return;
    }

    vol->dst_da = soft_coef;
    vol->da_step_interval = (vol->dst_da - vol->cur_da) / (vol->sample_rate * 200); //fade in 200ms
    if(vol->da_step_interval == 0) {
        if(vol->dst_da < vol->cur_da) {
            vol->da_step_interval = -1;
        } else {
            vol->da_step_interval = 1;
        }
    }
}

void soft_volume_init(volume_t *vol, uint16_t sample_rate_khz, uint16_t channel, uint16_t mask, int32_t soft_coef)
{
    memset(vol, 0, sizeof(volume_t));
    vol->sample_rate = sample_rate_khz;
    vol->channel = channel;
    vol->mask = mask & ((1 << channel) - 1);
    vol->dst_da = soft_coef;
    vol->cur_da = soft_coef;
    if(channel == 1) {
        vol->mask = 1;
    }
}

