/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio track.
*/

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <assert.h>
#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <audio_track.h>
#include <zephyr/sys/util.h>
#include <media_mem.h>
#include <ringbuff_stream.h>
#ifdef CONFIG_MEDIA_PLAYER
#include <media_player.h>
#endif

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "audio track"


enum {
    FADE_MODE_NONE,
    FADE_MODE_IN,
    FADE_MODE_OUT,
};


//static uint8_t reload_pcm_buff[2048] __aligned(4);

extern uint32_t get_sample_rate_hz(uint8_t fs_khz);

#ifdef CONFIG_MEDIA_EFFECT
extern void *media_fade_open(uint8_t sample_rate, uint8_t channels, uint8_t sample_bits, uint8_t is_interweaved);
extern void media_fade_close(void *handle);
extern int media_fade_process(void *handle, void **inout_buf, int samples);
extern int media_fade_in_set(void *handle, int fade_time_ms);
extern int media_fade_out_set(void *handle, int fade_time_ms);
extern int media_fade_out_is_finished(void *handle);
#endif /* CONFIG_MEDIA_EFFECT */

static int _audio_track_request_more_data_dac0(void *handle, uint32_t reason)
{
	static uint8_t printk_cnt = 0;
	struct audio_track_t *audio_track = (struct audio_track_t *)handle;
	int read_len = audio_track->pcm_frame_size / 2;
	int stream_length = stream_get_length(audio_track->audio_stream);
	int ret = 0;
	bool reload_mode = ((audio_track->channel_mode & AUDIO_DMA_RELOAD_MODE) == AUDIO_DMA_RELOAD_MODE);
	uint8_t *buf = NULL;

    if(!audio_track->stared) {
        return 0;
    }

	if (reload_mode) {
		if (reason == AOUT_DMA_IRQ_HF) {
			buf = audio_track->pcm_frame_buff;
		} else if (reason == AOUT_DMA_IRQ_TC) {
			buf = audio_track->pcm_frame_buff + read_len;
		}
	} else {
		buf = audio_track->pcm_frame_buff;
		if (stream_length > audio_track->pcm_frame_size) {
			read_len = audio_track->pcm_frame_size;
		} else {
			read_len = audio_track->pcm_frame_size / 2;
		}
		if (audio_track->channel_id == AOUT_FIFO_DAC0) {
			if (reason == AOUT_DMA_IRQ_TC) {
				os_printk("pcm empty\n");
			}
		}
	}

	if (audio_track->compensate_samples > 0) {
		/* insert data */
		if (audio_track->compensate_samples < read_len) {
			read_len = audio_track->compensate_samples;
		}
		memset(buf, 0, read_len);
		audio_track->fill_cnt += read_len;
		audio_track->compensate_samples -= read_len;
		goto exit;
	} else if (audio_track->compensate_samples < 0) {
		/* drop data */
		if (read_len > -audio_track->compensate_samples) {
			read_len = -audio_track->compensate_samples;
		}
		if (stream_length >= read_len * 2) {
			stream_read(audio_track->audio_stream, buf, read_len);
			//update stream_length
			stream_length = stream_get_length(audio_track->audio_stream);
			audio_track->fill_cnt -= read_len;
			audio_track->compensate_samples += read_len;
		}
	}

	if (read_len > stream_length) {
		if (!audio_track->flushed) {
			if (!printk_cnt++) {
				printk("F\n");
                //_playback_decoder_dump_buffer(true);
			}
			stream_read(audio_track->audio_stream, buf, stream_length);
			memset(buf + stream_length, 0, read_len - stream_length);
			audio_track->fill_cnt += read_len;
			goto exit;
		} else {
			read_len = stream_length;
            if(read_len < 0)
                read_len = 0;
		}
	} else {
	    printk_cnt = 0;
	}

	ret = stream_read(audio_track->audio_stream, buf, read_len);
	if (ret != read_len) {
		if (!printk_cnt++) {
			printk("F\n");
            //_playback_decoder_dump_buffer(true);
		}
		memset(buf, 0, read_len);
		audio_track->fill_cnt += read_len;
	}

	if (audio_track->muted) {
		memset(buf, 0, read_len);
		//audio_track->fill_cnt += read_len;
		goto exit;
	}

    ret = audio_track->pcm_frame_size / 2;
    if (reload_mode && (read_len != ret)) {
        if(audio_track->flushed && (audio_track->flushed < 10) && (0 == read_len)) {
            audio_track->flushed++;
        }

        memset(buf + read_len, 0, ret - read_len);
        read_len = ret;
    }

exit:
#ifdef CONFIG_MUSIC_DAE_FADE
    if (audio_track->fade_handle && (audio_track->fade_mode == FADE_MODE_OUT) && (read_len > 0)) {
        int samples = read_len / audio_track->frame_size;
        media_fade_process(audio_track->fade_handle, (void **)&buf, samples);
    }
#endif

	if (!reload_mode && read_len > 0) {
		hal_aout_channel_write_data(audio_track->audio_handle, buf, read_len);
	}

	if (audio_track->channel_id == AOUT_FIFO_DAC0 && !reload_mode) {
#if 0
		/**local music max send 3K pcm data */
		if (audio_track->stream_type == AUDIO_STREAM_LOCAL_MUSIC) {
			if (stream_get_length(audio_track->audio_stream) > audio_track->pcm_frame_size) {
				stream_read(audio_track->audio_stream, buf, audio_track->pcm_frame_size);

#ifdef CONFIG_MUSIC_DAE_FADE
                if (audio_track->fade_handle && (audio_track->fade_mode == FADE_MODE_OUT)) {
                    int samples = audio_track->pcm_frame_size / audio_track->frame_size;
                    media_fade_process(audio_track->fade_handle, (void **)&buf, samples);
                }
#endif
				hal_aout_channel_write_data(audio_track->audio_handle, buf, audio_track->pcm_frame_size);
			}

			if (stream_get_length(audio_track->audio_stream) > audio_track->pcm_frame_size) {
				stream_read(audio_track->audio_stream, buf, audio_track->pcm_frame_size);

#ifdef CONFIG_MUSIC_DAE_FADE
                if (audio_track->fade_handle && (audio_track->fade_mode == FADE_MODE_OUT)) {
                    int samples = audio_track->pcm_frame_size / audio_track->frame_size;
                    media_fade_process(audio_track->fade_handle, (void **)&buf, samples);
                }
#endif
				hal_aout_channel_write_data(audio_track->audio_handle, buf, audio_track->pcm_frame_size);
			}
		}
#endif

		/**last frame send more 2 samples */
		if (audio_track->flushed && stream_get_length(audio_track->audio_stream) == 0) {
			memset(buf, 0, audio_track->frame_size * 2);
			hal_aout_channel_write_data(audio_track->audio_handle, buf, audio_track->frame_size * 2);
		}
	}

	return 0;
}

static int _audio_track_request_more_data_dac1(void *handle, uint32_t reason)
{
    static int read_offset = 0;
	struct audio_track_t *audio_track = (struct audio_track_t *)handle;
	int read_len = audio_track->pcm_frame_size;
	int stream_length = stream_get_length(audio_track->audio_stream);
	uint8_t *buf = NULL;

    if(!audio_track->stared) {
        return 0;
    }

    //printk("dac1 irq:%d\n", reason);

    if ((audio_track->channel_mode & AUDIO_DMA_RELOAD_MODE) != AUDIO_DMA_RELOAD_MODE) {
         if (reason == AOUT_DMA_IRQ_HF) {
            if (audio_track->kick_fifo_flag == 1) {
                audio_track->kick_fifo_flag = 0;
                printk("dac1 stop kick fifo\n");
            }

            if (read_offset == 0) {
                read_offset = audio_track->pcm_frame_size;
            } else {
                read_offset = 0;
            }

            if (stream_length < read_len) {
                read_len = stream_length;
            }

            buf = audio_track->pcm_frame_buff + read_offset;

            int pcm_buffer_size = hal_aout_channel_get_buffer_size(audio_track->audio_handle);
            int pcm_buffer_space = hal_aout_channel_get_buffer1_space(audio_track->audio_handle);
            
            if (read_len > 32) {
                stream_read(audio_track->audio_stream, buf, read_len);
                hal_aout_channel_write_data(audio_track->audio_handle, buf, read_len);
            } else {
                audio_track->kick_fifo_flag = 1;
                printk("need kick fifo:%d_%d_%d, cycle: %u\n",
                    read_len, stream_get_length(audio_track->audio_stream),
                    pcm_buffer_size - pcm_buffer_space,
                    os_cycle_get_32()/24);
            }
         }
    } else {
        printk("reload mode\n");
    }

	return 0;
}

static void *_audio_track_init(struct audio_track_t *handle, uint8_t trigger_en)
{
	audio_out_init_param_t aout_param = {0};

#ifdef AOUT_CHANNEL_AA
	if (handle->channel_type == AOUT_CHANNEL_AA) {
		aout_param.aa_mode = 1;
	}
#endif

	aout_param.sample_rate =  handle->output_sample_rate_hz/1000;
	aout_param.channel_type = handle->channel_type;
	aout_param.channel_id =  handle->channel_id;
	aout_param.data_width =  (handle->audio_format == AUDIO_FORMAT_PCM_16_BIT)? 16: 32;
	aout_param.channel_mode = (handle->channels == 1) ? MONO_MODE : STEREO_MODE;
	aout_param.fifo_in_sel = handle->fifo_in_sel;
	aout_param.sample_cnt_enable = 1;
    aout_param.lrm_align_en = handle->lrm_align_en;
	aout_param.left_volume = audio_system_get_current_pa_volume(handle->stream_type);
	aout_param.right_volume = aout_param.left_volume;
    aout_param.trigger_en = trigger_en;

    if ((handle->stream_type == AUDIO_STREAM_TTS) || (handle->stream_type == AUDIO_STREAM_TIP)) {
	    aout_param.callback = _audio_track_request_more_data_dac1;
	} else {
	    aout_param.callback = _audio_track_request_more_data_dac0;
	}
	aout_param.callback_data = handle;

	if ((handle->channel_mode & AUDIO_DMA_RELOAD_MODE) == AUDIO_DMA_RELOAD_MODE) {
		aout_param.dma_reload = 1;
		aout_param.reload_len = handle->pcm_frame_size;
		aout_param.reload_addr = handle->pcm_frame_buff;
	}

	return hal_aout_channel_open(&aout_param);
}

static void _audio_track_stream_observer_notify(void *observer, int readoff, int writeoff, int total_size,
										unsigned char *buf, int num, stream_notify_type type)
{
	struct audio_track_t *handle = (struct audio_track_t *)observer;

	if (type == STREAM_NOTIFY_WRITE) {
        bool need_fill_dac = false;
        uint16_t fill_size = 0;
        if (!handle->stared) {
            if (stream_get_length(handle->audio_stream) >= handle->pcm_frame_size) {
        		if (handle->event_cb)
        			handle->event_cb(1, handle->user_data);

        		handle->stared = 1;
                fill_size = handle->pcm_frame_size;
                need_fill_dac = true;
            }
        } else {
            if ((handle->kick_fifo_flag == 1) && (stream_get_length(handle->audio_stream) >= handle->pcm_frame_size)) {
                fill_size = stream_get_length(handle->audio_stream);
                need_fill_dac = true;
                handle->kick_fifo_flag = 0;
            }
        }

        if (need_fill_dac == true) {
            if(!os_is_in_isr()) {
        		os_sched_lock();
            }

    		stream_read(handle->audio_stream, handle->pcm_frame_buff, fill_size);
            handle->total_samples_filled = fill_size / handle->frame_size;
            handle->sample_fix = 0;

            printk("kick to dac:%d_%d, cycle: %u\n", fill_size, handle->channel_mode, os_cycle_get_32()/24);

    		if ((handle->channel_mode & AUDIO_DMA_RELOAD_MODE) == AUDIO_DMA_RELOAD_MODE) {
    			hal_aout_channel_start(handle->audio_handle);
    		} else {
    			hal_aout_channel_write_data(handle->audio_handle, handle->pcm_frame_buff, fill_size);
    		}

            if(!os_is_in_isr()) {
        		os_sched_unlock();
            }
        }
	}
}

struct audio_track_t *audio_track_create(uint8_t stream_type, int sample_rate,
									uint8_t audio_format, uint8_t audio_mode, void *outer_stream,
									void (*event_cb)(uint8_t event, void *user_data), void *user_data)
{
    uint8_t sample_bits = 16;
    uint8_t trigger_en;
	struct audio_track_t *audio_track = NULL;

	audio_system_mutex_lock();

	audio_track = mem_malloc(sizeof(struct audio_track_t));
	if (!audio_track) {
		SYS_LOG_ERR("audio track malloc failed");
		goto err_exit;
	}

	memset(audio_track, 0, sizeof(struct audio_track_t));
	audio_track->stream_type = stream_type;
	audio_track->audio_format = audio_format;
	audio_track->sample_rate = sample_rate;
	audio_track->compensate_samples = 0;
    audio_track->lrm_align_en = (audio_mode & 0x10) ? 1 : 0;
    trigger_en = (audio_mode & 0x20) ? 1 : 0;
    audio_mode &= 0xf;

	audio_track->channel_type = audio_policy_get_out_channel_type(stream_type);
	audio_track->channel_id = audio_policy_get_out_channel_id(stream_type);
	audio_track->channel_mode = audio_policy_get_out_channel_mode(stream_type);
	audio_track->volume = audio_system_get_stream_volume(stream_type);
	// keep hardware volume fixed
	audio_track->volume = 13;

	if (audio_policy_get_channel_resample(stream_type)) {
		audio_track->output_sample_rate_hz = audio_system_get_output_sample_rate();
	}

	if (!audio_track->output_sample_rate_hz) {
		audio_track->output_sample_rate_hz = audio_track->sample_rate;
	}
    audio_track->output_sample_rate_hz = get_sample_rate_hz(audio_track->output_sample_rate_hz);

	if (audio_mode == AUDIO_MODE_DEFAULT)
		audio_mode = audio_policy_get_out_audio_mode(stream_type);

    if (audio_format == AUDIO_FORMAT_PCM_32_BIT) {
        sample_bits = 32;
    } else if (audio_format == AUDIO_FORMAT_PCM_24_BIT) {
        sample_bits = 24;
    } else if (audio_format == AUDIO_FORMAT_PCM_16_BIT) {
        sample_bits = 16;
    } else {
        SYS_LOG_INF("invalid sample bits:%d\n", audio_format);
    }

	if (audio_mode == AUDIO_MODE_MONO) {
        audio_track->channels = 1;
        audio_track->frame_size = audio_track->channels * (sample_bits / 8);
	} else if (audio_mode == AUDIO_MODE_STEREO) {
        audio_track->channels = 2;
        audio_track->frame_size = audio_track->channels * (sample_bits / 8);
	}

	/* dma reload buff */
	if (system_check_low_latencey_mode()) {
		if (audio_track->sample_rate <= 16) {
			audio_track->pcm_frame_size = 256;
		} else {
			audio_track->pcm_frame_size = 512;
		}
	} else {
		/*FIXME keytone use 48KHz temporarily*/
		audio_track->pcm_frame_size = (sample_rate <= 16) ?
		    ((audio_track->output_sample_rate_hz / 1000) * audio_track->frame_size * 8) : 768; //8ms
	}

	//audio_track->pcm_frame_buff = reload_pcm_buff;
	//if (!audio_track->pcm_frame_buff) {
	//	SYS_LOG_ERR("pcm_frame_buff init failed");
	//	goto err_exit;
	//}

	audio_track->audiopll_mode = 1; /*FIXME, use fractional-N mode*/
    //use cpu dma by default, call audio_track_set_fifo_src for switch to dsp dma
	audio_track->fifo_in_sel = audio_policy_get_out_fifo_in_sel(stream_type);

	audio_track->audio_handle = _audio_track_init(audio_track, trigger_en);
	if (!audio_track->audio_handle) {
		SYS_LOG_ERR("audio track init failed");
		goto err_exit;
	}

    hal_aout_channel_reset_sample_cnt(audio_track->audio_handle);
	hal_aout_channel_enable_sample_cnt(audio_track->audio_handle, true);

//      if (audio_system_get_current_volume(audio_track->stream_type) == 0) {
//      	hal_aout_channel_mute_ctl(audio_track->audio_handle, 1);
//      } else {
//      	hal_aout_channel_mute_ctl(audio_track->audio_handle, 0);
//      }

	if (outer_stream) {
		audio_track->audio_stream = ringbuff_stream_create((struct acts_ringbuf *)outer_stream);
	} else {
		audio_track->audio_stream = ringbuff_stream_create_ext(
									media_mem_get_cache_pool(OUTPUT_PCM, stream_type),
									media_mem_get_cache_pool_size(OUTPUT_PCM, stream_type));
	}

	if (!audio_track->audio_stream) {
		SYS_LOG_ERR("stream create failed");
		goto err_exit;
	}

	if (stream_open(audio_track->audio_stream, MODE_IN_OUT | MODE_WRITE_BLOCK)) {
		stream_destroy(audio_track->audio_stream);
		audio_track->audio_stream = NULL;
		SYS_LOG_ERR(" stream open failed ");
		goto err_exit;
	}

	stream_set_observer(audio_track->audio_stream, audio_track,
		_audio_track_stream_observer_notify, STREAM_NOTIFY_WRITE | STREAM_NOTIFY_PRE_WRITE);

	if (audio_system_register_track(audio_track)) {
		SYS_LOG_ERR(" registy track failed ");
		goto err_exit;
	}

#ifdef CONFIG_MUSIC_DAE_FADE
    audio_track->fade_handle = media_fade_open(
        audio_track->sample_rate,
        audio_track->channels,
        (audio_track->audio_format != AUDIO_FORMAT_PCM_16_BIT) ? 32 : 16,
        1);
#endif

	audio_track->event_cb = event_cb;
	audio_track->user_data = user_data;

	/*FIXME keytone use 48KHz temporarily*/
	//if (audio_track->sample_rate <= 16) {
	int he_thres = audio_track->sample_rate * audio_track->channels * 4;
	if ((audio_track->stream_type == AUDIO_STREAM_TIP) || (audio_track->stream_type == AUDIO_STREAM_TTS))
	    hal_aout_set_pcm1_threshold(audio_track->audio_handle, he_thres, he_thres + 4);
	else
		hal_aout_set_pcm_threshold(audio_track->audio_handle, he_thres, he_thres + 4);
	//}

	SYS_LOG_INF("stream_type: %d, format: %d, channels: %d, channel type: %d, id: %d, mode: %d, sample rate: %d/%d, vol: %d, audio_track: %p, trigger_en: %d",
    	audio_track->stream_type,
    	audio_track->audio_format,
    	audio_track->channels,
    	audio_track->channel_type,
    	audio_track->channel_id,
    	audio_track->channel_mode,
    	audio_track->sample_rate,
    	audio_track->output_sample_rate_hz,
    	audio_track->volume,
    	audio_track, trigger_en);
	audio_system_mutex_unlock();
	return audio_track;

err_exit:
	if (audio_track)
		mem_free(audio_track);
	audio_system_mutex_unlock();
	return NULL;
}

int audio_track_destory(struct audio_track_t *handle)
{
	assert(handle);

	SYS_LOG_INF("destory %p begin", handle);
	audio_system_mutex_lock();

	if (audio_system_unregister_track(handle)) {
		SYS_LOG_ERR(" failed\n");
		return -ESRCH;
	}

	if (handle->audio_handle) {
		hal_aout_channel_close(handle->audio_handle);
	}

	if (handle->audio_stream) {
        stream_close(handle->audio_stream);
		stream_destroy(handle->audio_stream);
	}

#ifdef CONFIG_MUSIC_DAE_FADE
	if (handle->fade_handle)
		media_fade_close(handle->fade_handle);
#endif

	mem_free(handle);

	audio_system_mutex_unlock();
	SYS_LOG_INF("destory %p ok", handle);
	return 0;
}

int audio_track_start(struct audio_track_t *handle)
{
	assert(handle);

	audio_track_set_waitto_start(handle, false);

	if(!handle->stared && handle->dsp_fifo_src) {
        if(!os_is_in_isr()) {
    		os_sched_lock();
        }
        
        if (handle->event_cb)
            handle->event_cb(1, handle->user_data);

		SYS_LOG_INF("hal_aout_channel_start");
		handle->stared = 1;
		hal_aout_channel_start(handle->audio_handle);

        if(!os_is_in_isr()) {
    		os_sched_unlock();
        }
	} else if (!handle->stared && stream_get_length(handle->audio_stream) >= handle->pcm_frame_size) {

		os_sched_lock();

		if (handle->event_cb) {
			handle->event_cb(1, handle->user_data);
		}

		handle->stared = 1;

		stream_read(handle->audio_stream, handle->pcm_frame_buff, handle->pcm_frame_size);
        handle->total_samples_filled = handle->pcm_frame_size / handle->frame_size;
        handle->sample_fix = 0;

#ifdef CONFIG_MUSIC_DAE_FADE
        if (handle->fade_handle  && (handle->fade_mode == FADE_MODE_IN)) {
            int samples = handle->pcm_frame_size / handle->frame_size;
            media_fade_process(handle->fade_handle, (void **)&handle->pcm_frame_buff, samples);
        }
#endif

		if ((handle->channel_mode & AUDIO_DMA_RELOAD_MODE) == AUDIO_DMA_RELOAD_MODE) {
			hal_aout_channel_start(handle->audio_handle);
		} else {
			hal_aout_channel_write_data(handle->audio_handle, handle->pcm_frame_buff, handle->pcm_frame_size);
		}

		os_sched_unlock();
	}
	
	return 0;
}

int audio_track_stop(struct audio_track_t *handle)
{
	assert(handle);

	SYS_LOG_INF("stop %p begin ", handle);

    handle->stared = 0;
	if (handle->audio_handle)
		hal_aout_channel_stop(handle->audio_handle);

	SYS_LOG_INF("stop %p ok ", handle);
	return 0;
}

int audio_track_pause(struct audio_track_t *handle)
{
	assert(handle);

	handle->muted = 1;

	stream_flush(handle->audio_stream);

	return 0;
}

int audio_track_resume(struct audio_track_t *handle)
{
	assert(handle);

	handle->muted = 0;

	return 0;
}

int audio_track_mute(struct audio_track_t *handle, int mute)
{
	assert(handle);

    handle->muted = mute;

	return 0;
}

int audio_track_is_muted(struct audio_track_t *handle)
{
	assert(handle);

    return handle->muted;
}

int audio_track_write(struct audio_track_t *handle, unsigned char *buf, int num)
{
	int ret = 0;

	assert(handle && handle->audio_stream);

	ret = stream_write(handle->audio_stream, buf, num);
	if (ret != num) {
		SYS_LOG_WRN(" %d %d\n", ret, num);
	}

	return ret;
}

int audio_track_flush(struct audio_track_t *handle)
{
	int try_cnt = 0;
	uint32_t flags;
    bool reload_mode = ((handle->channel_mode & AUDIO_DMA_RELOAD_MODE) == AUDIO_DMA_RELOAD_MODE);

	assert(handle);

	flags = irq_lock();
	if (handle->flushed) {
		irq_unlock(flags);
		return 0;
	}
	/**wait trace stream read empty*/
	handle->flushed = 1;
	irq_unlock(flags);

    if(reload_mode) {
    	while (stream_get_length(handle->audio_stream) > 0
    			&& (try_cnt++ < 100) && handle->stared) {
    		if (try_cnt % 10 == 0) {
    			SYS_LOG_INF("try_cnt %d stream %d\n", try_cnt,
    					stream_get_length(handle->audio_stream));
    		}
    		os_sleep(2);
    	}

    	SYS_LOG_INF("try_cnt %d, left_len %d\n", try_cnt,
    			stream_get_length(handle->audio_stream));
    } else {
        int pcm_buffer_space;
        int pcm_buffer_size = hal_aout_channel_get_buffer_size(handle->audio_handle) - 1;
        if (handle->channel_id == AOUT_FIFO_DAC1) {
            pcm_buffer_space = hal_aout_channel_get_buffer1_space(handle->audio_handle);
        } else {
            pcm_buffer_space = hal_aout_channel_get_buffer_space(handle->audio_handle);
        }

        while ((pcm_buffer_space < pcm_buffer_size)
    			&& (try_cnt++ < 100) && handle->stared) {
    		if (try_cnt % 10 == 0) {
    			SYS_LOG_INF("try_cnt %d space %d\n", try_cnt,
    					hal_aout_channel_get_buffer1_space(handle->audio_handle));
    		}
    		
    		os_sleep(2);

            if (handle->channel_id == AOUT_FIFO_DAC1) {
                pcm_buffer_space = hal_aout_channel_get_buffer1_space(handle->audio_handle);
            } else {
                pcm_buffer_space = hal_aout_channel_get_buffer_space(handle->audio_handle);
            }
    	}
#ifdef CONFIG_MUSIC_DAE_FADE
    	SYS_LOG_INF("try_cnt %d, left_len %d + %d, fadeout: %d\n", try_cnt,
    			pcm_buffer_size + 1 - hal_aout_channel_get_buffer_space(handle->audio_handle),
    			stream_get_length(handle->audio_stream),
    			media_fade_out_is_finished(handle->fade_handle));
#endif
    }

	return 0;
}

int audio_track_set_fade_in(struct audio_track_t *handle, int fade_time)
{
	assert(handle);

#ifdef CONFIG_MUSIC_DAE_FADE
    if (handle->fade_handle && (handle->fade_mode != FADE_MODE_IN)) {
        SYS_LOG_INF("fade in %d\n", fade_time);
        media_fade_in_set(handle->fade_handle, fade_time);
        handle->fade_mode = FADE_MODE_IN;
    }
#endif
	return 0;
}

int audio_track_set_fade_out(struct audio_track_t *handle, int fade_time)
{
	assert(handle);

#ifdef CONFIG_MUSIC_DAE_FADE
    if (handle->fade_handle && (handle->fade_mode != FADE_MODE_OUT)) {
        SYS_LOG_INF("fade out %d\n", fade_time);
        media_fade_out_set(handle->fade_handle, fade_time);
        handle->fade_mode = FADE_MODE_OUT;
    }
#endif
	return 0;
}

int audio_track_set_waitto_start(struct audio_track_t *handle, bool wait)
{
	assert(handle);

	handle->waitto_start = wait ? 1 : 0;
	return 0;
}

int audio_track_is_waitto_start(struct audio_track_t *handle)
{
	if (!handle)
		return 0;

	return handle->waitto_start;
}

int audio_track_set_volume(struct audio_track_t *handle, int volume)
{
	int32_t pa_volume = 0;

	assert(handle);

	pa_volume = audio_policy_get_pa_volume(handle->stream_type, volume);
	SYS_LOG_INF("volume %d, pa_volume %d\n", volume, pa_volume);

	if (volume) {
		hal_aout_channel_mute_ctl(handle->audio_handle, 0);
		hal_aout_channel_set_pa_vol_level(handle->audio_handle, pa_volume);
	} else {
//      	hal_aout_channel_mute_ctl(handle->audio_handle, 1);
//      	if (audio_policy_get_out_channel_type(handle->stream_type) == AUDIO_CHANNEL_I2STX5) {
//      		/* i2s not support mute, so we set lowest volume -71625*/
//      		pa_volume = -71625;
//      		hal_aout_channel_set_pa_vol_level(handle->audio_handle, pa_volume);
//      	}
	}

	handle->volume = volume;
	return 0;
}

//0.001 db
int audio_track_set_volume_db(struct audio_track_t *handle, int volume_db)
{
	int32_t pa_volume = volume_db;

	assert(handle);

	SYS_LOG_INF("pa_volume %d\n", pa_volume);

	hal_aout_channel_mute_ctl(handle->audio_handle, 0);
	hal_aout_channel_set_pa_vol_level(handle->audio_handle, pa_volume);
	return 0;
}

int audio_track_set_mute(struct audio_track_t *handle, bool mute)
{
	int last_volume;
	int32_t pa_volume;

	assert(handle);

	SYS_LOG_INF(" mute %d\n", mute);
	handle->muted = mute;

	if (!mute) {
		last_volume = audio_track_get_volume(handle);
		pa_volume = audio_policy_get_pa_volume(handle->stream_type, last_volume);
		SYS_LOG_INF("restore to volume %d, pa_volume %d\n", last_volume, pa_volume);
	} else {
		last_volume = 0;
		pa_volume = -71625;
	}

	hal_aout_channel_set_pa_vol_level(handle->audio_handle, pa_volume);
	hal_aout_channel_mute_ctl(handle->audio_handle, mute);
	return 0;
}

int audio_track_get_volume(struct audio_track_t *handle)
{
	assert(handle);

	return handle->volume;
}

int audio_track_set_samplerate(struct audio_track_t *handle, int sample_rate)
{
	assert(handle);

	handle->sample_rate = sample_rate;
	return 0;
}

int audio_track_get_samplerate(struct audio_track_t *handle)
{
	assert(handle);

	return handle->sample_rate;
}

io_stream_t audio_track_get_stream(struct audio_track_t *handle)
{
	assert(handle);

	return handle->audio_stream;
}

int audio_track_get_fill_samples(struct audio_track_t *handle)
{
	assert(handle);
	if (handle->fill_cnt) {
		SYS_LOG_INF("fill_cnt %d\n", handle->fill_cnt);
	}
	return handle->fill_cnt;
}

int audio_track_compensate_samples(struct audio_track_t *handle, int samples_cnt)
{
#ifdef CONFIG_SYS_IRQ_LOCK
	SYS_IRQ_FLAGS flags;
#endif
	assert(handle);
#ifdef CONFIG_SYS_IRQ_LOCK
	sys_irq_lock(&flags);
#endif
	handle->compensate_samples = samples_cnt;
#ifdef CONFIG_SYS_IRQ_LOCK
	sys_irq_unlock(&flags);
#endif
	return 0;
}

uint32_t audio_track_get_play_time(struct audio_track_t *handle)
{
    uint32_t play_time;
    uint32_t sample_count;
    uint64_t sample_play;
    int32_t sample_fix;

    assert(handle);
    if(!handle->stared)
        return 0;

    uint32_t flags;

    flags = irq_lock();
    sample_play = handle->total_samples_filled + handle->sample_fix;
    sample_fix = handle->sample_fix;
    sample_count = hal_aout_channel_get_sample_cnt(handle->audio_handle) / handle->channels;
    irq_unlock(flags);

    if((sample_play & 0x3FFFll) >= (sample_count & 0x3FFF)) {
        sample_play = (sample_play & ~0x3FFFll) | (sample_count & 0x3FFF);
    } else {
        sample_play = ((sample_play & ~0x3FFFll) | (sample_count & 0x3FFF)) - 0x4000;
    }

    play_time = (sample_play - sample_fix) * 1000 / handle->output_sample_rate_hz;
	return play_time;
}

uint32_t audio_track_get_play_sample_cnt(struct audio_track_t *handle)
{
    if(!handle) {
        return 0;
    }
    return hal_aout_channel_get_sample_cnt(handle->audio_handle);
}

int audio_track_set_lr_channel_enable(struct audio_track_t *handle, bool l_enable, bool r_enable)
{
	assert(handle);

	SYS_LOG_INF("lr enable: %d, %d\n", l_enable, r_enable);
	return hal_aout_lr_channel_enable(handle->audio_handle, l_enable, r_enable);
}

int audio_track_set_fifo_src(struct audio_track_t *handle, bool from_dsp, void *dsp_audio_set_param)
{
	int ret = 0;
	assert(handle);

	SYS_LOG_INF("from dsp: %d\n", from_dsp);

	if (from_dsp) {
        handle->dsp_fifo_src = 1;
		ret = hal_aout_set_fifo_src(handle->audio_handle, handle->channel_id, true, dsp_audio_set_param);
	} else {
		ret = hal_aout_set_fifo_src(handle->audio_handle, handle->channel_id, false, NULL);
	}

	return ret;
}

int audio_track_set_pcmbuf_threshold(struct audio_track_t *handle)
{
    int he_thres;
    int hf_thres;

    switch(handle->stream_type) {
    case AUDIO_STREAM_TTS:
    case AUDIO_STREAM_TIP:
        he_thres = 350;
        hf_thres = he_thres + 0x4;
        hal_aout_set_pcm1_threshold(handle->audio_handle, he_thres, hf_thres);
        break;
    default:
#ifdef CONFIG_AUDIO_OUTPUT_FROM_DSP
    	he_thres = handle->output_sample_rate_hz / 1000 * handle->channels / 3; /*330us*/
#else
    	he_thres = handle->output_sample_rate_hz / 1000 * handle->channels * 1; /*1ms*/
#endif
    	hf_thres = he_thres + 0x4;
    	hal_aout_set_pcm_threshold(handle->audio_handle, he_thres, hf_thres);
        break;
    }

    handle->he_thres = he_thres;

    return 0;
}

int audio_track_set_filter_mode(struct audio_track_t *handle, uint8_t filter_mode)
{	
	hal_aout_channel_set_filter_mode(handle->audio_handle, filter_mode);
	return 0;
}

int audio_track_set_hw_trigger(struct audio_track_t *handle)
{
    if((handle->channel_id == AOUT_FIFO_DAC0) || (handle->channel_id == AOUT_FIFO1_DAC0)) {
        dac_ext_trigger_ctl_t trigger_ctl;

        hal_aout_channel_set_dac_trigger_src(handle->audio_handle, TRIGGER_SRC_TWS_IRQ0);

        memset(&trigger_ctl, 0, sizeof(trigger_ctl));
        //trigger_ctl.t.dac_digital_trigger_en = 1;
        trigger_ctl.t.dac_dsp_drq_trigger_en = 1;
        //trigger_ctl.t.sdm_cnt_trigger_en = 1;
        //trigger_ctl.t.sdm_cnt_lock_en = 1;
        hal_aout_trigger_src_control(handle->audio_handle, &trigger_ctl);

        printk("set hw trigger, fifo ctl: 0x%x, allen: 0x%x, trigger: 0x%x",
            sys_read32(0xc005c004), sys_read32(0xc005c0e0), sys_read32(0xc005c060));
    } else if((handle->channel_id == AOUT_FIFO_I2STX0) || (handle->channel_id == AOUT_FIFO_I2STX1)) {
        i2s_ext_trigger_ctl_t trigger_ctl;

        hal_aout_channel_set_i2s_trigger_src(handle->audio_handle, TRIGGER_SRC_TWS_IRQ0);

        memset(&trigger_ctl, 0, sizeof(trigger_ctl));
        trigger_ctl.t.i2s_fifo_dspdrq_trigger_en = 1;
        hal_aout_i2s_trigger_src_control(handle->audio_handle, &trigger_ctl);
    } else if(handle->channel_id == AOUT_FIFO_SPDIFTX0) {
        spdif_ext_trigger_ctl_t trigger_ctl;

        hal_aout_channel_set_spdif_trigger_src(handle->audio_handle, TRIGGER_SRC_TWS_IRQ0);

        memset(&trigger_ctl, 0, sizeof(trigger_ctl));
        trigger_ctl.t.spdif_fifo_dspdrq_trigger_en = 1;
        hal_aout_spdif_trigger_src_control(handle->audio_handle, &trigger_ctl);
    }
	return 0;
}

