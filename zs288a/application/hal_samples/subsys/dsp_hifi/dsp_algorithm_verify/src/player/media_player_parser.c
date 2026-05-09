
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <dsp.h>
#include "dsp_hal.h"
#include "dsp_session_hal.h"
#include "media_player.h"
#include "media_player_params.h"
#include "media_player_parser.h"
#include "acts_ringbuf.h"
#include "soc_cfg.h"
#include "as_audio_codec.h"

__aligned(4) static char g_parser_chuck_buf[PARSER_CHUNK_BUF_SIZE];
__aligned(4) static char g_parser_global_buf[7260];

K_THREAD_STACK_DEFINE(parser_stack, PARSER_STACK_SIZE);

static player_parser_ops_t g_parser_ops[] =
{
#if 0
	{
		.stream_type = DSP_FORMAT_APE,
		.al_parser_ops = as_parser_ops_ape,
	},

	{
		.stream_type = DSP_FORMAT_FLA,
		.al_parser_ops = as_parser_ops_flac,
	},
#endif
	{
		.stream_type = DSP_FORMAT_MP3,
		.al_parser_ops = as_parser_ops_mp3,
	},
#if 0
	{
		.stream_type = DSP_FORMAT_WAV,
		.al_parser_ops = as_parser_ops_wav,
	},

	{
		.stream_type = DSP_FORMAT_WMA,
		.al_parser_ops = as_parser_ops_wma,
	},
#endif
	{
		.stream_type = DSP_FORMAT_M4A,
		.al_parser_ops = as_parser_ops_a13,
	},
};

player_parser_ops_t *parser_get_ops(uint32_t stream_type)
{
	int i = 0;

    uint32_t ops_num =  (sizeof(g_parser_ops) / sizeof(g_parser_ops[0]));
	for (i = 0; i < ops_num; i++) {
		if (stream_type == g_parser_ops[i].stream_type) {
			return &g_parser_ops[i];
		}
	}

	return NULL;
}

static int parser_check_format(player_parser_t *parser)
{
	uint8_t format = parser->param.stream_type;
	storage_io_t *storage_io;
	char extension[8];
    int ret;

	storage_io = storage_io_wrap_stream(parser->param.indata_stream);
	if (!storage_io)
		return -1;

	memset(extension, 0, sizeof(extension));
	ret = as_decoder_format_check(storage_io, extension);
	storage_io_unwrap_stream(storage_io);

	if (ret) {
		printk("format_check failed (ret=%d)\n", ret);
		return -1;
	}

	printk("extension = %s\n", extension);

	if (!strcmp(extension, "mp3")) {
		format = DSP_FORMAT_MP3;
	} else if (!strcmp(extension, "wav")) {
		format = DSP_FORMAT_WAV;
	} else if (!strcmp(extension, "wma")) {
		format = DSP_FORMAT_WMA;
	} else if (!strcmp(extension, "ape")) {
		format = DSP_FORMAT_APE;
	} else if (!strcmp(extension, "flac")) {
		format = DSP_FORMAT_FLA;
	}  else if (!strcmp(extension, "aac")) {
		format = DSP_FORMAT_M4A;
	}  else if (!strcmp(extension, "act")) {
		format = DSP_FORMAT_ACT;
	}else if (!strcmp(extension, "sbc")) {
		format = DSP_FORMAT_SBC;
	} else if (!strcmp(extension, "nav")) {
		format = DSP_FORMAT_NAV;
	} else{
		/* TODO: add more format extension comparing */
	}

	if (parser->param.stream_type != format) {
        printk("parser new format:%d, %d\n", format, parser->param.stream_type);
        parser->param.stream_type = format;
	}

	return 0;
}

static int parser_get_chunk(player_parser_t *parser, bool force_end)
{
	int ret;
    asparse_bs_info_t bs_info;

	if (parser->input_eof)
		return -1;

    if ((!force_end) && (parser->parser_chunk->head != 0)) {
        printk("prev chunk still here\n");
        return -1;
    }
        
    memset(&bs_info, 0, sizeof(bs_info));
    bs_info.outbuf = parser->bs_info.outbuf;

	if (force_end) {
		/* mark "eof */
		parser->input_eof = 1;

		/* not all parsers support AP_CMD_FORCE_ENDFILE or have "EOF" chunk */
		ret = parser->parser_ops->al_parser_ops(parser->parser_lib, AP_CMD_FORCE_ENDFILE, (unsigned int)&bs_info);
		if (ret || !bs_info.chunk_bytes) {
			parser->parser_chunk->head = 0;
			return -1;
		}

		printk("force_end = %d, chunk_bytes = %d\n", force_end, bs_info.chunk_bytes);
	} else {
	    //printk("get chunk\n");
		ret = parser->parser_ops->al_parser_ops(parser->parser_lib, AP_CMD_GET_CHUNK, (unsigned int)&bs_info);
		if (ret) { /* AP_RET_ENDFILE */
			printk("reach end (ret=%d)\n", ret);
			parser->input_eof = 1;
			return -1;
		}
	}

	//print_hex("GET ", (void *)&handle->parser_chunk->data[0], 32);

	/* pad one "0" byte for odd chunk */
	if (bs_info.chunk_bytes & 0x1)
		parser->parser_chunk->data[bs_info.chunk_bytes] = 0;

	parser->parser_chunk->head = bs_info.chunk_bytes;
	parser->parser_chunk->head |= bs_info.chunk_rest ?
							CHUNK_TYPE_REST : CHUNK_TYPE_DATA;

	printk("get chunk:%d, %d\n", bs_info.chunk_bytes, parser->parser_chunk->head);
							
    parser->bs_info.chunk_start_time = bs_info.chunk_start_time;
    parser->bs_info.chunk_start_offset = bs_info.chunk_start_offset;

	return 0;
}

/* 保存一个chunk的数据
 */
static int parser_put_chunk(player_parser_t *parser)
{
	if (parser->parser_chunk->head) {
		unsigned int chunk_size = CHUNK_SIZE(parser->parser_chunk->head);
		/* dsp requires 16-bit word alignment */
		unsigned int chunk_bytes = CHUNK_HDRSZ + ROUND_UP(chunk_size, 2);

		if (acts_ringbuf_space(parser->param.outdata_pool) < chunk_bytes) {
			printk("outdata pool no space:%d, %d\n", acts_ringbuf_space(parser->param.outdata_pool), chunk_bytes);
			return -1;
		}
		
        printk("put chunk:%d, %x\n", chunk_bytes, parser->parser_chunk->head);
		acts_ringbuf_put(parser->param.outdata_pool, (void *)parser->parser_chunk, chunk_bytes);
		parser->parser_chunk->head = 0;
	}

	return 0;
}

static void player_parser_loop(void *arg1, void *arg2, void *arg3)
{
    player_parser_t *parser = (player_parser_t *)arg1;

	while (1) {

	    if (parser->status == PARSER_STATUS_START) {
            //get trunk
            parser_get_chunk(parser, 0);
            
            //put trunk
            parser_put_chunk(parser);
	    }
	    
		k_msleep(100);
	}
	
	printk("parser thread exit\n");
}


int media_player_create_parser(void *handle, player_parser_param_t *param, player_parser_info_t *info)
{
    int ret;
    player_parser_t *parser;
    
    if ((!handle) || (!param)) {
        printk("param invalid\n");
        return -1;
    }

    printk("create parser <%d-%d>\n", param->id, param->stream_type);

    player_handle_t *player = (player_handle_t *)handle;

    if (param->id >= PARSER_ID_MAX)
        return -1;
        
    if (player->parser_table[param->id] != NULL) {
        printk("parser exist\n");
        return 0;
    }

    parser = (player_parser_t *)mem_malloc(sizeof(player_parser_t));
    if (!parser)
        return -1;
    memset((void *)parser, 0, sizeof(player_parser_t));

    memcpy(&parser->param, param, sizeof(player_parser_param_t));

    parser->parser_ops = parser_get_ops(param->stream_type);
    if (!parser->parser_ops)
        return -1;

    parser_check_format(parser);
    
    parser->parser_chunk = (parser_chunk_t *)g_parser_chuck_buf;
	memset(parser->parser_chunk, 0, CHUNK_HDRSZ); //memset header 
	parser->bs_info.outbuf = parser->parser_chunk->data;

    printk("parser chunk addr:%x, %d\n", (uint32_t)parser->parser_chunk, (uint32_t)parser->parser_chunk->data);

	parser->input_storage = storage_io_block_stream(param->indata_stream);
	if (!parser->input_storage) {
		printk("storage_io_wrap_stream failed\n");
		return -1;
	}

    as_mem_info_t music_mem_info;
    memset(&music_mem_info, 0, sizeof(as_mem_info_t));
    parser->parser_ops->al_parser_ops(NULL, AP_CMD_MEM_REQUIRE, (u32_t)&music_mem_info);
    printk("parser mem:%d, :%d\n", music_mem_info.global_buf_len[0], music_mem_info.share_buf_len[0]);

    char *parser_global_buf = g_parser_global_buf;
	int parser_global_buf_size = sizeof(g_parser_global_buf);
    if((parser_global_buf_size < music_mem_info.global_buf_len[0]) || (music_mem_info.share_buf_len[0] > 0)) {
        printk("need more buf:%d\n", music_mem_info.global_buf_len[0]);
        return -1;
    }

    asparse_param_t parser_param;
    parser_param.hnd = NULL;
	parser_param.storage_io = parser->input_storage;
	parser_param.global_buf_addr[0] = parser_global_buf;
	parser_param.share_buf_addr[0] = NULL;
	parser_param.global_buf_len[0] = music_mem_info.global_buf_len[0];
	parser->parser_ops->al_parser_ops(0, AP_CMD_OPEN, (unsigned int)&parser_param);
	if (!parser_param.hnd) {
		printk("parser open failed\n");
		return -1;
	}

	parser->parser_lib = parser_param.hnd;

	ret = parser->parser_ops->al_parser_ops(parser->parser_lib, AP_CMD_PARSER_HEADER, (unsigned int)&(parser->ap_info));
	if (ret) {
		printk("parser head error\n");
		return -1;
	}

	printk("format=%s,max_chunksize=%d,total_time=%d,avg_bitrate=%d,sample_rate=%d,sample_bits=%d,channels=%d\n",
			parser->ap_info.extension, parser->ap_info.max_chunksize,
			parser->ap_info.total_time, parser->ap_info.avg_bitrate,
			parser->ap_info.sample_rate, parser->ap_info.sample_bits,
			parser->ap_info.channels);

	if (parser->ap_info.sample_rate > PARSER_MAX_SAMPLE_RATE) {
		printk("sample rate too big:%d\n", parser->ap_info.sample_rate);
		return -1;
	}

	if (parser->ap_info.max_chunksize > MAX_CHUNK_SIZE) {
		printk("max chunk size error:%d\n", parser->ap_info.max_chunksize);
		return -1;
	}
	
	uint32_t required_output_size = CHUNK_HDRSZ + parser->ap_info.max_chunksize;
	if (acts_ringbuf_size(param->outdata_pool) < required_output_size) {
		printk("outdata pool too small:%d\n", required_output_size);
		return -1;
	}
	
	info->sample_rate = parser->ap_info.sample_rate / 1000;
	info->channels = 2;

    parser->status = PARSER_STATUS_INIT;
	parser->thread_id = k_thread_create(&parser->thread_handle, parser_stack, PARSER_STACK_SIZE,
        player_parser_loop, (void *)parser, NULL, NULL, PARSER_PRIORITY, 0, K_NO_WAIT);

	player->parser_table[param->id] = parser;

	return 0;
}

int media_player_destroy_parser(void *handle, player_parser_id_e id)
{
    player_parser_t *parser;
    
    if (!handle) {
        printk("param invalid\n");
        return -1;
    }

    printk("destroy parser <%d>\n", id);

    player_handle_t *player = (player_handle_t *)handle;
    parser = player->parser_table[id];
    if (!parser)
        return -1;

    parser->status = PARSER_STATUS_DESTROY;
    
	if (parser->input_storage) {
		storage_io_unwrap_stream(parser->input_storage);
		parser->input_storage = NULL;
	}

    if (parser->thread_id) {
        k_thread_abort(&parser->thread_handle);
        parser->thread_id = 0;
    }

	if (parser->parser_lib) {
		parser->parser_ops->al_parser_ops(parser->parser_lib, AP_CMD_CLOSE, 0);
		parser->parser_lib = NULL;
	}

    mem_free(parser);
    parser = NULL;
    player->parser_table[id] = NULL;

    return 0;
}

