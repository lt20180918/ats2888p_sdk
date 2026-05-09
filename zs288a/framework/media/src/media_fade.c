
#include <string.h>
#include <media_fade.h>
#include <os_common_api.h>

static const char fade_const_str1[] = "fade finish\n";

static void fade_process_32(void *hd, int32_t *pcm, uint32_t sample_pairs)
{
    media_fade_t *handle = (media_fade_t*)hd;
    int i;

    if (handle->fade_flag == FADE_STA_NONE) {
        return;
    }
    if (handle->fade_flag == FADE_STA_OUT_FINISH) {
        memset(pcm, 0, sizeof(int) * sample_pairs * handle->channels);
        return;
    }

	for (i = 0; i < sample_pairs && handle->fade_samples_index < handle->fade_samples_total; handle->fade_samples_index++, i++) {
		for(int j=0; j<handle->channels; j++) {
			*pcm = ((int64_t)*pcm * handle->fade_step_next) >> 30;
            pcm++;
		}

		if (handle->fade_flag == FADE_STA_IN) {
			handle->fade_step_next += handle->fade_step;
		} else {
			handle->fade_step_next -= handle->fade_step;
		}
	}

    if (handle->fade_samples_index >= handle->fade_samples_total) {
		if (handle->fade_flag == FADE_STA_IN) {
			handle->fade_flag = FADE_STA_IN_FINISH;
		} else {
			if (i < sample_pairs) {
				memset(pcm, 0, sizeof(int32_t) * (sample_pairs-i) * handle->channels);
			}
			handle->fade_flag = FADE_STA_OUT_FINISH;
		}
		printk(fade_const_str1);
	}
}

static void fade_process_16(void *hd, int32_t *pcm_in, uint32_t sample_pairs)
{
    media_fade_t *handle = (media_fade_t*)hd;
    short *pcm = (short*)pcm_in;
    int i;

    if (handle->fade_flag == FADE_STA_NONE) {
        return;
    }
    if (handle->fade_flag == FADE_STA_OUT_FINISH) {
        memset(pcm, 0, sizeof(short) * sample_pairs * handle->channels);
        return;
    }

	for (i = 0; i < sample_pairs && handle->fade_samples_index < handle->fade_samples_total; handle->fade_samples_index++, i++) {
        for(int j=0; j<handle->channels; j++) {
			*pcm = ((int64_t)*pcm * handle->fade_step_next) >> 30;
            pcm++;
		}

		if (handle->fade_flag == FADE_STA_IN) {
			handle->fade_step_next += handle->fade_step;
		} else {
			handle->fade_step_next -= handle->fade_step;
		}
	}

    if (handle->fade_samples_index >= handle->fade_samples_total) {
		if (handle->fade_flag == FADE_STA_IN) {
			handle->fade_flag = FADE_STA_IN_FINISH;
		} else {
			if (i < sample_pairs) {
				memset(pcm, 0, sizeof(short) * (sample_pairs-i) * handle->channels);
			}
			handle->fade_flag = FADE_STA_OUT_FINISH;
		}
		printk(fade_const_str1);
	}
}

void fade_process(media_fade_t *handle, int32_t *pcm, uint32_t sample_pairs)
{
    handle->fade_process(handle, pcm, sample_pairs);
}

void fade_config(media_fade_t *handle, uint16_t sample_rate, uint16_t channels, uint16_t fade_mode, uint16_t fade_time, int width16)
{
    if((handle->fade_flag == fade_mode)
        || ((handle->fade_flag == FADE_STA_OUT_FINISH) && (fade_mode == FADE_STA_OUT))) {
        return ;
    }

    handle->fade_flag = fade_mode;
    handle->channels = channels;
    if(width16 == 1) {
        handle->fade_process = fade_process_16;
    } else {
        handle->fade_process = fade_process_32;
    }
    
    handle->fade_samples_total = sample_rate / 1000 * fade_time;
    handle->fade_samples_index = 0;
    handle->fade_step = (1<<30) / handle->fade_samples_total;
    if (fade_mode == FADE_STA_IN) {
    	handle->fade_step_next = 0;
    } else {
    	handle->fade_step_next = handle->fade_step * (handle->fade_samples_total - 1);
    }
}

void fade_init(media_fade_t *handle)
{
    memset(handle, 0, sizeof(media_fade_t));
    handle->fade_flag = FADE_STA_NONE;
    handle->fade_process = fade_process_32;
}

