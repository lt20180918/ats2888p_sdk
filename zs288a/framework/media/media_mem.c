/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file media mem interface
 */
#define SYS_LOG_DOMAIN "media"
#include <zephyr/linker/section_tags.h>
#include <os_common_api.h>
#include <mem_manager.h>
#include <media_service.h>
#include <audio_system.h>
//#include <music_postprocessor_dsp.h>
//#include <btcall_processor_dsp.h>
#include "audio_effect.h"

#include "media_mem.h"
#include "media_bt_dsp_xfer.h"
#include <soc_dsp.h>


struct media_memory_cell {
	uint8_t mem_type;
	uint32_t mem_base;
	uint32_t mem_size;
};

struct media_memory_block {
	uint8_t stream_type;
	struct media_memory_cell mem_cell[24];
};

typedef struct  {
    union {
        btmusic_effect_param_t music_dae_para;
        effect_param_t hfp_dae_para;
    };
}dae_para_t;

#ifdef CONFIG_MEDIA

static char playback_input_buffer[0x2600]  	__in_section_unique(DSP_SHARE_RAM);

//overlay use for usound upload/download and tws encode, 48 * 3(ms) * 6(24bit) * 2(up/down)
static char usound_tws_buf[0x6C0]  __aligned(8) __in_section_unique(DSP_SHARE_RAM);

static char local_recorder_dsp_out_buf[0xc00]  __aligned(8) __in_section_unique(DSP_SHARE_RAM);
#ifdef CONFIG_ENCODER_WAV
static char local_recorder_global_buffer[256]  __aligned(8);
static char local_recorder_share_buffer[1024]  __aligned(8);
static char local_recorder_enc_buffer[1024]  __aligned(8);
static char local_recorder_codec_stack[1536] __aligned(ARCH_STACK_PTR_ALIGN);
#endif

static char tts_in_buffer[20]  __aligned(8);
static char tts_out_buffer[0x800]  __aligned(8) __in_section_unique(DSP_SHARE_RAM);
static char tts_codec_stack[1536] __aligned(ARCH_STACK_PTR_ALIGN);
//tts support 16/24/48k
static char tts_global_buffer[496]  __aligned(8);
static char tts_share_buffer[240]  __aligned(8);
//tip support 48k
static char tip_global_buffer[196]  __aligned(8);
//tip_share_buffer用于存放pcm数据，解码后没有一次性取出，不能与tts_share_buffer复用
static char tip_share_buffer[80]  __aligned(8);


#ifdef CONFIG_ACTIONS_PARSER
static char parser_chuck_buffer[0x1002];
static char parser_stack[2048] __aligned(ARCH_STACK_PTR_ALIGN);
/*
overlay bss:
    flac: 1136
    wma: 1468
    ape: 3152
    mp3: 3672
    wav: 584
    m4a: 3536
*/
#endif

#ifdef CONFIG_MEDIA_EFFECT
static dae_para_t dae_para  __in_section_unique(DSP_SHARE_RAM);
static char dsp_adt_msg_buffer[2848] __in_section_unique(DSP_SHARE_RAM);
#endif
#ifdef CONFIG_KARAOKE_EFFECT
static karaoke_effect_param_t karaoke_para  __in_section_unique(DSP_SHARE_RAM);
static dsp_info_t dsp_info  __in_section_unique(DSP_SHARE_RAM);
#endif
#ifdef CONFIG_GUITAR_EFFECT
static guitar_effect_param_t guitar_para  __in_section_unique(DSP_SHARE_RAM);
#endif
#ifdef CONFIG_SUPPORT_ENERGY
static char dsp_energy[120] __in_section_unique(DSP_SHARE_RAM);
static dsp_energy_params_t energy_param __in_section_unique(DSP_SHARE_RAM);
#endif

//#ifdef CONFIG_ASET
static char aset_dump_buffer[30]  __aligned(8) __in_section_unique(DSP_SHARE_RAM);//224
//#endif


static const struct media_memory_block media_memory_config[] = {
	{
		.stream_type = AUDIO_STREAM_MUSIC,
		.mem_cell = {
            {.mem_type = OUTPUT_PKG_HDR,  .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x80,},
			{.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x80], .mem_size = sizeof(playback_input_buffer)-0x80,},

        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif 

        #ifdef CONFIG_ASET
			{.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&aset_dump_buffer[0], .mem_size = sizeof(aset_dump_buffer),},
        #endif
		},
	},
	{
		.stream_type = AUDIO_STREAM_VOICE,
		.mem_cell = {
            {.mem_type = OUTPUT_PKG_HDR,  .mem_base = (uint32_t)&playback_input_buffer[0x00], .mem_size = 0x40,},
			{.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x40], .mem_size = 0x2A8,},

			//{.mem_type = INPUT_CAPTURE,  .mem_base = (uint32_t)&playback_input_buffer[0xAA8], .mem_size = 0x800,},
			//{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&playback_input_buffer[0x16A8], .mem_size = 0x15C,},

			//{.mem_type = OUTPUT_SCO, .mem_base = (uint32_t)&playback_input_buffer[0x1804], .mem_size = 0xE8,},
            //{.mem_type = AEC_REFBUF0,    .mem_base = (uint32_t)&playback_input_buffer[0x1A58], .mem_size = 0x200,},
			//{.mem_type = TX_SCO,     .mem_base = (uint32_t)&playback_input_buffer[0x18EC], .mem_size = 0x7C,},
			//{.mem_type = RX_SCO,     .mem_base = (uint32_t)&playback_input_buffer[0x1968], .mem_size = 0xF0,},

 			//{.mem_type = TOOL_ASQT_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x1C58], .mem_size = 0xC00,},
        #ifdef CONFIG_ASET
			{.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&aset_dump_buffer[0], .mem_size = sizeof(aset_dump_buffer),},
        #endif
        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
        #endif
		},
	},
    {
		.stream_type = AUDIO_STREAM_LOCAL_MUSIC,
		.mem_cell = {
            {.mem_type = PARSER_PARAM_BUFFER, .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x100,},
            {.mem_type = PARSER_EVT_BUFFER, .mem_base = (uint32_t)&playback_input_buffer[0x100], .mem_size = 0x20,},
			{.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x120], .mem_size = sizeof(playback_input_buffer)-0x120,},
			{.mem_type = OUTPUT_PARSER,   .mem_base = (uint32_t)&playback_input_buffer[0x120], .mem_size = sizeof(playback_input_buffer)-0x120,},

			{.mem_type = PARSER_CHUCK,    .mem_base = (uint32_t)&parser_chuck_buffer[0], .mem_size = sizeof(parser_chuck_buffer),},
			{.mem_type = PARSER_STACK, 	  .mem_base = (uint32_t)&parser_stack[0], .mem_size = sizeof(parser_stack),},

            // for test
            //{.mem_type = OUTPUT_PCM, .mem_base = (uint32_t)&playback_input_buffer[0x2120], .mem_size = 0x1000,},
        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif

        //#ifdef CONFIG_ASET
			{.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&aset_dump_buffer[0], .mem_size = sizeof(aset_dump_buffer),},
        //#endif
		},
	},

	{
		.stream_type = AUDIO_STREAM_TTS,
		.mem_cell = {
		    {.mem_type = INPUT_PLAYBACK, .mem_base = (uint32_t)&tts_in_buffer[0], .mem_size = sizeof(tts_in_buffer),},
			{.mem_type = OUTPUT_PLAYBACK, .mem_base = (uint32_t)&tts_out_buffer[0], .mem_size = sizeof(tts_out_buffer),},
			{.mem_type = CODEC_STACK, .mem_base = (uint32_t)&tts_codec_stack[0], .mem_size = sizeof(tts_codec_stack),},

            {.mem_type = DECODER_GLOBAL_DATA, .mem_base = (uint32_t)&tts_global_buffer[0], .mem_size = sizeof(tts_global_buffer),},
			{.mem_type = DECODER_SHARE_DATA, .mem_base = (uint32_t)&tts_share_buffer[0], .mem_size = sizeof(tts_share_buffer),},
		},
	},

    {
		.stream_type = AUDIO_STREAM_TIP,
		.mem_cell = {
            {.mem_type = DECODER_GLOBAL_DATA, .mem_base = (uint32_t)&tip_global_buffer[0], .mem_size = sizeof(tip_global_buffer),},
			{.mem_type = DECODER_SHARE_DATA, .mem_base = (uint32_t)&tip_share_buffer[0], .mem_size = sizeof(tip_share_buffer),},
		},
	},

	{
		.stream_type = AUDIO_STREAM_LINEIN,
		.mem_cell = {
			{.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0xC00,},
            {.mem_type = INPUT_PCM,  .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0xC00,},
            {.mem_type = RECORD_DMA_BUF,  .mem_base = (uint32_t)&playback_input_buffer[0xC00], .mem_size = 0x800,},

        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif

        //#ifdef CONFIG_ASET
            {.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x1400], .mem_size = sizeof(playback_input_buffer)-0x1400,},
        //#endif
		},
	},
	{
		.stream_type = AUDIO_STREAM_USOUND,
		.mem_cell = {
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = sizeof(usound_tws_buf),},
			//{.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x800], .mem_size = 0x800,},
            {.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = sizeof(playback_input_buffer),},

 			//{.mem_type = TOOL_ASQT_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x1C58], .mem_size = 0xC00,},
			//{.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&aset_dump_buffer[0], .mem_size = sizeof(aset_dump_buffer),},

        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif
		},
	},
	{
		.stream_type = AUDIO_STREAM_USOUND_LIVE_DOWN,
		.mem_cell = {
			{.mem_type = INPUT_PLAYBACK, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = 0x360,},

        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif
		},
	},
	{
		.stream_type = AUDIO_STREAM_USOUND_LIVE_UP,
		.mem_cell = {
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0x360], .mem_size = 0x360,},
		},
	},
	{
		.stream_type = AUDIO_STREAM_LOCAL_RECORD,
		.mem_cell = {
			{.mem_type = INPUT_CAPTURE,  .mem_base = (uint32_t)&local_recorder_dsp_out_buf[0x000], .mem_size = sizeof(local_recorder_dsp_out_buf),},
            {.mem_type = OUTPUT_CAPTURE,  .mem_base = (uint32_t)&local_recorder_dsp_out_buf[0x000], .mem_size = sizeof(local_recorder_dsp_out_buf),},
#ifdef CONFIG_ENCODER_WAV
			{.mem_type = ENCODER_GLOBAL_DATA,  .mem_base = (uint32_t)&local_recorder_global_buffer[0x000], .mem_size = sizeof(local_recorder_global_buffer),},
			{.mem_type = ENCODER_SHARE_DATA,  .mem_base = (uint32_t)&local_recorder_share_buffer[0x000], .mem_size = sizeof(local_recorder_share_buffer),},
            {.mem_type = CODEC_STACK, .mem_base = (uint32_t)&local_recorder_codec_stack[0], .mem_size = sizeof(local_recorder_codec_stack),},
            {.mem_type = INPUT_ENCBUF, .mem_base = (uint32_t)&local_recorder_enc_buffer[0], .mem_size = sizeof(local_recorder_enc_buffer),},
#endif
		},
	},

    {
		.stream_type = AUDIO_STREAM_TWS_MIC,
		.mem_cell = {
			{.mem_type = ISO_RECV_REPORT_DATA, .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x80,},
		    {.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x80], .mem_size = 0x178,},

            {.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x200], .mem_size = sizeof(playback_input_buffer)-0x200,},

			{.mem_type = ISO_SEND_REPORT_DATA, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = 0x80,},
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0x80], .mem_size = 0x178,},
		},
	},
	{
		.stream_type = AUDIO_STREAM_AURACAST_MIC,
		.mem_cell = {
			{.mem_type = ISO_RECV_REPORT_DATA, .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x80,},
		    {.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x80], .mem_size = 0x178,},

            {.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x200], .mem_size = sizeof(playback_input_buffer)-0x200,},

			{.mem_type = ISO_SEND_REPORT_DATA, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = 0x80,},
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0x80], .mem_size = 0x178,},
		},
	},
	{
		.stream_type = AUDIO_STREAM_TWS,
		.mem_cell = {
        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif

			{.mem_type = ISO_RECV_REPORT_DATA, .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x160,},
		    {.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x160], .mem_size = 208 * 8,},

            {.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0x800], .mem_size = sizeof(playback_input_buffer)-0x800,},

			{.mem_type = ISO_SEND_REPORT_DATA, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = 0x160,},
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0x160], .mem_size = 208 * 4,},
		},
	},
	{
		.stream_type = AUDIO_STREAM_AURACAST,
		.mem_cell = {
        #ifdef CONFIG_MEDIA_EFFECT
			{.mem_type = DAE_PARAM,  .mem_base = (uint32_t)&dae_para, .mem_size = sizeof(dae_para),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif

			{.mem_type = ISO_RECV_REPORT_DATA, .mem_base = (uint32_t)&playback_input_buffer[0], .mem_size = 0x160,},
		    {.mem_type = INPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x160], .mem_size = 208 * 16,},
            //{.mem_type = OUTPUT_PLAYBACK,  .mem_base = (uint32_t)&playback_input_buffer[0x7E0], .mem_size = 208 * 8,},

            {.mem_type = NEW_DEBUG_DUMP_BUF, .mem_base = (uint32_t)&playback_input_buffer[0xE60], .mem_size = sizeof(playback_input_buffer)-0xE60,},

			{.mem_type = ISO_SEND_REPORT_DATA, .mem_base = (uint32_t)&usound_tws_buf[0], .mem_size = 0x160,},
			{.mem_type = OUTPUT_CAPTURE, .mem_base = (uint32_t)&usound_tws_buf[0x160], .mem_size = 208 * 4,},
		},
	},
    {
		.stream_type = AUDIO_STREAM_KARAOKE,
		.mem_cell = {
        #ifdef CONFIG_KARAOKE_EFFECT
			{.mem_type = KARAOKE_MSE_PARAM,  .mem_base = (uint32_t)&karaoke_para, .mem_size = sizeof(karaoke_para),},
            {.mem_type = DSP_INFO_PARAM,  .mem_base = (uint32_t)&dsp_info, .mem_size = sizeof(dsp_info),},
			{.mem_type = ADT_MSG_BUFFER, .mem_base = (uint32_t)&dsp_adt_msg_buffer, .mem_size = sizeof(dsp_adt_msg_buffer),},
        #endif
        #ifdef CONFIG_GUITAR_EFFECT
			{.mem_type = GUITAR_MSE_PARAM,  .mem_base = (uint32_t)&guitar_para, .mem_size = sizeof(guitar_para),},
        #endif
        #ifdef CONFIG_SUPPORT_ENERGY
			{.mem_type = ENERGY_BUFFER,  .mem_base = (uint32_t)&dsp_energy, .mem_size = sizeof(dsp_energy),},
            {.mem_type = ENERGY_PARAMS,  .mem_base = (uint32_t)&energy_param, .mem_size = sizeof(energy_param),},
        #endif
		},
	},
};

static const struct media_memory_block *_memdia_mem_find_memory_block(int stream_type)
{
	const struct media_memory_block *mem_block = NULL;
	if (stream_type == AUDIO_STREAM_FM
		|| stream_type == AUDIO_STREAM_MIC_IN
		|| stream_type == AUDIO_STREAM_I2S_RX0
		|| stream_type == AUDIO_STREAM_I2S_RX1
		|| stream_type == AUDIO_STREAM_SPDIF_RX) {
		stream_type = AUDIO_STREAM_LINEIN;
	}

	for (int i = 0; i < ARRAY_SIZE(media_memory_config) ; i++) {
		mem_block = &media_memory_config[i];
		if (mem_block->stream_type == stream_type) {
			return mem_block;
		}
	}

	return NULL;
}

static const struct media_memory_cell *_memdia_mem_find_memory_cell(const struct media_memory_block *mem_block, int mem_type)
{
	const struct media_memory_cell *mem_cell = NULL;

	for (int i = 0; i < ARRAY_SIZE(mem_block->mem_cell) ; i++) {
		mem_cell = &mem_block->mem_cell[i];
		if (mem_cell->mem_type == mem_type) {
			return mem_cell;
		}
	}

	return NULL;
}

void *media_mem_get_cache_pool(int mem_type, int stream_type)
{
	const struct media_memory_block *mem_block = NULL;
	const struct media_memory_cell *mem_cell = NULL;
	void *addr = NULL;

	mem_block = _memdia_mem_find_memory_block(stream_type);

	if (!mem_block) {
		goto exit;
	}

	mem_cell = _memdia_mem_find_memory_cell(mem_block, mem_type);

	if (!mem_cell) {
		goto exit;
	}

	return (void *)mem_cell->mem_base;

exit:
	return addr;
}

int media_mem_get_cache_pool_size(int mem_type, int stream_type)
{
	const struct media_memory_block *mem_block = NULL;
	const struct media_memory_cell *mem_cell = NULL;
	int mem_size = 0;

	mem_block = _memdia_mem_find_memory_block(stream_type);

	if (!mem_block) {
		goto exit;
	}

	mem_cell = _memdia_mem_find_memory_cell(mem_block, mem_type);

	if (!mem_cell) {
		goto exit;
	}

	return mem_cell->mem_size;

exit:
	return mem_size;
}

int media_mem_get_cache_pool_size_ext(int mem_type, int stream_type, int format, int block_size, int block_num)
{
	int max_size = media_mem_get_cache_pool_size(mem_type, stream_type);
	int need_size = max_size;

	if (format == NAV_TYPE) {
        need_size = max_size / (block_size + 8);
		if (need_size < block_num) {
			SYS_LOG_WRN("need_size:%d > max_size:%d\n", (block_size + 8) * block_num, max_size);
		}

		need_size *= block_size + 8;
	}

	return need_size;
}

#ifdef CONFIG_SOC_NO_PSRAM
__in_section_unique(media.noinit.heap)
#endif
static char __aligned(4) media_mem_buffer[1536];

STRUCT_SECTION_ITERABLE(k_heap, media_mem_pool) = {
	.heap = {
		.init_mem = media_mem_buffer,
		.init_bytes = sizeof(media_mem_buffer),
	},
};

void *media_mem_malloc(int size, int memory_type)
{
	return k_heap_alloc(&media_mem_pool, size, K_NO_WAIT);
}

void media_mem_free(void *ptr)
{
	if (ptr != NULL) {
		k_heap_free(&media_mem_pool, ptr);
	}
}
#else
void *media_mem_get_cache_pool(int mem_type, int stream_type)
{
	return NULL;
}
int media_mem_get_cache_pool_size(int mem_type, int stream_type)
{
	return 0;
}

void *media_mem_malloc(int size, int memory_type)
{
	return NULL;
}

void media_mem_free(void *ptr)
{

}
#endif
