/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback decode mcu.
*/

#include <assert.h>
#include <ringbuff_stream.h>
#include <audio_track.h>
#include "playback_service_inner.h"
#include <acts_ringbuf.h>
#include <section_overlay.h>
#include <soc_regs.h>


#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "playback"
#endif

//#define DECODE_PROFILE

#ifdef DECODE_PROFILE
typedef struct  {
	uint32_t count;
	uint32_t cycles;
    uint32_t cycles_max;
	uint32_t start_cycle;
    uint32_t key;
}profile_counter_t;

static profile_counter_t profile_counter;

static void sys_profile_reset(void)
{
	profile_counter.count = 0;
	profile_counter.cycles = 0;
    profile_counter.cycles_max = 0;
}

static void sys_profile_begin(void)
{
    profile_counter.key = irq_lock();
	profile_counter.start_cycle = k_cycle_get_32();
}

static void sys_profile_end(int samples)
{
    uint32_t run_cycles = k_cycle_get_32() - profile_counter.start_cycle;
    irq_unlock(profile_counter.key);

    profile_counter.cycles += run_cycles;
    if (run_cycles > profile_counter.cycles_max) {
        profile_counter.cycles_max = run_cycles;
    }
    profile_counter.count += samples;
}

static void sys_profile_finish(int sample_rate)
{
    uint64_t run_us = k_cyc_to_us_floor32(profile_counter.cycles);
    uint64_t total_us = profile_counter.count * 1000000ll / sample_rate;
    uint32_t corepll = (sys_read32(COREPLL_CTL) & 0x7F) * 8;
    uint32_t cmu_sysclk = sys_read32(CMU_SYSCLK);
    uint32_t clk_src = cmu_sysclk & 0x7;
    uint32_t clk_div = (cmu_sysclk >> 4) & 0xF;
    uint32_t cpupll = 0;

    switch(clk_src) {
    case 1: //hosc
        cpupll = 32;
        break;
    case 2: //corepll
        cpupll = corepll;
        break;
    case 5: //spll96M
        cpupll = 96;
        break;
    default:
        break;
    }
    switch(clk_div) {
    case 14: //1.5
        cpupll = cpupll * 2 / 3;
        break;
    case 15: //2.5
        cpupll = cpupll * 2 / 5;
        break;
    default: //clk_div+1
        cpupll = cpupll / (clk_div+1);
        break;
    }
    printk("act4 profile: %u khz, coerpll: %u M, sys_pll: %u M\n",
        (uint32_t)(cpupll * 1000 * run_us / total_us), corepll, cpupll);
}

#endif //DECODE_PROFILE

#define MIX_FRAME_LEN (64)

OS_MUTEX_DEFINE(tts_mix_mutex);

typedef struct {
    playback_srv_handle_t *handle[2]; //0 for tts, 1 for tip
    struct dsp_session_buf *mix_stream;
    int8_t start_mix;

    int8_t thread_running;
    int8_t thread_quited;
    os_tid_t tid;

    struct dsp_session *session;
    app_tts_t *app_tts;
} tts_mix_t;

static tts_mix_t tts_mix = {0};

#ifdef CONFIG_DECODER_ACT
//16: 36(globalbuf0)+115*4(globalbuf1)+20(inbuf)+240(outbuf)=756, cpu: 211M
//24: 36(globalbuf0)+114*4(globalbuf1)+20(inbuf)+160(outbuf)=672, cpu: 214M
//48: 36(globalbuf0)+40*4(globalbuf1)+20(inbuf)+80(outbuf)=296, cpu: 7M
int as_decoder_ops_act(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args)
{
    int ret = 0;

    switch(cmd) {
    case AD_CMD_OPEN:
        {
            ascodec_param_t *as_dec = (ascodec_param_t*)args;
            storage_io_t *io = (storage_io_t*)as_dec->param;
            parser_act4_t parser_pcm;
            unsigned short act4_type = 0;
            unsigned char ch_sr_info = 0, ch_bit = 0, sr_bit = 0;
            int ret;

            ret = io->read(&act4_type, sizeof(short), 1, io);
            if((ret != sizeof(short)) || (act4_type != 0xf8c6)) {
                SYS_LOG_ERR("invalid type: %x", act4_type);
                return -1;
            }

            ret = io->read(&ch_sr_info, sizeof(char), 1, io);
            if(ret != sizeof(char)) {
                return -1;
            }

            ch_bit = (ch_sr_info & 0xf);
            sr_bit = ((ch_sr_info >> 4 )& 0xf);

            if (sr_bit == 1){
                parser_pcm.samplerate = 16000;
                if((as_dec->global_buf_len[0] < 496) || (as_dec->share_buf_len[0] < 240)) {
                    SYS_LOG_ERR("no enough: %d, %d", as_dec->global_buf_len[0], as_dec->share_buf_len[0]);
                    return -1;
                }
            }else if (sr_bit == 2) {
                parser_pcm.samplerate = 24000;
                if((as_dec->global_buf_len[0] < 492) || (as_dec->share_buf_len[0] < 160)) {
                    SYS_LOG_ERR("no enough: %d, %d", as_dec->global_buf_len[0], as_dec->share_buf_len[0]);
                    return -1;
                }
            }else if (sr_bit == 3) {
                parser_pcm.samplerate = 48000;
            }else{
                return -1;
            }

            parser_pcm.channels = ch_bit+1;//1;//2;
            parser_pcm.bitrate = 4 * parser_pcm.samplerate;//48000*4;//24000*4;//16000*4;

            as_dec->param = &parser_pcm;
            as_dec->global_buf_addr[1] = as_dec->global_buf_addr[0] + 36;
            as_dec->global_buf_len[1] = as_dec->global_buf_len[0] - 36;
            as_dec->global_buf_len[0] = 36;

            ret = as_decoder_ops_act4(NULL, AD_CMD_OPEN, (unsigned int)as_dec);

            printk("act4 open, ret: %d, hnd: %p, chn: %d, samples rate: %d\n",
                ret, as_dec->hnd, parser_pcm.channels, parser_pcm.samplerate);
            if(as_dec->hnd) {
                *(void**)hnd = as_dec;
            }
            as_dec->param = io;
        }
        break;
    case AD_CMD_CLOSE:
        {
            ascodec_param_t *as_dec = (ascodec_param_t*)args;
            ret = as_decoder_ops_act4(as_dec->hnd, AD_CMD_CLOSE, args);
        }
        break;
    case AD_CMD_FRAME_PROCESS:
        {
            ascodec_param_t *as_dec = (ascodec_param_t*)hnd;
            asout_pcm_t *asout_pcm = (asout_pcm_t*)args;
            storage_io_t *io = (storage_io_t*)as_dec->param;
            char *inbuf = (char*)as_dec->share_buf_addr[2];
            asdec_frame_info_t frame_info;
            short package_size = 20;

    		ret = io->read(inbuf, sizeof(char), package_size, io);
    		if(ret != package_size) {
                printf("io read fail: %d\n", ret);
    			return -2;
    		}

            memset(&frame_info, 0, sizeof(asdec_frame_info_t));
    		frame_info.asin_bs.bs = inbuf;
    		frame_info.asin_bs.len = package_size;

    		ret = as_decoder_ops_act4(as_dec->hnd, AD_CMD_FRAME_PROCESS, (unsigned int)&frame_info);
            if(0 == ret) {
                memcpy(asout_pcm, &frame_info.asout_pcm, sizeof(asout_pcm_t));
            }
        }
        break;
    case AD_CMD_CHUNK_RESET:
        {
            //ascodec_param_t *as_dec = (ascodec_param_t*)args;
            //ret = as_decoder_ops_act4(as_dec->hnd, AD_CMD_CHUNK_RESET, args);
        }
        break;
    case AD_CMD_MEM_REQUIRE:
        {
            as_mem_info_t *as_meminfo = (as_mem_info_t*)args;
            as_meminfo->global_buf_len[0] = 196; //496;
            as_meminfo->share_buf_len[0] = 80; //240;
        }
        break;
    default:
        break;
    }

    return ret;
}
#endif //CONFIG_DECODER_ACT

static void mix_pcm_16bit_16bit(short *outbuf, short *inbuf, int len)
{
	for (int i = 0; i < len; ++i, outbuf++, inbuf++) {
        int tmp = (int)*inbuf + *outbuf;
        if(tmp > INT16_MAX) {
            *outbuf = INT16_MAX;
    	} else if(tmp < INT16_MIN) {
            *outbuf = INT16_MIN;
    	} else {
            *outbuf = tmp;
    	}
	}
}

static int _playback_get_pcm_frame(playback_srv_handle_t *handle, short **buf, uint8_t decode_only)
{
    playback_mcu_handle_t *mcu_handle = &handle->mcu;
	media_decoder_t *decoder = mcu_handle->mcu_decoder;
	as_decoder_ops_t decoder_ops = decoder->decoder_ops;
    int real_read_bytes = 0;
    uint32_t bytes = MIX_FRAME_LEN * sizeof(short);
	int ret = 0;

    if (handle->format == PCM_MCU_TYPE) {
        if(decode_only) {
            return 0;
        }

        real_read_bytes = stream_get_length(handle->input_stream);
        if (real_read_bytes > bytes) {
            real_read_bytes = bytes;
        }

        if (real_read_bytes == 0) {
            printk("%d dec finish\n", handle->stream_type);
            return -1;
        }

        stream_read(handle->input_stream, mcu_handle->pcm_buf, real_read_bytes);
        *buf = mcu_handle->pcm_buf;

        //printk("get pcm by tip, readL:%d, inputL:%d\n", 
        //                    real_read_bytes,
        //                    stream_get_length(handle->input_stream));
    } else {
        if (decoder->asout_pcm.samples <= 0) {
#ifdef DECODE_PROFILE
            if(handle->stream_type == AUDIO_STREAM_TTS) {
                sys_profile_begin();
            }
#endif // DECODE_PROFILE

        	ret = decoder_ops(decoder->libdec_hnd, AD_CMD_FRAME_PROCESS, (unsigned int)&decoder->asout_pcm);

#ifdef DECODE_PROFILE
            if(handle->stream_type == AUDIO_STREAM_TTS) {
                sys_profile_end(decoder->asout_pcm.samples);
            }
#endif // DECODE_PROFILE

        	if (ret) {
        		printk("%d dec finish\n", handle->stream_type);
        		return -1;
        	}
        }

        if(decode_only) {
            return 0;
        }

        real_read_bytes = decoder->asout_pcm.samples * sizeof(short); 
        if (real_read_bytes > bytes) {
            real_read_bytes = bytes;
        }

        *buf = decoder->asout_pcm.pcm[0];
        decoder->asout_pcm.pcm[0] = (uint8_t *)decoder->asout_pcm.pcm[0] + real_read_bytes;
        decoder->asout_pcm.samples -= real_read_bytes / sizeof(short);

        //printk("get pcm by buf, readLL:%d, decSam:%d, inputL:%d\n", 
        //                    real_read_bytes, 
        //                    decoder->asout_pcm.samples,
        //                    stream_get_length(handle->input_stream));
    }

    soft_volume_process(&mcu_handle->volume, *buf, real_read_bytes / sizeof(short));
    fade_process(&mcu_handle->fade, (int32_t *)*buf, real_read_bytes / sizeof(short));
    return real_read_bytes;
}

static void tts_mix_stop(void)
{
    int count = 0;

    if((!tts_mix.handle[0] || tts_mix.handle[0]->decode_completed)
        && (!tts_mix.handle[1] || tts_mix.handle[1]->decode_completed)
        && tts_mix.start_mix) {

        tts_mix.start_mix = 0;
        while(dsp_session_buf_length(tts_mix.mix_stream) && (count++ < 20)) {
            os_sleep(1);
        }

        dsp_session_submit_command(tts_mix.session, DSP_CMD_TTS_STOP, 0, NULL, 0, NULL);
        while(tts_mix.app_tts->start && (count++ < 20)) {
            os_sleep(1);
        }
    }
}

static void tts_mix_thread_loop(void *p1, void *p2, void *p3)
{
    short *pcm_buf_tts = NULL;
    short *pcm_buf_tip = NULL;
    int len_tts = 0;
    int len_tip = 0;

	do {
		os_mutex_lock(&tts_mix_mutex, OS_FOREVER);
        if(dsp_session_buf_space(tts_mix.mix_stream) < MIX_FRAME_LEN * sizeof(short)) {
            if(tts_mix.handle[0] && !tts_mix.handle[0]->decode_completed) {
                _playback_get_pcm_frame(tts_mix.handle[0], &pcm_buf_tts, 1);
            }
            if(tts_mix.handle[1] && !tts_mix.handle[1]->decode_completed) {
                _playback_get_pcm_frame(tts_mix.handle[1], &pcm_buf_tip, 1);
            }
            if(dsp_session_buf_space(tts_mix.mix_stream) < MIX_FRAME_LEN * sizeof(short)) {
                os_mutex_unlock(&tts_mix_mutex);
                os_sleep(2);
                continue;
            }
        }
        if((!tts_mix.handle[0] || tts_mix.handle[0]->decode_completed)
            && (!tts_mix.handle[1] || tts_mix.handle[1]->decode_completed)) {
            os_mutex_unlock(&tts_mix_mutex);
            os_sleep(2);
            continue;
        }

        if(tts_mix.handle[0] && !tts_mix.handle[0]->decode_completed && !len_tts) {
            len_tts = _playback_get_pcm_frame(tts_mix.handle[0], &pcm_buf_tts, 0);
            if(len_tts <= 0) {
                tts_mix.handle[0]->decode_completed = 1;
                tts_mix_stop();
                os_mutex_unlock(&tts_mix_mutex);

                tts_mix.handle[0]->decode_stop_event_pending = 1;
        		SYS_LOG_INF("play completed\n");
                continue;
            }
        }
        if(tts_mix.handle[1] && !tts_mix.handle[1]->decode_completed && !len_tip) {
            len_tip = _playback_get_pcm_frame(tts_mix.handle[1], &pcm_buf_tip, 0);
            if(len_tip <= 0) {
                tts_mix.handle[1]->decode_completed = 1;
                tts_mix_stop();
        		os_mutex_unlock(&tts_mix_mutex);

                tts_mix.handle[0]->decode_stop_event_pending = 1;
        		SYS_LOG_INF("play completed\n");
                continue;
            }
        }

        if((len_tts > 0) && (len_tip > 0)) {
            int mix_len = min(len_tts, len_tip);
            mix_pcm_16bit_16bit(pcm_buf_tts, pcm_buf_tip, mix_len / sizeof(short));
            dsp_session_buf_write(tts_mix.mix_stream, pcm_buf_tts, mix_len);

            len_tts -= mix_len;
            len_tip -= mix_len;
            pcm_buf_tts = pcm_buf_tts + mix_len / sizeof(short);
            pcm_buf_tip = pcm_buf_tip + mix_len / sizeof(short);
        } else if(len_tts > 0) {
            dsp_session_buf_write(tts_mix.mix_stream, pcm_buf_tts, len_tts);
            len_tts = 0;
        } else if(len_tip > 0) {
            dsp_session_buf_write(tts_mix.mix_stream, pcm_buf_tip, len_tip);
            len_tip = 0;
        } else {
        }

        if(!tts_mix.start_mix) {
            if(dsp_session_buf_space(tts_mix.mix_stream) < MIX_FRAME_LEN * sizeof(short)) {
                tts_mix.start_mix = 1;
                RINGBUF_TYPE ttsbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(tts_mix.mix_stream));
                dsp_session_submit_command(tts_mix.session, DSP_CMD_TTS_START, 0, &ttsbuf, sizeof(ttsbuf), NULL);
            }
        } else {
            if(tts_mix.app_tts->drop) {
                tts_mix.app_tts->drop = 0;
                SYS_LOG_ERR("tts drop");
            }
        }

        os_mutex_unlock(&tts_mix_mutex);
	} while (tts_mix.thread_running);

	os_thread_priority_set(os_current_get(), -CONFIG_NUM_COOP_PRIORITIES);
	tts_mix.thread_quited = true;
}

static void tts_mix_add_stream(playback_srv_handle_t *handle)
{
    app_main_t *app_info;

    if((handle->stream_type != AUDIO_STREAM_TTS) && (handle->stream_type != AUDIO_STREAM_TIP)) {
        return;
    }

    if(NULL == tts_mix.mix_stream){
        char *mix_buf = media_mem_get_cache_pool(OUTPUT_PLAYBACK, AUDIO_STREAM_TTS);
        char *thread_stack = media_mem_get_cache_pool(CODEC_STACK, AUDIO_STREAM_TTS);
        if(!mix_buf || !thread_stack) {
    		SYS_LOG_WRN("malloc failed\n");
    		return;
    	}

        tts_mix.session = dsp_open_global_session(NULL);
        if(!tts_mix.session){
            SYS_LOG_ERR("dsp session null");
    		return;
        }

        app_info = (app_main_t*)dsp_session_get_app_info(tts_mix.session);
        tts_mix.app_tts = &app_info->tts;

        tts_mix.mix_stream = dsp_session_buf_init(NULL,
            media_mem_get_cache_pool(OUTPUT_PLAYBACK, AUDIO_STREAM_TTS),
            media_mem_get_cache_pool_size(OUTPUT_PLAYBACK, AUDIO_STREAM_TTS));

    	tts_mix.thread_quited = 0;
        tts_mix.thread_running = 1;
        tts_mix.start_mix = 0;
    	tts_mix.tid = (os_tid_t)os_thread_create(
    			thread_stack, media_mem_get_cache_pool_size(CODEC_STACK, AUDIO_STREAM_TTS),
    			tts_mix_thread_loop, NULL, NULL, NULL,
    			CONFIG_TTS_THREAD_PRIORITY, 0, OS_NO_WAIT);
    	os_thread_name_set(tts_mix.tid, "tts_mix");
    }

    os_mutex_lock(&tts_mix_mutex, OS_FOREVER);
    if(handle->stream_type == AUDIO_STREAM_TTS) {
        tts_mix.handle[0] = handle;
    } else {
        tts_mix.handle[1] = handle;
    }
    os_mutex_unlock(&tts_mix_mutex);
}

static void tts_mix_remove_stream(playback_srv_handle_t *handle)
{
    int count = 0;

    if((handle->stream_type != AUDIO_STREAM_TTS) && (handle->stream_type != AUDIO_STREAM_TIP)) {
        return;
    }

    if(!tts_mix.thread_running) {
        SYS_LOG_ERR("err stat\n");
        return;
    }

    os_mutex_lock(&tts_mix_mutex, OS_FOREVER);
    if(handle->stream_type == AUDIO_STREAM_TTS) {
        tts_mix.handle[0] = NULL;
    } else {
        tts_mix.handle[1] = NULL;
    }
    os_mutex_unlock(&tts_mix_mutex);

    if(!tts_mix.handle[0] && !tts_mix.handle[1]) {
        tts_mix.thread_running = 0;

        if(tts_mix.tid) {
    		os_thread_prepare_terminal((int)tts_mix.tid);
    		while (!tts_mix.thread_quited && (count++ < 300)) {
    			os_sleep(1);
    		}
            if(count >= 300) {
                SYS_LOG_ERR("timeout\n");
            }

    		os_thread_wait_terminal((int)tts_mix.tid);
    		tts_mix.tid = NULL;
        }

        if(tts_mix.mix_stream) {
            dsp_session_buf_destroy(tts_mix.mix_stream);
            tts_mix.mix_stream = NULL;
        }

        if(tts_mix.session) {
            dsp_close_global_session(tts_mix.session);
            tts_mix.session = NULL;
        }
    }
}

static void playback_mcu_update_soft_volume(playback_srv_handle_t *handle, int init)
{
    playback_mcu_handle_t *mcu_handle = &handle->mcu;
    int32_t vol = 0;
    int volume_level;

    volume_level = audio_system_get_stream_volume(handle->stream_type);
    if(volume_level) {
        vol = media_db_to_coef30(audio_policy_get_da_volume(handle->stream_type, volume_level));
    }

    if(init) {
        soft_volume_init(&mcu_handle->volume, handle->sample_rate_hz/1000, handle->channels, 3, vol);
    } else {
        //no sync volume when tts playing
        //soft_volume_set_coef(&mcu_handle->volume, vol);
    }
}

static int _playback_init_decoder_library_mcu(enum media_type type)
{
#ifdef CONFIG_SECTION_OVERLAY
	int overlay_id;

	overlay_id = codec_get_overlay_id(type, CODEC_DEC);
	if (overlay_id > 0) {
		overlay_section_init(overlay_id);
	}
#endif

	return 0;
}

static void _playback_decoder_cleanup_mcu(playback_srv_handle_t *handle)
{
    playback_mcu_handle_t *mcu_handle = &handle->mcu;

	if (mcu_handle->mcu_decoder) {
		media_decoder_t *decoder = mcu_handle->mcu_decoder;

		if (decoder->as_dec.param)
			storage_io_unwrap_stream((storage_io_t *)decoder->as_dec.param);

		if (decoder->libdec_hnd)
			decoder->decoder_ops(decoder->libdec_hnd, AD_CMD_CLOSE, 0);

		media_mem_free(decoder);
		mcu_handle->mcu_decoder = NULL;
	}
    if (mcu_handle->pcm_buf) {
		media_mem_free(mcu_handle->pcm_buf);
		mcu_handle->pcm_buf = NULL;
	}
}

int playback_decoder_close_mcu(playback_srv_handle_t *handle)
{
	_playback_decoder_cleanup_mcu(handle);
	return 0;
}

int playback_decoder_init_mcu(playback_srv_handle_t *handle, media_init_param_t *param)
{
    //media_playback_param_t *playback = param->playback;
    playback_mcu_handle_t *mcu_handle = &handle->mcu;
	media_decoder_t *decoder = NULL;
	as_decoder_ops_t decoder_ops = NULL;
	as_mem_info_t as_meminfo;
	int global_size, share_size;
	int ret = 0;

	mcu_handle->mcu_decoder = media_mem_malloc(sizeof(media_decoder_t), MCU_MEMORY);
	if (!mcu_handle->mcu_decoder)
		return -ENOMEM;

	memset(mcu_handle->mcu_decoder, 0, sizeof(media_decoder_t));

	if (handle->format == PCM_MCU_TYPE) {
        mcu_handle->pcm_buf = media_mem_malloc(MIX_FRAME_LEN * sizeof(short), MCU_MEMORY);
        if(NULL == mcu_handle->pcm_buf) {
            media_mem_free(mcu_handle->mcu_decoder);
            return -ENOMEM;
        }

        //pcm no need decode
        return 0;
	}

	decoder_ops = codec_get_ops(handle->format, CODEC_DEC);
	if (!decoder_ops)
		return -EINVAL;

	_playback_init_decoder_library_mcu(handle->format);

	decoder = mcu_handle->mcu_decoder;
	decoder->decoder_ops = decoder_ops;

	decoder->as_dec.param = (void *)storage_io_wrap_stream(handle->input_stream);
	if (!decoder->as_dec.param) {
		SYS_LOG_ERR("storage_io_wrap_stream failed\n");
		ret = -ENOMEM;
		goto err_exit;
	}

	memset(&as_meminfo, 0, sizeof(as_meminfo));
	decoder_ops(NULL, AD_CMD_MEM_REQUIRE, (unsigned int)&as_meminfo);

	global_size = media_mem_get_cache_pool_size(DECODER_GLOBAL_DATA, param->stream_type);
	share_size = media_mem_get_cache_pool_size(DECODER_SHARE_DATA, param->stream_type);
	if ((as_meminfo.global_buf_len[0] > global_size) ||
		(as_meminfo.share_buf_len[0] > share_size)) {
		SYS_LOG_ERR("mem lack (g: %d < %d, s: %d < %d)\n",
				global_size, as_meminfo.global_buf_len[0],
				share_size, as_meminfo.share_buf_len[0]);
		ret = -ENOMEM;
		goto err_exit;
	}

	SYS_LOG_INF("global size:%d/%d, share size:%d/%d\n",
    	as_meminfo.global_buf_len[0], global_size, as_meminfo.share_buf_len[0], share_size);

	decoder->as_dec.global_buf_len[0] = global_size;
	if (decoder->as_dec.global_buf_len[0] > 0) {
		decoder->as_dec.global_buf_addr[0] = media_mem_get_cache_pool(
				DECODER_GLOBAL_DATA, param->stream_type);
		memset(decoder->as_dec.global_buf_addr[0], 0, decoder->as_dec.global_buf_len[0]);
	}

	decoder->as_dec.share_buf_len[0] = share_size;
	if (decoder->as_dec.share_buf_len[0] > 0) {
		decoder->as_dec.share_buf_addr[0] = media_mem_get_cache_pool(
				DECODER_SHARE_DATA, param->stream_type);
	}

    if((handle->stream_type == AUDIO_STREAM_TTS) || (handle->stream_type == AUDIO_STREAM_TIP)) {
        decoder->as_dec.share_buf_addr[2] = media_mem_get_cache_pool(INPUT_PLAYBACK, AUDIO_STREAM_TTS);
        decoder->as_dec.share_buf_len[2] = media_mem_get_cache_pool_size(INPUT_PLAYBACK, AUDIO_STREAM_TTS);
    }

	decoder->as_dec.output_bps = 16;
	ret = decoder_ops(&decoder->libdec_hnd, AD_CMD_OPEN, (unsigned int)&decoder->as_dec);
	if (ret || !decoder->libdec_hnd) {
		SYS_LOG_ERR("AD_CMD_OPEN fail (ret=%d)!\n", ret);
		ret = -EINVAL;
		goto err_exit;
	}

	decoder_ops(decoder->libdec_hnd, AD_CMD_CHUNK_RESET, 0);
    playback_mcu_update_soft_volume(handle, 1);
    fade_init(&mcu_handle->fade);

	return 0;
err_exit:
	_playback_decoder_cleanup_mcu(handle);
	return ret;
}

int playback_decoder_seek_mcu(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage)
{
    return 0;
}

int playback_decoder_heavy_loop_mcu(playback_srv_handle_t *handle)
{
	return 0;
}

int playback_decoder_loop_mcu(playback_srv_handle_t *handle)
{
    if(handle->decode_stop_event_pending) {
        handle->decode_stop_event_pending = 0;
        playback_do_event(handle, PLAYBACK_EVENT_STOP_COMPLETE, NULL, 0);
    }
	return 0;
}

int playback_decoder_get_state_mcu(playback_srv_handle_t *handle, int state_type)
{
	return 0;
}

int playback_decoder_pause_mcu(playback_srv_handle_t *handle)
{
	handle->play_paused = 1;
	return 0;
}

int playback_decoder_resume_mcu(playback_srv_handle_t *handle)
{
	handle->play_paused = 0;
	return 0;
}

int playback_decoder_start_mcu(playback_srv_handle_t *handle)
{
#ifdef DECODE_PROFILE
    if(handle->stream_type == AUDIO_STREAM_TTS) {
        sys_profile_reset();
    }
#endif // DECODE_PROFILE

	handle->play_started = 0;
	handle->play_paused = 0;
	handle->play_completed = 0;
	handle->decode_completed = 0;

    tts_mix_add_stream(handle);
	return 0;
}

int playback_decoder_stop_mcu(playback_srv_handle_t *handle)
{
    tts_mix_remove_stream(handle);
	handle->play_completed = 1;

#ifdef DECODE_PROFILE
    if(handle->stream_type == AUDIO_STREAM_TTS) {
        sys_profile_finish(handle->sample_rate_hz);
    }
#endif // DECODE_PROFILE
	return 0;
}

int playback_decoder_get_parameter_mcu(playback_srv_handle_t *handle, media_param_t *param)
{
	switch (param->type) {
	case MEDIA_PARAM_MEDIAINFO:
	case MEDIA_PARAM_BREAKPOINT:
	default:
		return -EINVAL;
	}
}

int playback_decoder_set_parameter_mcu(playback_srv_handle_t *handle, media_param_t *param)
{
    playback_mcu_handle_t *mcu_handle = &handle->mcu;
	int ret = -EINVAL;

	if (param->type == MEDIA_PARAM_UPDATE_VOLUME) {
        os_mutex_lock(&tts_mix_mutex, OS_FOREVER);
		playback_mcu_update_soft_volume(handle, 0);
        os_mutex_unlock(&tts_mix_mutex);
        return 0;
	}
    if(param->type == MEDIA_EFFECT_EXT_FADEOUT) {
        fade_config(&mcu_handle->fade, handle->sample_rate_output_hz, handle->channels,
            FADE_STA_OUT, (uint32_t)param->pbuf, (handle->sample_bits == 32) ? 2 : 1);
        return 0;
    }

	return ret;
}

