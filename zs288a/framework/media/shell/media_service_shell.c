/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <errno.h>
#include <zephyr/shell/shell.h>
#include <zephyr/devicetree.h>
#include <mem_manager.h>
#include "dsp_hal.h"
#include "dsp/app_cmd.h"
#include <os_common_api.h>
#include <soc_dsp.h>
#include "media_mem.h"
#include "audio_system.h"

unsigned int shareram_dsp_to_mcu_address(unsigned int dsp_addr)
{
	int mcu_addr = 0;

	if (dsp_addr >= DSP_SHARE_BASE && dsp_addr < DSP_SHARE_BASE + DSP_SHARE_MEM_SIZE / 2) {
		mcu_addr = CPU_SHARE_BASE + (dsp_addr - DSP_SHARE_BASE) * 2;
	}
	return mcu_addr;
}

static int dsp_console_set_cmd(uint16_t id, uint32_t param1, uint32_t param2)
{
    struct dsp_session *session;
    uint32_t data[2];

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

	data[0] = param1;
	data[1] = param2;
	dsp_session_submit_command(session, id, 0, data, sizeof(data), NULL);

    dsp_close_global_session(session);
	return 0;
}

int shell_cmd_dsp_console(const struct shell *shell_p, size_t argc, char **argv)
{
	unsigned long writeval;
	unsigned long addr, count;
	int ret, i;

	if (argc < 2) {
		return -EINVAL;
	}

	if (!strcmp(argv[1], "help")) {
		printk("Dsp Console Commands:\n");
		printk("dsp dspload : show dsp load statistic preriodically: dspload start [ms] | stop\n");
		printk("dsp mdw     : display memory by word: mdw address [count]\n");
		printk("dsp mdh     : display memory by half-word: mdh address [count]\n");
		printk("dsp mww     : memory write (fill) by word: mww address value [count]\n");
		printk("dsp mwh     : memory write (fill) by half-word: mwh address value [count]\n");
		printk("dsp rin     : register in: rin address\n");
		printk("dsp rout    : register out: rout address value\n");
		printk("dsp debug   : dump debug infos: debug [count]\n");
		printk("dsp debugw  : write debug infos: debugw index value\n");
		printk("dsp jtag    : enter jtag (group3) mode: jtag\n");
		printk("dsp energy  : show signal energy average: energy start [bitmap] | stop");
		return 0;
	}

	if (!strcmp(argv[1], "dspload")) {
		int start_f = true;
		int interval_ms = 2000;
		
		if (argc < 3) {
			return -EINVAL;
		}
		
		if (!strcmp(argv[2], "start")) {
			if (argc > 3)
				interval_ms = strtoul(argv[3], NULL, 0);
			printk("Start dsp load statistic, interval %d ms\n", interval_ms);
		} else if (!strcmp(argv[2], "stop")) {
			printk("Stop dsp load statistic\n");
			start_f = false;
		} else {
			printk("usage:\n");
			printk("  dspload start [2000]\n");
			printk("  dspload stop\n");

			return -EINVAL;
		}
		
		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_DSPLOAD, start_f, interval_ms);
	} else if (!strcmp(argv[1], "mdw")) {
		if (argc < 4) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			//return -EINVAL;
		}
		count = strtoul(argv[3], NULL, 0);
		if (count > 16) {
			count = 16;
		}
		if (count == 0) {
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MDW, addr, count);
	} else if (!strcmp(argv[1], "mdh")) {
		if (argc < 4) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			//return -EINVAL;
		}
		count = strtoul(argv[3], NULL, 0);
		if (count > 16) {
			count = 16;
		}
		if (count == 0) {
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MDH, addr, count);
	} else if (!strcmp(argv[1], "mww")) {
		if (argc < 4) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			//return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);
		
		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MWW, addr, writeval);
	} else if (!strcmp(argv[1], "mwh")) {
		if (argc < 4) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (!is_valid_dsp_data_address(addr)) {
			printk("invalid dsp data addr:%lx\n", addr);
			//return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);
		
		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_MWH, addr, writeval);
	} else if (!strcmp(argv[1], "rin")) {
		if (argc < 3) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (addr & 0x03) {
			printk("invalid dsp register addr:%lx\n", addr);
			return -EINVAL;
		}

		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_RIN, addr, 0);
	} else if (!strcmp(argv[1], "rout")) {
		if (argc < 4) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 16);
		if (addr & 0x3) {
			printk("invalid dsp register addr:%lx\n", addr);
			return -EINVAL;
		}
		writeval = strtoul(argv[3], NULL, 16);
		
		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_ROUT, addr, writeval);
	} else if (!strcmp(argv[1], "debug")) {
		extern char __share_dsp_config_ram_start[];
		uint32_t * debug_info_base = (uint32_t *)(__share_dsp_config_ram_start + 0x40);

		if (argc >= 3)
			count = strtoul(argv[2], NULL, 16);
		else
			count = 16;
		if (count <= 0 || count > 16) count = 16;

		printk("DSP debug infos:\n");
		for (i = 0; i < count; ) {
			printk("0x%08x ", *(debug_info_base + i));
			if (++i % 4 == 0) printk("\n");
		}
		if (i % 4) printk("\n");

		ret = 0;
	} else if (!strcmp(argv[1], "debugw")) {
		extern char __share_dsp_config_ram_start[];
		uint32_t * debug_info_base = (uint32_t *)(__share_dsp_config_ram_start + 0x40);
		uint32_t debug_info_idx, debug_info_val;

		if (argc != 4) {
			return -EINVAL;
		}

		debug_info_idx = strtoul(argv[2], NULL, 16);
		debug_info_val = strtoul(argv[3], NULL, 16);

		printk("DSP debug infos write:%d, 0x%x\n", debug_info_idx, debug_info_val);
		*(debug_info_base + debug_info_idx) = debug_info_val;

		ret = 0;
	} else if (!strcmp(argv[1], "jtag")) {
		sys_write32(sys_read32(JTAG_CTL) | (1<<12) | (0x2<<8), JTAG_CTL);
		printk("\n\nenter dsp jtag group3 mode, ctl 0x%x\n", sys_read32(JTAG_CTL));
		printk("    JTEST -> GPIO19\n");
		printk("    JTCK  -> GPIO28\n");
		printk("    JTDI  -> GPIO29\n");
		printk("    JTMS  -> GPIO20\n");
		printk("    JTDO  -> GPIO30\n\n");
		ret = 0;
	} else if (!strcmp(argv[1], "energy")) {
		int start_f = true;
		uint32_t en_bitmap = 0xffffffff;
		
		if (argc < 3) {
			return -EINVAL;
		}
		
		if (!strcmp(argv[2], "start")) {
			if (argc > 3)
				en_bitmap = strtoul(argv[3], NULL, 16);
			printk("Start dsp energy log, bitmap 0x%x\n", en_bitmap);
		} else if (!strcmp(argv[2], "stop")) {
			printk("Stop dsp energy log\n");
			start_f = false;
		} else {
			printk("usage:\n");
			printk("  energy start [0xf]\n");
			printk("  energy stop\n");

			return -EINVAL;
		}
		
		ret = dsp_console_set_cmd(DSP_CMD_CONSOLE_ENERGY, start_f, en_bitmap);
	} else if (!strcmp(argv[1], "asrc")) {
		if (argc < 3) {
			return -EINVAL;
		}
		
		addr = strtoul(argv[2], NULL, 0);
		dsp_console_set_cmd(DSP_CMD_CONSOLE_DUMP_ASRC_REG, addr, 0);
	} else {
		return -EINVAL;
	}
	
	return 0;
}

int shell_cmd_dump_dsp_stat(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    int dsp_stat;
    int dsp_err;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    dsp_stat = dsp_session_get_state(session);
    dsp_err = dsp_session_get_error(session);
    printk("dsp_stat: %u, dsp_err: 0x%x\n", dsp_stat, dsp_err);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_dsp_debug_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    int *debug_base;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    debug_base = (int*)dsp_session_get_debug_info(session);

    printk("debug info 0:%d/0x%x 1:%d/0x%x 2:%d/0x%x 3:%d/0x%x 4:%d/0x%x 5:%d/0x%x 6:%d/0x%x\n",
        debug_base[0], debug_base[0], debug_base[1], debug_base[1],
        debug_base[2], debug_base[2], debug_base[3], debug_base[3],
        debug_base[4], debug_base[4], debug_base[5], debug_base[5], debug_base[6], debug_base[6]);
    printk("debug info 7:%d/0x%x 8:%d/0x%x 9:%d/0x%x 10:%d/0x%x 11:%d/0x%x 12:%d/0x%x 13:%d/0x%x\n",
        debug_base[7], debug_base[7], debug_base[8], debug_base[8],
        debug_base[9], debug_base[9], debug_base[10], debug_base[10],
        debug_base[11], debug_base[11], debug_base[12],debug_base[12], debug_base[13],debug_base[13]);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_karaoke_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_karaoke_t *karaoke;
    karaoke_effect_param_t *karaoke_para;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    karaoke = &app_info->karaoke;
    karaoke_para = media_mem_get_cache_pool(KARAOKE_MSE_PARAM, AUDIO_STREAM_KARAOKE);

    printk("karaoke info start: %u/%u, guitar: %u, mic: %u, subwoofer: %u, line: %u, cnt: %u/%u, time: %u, channel mode: %u, energy: 0x%x\n",
        karaoke->start, karaoke->aout_start,
        karaoke->guitar_in, karaoke->mic_in, karaoke->subwoofer_enable,
        karaoke->run_line, karaoke->aout_count, karaoke->work_cnt, karaoke->run_time, karaoke->output_mode,
        karaoke_para ? karaoke_para->endout_energy : 0);
    printk("tws diff: %lld, tws mode: %u, mic: %u, ready: %u, trigger: %u, anchor: %u, adc: %u, lc3: %u, fix: %d\n",
        karaoke->tws_diff_ns, karaoke->tws_mode, karaoke->restransmit_mic, karaoke->tws_data_ready, karaoke->tws_hw_triggered,
        karaoke->anchor_time_valid, karaoke->adc_started, karaoke->lc3_min_padding, karaoke->sample_fix);

    struct acts_ringbuf *tws_buf = &karaoke->tws_buf;
    printk("tws_buf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
        acts_ringbuf_space(tws_buf), acts_ringbuf_length(tws_buf),
        tws_buf->head, tws_buf->tail, tws_buf->size);

    struct acts_ringbuf *daebuf = &karaoke->dae_out_buf;
    printk("dae space: %u, len: %u, head: %u, tail: %u, size: %u\n",
        acts_ringbuf_space(daebuf), acts_ringbuf_length(daebuf),
        daebuf->head, daebuf->tail, daebuf->size);

    struct acts_ringbuf *out_buf = &karaoke->aout_buf;
    printk("out_buf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
        acts_ringbuf_space(out_buf), acts_ringbuf_length(out_buf),
        out_buf->head, out_buf->tail, out_buf->size);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_player_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_player_t *player;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    player = &app_info->player;

    printk("player prepare: %u, start: %u, decoder: %u, mix: %u, aps: %d, fix: %d, lost: %u, asrc cache: %d\n",
        player->prepare, player->start, player->decoder_start, player->player_mix,
        player->aps_level, player->sample_fix, player->lost_cnt, player->asrc_cache_len);
    printk("pcm det: 0x%08x 0x%08x 0x%08x 0x%08x\n",
        player->pcm_det[0], player->pcm_det[1], player->pcm_det[2], player->pcm_det[3]);

    printk("handle: %p, fops: %p\n", player->dec_data.handle, player->dec_data.fops);

    struct decoder_dspfunc_params *params = &player->decoder_info.params;
    printk("format: %u, bits: %u, chn: %u, aps: %u, phase: %u, sr: %u, sr out: %u\n",
        params->format, params->sample_bits, params->channels,
        params->res_aps_enable, params->res_phase_enable,
        params->sample_rate, params->sample_rate_out);

    struct acts_ringbuf *inbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->inbuf);
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    struct acts_ringbuf *inbuf_mcu = (struct acts_ringbuf*)shareram_dsp_to_mcu_address((uint32_t)player->dec_data.inbuf);
    if(inbuf_mcu) {
        printk("inbuf mcu space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf_mcu), acts_ringbuf_length(inbuf_mcu),
            inbuf_mcu->head, inbuf_mcu->tail, inbuf_mcu->size);
    }

    struct acts_ringbuf *outbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->outbuf);
    if(outbuf) {
        printk("outbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(outbuf), acts_ringbuf_length(outbuf),
            outbuf->head, outbuf->tail, outbuf->size);
    }

    struct acts_ringbuf *hdrbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->hdrbuf);
    if(hdrbuf) {
        printk("hdrbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(hdrbuf), acts_ringbuf_length(hdrbuf),
            hdrbuf->head, hdrbuf->tail, hdrbuf->size);
    }

    struct decoder_dspfunc_runtime *runtime = &player->decoder_info.runtime;
    printk("frame size: %u, count: %u, lost: %u, raw: %u, decoding: %u\n",
        runtime->frame_size, runtime->sample_count, runtime->datalost_count, runtime->raw_count, runtime->decoding);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_recorder_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_recorder_t *recorder;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    recorder = &app_info->recorder;

    printk("recorder prepare: %u, start: %u, lost: %u\n",
        recorder->prepare, recorder->start, recorder->data_lost);

    printk("handle: %p, fops: %p\n", recorder->rec_data.handle, recorder->rec_data.fops);

    struct encoder_dspfunc_params *params = &recorder->encoder_info.params;
    printk("format: %u, sub format: %u, bits: %u, sr: %u, sr out: %u\n",
        params->format, params->sub_format, params->sample_bits, 
        params->sample_rate, params->sample_rate_out);
    printk("ch: %u, ch out: %u, bitrate: %u, frame size: %u, time: %u\n",
        params->channels, params->channels_out,
        params->bit_rate, params->frame_size,
        (params->encode_time) ? *(uint32_t*)shareram_dsp_to_mcu_address((uint32_t)params->encode_time) : 0);

    struct acts_ringbuf *inbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->inbuf);
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    struct acts_ringbuf *outbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->outbuf);
    if(outbuf) {
        printk("outbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(outbuf), acts_ringbuf_length(outbuf),
            outbuf->head, outbuf->tail, outbuf->size);
    }

    struct encoder_dspfunc_runtime *runtime = &recorder->encoder_info.runtime;
    printk("runtime frame size: %u, count: %u, ratio: %u\n",
        runtime->frame_size, runtime->sample_count, runtime->compression_ratio);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_live_capture_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_live_capture_t *live_capture;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    live_capture = &app_info->live_capture;

    printk("live_capture prepare: %u, start: %u, lost: %u, monitor: %u, dac: %u, sample bits: %u, aps: %d, time: %u, asrc: %d\n",
        live_capture->prepare, live_capture->start, live_capture->data_lost,
        live_capture->monitor_enable, live_capture->monitor_dac0_started,
        live_capture->sample_bits, live_capture->aps_level, live_capture->max_buffer_time, live_capture->asrc_cache_len);

    struct acts_ringbuf *inbuf = &live_capture->inbuf;
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    struct acts_ringbuf *outbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address((uint32_t)live_capture->outbuf);
    if(outbuf) {
        printk("outbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(outbuf), acts_ringbuf_length(outbuf),
            outbuf->head, outbuf->tail, outbuf->size);
    }

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_live_player_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_live_player_t *live_player;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    live_player = &app_info->live_player;

    printk("live_player prepare: %u, start: %u, lost: %u, sample bits: %u, aps: %d\n",
        live_player->prepare, live_player->start, live_player->data_lost,
        live_player->sample_bits, live_player->aps_level);

    struct acts_ringbuf *inbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address((uint32_t)live_player->inbuf);
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    struct acts_ringbuf *outbuf = &live_player->outbuf;
    if(outbuf) {
        printk("outbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(outbuf), acts_ringbuf_length(outbuf),
            outbuf->head, outbuf->tail, outbuf->size);
    }

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_tws_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_tws_t *tws;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    tws = &app_info->tws;

    printk("tws prepare: %u, start: %u, lost: %u\n",
        tws->prepare, tws->start, tws->data_lost);

    printk("handle: %p, fops: %p\n", tws->rec_data.handle, tws->rec_data.fops);

    struct encoder_dspfunc_params *params = &tws->encoder_info.params;
    printk("format: %u, sub format: %u, bits: %u, sr: %u, sr out: %u\n",
        params->format, params->sub_format, params->sample_bits, 
        params->sample_rate, params->sample_rate_out);
    printk("ch: %u, ch out: %u, bitrate: %u, frame size: %u, time: %u\n",
        params->channels, params->channels_out,
        params->bit_rate, params->frame_size,
        (params->encode_time) ? *(uint32_t*)shareram_dsp_to_mcu_address((uint32_t)params->encode_time) : 0);

    struct acts_ringbuf *inbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->inbuf);
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    struct acts_ringbuf *outbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address(params->outbuf);
    if(outbuf) {
        printk("outbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(outbuf), acts_ringbuf_length(outbuf),
            outbuf->head, outbuf->tail, outbuf->size);
    }

    struct encoder_dspfunc_runtime *runtime = &tws->encoder_info.runtime;
    printk("runtime frame size: %u, count: %u, ratio: %u\n",
        runtime->frame_size, runtime->sample_count, runtime->compression_ratio);

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_tts_info(const struct shell *shell_p, size_t argc, char **argv)
{
    struct dsp_session *session;
    app_main_t *app_info;
    app_tts_t *tts;

    session = dsp_open_global_session(NULL);
    if(!session){
        SYS_LOG_ERR("dsp session null");
		return -1;
    }

    app_info = (app_main_t*)dsp_session_get_app_info(session);
    tts = &app_info->tts;

    printk("tts start: %u/%u, drop: %u\n",
        tts->mix_start, tts->start, tts->drop);

    struct acts_ringbuf *inbuf = (struct acts_ringbuf*)shareram_dsp_to_mcu_address((uint32_t)tts->tts_buf);
    if(inbuf) {
        printk("inbuf space: %u, len: %u, head: %u, tail: %u, size: %u\n",
            acts_ringbuf_space(inbuf), acts_ringbuf_length(inbuf),
            inbuf->head, inbuf->tail, inbuf->size);
    }

    dsp_close_global_session(session);
    return 0;
}

int shell_cmd_dump_dsp_info(const struct shell *shell_p, size_t argc, char **argv)
{
    shell_cmd_dump_dsp_debug_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_karaoke_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_player_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_recorder_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_live_capture_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_live_player_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_tts_info(shell_p, argc, argv);
    printk("\n");
    os_sleep(1);

    shell_cmd_dump_tws_info(shell_p, argc, argv);

    printk("MRCR2: 0x%x\n", sys_read32(MRCR2));
    printk("CMU_DEVCLKEN2: 0x%x\n", sys_read32(CMU_DEVCLKEN2));
    printk("CMU_MEMCLKSRC0: 0x%x\n", sys_read32(CMU_MEMCLKSRC0));
    printk("CMU_MEMCLKSRC1: 0x%x\n", sys_read32(CMU_MEMCLKSRC1));
    printk("CMU_ASRCCLK: 0x%x\n", sys_read32(CMU_ASRCCLK));
    printk("CMU_AUDDSPCLK: 0x%x\n", sys_read32(CMU_AUDDSPCLK));

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_media,
	SHELL_CMD(dsp, NULL, "dsp help for details", shell_cmd_dsp_console),
	SHELL_CMD(dsp_stat, NULL, "dump dsp stat", shell_cmd_dump_dsp_stat),
	SHELL_CMD(dsp_info, NULL, "dump dsp tws info", shell_cmd_dump_dsp_info),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(media, &sub_media, "Media commands", NULL);

