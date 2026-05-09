/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback decode dsp.
*/

#include <mem_manager.h>
#include <media_mem.h>
#include <dsp/dsp_hal_defs.h>
#include <dsp/app_cmd.h>
#include <string.h>
#include <audio_system.h>
#include <audio_track.h>
#include "audio_processor.h"
#include "playback_service.h"
#include "playback_service_inner.h"
#include "sdfs.h"
#ifdef CONFIG_PARSER_SERVICE
#include "parser_service.h"
#endif

#if defined(CONFIG_SYS_LOG)
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "playback"
#endif

#define DEBUG_LATENCY_LOG

enum {
    DSP_CMD_PLAYBACK_OPEN,
    DSP_CMD_PLAYBACK_PREPARE, // 1
	DSP_CMD_PLAYBACK_START, // 2
    DSP_CMD_PLAYBACK_STOP, // 3
    DSP_CMD_PLAYBACK_CLOSE, // 4
    DSP_CMD_PLAYBACK_SET_DECODER_PARAM, // 5, struct decoder_dspfunc_params
    DSP_CMD_PLAYBACK_SET_NAV_PARAM, // 6, media_nav_param_t
    DSP_CMD_PLAYBACK_SET_STREAM_END, // 7
    DSP_CMD_PLAYBACK_FADE_IN, // 8, command->sub_cmd
    DSP_CMD_PLAYBACK_FADE_OUT, // 9, command->sub_cmd
    DSP_CMD_PLAYBACK_SET_VOLUME, // A, dsp_playback_vol_t
    DSP_CMD_PLAYBACK_PAUSE, // B
    DSP_CMD_PLAYBACK_RESUME, // C
    DSP_CMD_PLAYBACK_SEEK, // D
    DSP_CMD_PLAYBACK_SET_DAE, // E
    DSP_CMD_PLAYBACK_SET_PLAYTIME, // F
    DSP_CMD_PLAYBACK_SET_DEBUG_DUMP, // 10, struct decoder_dspfunc_debug
    DSP_CMD_PLAYBACK_SET_URGENT_FADE_TIME, // 11, command->sub_cmd
    DSP_CMD_PLAYBACK_SET_USER_EQ, // 12, user_eq_para_t*
    DSP_CMD_PLAYBACK_SET_DYNAMIC_EQ, // 13, user_deq_para_t
    DSP_CMD_PLAYBACK_PSH_ENABLE, // 14, command->sub_cmd
    DSP_CMD_PLAYBACK_SET_PSH_LEVEL, // 15, command->sub_cmd, 5 ~ -5
    DSP_CMD_PLAYBACK_SET_PHASE_DEGREE, // 16, command->sub_cmd, 0 ~ 360
};


#include <zephyr/shell/shell.h>
int shell_cmd_dump_dsp_info(const struct shell *shell_p, size_t argc, char **argv);

//#define ENABLE_PLAYER_DUMPSTREAM
#ifdef ENABLE_PLAYER_DUMPSTREAM
static io_stream_t dumpstream = NULL;
static unsigned int dumpstream_count = 0;
static int dumpstream_size = 0;

static void _player_open_dumpstream(playback_srv_handle_t *handle)
{
	char buffer[16];
	snprintf(buffer, sizeof(buffer), "/SD:/%u.raw", dumpstream_count++);
	dumpstream = file_stream_create((void *)buffer);
    dumpstream_size = 0;
	if (dumpstream) {
		int ret = stream_open(dumpstream, MODE_OUT);
		if (ret) {
			SYS_LOG_WRN("open dumpstream file %s failed (ret=%d)\n", buffer, ret);
			stream_destroy(dumpstream);
			dumpstream = NULL;
		} else {
			SYS_LOG_INF("open dumpstream file %s\n", buffer);
		}
	}
}

static void _player_close_dumpstream(playback_srv_handle_t *handle)
{
	if (dumpstream) {
		stream_close(dumpstream);
		stream_destroy(dumpstream);
		dumpstream = NULL;
		SYS_LOG_INF("close dumpstream file, size:%d\n", dumpstream_size);
	}
}
#endif

static int _set_dsp_playback_config(playback_dsp_handle_t *dsp_handle, uint16_t cmd, uint16_t sub_cmd, void *data, int len, struct k_sem *sem)
{
    switch(cmd) {
    case DSP_CMD_PLAYBACK_OPEN:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_OPEN;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_OPEN;
        }
        break;
    case DSP_CMD_PLAYBACK_PREPARE:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_PREPARE;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_PREPARE;
        }
        break;
    case DSP_CMD_PLAYBACK_START:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_START;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_START;
        }
        break;
    case DSP_CMD_PLAYBACK_STOP:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_STOP;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_STOP;
        }
        break;
    case DSP_CMD_PLAYBACK_CLOSE:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_CLOSE;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_CLOSE;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_DECODER_PARAM:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_DECODER_PARAM;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_SET_DECODER_PARAM;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_NAV_PARAM:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_NAV_PARAM;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_STREAM_END:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_STREAM_END;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_FADE_IN:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_FADE_IN;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_FADE_IN;
        }
        break;
    case DSP_CMD_PLAYBACK_FADE_OUT:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_FADE_OUT;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_FADE_OUT;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_VOLUME:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_VOLUME;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_SET_VOLUME;
        }
        break;
    case DSP_CMD_PLAYBACK_PAUSE:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_PAUSE;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_RESUME:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_RESUME;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SEEK:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SEEK;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_DAE:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_DAE;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_PLAYTIME:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_PLAYTIME;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_DEBUG_DUMP:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_DEBUG_DUMP;
        } else {
            return -1;
        }
        break;
    case DSP_CMD_PLAYBACK_SET_URGENT_FADE_TIME:
        if(dsp_handle->dsp_func == DSP_CMD_PLAYER) {
            cmd = DSP_CMD_PLAYER_SET_URGENT_FADE_TIME;
        } else {
            cmd = DSP_CMD_LIVE_PLAYER_SET_URGENT_FADE_TIME;
        }
        break;
    case DSP_CMD_PLAYBACK_PSH_ENABLE:
        cmd = DSP_CMD_PLAYER_PSH_ENABLE;
        break;
    case DSP_CMD_PLAYBACK_SET_PSH_LEVEL:
        cmd = DSP_CMD_PLAYER_SET_PSH_LEVEL;
        break;
    
    default:
        return -1;
    }

    return dsp_session_submit_command(dsp_handle->dsp_session_handle, cmd, sub_cmd, data, len, sem);
}

static inline bool is_hfp(playback_srv_handle_t *handle)
{
	switch (handle->format) {
	case MSBC_TYPE:
	case CVSD_TYPE:
		return true;
	default:
		return false;
	}
}

uint16_t get_dsp_stream_type(uint8_t stream_type)
{
	switch (stream_type) {
	case AUDIO_STREAM_LINEIN:
        return DSP_STREAM_TYPE_AUX;
	case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
    case AUDIO_STREAM_USOUND_LIVE_UP:
		return DSP_STREAM_TYPE_USOUND;
    case AUDIO_STREAM_MUSIC:
		return DSP_STREAM_TYPE_BTMUSIC;
    case AUDIO_STREAM_VOICE:
		return DSP_STREAM_TYPE_BTCALL;
    case AUDIO_STREAM_TWS:
		return DSP_STREAM_TYPE_TWS;
    case AUDIO_STREAM_TWS_MIC:
		return DSP_STREAM_TYPE_TWS_MIC;
    case AUDIO_STREAM_AURACAST:
        return DSP_STREAM_TYPE_AURACAST;
    case AUDIO_STREAM_I2S_RX0:
        return DSP_STREAM_TYPE_I2S0;
    case AUDIO_STREAM_I2S_RX1:
        return DSP_STREAM_TYPE_I2S1;
    case AUDIO_STREAM_SPDIF_RX:
        return DSP_STREAM_TYPE_SPDIF;
    case AUDIO_STREAM_AURACAST_MIC:
        return DSP_STREAM_TYPE_AURACAST_MIC;
    case AUDIO_STREAM_LOCAL_MUSIC:
        return DSP_STREAM_TYPE_LOCAL_MUSIC;
	default:
		return DSP_STREAM_TYPE_DEFAULT;
	}
}

static void _playback_stream_observer_notify(
    void *observer, int readoff, int writeoff, int total_size,
    unsigned char *buf, int num, stream_notify_type type)
{
    playback_srv_handle_t *handle = (playback_srv_handle_t *)observer;
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    dsp_pkthdr_t dsp_pkthdr;

    if(STREAM_NOTIFY_WRITE == type) {
        dsp_session_kick(dsp_handle->dsp_session_handle);
        return;
    }
    if((STREAM_NOTIFY_PRE_WRITE != type) || (num <= sizeof(dsp_pkthdr_t)))
        return;

    memcpy(&dsp_pkthdr, buf, sizeof(dsp_pkthdr_t));
    if(stream_get_space(handle->input_stream) < num) {
        handle->status.err_cnt++;
        return;
    }

    //printk("no: %u, size: %u, padding: %u, status: %u\n",
    //    dsp_pkthdr.seq_no, dsp_pkthdr.frame_len, dsp_pkthdr.padding_len, dsp_pkthdr.status);
    if(!os_is_in_isr()) {
        os_mutex_lock(&dsp_handle->stream_mutex, OS_FOREVER);
    }
    dsp_handle->last_stream_time = k_cycle_get_32();
    dsp_handle->delta_stream_time = 0xeeeeeeee;
    if(handle->format == PCM_TYPE) {
        dsp_handle->samples_decoded += num / handle->frame_size;
    } else if(handle->format == SBC_TYPE) {
        dsp_handle->frame_cnt += dsp_pkthdr.frame_cnt;
    } else {
        dsp_handle->frame_cnt++;
    }
    if(!os_is_in_isr()) {
        os_mutex_unlock(&dsp_handle->stream_mutex);
    }

#ifdef ENABLE_PLAYER_DUMPSTREAM
    if((handle->format == SBC_TYPE) || (handle->format == AAC_TYPE)){
		if (dumpstream) {
            dumpstream_size += num;
			stream_write(dumpstream, (void *)buf, num);
		}
    }
#endif

#if 0
    if(((handle->format == MSBC_TYPE) || (handle->format == CVSD_TYPE))
        && dsp_pkthdr.status){
        printk("miss %u\n", dsp_pkthdr.seq_no);
    }
#endif
}

static int _playback_get_pcm_time(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    int stream_samples;
    int pkt_delay;
    int pcm_time = 0;
    uint32_t current_cycle = 0;
    uint32_t samples_play = 0;
    uint32_t samples_decoded_out;

    if(!dsp_handle->session_outbuf_hdr || !dsp_handle->dsp_player) {
        if(handle->stream_type == AUDIO_STREAM_USOUND_LIVE_DOWN) {
            //only for start uac live playback
            return dsp_handle->samples_decoded *   1000000ll / handle->sample_rate_hz;
        }
        return 0;
    }

    if(dsp_handle->sample_cnt_ver != dsp_handle->dsp_player->sample_cnt_ver) {
        dsp_handle->cycles_player = dsp_handle->dsp_player->cycles_player;
        dsp_handle->sample_cnt_player = dsp_handle->dsp_player->sample_cnt_player;
        dsp_handle->sample_cnt_ver = dsp_handle->dsp_player->sample_cnt_ver;
        dsp_handle->sample_cnt_valid = 1;
    }

    os_mutex_lock(&dsp_handle->stream_mutex, OS_FOREVER);
    uint32_t key = os_irq_lock();

    samples_decoded_out = (uint64_t)dsp_handle->samples_decoded * handle->sample_rate_output_hz / handle->sample_rate_hz;
    if(dsp_handle->sample_cnt_valid) {
        current_cycle = k_cycle_get_32();
        samples_play = dsp_handle->sample_cnt_player
            + k_cyc_to_us_floor32(current_cycle - dsp_handle->cycles_player) * (uint64_t)handle->sample_rate_output_hz / 1000000
            - dsp_handle->last_sample_cnt;
    }
    //printk("cnt: %u, %u, %u, %u, %u, %u\n",
    ///    dsp_handle->cycles_player, dsp_handle->sample_cnt_player,
    //    dsp_handle->last_sample_cnt, current_cycle, samples_play, samples_decoded_out);

    while(samples_decoded_out < samples_play) {
        dsp_pkthdr_t dsp_pkthdr;

        if(dsp_session_buf_length(dsp_handle->session_outbuf_hdr) < sizeof(dsp_pkthdr))
            break;

        // read info of every decoded frame, padding_len is decoded frame length in bytes
        dsp_session_buf_read(dsp_handle->session_outbuf_hdr, &dsp_pkthdr, sizeof(dsp_pkthdr));
        //printk("play no: %u, size: %u, padding: %u\n",
        //    dsp_pkthdr.seq_no, dsp_pkthdr.frame_len, dsp_pkthdr.padding_len);

        uint16_t pkt_samples = dsp_pkthdr.padding_len / handle->frame_size;
        dsp_handle->frame_cnt--;
        dsp_handle->samples_decoded += pkt_samples;
        samples_decoded_out = (uint64_t)dsp_handle->samples_decoded * handle->sample_rate_output_hz / handle->sample_rate_hz;

        if (dsp_pkthdr.padding_len > 0) {
            if((dsp_handle->frame_samples != pkt_samples) && (handle->format == SBC_TYPE)) {
                dsp_handle->frame_samples = pkt_samples;
                //printk("frame samples: %d, len: %d\n", dsp_handle->frame_samples, dsp_pkthdr.frame_len);
            }
        }
    }

    if((samples_play >= handle->sample_rate_output_hz) && (dsp_handle->samples_decoded >= handle->sample_rate_hz)) {
        samples_play -= handle->sample_rate_output_hz;
        dsp_handle->last_sample_cnt += handle->sample_rate_output_hz;
        dsp_handle->samples_decoded -= handle->sample_rate_hz;
    }

    // 2. rawdata stored, samples
    stream_samples = dsp_handle->frame_cnt * dsp_handle->frame_samples + dsp_handle->samples_decoded;

    // 5. delta time from last received pkt, us (might be incorrect when a2dp)
    if ((is_hfp(handle) || (dsp_handle->last_stream_time > 0))
        && (dsp_handle->delta_stream_time == 0xeeeeeeee)
        && dsp_handle->sample_cnt_valid) {
        dsp_handle->delta_stream_time = k_cyc_to_us_floor32(current_cycle - dsp_handle->last_stream_time);
    }

    if (dsp_handle->delta_stream_time == 0xeeeeeeee) {
        pkt_delay = 0;
    } else {
        pkt_delay = dsp_handle->delta_stream_time;
    }

    pcm_time = stream_samples * 1000000ll / handle->sample_rate_hz
        - samples_play * 1000000ll / handle->sample_rate_output_hz;
    //printk("pt: %d, sample: %d, delay: %d, cnt: %u, %u, %u\n",
    //    pcm_time, stream_samples, pkt_delay,
    //    dsp_handle->frame_cnt, dsp_handle->frame_samples, dsp_handle->samples_decoded);

    os_irq_unlock(key);
    os_mutex_unlock(&dsp_handle->stream_mutex);
    
    return (pcm_time + pkt_delay);
}

#if 0
static void _playback_init_dsp_play_time(playback_srv_handle_t *handle, uint16_t playtime_us)
{
	struct dspfunc_play_ontime_params play_ontime_param;

	memset(&play_ontime_param, 0x0, sizeof(play_ontime_param));

	if(handle->format == NAV_TYPE || handle->format == PCM_TYPE) {
		play_ontime_param.play_ontime_enable = 1;
		play_ontime_param.play_ontime_mode = PLAY_ONTIME_LATENCY;
		play_ontime_param.time_val_lo = handle->latency_us;
		play_ontime_param.play_flag = NULL;
		_set_dsp_post_process_config(handle, DSP_POST_CONFIG_PLAY_ONTIME, sizeof(play_ontime_param), &play_ontime_param);
	}
}
#endif

static void playback_output_update_soft_volume(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    dsp_playback_vol_t dsp_playback_vol;
    dsp_vol_t dsp_lte_vol;
    int volume_level;
    int volume_db;

    if (!dsp_handle->dsp_session_handle)
		return;

    volume_level = audio_system_get_stream_volume(handle->stream_type);
    dsp_playback_vol.vol = media_db_to_coef30(audio_policy_get_da_volume(handle->stream_type, volume_level));
    dsp_playback_vol.vol_after_dae = media_db_to_coef30(audio_policy_get_after_dae_da_volume(handle->stream_type, volume_level));
    if(volume_level == 0) {
        dsp_playback_vol.vol = 0;
    }

    _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_VOLUME, 0,
            &dsp_playback_vol, sizeof(dsp_playback_vol), NULL);
    SYS_LOG_INF("volume_level:%d vol:%d/0x%x vol_dae:%d/0x%x",
        volume_level,
        audio_policy_get_da_volume(handle->stream_type, volume_level), dsp_playback_vol.vol,
        audio_policy_get_after_dae_da_volume(handle->stream_type, volume_level), dsp_playback_vol.vol_after_dae);

    if (handle->post_processor)
		audio_processor_set_parameter(handle->post_processor, MEDIA_EFFECT_EXT_SET_VOLUME, (void*)volume_level, 0);

    //lte volume compensate
    if(dsp_handle->dsp_player) {
        volume_level = audio_system_get_stream_volume(AUDIO_STREAM_DEFAULT);
        volume_db = -(audio_policy_get_da_volume(AUDIO_STREAM_DEFAULT, volume_level)
            + audio_policy_get_after_dae_da_volume(AUDIO_STREAM_DEFAULT, volume_level))/3;
    } else {
        volume_db = 0;
    }

    dsp_lte_vol.vol = media_db_to_coef15(volume_db);
    dsp_session_submit_command(dsp_handle->dsp_session_handle, DSP_CMD_KARAOKE_SET_LTE_COMPENSATE_VOL, 0, &dsp_lte_vol, sizeof(dsp_lte_vol), NULL);
    SYS_LOG_INF("lte volume compensate: %d, 0x%x\n", volume_db, dsp_lte_vol.vol);
}

static void _playback_init_dsp_decoder_param(playback_srv_handle_t *handle, media_init_param_t *param)
{
    media_playback_param_t *playback = param->playback;
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	struct decoder_dspfunc_params decoder_params;
    int sub_format = 0;

    memset(&decoder_params, 0, sizeof(decoder_params));

#ifdef CONFIG_PARSER_SERVICE
    media_srv_handle_t *media_handle = handle->media_srv_handle;
	parser_public_info_t *parser_info = media_handle->subsrv_handles[MEDIA_PARSER] ?
			parser_service_get_public_info(media_handle->subsrv_handles[MEDIA_PARSER]) : NULL;

	if (parser_info) {
        int *parser_param = (int*)media_mem_get_cache_pool(PARSER_PARAM_BUFFER, param->stream_type);

        if(parser_info->ap_info.buf_len > media_mem_get_cache_pool_size(PARSER_PARAM_BUFFER, param->stream_type)) {
            SYS_LOG_ERR("parser buf too large: %d\n", parser_info->ap_info.buf_len);
            return;
        }

		memcpy(parser_param, parser_info->ap_info.buf, parser_info->ap_info.buf_len);
        sub_format = parser_info->sub_format;

		decoder_params.format_pbuf = mcu_to_dsp_data_address(POINTER_TO_UINT(parser_param));
		decoder_params.format_pbufsz = parser_info->ap_info.buf_len;
		decoder_params.evtbuf = parser_info->evtbuf ?
				(RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(parser_info->evtbuf)) : 0;

        SYS_LOG_INF("media_handle %p parser service %p, parser_param: %d, %d, %d, %d\n",
            media_handle, media_handle->subsrv_handles[MEDIA_PARSER],
            parser_param[0], parser_param[1], parser_param[2], parser_param[3]);
	}
#endif /* CONFIG_PARSER_SERVICE */

	decoder_params.format = handle->format;
    decoder_params.sub_format = sub_format;
    decoder_params.sample_bits = playback->sample_bits;
	decoder_params.channels = playback->channels;
	decoder_params.res_aps_enable = audio_policy_get_out_channel_support_resample_aps(param->stream_type);
	decoder_params.res_phase_enable = audio_policy_get_out_channel_support_resample_phase(param->stream_type);
    decoder_params.stream_type = get_dsp_stream_type(param->stream_type);
	decoder_params.sample_rate = handle->sample_rate_hz;
	decoder_params.sample_rate_out = handle->sample_rate_output_hz;
	decoder_params.inbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_inbuf));
	decoder_params.outbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_outbuf));
	decoder_params.hdrbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_outbuf_hdr));

    if(0 == decoder_params.inbuf2) {
        decoder_params.inbuf2 = decoder_params.inbuf;
    } else {
        decoder_params.inbuf2 = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_inbuf2));
    }

    if(decoder_params.res_aps_enable || decoder_params.res_phase_enable
        || (decoder_params.sample_rate != decoder_params.sample_rate_out)) {
        media_asrc_request();
        dsp_handle->asrc_requested = 1;
    }

	/* configure decoder */
    _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_DECODER_PARAM, 0,
            &decoder_params, sizeof(decoder_params), NULL);

	if (playback->format == NAV_TYPE) {
        media_nav_param_t *navparam = param->nav_param;

        struct decoder_dspfunc_nav_params nav_param = {
			.recv_report_buf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(navparam->recv_report_rb)),
			.iso_trigger_info_buf = (uint32_t)navparam->iso_trigger_info_buf,
            .sdu = navparam->sdu,
            .sdu_interval = navparam->sdu_interval,
            .bitrate = navparam->bitrate,
            .sync_delay = navparam->sync_delay,
            .stream_type = navparam->stream_type,
            .codec_bit_width = navparam->codec_bit_width,
            .instance_num = navparam->instance_num,
            .channels_per_instance = navparam->channels_per_instance,
            .audio_handle[0] = navparam->audio_handle[0],
            .audio_handle[1] = navparam->audio_handle[1],
            .presentation_delay = navparam->presentation_delay,
            .protocol_type = navparam->protocol_type,
            .frames_per_pkt = navparam->frames_per_pkt,
        };

        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_NAV_PARAM, 0,
            &nav_param, sizeof(nav_param), NULL);
	}

	SYS_LOG_INF("format = %u, inbuf = 0x%x, outbuf = 0x%x",
    	decoder_params.format, decoder_params.inbuf, decoder_params.outbuf);
}

static void _playback_init_dsp_out_param(playback_srv_handle_t *handle, media_init_param_t *param)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    uint16_t urgent_fade_time;

    playback_output_update_soft_volume(handle);

    urgent_fade_time = audio_policy_get_urgent_fadeout_time(handle->stream_type);
    _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_URGENT_FADE_TIME, urgent_fade_time, NULL, 0, NULL);

#ifdef xxxx
    media_playback_param_t *playback = param->playback;

	struct misc_dspfunc_parsms misc_params = {
		.auto_mute = false,
	};

	if (is_hfp(handle)) {
		if (playback->auto_mute) {
			misc_params.auto_mute = true;
			misc_params.auto_mute_threshold = playback->auto_mute_threshold;
		}

		//_set_dsp_post_process_config(handle, DSP_POST_CONFIG_MISC, sizeof(misc_params), &misc_params);
	}

	/*FIXME?*/
	if (handle->format == NAV_TYPE || handle->format == PCM_TYPE) {
		_playback_init_dsp_play_time(handle, 0);
	} else {
			struct dspfunc_play_ontime_params play_ontime_param = {
				.play_ontime_enable = 1,
				.play_ontime_mode = PLAY_ONTIME_LATENCY,
				.time_val_lo = handle->input_start_threshold, /*FIXME*/
			};

			//_set_dsp_post_process_config(handle, DSP_POST_CONFIG_PLAY_ONTIME, sizeof(play_ontime_param), &play_ontime_param);
	}

    SYS_LOG_INF("session_outbuf_chan = 0x%p", handle->session_outbuf_chan);
    SYS_LOG_INF("session_outbuf_subwoofer = 0x%p", handle->session_outbuf_subwoofer);
    SYS_LOG_INF("auto_mute = %d", misc_params.auto_mute);
    SYS_LOG_INF("auto_mute_threshold = %d", misc_params.auto_mute_threshold);
#endif
}

static void _playback_init_dsp_aec_ref_param(playback_srv_handle_t *handle, media_init_param_t *param)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    uint8_t ref_stream_type;
    struct aec_dspfunc_ref_params ref_param;

    if(audio_policy_is_out_channel_aec_reference(param->stream_type)){
        ref_stream_type = audio_policy_get_out_channel_aec_reference_stream_type(param->stream_type);

        if(ref_stream_type == AUDIO_MODE_MONO){
            dsp_handle->session_ref0 = dsp_session_buf_init(dsp_handle->dsp_session_handle,
						media_mem_get_cache_pool(AEC_REFBUF0, param->stream_type),
						media_mem_get_cache_pool_size(AEC_REFBUF0, param->stream_type));

			if(!dsp_handle->session_ref0){
                SYS_LOG_ERR("ref buffer null\n");
			}

            ref_param.delay = DSP_AEC_REF_DELAY;
            ref_param.channel_num = 1;
            ref_param.channel[0].stream_type = REF_STREAM_MONO;
            ref_param.channel[0].srcbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_outbuf));
            ref_param.channel[0].refbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_ref0));
        }

		//_set_dsp_post_process_config(handle, DSP_POST_CONFIG_AEC_REF, sizeof(ref_param), &ref_param);
    }

}

int playback_init_aec_ref_buf_param(RINGBUF_TYPE *refbuf, media_init_param_t *param, void *media_handle)
{
    uint8_t ref_stream_type;
    playback_srv_handle_t *handle = (playback_srv_handle_t *)((media_srv_handle_t *)media_handle)->subsrv_handles[MEDIA_PLAYBACK];
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

    ref_stream_type = audio_policy_get_out_channel_aec_reference_stream_type(param->stream_type);

    if(ref_stream_type == AUDIO_MODE_MONO){
        refbuf[0] = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->session_ref0));
        SYS_LOG_INF("ref buf %p %x\n", dsp_handle->session_ref0, refbuf[0]);
        return 1;
    }else{
        return 0;
    }
}


static int _playback_init_decoder_library_dsp(playback_srv_handle_t *handle,media_init_param_t *param)
{
    media_playback_param_t *playback = param->playback;
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	struct dsp_session *session = NULL;
	struct dsp_session_buf *session_inbuf = NULL;
	struct dsp_session_buf *session_outbuf = NULL;
    app_main_t *app_info;
	int ret = 0;

	session = dsp_open_global_session("MAIN.dsp");
	if (!session) {
		SYS_LOG_ERR("dsp_open_global_session failed\n");
		return -ENODEV;
	}

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    switch(param->stream_type) {
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
        dsp_handle->dsp_func = DSP_CMD_LIVE_PLAYER;
        dsp_handle->dsp_live_player = &app_info->live_player;
        break;
    default:
#ifdef ENABLE_PLAYER_DUMPSTREAM
        _player_open_dumpstream(handle);
#endif
        dsp_handle->dsp_func = DSP_CMD_PLAYER;
        dsp_handle->dsp_player = &app_info->player;
        break;
    }

    if (handle->input_stream) {
        session_inbuf = stream_get_ringbuffer(handle->input_stream);
        if((param->stream_type == AUDIO_STREAM_MUSIC)
            || (param->stream_type == AUDIO_STREAM_VOICE)
            || (param->stream_type == AUDIO_STREAM_USOUND_LIVE_DOWN)
            || (param->stream_type == AUDIO_STREAM_USOUND)
            || (param->stream_type == AUDIO_STREAM_I2S_RX0)
            || (param->stream_type == AUDIO_STREAM_I2S_RX1)
            || (param->stream_type == AUDIO_STREAM_SPDIF_RX)) {
            os_mutex_init(&dsp_handle->stream_mutex);

            //set default frame_samples, will be modified after first frame decode out
            switch(handle->format) {
            case AAC_TYPE:
                dsp_handle->frame_samples = 1024;
                break;
            case SBC_TYPE:
                dsp_handle->frame_samples = 128;
                break;
            case MSBC_TYPE:
                dsp_handle->frame_samples = 120;
                break;
            case CVSD_TYPE:
                dsp_handle->frame_samples = 60;
                break;
            default:
                break;
            }

            stream_set_observer(handle->input_stream, handle,
                _playback_stream_observer_notify, STREAM_NOTIFY_PRE_WRITE | STREAM_NOTIFY_WRITE);

            dsp_handle->session_outbuf_hdr = dsp_session_buf_init(session,
                media_mem_get_cache_pool(OUTPUT_PKG_HDR, param->stream_type),
                media_mem_get_cache_pool_size(OUTPUT_PKG_HDR, param->stream_type));
        }
    }

    if (playback->input_stream2) {
        dsp_handle->session_inbuf2 = stream_get_ringbuffer(playback->input_stream2);
    }

	if (!session_inbuf) {
		session_inbuf = dsp_session_buf_init(session,
							media_mem_get_cache_pool(INPUT_PLAYBACK, param->stream_type),
							media_mem_get_cache_pool_size(INPUT_PLAYBACK, param->stream_type));
		dsp_handle->session_inbuf_owner = 1;
	}

	if (handle->output_stream) {
		session_outbuf = stream_get_ringbuffer(handle->output_stream);
	}

	if (!session_inbuf) {
		SYS_LOG_ERR("dsp_session_buf_alloc failed\n");
		ret = -ENOMEM;
		goto err_out;
	}

	dsp_handle->dsp_session_handle = session;
	dsp_handle->session_inbuf = session_inbuf;
	dsp_handle->session_outbuf = session_outbuf;
	handle->play_started = 0;
	_set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_OPEN, 0, NULL, 0, NULL);

	/* decoder part */
	_playback_init_dsp_decoder_param(handle, param);

	/* output part */
	if (playback->output_stream == NULL) {
		_playback_init_dsp_out_param(handle, param);
		_playback_init_dsp_aec_ref_param(handle, param);
	}

	SYS_LOG_INF("dsp_session_begin \n");
	_set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_PREPARE, 0, NULL, 0, NULL);

	return 0;
err_out:
	if (session_inbuf && dsp_handle->session_inbuf_owner)
		dsp_session_buf_destroy(session_inbuf);

	dsp_close_global_session(session);
	return ret;
}

static int _playback_stop_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

    //reset lte compentsate volume
    dsp_handle->dsp_player = NULL;
    playback_output_update_soft_volume(handle);

	_set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_STOP, 0, NULL, 0, NULL);
	SYS_LOG_INF("---handle %p--\n", handle);
	return 0;
}

static int _playback_start_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	SYS_LOG_INF("--enter---");
	if(dsp_handle->dsp_session_handle){
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_START, 0, NULL, 0, NULL);
	}

	return ret;
}

int playback_decoder_stop_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	if (!dsp_handle->dsp_session_handle) {
		ret = -ENOTCONN;
		goto exit;
	}

#ifdef ENABLE_PLAYER_DUMPSTREAM
    _player_close_dumpstream(handle);
#endif
	_playback_stop_dsp(handle);
exit:
	return ret;
}

int playback_decoder_close_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	if (dsp_handle->dsp_session_handle) {
		os_sem sem;

		os_sem_init(&sem, 0, 1);
		_set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_CLOSE, 0, NULL, 0, &sem);

		if (os_sem_take(&sem, 1000)) {
			SYS_LOG_ERR("stop session timeout");
			ret = -ETIME;

            shell_cmd_dump_dsp_info(NULL, 0, NULL);
            shell_cmd_dump_dsp_info(NULL, 0, NULL);
		}

		dsp_close_global_session(dsp_handle->dsp_session_handle);
		dsp_handle->dsp_session_handle = NULL;
	}

	if (dsp_handle->session_inbuf && dsp_handle->session_inbuf_owner) {
		dsp_session_buf_destroy(dsp_handle->session_inbuf);
		dsp_handle->session_inbuf = NULL;
	}

	if (dsp_handle->session_outbuf && dsp_handle->session_outbuf_owner) {
		dsp_session_buf_destroy(dsp_handle->session_outbuf);
		dsp_handle->session_outbuf = NULL;
	}

    if (dsp_handle->session_ref0){
		dsp_session_buf_destroy(dsp_handle->session_ref0);
		dsp_handle->session_ref0 = NULL;
	}

    if (dsp_handle->session_outbuf_hdr) {
        dsp_session_buf_destroy(dsp_handle->session_outbuf_hdr);
        dsp_handle->session_outbuf_hdr = NULL;
    }

    if(dsp_handle->asrc_requested) {
        media_asrc_release();
        dsp_handle->asrc_requested = 0;
    }

	return ret;
}

int playback_decoder_seek_dsp(playback_srv_handle_t *handle, media_seek_info_t *info, seek_stage_e seek_stage)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
    int ret = 0;
    
    switch(seek_stage) {
    case SEEK_STAGE_PRE:
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_FADE_OUT, 20, NULL, 0, NULL);
        os_sleep(22);

        {
            os_sem sem;
            
    		os_sem_init(&sem, 0, 1);
            _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_PAUSE, 0, NULL, 0, &sem);

    		if (os_sem_take(&sem, 1000)) {
    			SYS_LOG_ERR("pause timeout");
    			ret = -ETIME;
    		}
        }
        break;
    case SEEK_STAGE_ONGOING:
        {
            os_sem sem;
            
    		os_sem_init(&sem, 0, 1);
            _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SEEK, 0, NULL, 0, &sem);

    		if (os_sem_take(&sem, 1000)) {
    			SYS_LOG_ERR("seek timeout");
    			ret = -ETIME;
    		}
        }
        break;
    default:
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_FADE_IN, 20, NULL, 0, NULL);
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_RESUME, 0, NULL, 0, NULL);
        break;
    }

	return ret;
}

int playback_decoder_init_dsp(playback_srv_handle_t *handle, media_init_param_t *param)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	ret = _playback_init_decoder_library_dsp(handle,param);
	if (ret) {
		SYS_LOG_ERR("decoder library load failed\n");
	}

	if (!dsp_handle->dsp_session_handle) {
		SYS_LOG_ERR("dsp session handle NULL\n");
		ret = -ENOTCONN;
		goto err_exit;
	}

err_exit:
	return ret;
}

static int _playback_put_data_to_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int len = 0;
	int ret = 0;

	if (dsp_handle->session_inbuf != stream_get_ringbuffer(handle->input_stream)) {
		ret = dsp_session_buf_space(dsp_handle->session_inbuf);

		if (ret > 0) {
			len = dsp_session_buf_write_from_stream(dsp_handle->session_inbuf,
						handle->input_stream, ROUND_DOWN(ret, 2),
						(dsp_session_buf_read_fn)stream_read);
          
            if(!len && handle->is_local_format
                && !handle->media_srv_handle->subsrv_handles[MEDIA_PARSER]) {
                if(!handle->decode_completed) {
                    _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_STREAM_END, 0, NULL, 0, NULL);
                    handle->decode_completed = 1;
                }
                if(!handle->play_completed && handle->decode_completed
                    && (dsp_session_buf_length(dsp_handle->session_inbuf) == 0)
                    && (dsp_handle->session_outbuf && dsp_session_buf_length(dsp_handle->session_outbuf) == 0)) {

                    if (handle->audio_track && handle->out_stream_owner) {
                        audio_track_flush(handle->audio_track);
                    }

                    playback_do_event(handle, PLAYBACK_EVENT_STOP_COMPLETE, NULL, 0);
                    handle->play_completed = 1;
                }
            }
		}else {
		    if(handle->status.err_cnt) {
                playback_do_event(handle, PLAYBACK_EVENT_STOP_COMPLETE, NULL, 0);
                handle->play_completed = 1;
		    }
		}
	}

	return len;
}

static int _playback_get_data_from_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int len = 0;

	if (handle->audio_track && handle->out_stream_owner && dsp_handle->session_outbuf
        && dsp_session_buf_length(dsp_handle->session_outbuf) >= 512) {
		audio_track_start(handle->audio_track);
	}

#ifdef CONFIG_PARSER_SERVICE
    void *parser_handle = handle->media_srv_handle->subsrv_handles[MEDIA_PARSER];

    do {
        if(!handle->is_local_format || !parser_handle || handle->play_completed)
            break;

        if(!parser_service_check_eof(parser_handle))
            break;

        if(!handle->decode_completed) {
            _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_STREAM_END, 0, NULL, 0, NULL);
            handle->decode_completed = 1;
            handle->data_empty_cnt = 0;
        }

        if((dsp_session_buf_length(dsp_handle->session_inbuf) != 0)
            || (dsp_handle->session_outbuf && dsp_session_buf_length(dsp_handle->session_outbuf) != 0)) {
            handle->data_empty_cnt = 0;
            break;
        }

        handle->data_empty_cnt++;
        if(handle->data_empty_cnt < 3)
            break;

        if (handle->audio_track && handle->out_stream_owner) {
            audio_track_flush(handle->audio_track);
        }

        SYS_LOG_INF("playback complete");
        playback_do_event(handle, PLAYBACK_EVENT_STOP_COMPLETE, NULL, 0);
        handle->play_completed = 1;
    }while(0);
#endif
	return len;
}

static void _playback_decoder_dump_stat_info(playback_srv_handle_t *handle)
{
	//dsp_session_dump_stat_info(handle->dsp_session_handle);
}

int playback_decoder_loop_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;
	int pcm_time = 0;

	if (!handle || !handle->input_stream || !dsp_handle->dsp_session_handle) {
		return -EINVAL;
	}

	_playback_put_data_to_dsp(handle);

    pcm_time = _playback_get_pcm_time(handle);

	if(!handle->play_started && pcm_time >= handle->input_start_threshold){
	    printk("pcm_time %d threshold %d\n",pcm_time, handle->input_start_threshold);
		_playback_start_dsp(handle);
		handle->play_started = 1;
	}

    if(handle->play_started && handle->need_aps) {
		audio_aps_monitor(pcm_time);
	}

	ret = _playback_get_data_from_dsp(handle);

#if 0
	struct system_dsp_profile_info profile_info;
	if (dsp_session_get_profile_info(handle->dsp_session_handle, &profile_info) == 0) {
		printk("dsp thread stat:\n");
		printk("     Thread name    DSP %%  Sleep  Preempted   Cycles\n");
		for (int i = 0; i < profile_info.items_count; i++) {
			printk("%16s%6u.%1u%8u%8u%12u\n", 
				profile_info.items[i].name,
				profile_info.items[i].cpu_pct/10, profile_info.items[i].cpu_pct%10,
				profile_info.items[i].normal_switches,
				profile_info.items[i].preempt_switches,
				profile_info.items[i].cycle_count);
		}
	}
#endif

	if (!dsp_handle->dsp_error_flag) {
		if (handle->status.err_cnt) {
            printk("mcu error: %d\n", handle->status.err_cnt);
			dsp_handle->dsp_error_flag = 1;
		}
        if (dsp_handle->dsp_player && dsp_handle->dsp_player->err_code) {
            printk("dsp error: 0x%x\n", dsp_handle->dsp_player->err_code);
			dsp_handle->dsp_error_flag = 1;
		}
        if (dsp_handle->dsp_live_player && dsp_handle->dsp_live_player->err_code) {
            printk("dsp error: 0x%x\n", dsp_handle->dsp_live_player->err_code);
			dsp_handle->dsp_error_flag = 1;
		}
        if(dsp_handle->dsp_error_flag) {
            playback_do_event(handle, PLAYBACK_EVENT_STOP_ERROR, NULL, 0);
            shell_cmd_dump_dsp_info(NULL, 0, NULL);
            shell_cmd_dump_dsp_info(NULL, 0, NULL);
        }
	}

	_playback_decoder_dump_stat_info(handle);
	return 0;
}

int playback_decoder_start_dsp(playback_srv_handle_t *handle)
{
	SYS_LOG_INF("playback_decoder_start_dsp \n");
	return 0;
}

int playback_decoder_pause_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

	if (!dsp_handle->dsp_session_handle)
		return -ENOTCONN;

	/*FIXME?*/
	//dsp_session_pause_func(handle->dsp_session_handle, handle->dsp_func);
	return 0;
}

int playback_decoder_resume_dsp(playback_srv_handle_t *handle)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

	if (!dsp_handle->dsp_session_handle)
		return -ENOTCONN;

	/*FIXME?*/
	//dsp_session_resume_func(handle->dsp_session_handle, handle->dsp_func);
	return 0;
}

int playback_decoder_get_state_dsp(playback_srv_handle_t *handle, media_state_info_t *info)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	int ret = 0;

	switch (info->state) {
	case PLAYER_DECODE_ERROR:
		info->result = dsp_session_get_error(dsp_handle->dsp_session_handle);
		break;
	case PLAYER_DECODE_SAMPLES:
		//info->result = dsp_session_get_samples_count(handle->dsp_session_handle, handle->dsp_func);
		break;
	case PLAYER_DECODE_DATALOST:
		//info->result = dsp_session_get_datalost_count(handle->dsp_session_handle, handle->dsp_func);
		break;
	case PLAYER_DECODE_RAW:
		//info->result = dsp_session_get_raw_count(handle->dsp_session_handle, handle->dsp_func);
		break;
	default:
		ret = -EINVAL;
		break;
	}

	return ret;
}

int playback_decoder_get_parameter_dsp(playback_srv_handle_t *handle, media_param_t *param)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

	if (param->type == MEDIA_PARAM_GET_STATE) {
		return playback_decoder_get_state_dsp(handle, param->pbuf);
	}
    if((param->type == MEDIA_PARAM_BREAKPOINT) && dsp_handle->dsp_player) {
        media_breakpoint_info_t *info = (media_breakpoint_info_t *)param->pbuf;
        info->time_offset = dsp_handle->dsp_player->decoder_info.runtime.sample_count
				 * (int64_t)1000ll/ handle->sample_rate_hz;
        //continue to get breakpoint in parser
        return -EINVAL;
    }
    if (param->type >= MEDIA_EFFECT_EXT_START) {
		if (handle->post_processor)
			return audio_processor_get_parameter(handle->post_processor, param->type, param->pbuf, param->plen);

		return -EINVAL;
	}

	return -EINVAL;
}

int playback_decoder_set_parameter_dsp(playback_srv_handle_t *handle, media_param_t *param)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;

	if (param->type == MEDIA_PARAM_UPDATE_VOLUME) {
		playback_output_update_soft_volume(handle);
		return 0;
	}
    if(param->type == MEDIA_EFFECT_EXT_FADEIN) {
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_FADE_IN, (uint32_t)param->pbuf, NULL, 0, NULL);
        return 0;
    }
    if(param->type == MEDIA_EFFECT_EXT_FADEOUT) {
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_FADE_OUT, (uint32_t)param->pbuf, NULL, 0, NULL);
        return 0;
    }
    if(param->type == MEDIA_PARAM_SET_TONE_CHANGE_ENABLE) {
        int enable = (int)param->pbuf ? 1 : 0;
        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_PSH_ENABLE, (uint32_t)enable, NULL, 0, NULL);
        return 0;
    }
    if(param->type == MEDIA_PARAM_SET_TONE_CHANGE_LEVEL) {
        int level = (int)param->pbuf;

        if(level < -5) {
            level = -5;
        } else if(level > 5) {
            level = 5;
        }

        _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_PSH_LEVEL, (uint32_t)level, NULL, 0, NULL);
        return 0;
    }
    if (param->type >= MEDIA_EFFECT_EXT_START) {
		if (handle->post_processor)
			return audio_processor_set_parameter(handle->post_processor, param->type, param->pbuf, param->plen);

		return -EINVAL;
	}

	return -EINVAL;
}

void playback_decoder_set_aps_level_dsp(playback_srv_handle_t *handle, int16_t level_ppm)
{
	playback_dsp_handle_t *dsp_handle = &handle->dsp;
    if(dsp_handle->dsp_player) {
        dsp_handle->dsp_player->aps_level = level_ppm;
    }
}

int playback_decoder_dump_data_dsp(playback_srv_handle_t *handle, media_data_dump_info_t *info)
{
    playback_dsp_handle_t *dsp_handle = &handle->dsp;
	struct dsp_session_buf **debug_ringbuf = NULL;
	struct decoder_dspfunc_debug debug;
	int i;

	memset(&debug, 0, sizeof(debug));

	for (i = 0; i < info->num; i++) {
		switch (info->tags[i]) {
		case MEDIA_DATA_TAG_DECODE_IN:
			debug_ringbuf = &dsp_handle->debug_inbuf;
			break;
		case MEDIA_DATA_TAG_DECODE_OUT:
			debug_ringbuf = & dsp_handle->debug_outbuf;
			break;
		case MEDIA_DATA_TAG_PLC:
			debug_ringbuf = &dsp_handle->debug_plcbuf;
			break;
        case MEDIA_DATA_TAG_RESAMPLE_OUT:
			debug_ringbuf = &dsp_handle->debug_resbuf;
			break;
		case MEDIA_DATA_TAG_DAE_OUT:
			debug_ringbuf = & dsp_handle->debug_daebuf;
			break;
		default:
			debug_ringbuf = NULL;
			break;
		}

		if (!debug_ringbuf)
			continue;

		*debug_ringbuf = info->bufs ? (struct dsp_session_buf *)info->bufs[i] : NULL;
	}

	if (dsp_handle->debug_inbuf)
		debug.stream = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_inbuf));

	if (dsp_handle->debug_outbuf)
		debug.pcmbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_outbuf));

	if (dsp_handle->debug_plcbuf)
		debug.plcbuf = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_plcbuf));

    if (dsp_handle->debug_resbuf)
		debug.res_data = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_resbuf));

	if (dsp_handle->debug_daebuf)
		debug.dae_data = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(dsp_handle->debug_daebuf));

    _set_dsp_playback_config(dsp_handle, DSP_CMD_PLAYBACK_SET_DEBUG_DUMP, 0, &debug, sizeof(debug), NULL);
	return 0;
}

