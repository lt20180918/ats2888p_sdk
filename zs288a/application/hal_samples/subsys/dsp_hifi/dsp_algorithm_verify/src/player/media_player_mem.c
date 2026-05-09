
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <dsp.h>
#include "dsp_hal.h"
#include "dsp_session_hal.h"
#include "media_player.h"
#include "media_player_mem.h"
#include "acts_ringbuf.h"
#include "soc_cfg.h"

#ifdef MEM_ALLOCATE_STATICAL

__in_section_unique(DSP_SHARE_CONFIG_RAM)
uint8_t g_share_memory_buf[10*1024];

//dump buf
#define MONITOR_SHARE_MEMORY_BUF 0x2FF1E000
#define MONITOR_SHARE_MEMORY_BUF_SIZE 3*1024


#define BTMUSIC_INDATA_OFFSET 0
#define BTMUSIC_INDATA_SIZE  9 * 1024
#define BTMUSIC_INPUT_RINGBUF_OFFSET BTMUSIC_INDATA_SIZE
#define BTMUSIC_INPUT_RINGBUF_SIZE  sizeof(struct acts_ringbuf)
#define BTMUSIC_MONITOR_RINGBUF_OFFSET BTMUSIC_INPUT_RINGBUF_OFFSET + BTMUSIC_INPUT_RINGBUF_SIZE
#define BTMUSIC_MONITOR_RINGBUF_SIZE  sizeof(struct acts_ringbuf)

#define BTCALL_INDATA_OFFSET 0
#define BTCALL_INDATA_SIZE  2 * 1024
#define BTCALL_OUTDATA_OFFSET BTCALL_INDATA_OFFSET + BTCALL_INDATA_SIZE
#define BTCALL_OUTDATA_SIZE  2 * 1024
#define BTCALL_INPUT_RINGBUF_OFFSET BTCALL_OUTDATA_OFFSET + BTCALL_OUTDATA_SIZE
#define BTCALL_INPUT_RINGBUF_SIZE  sizeof(struct acts_ringbuf)
#define BTCALL_OUTPUT_RINGBUF_OFFSET BTCALL_INPUT_RINGBUF_OFFSET + BTCALL_INPUT_RINGBUF_SIZE
#define BTCALL_OUTPUT_RINGBUF_SIZE  sizeof(struct acts_ringbuf)
#define BTCALL_MONITOR_RINGBUF_OFFSET BTCALL_OUTPUT_RINGBUF_OFFSET + BTCALL_OUTPUT_RINGBUF_SIZE
#define BTCALL_MONITOR_RINGBUF_SIZE  sizeof(struct acts_ringbuf)


static media_memory_block_t media_memory_config[] = 
{
	{
		.player_type = MEDIA_PLAYER_BTMUSIC,
		.mem_cell = {
            {.mem_type = MEM_FOR_BT_INDATA,  .mem_base = (uint32_t)&g_share_memory_buf[BTMUSIC_INDATA_OFFSET], .mem_size = BTMUSIC_INDATA_SIZE,},
            {.mem_type = MEM_FOR_BT_INPUT_RINGBUF,  .mem_base = (uint32_t)&g_share_memory_buf[BTMUSIC_INPUT_RINGBUF_OFFSET], .mem_size = BTMUSIC_INPUT_RINGBUF_SIZE,},
            {.mem_type = MEM_FOR_MONITOR_RINGBUF,  .mem_base = (uint32_t)&g_share_memory_buf[BTMUSIC_MONITOR_RINGBUF_OFFSET], .mem_size = BTMUSIC_MONITOR_RINGBUF_SIZE,},  
            {.mem_type = MEM_FOR_MONITOR,  .mem_base = (uint32_t)MONITOR_SHARE_MEMORY_BUF, .mem_size = MONITOR_SHARE_MEMORY_BUF_SIZE,},
		},
	},

	{
		.player_type = MEDIA_PLAYER_BTCALL,
		.mem_cell = {
            {.mem_type = MEM_FOR_BT_INDATA,  .mem_base = (uint32_t)&g_share_memory_buf[BTCALL_INDATA_OFFSET], .mem_size = BTCALL_INDATA_SIZE,},
            {.mem_type = MEM_FOR_BT_OUTDATA,  .mem_base = (uint32_t)&g_share_memory_buf[BTCALL_OUTDATA_OFFSET], .mem_size = BTCALL_OUTDATA_SIZE,},
            {.mem_type = MEM_FOR_BT_INPUT_RINGBUF,  .mem_base = (uint32_t)&g_share_memory_buf[BTCALL_INPUT_RINGBUF_OFFSET], .mem_size = BTCALL_INPUT_RINGBUF_SIZE,},
            {.mem_type = MEM_FOR_BT_OUTPUT_RINGBUF,  .mem_base = (uint32_t)&g_share_memory_buf[BTCALL_OUTPUT_RINGBUF_OFFSET], .mem_size = BTCALL_OUTPUT_RINGBUF_SIZE,},
            {.mem_type = MEM_FOR_MONITOR_RINGBUF,  .mem_base = (uint32_t)&g_share_memory_buf[BTCALL_MONITOR_RINGBUF_OFFSET], .mem_size = BTCALL_MONITOR_RINGBUF_SIZE,},  
            {.mem_type = MEM_FOR_MONITOR,  .mem_base = (uint32_t)MONITOR_SHARE_MEMORY_BUF, .mem_size = MONITOR_SHARE_MEMORY_BUF_SIZE,},
		},
	}
	
};

#else

#define MONITOR_SHARE_MEMORY_BUF_SIZE 3*1024
#define BTMUSIC_INDATA_SIZE  9 * 1024
#define BTCALL_INDATA_SIZE  2 * 1024
#define BTCALL_OUTDATA_SIZE  2 * 1024
#define VERIFY_INDATA_SIZE  9 * 1024

static media_memory_block_t media_memory_config[] = 
{
	{
		.player_type = MEDIA_PLAYER_BTMUSIC,
		.mem_cell = {
            {.mem_type = MEM_FOR_BT_INDATA,  .mem_base = 0, .mem_size = BTMUSIC_INDATA_SIZE, .mem_id = MEM_ID_BTMUSIC_INDATA,},
            {.mem_type = MEM_FOR_MONITOR,  .mem_base = 0, .mem_size = MONITOR_SHARE_MEMORY_BUF_SIZE, .mem_id = MEM_ID_DUMP_DATA,},
		},
	},

	{
		.player_type = MEDIA_PLAYER_BTCALL,
		.mem_cell = {
            {.mem_type = MEM_FOR_BT_INDATA,  .mem_base = 0, .mem_size = BTCALL_INDATA_SIZE, .mem_id = MEM_ID_BTCALL_INDATA,},
            {.mem_type = MEM_FOR_BT_OUTDATA,  .mem_base = 0, .mem_size = BTCALL_OUTDATA_SIZE, .mem_id = MEM_ID_BTCALL_OUTDATA,},
            {.mem_type = MEM_FOR_MONITOR,  .mem_base = 0, .mem_size = MONITOR_SHARE_MEMORY_BUF_SIZE, .mem_id = MEM_ID_DUMP_DATA,},
		},
	},

	{
		.player_type = MEDIA_PLAYER_VERIFY,
		.mem_cell = {
            {.mem_type = MEM_FOR_VERIFY_INDATA,  .mem_base = 0, .mem_size = VERIFY_INDATA_SIZE, .mem_id = MEM_ID_VERIFY_INDATA,},
            {.mem_type = MEM_FOR_MONITOR,  .mem_base = 0, .mem_size = MONITOR_SHARE_MEMORY_BUF_SIZE, .mem_id = MEM_ID_DUMP_DATA,},
		},
	}
	
};
#endif

static media_memory_block_t *find_memory_block(int player_type)
{
	media_memory_block_t *mem_block = NULL;

	for (int i = 0; i < ARRAY_SIZE(media_memory_config) ; i++) {
		mem_block = &media_memory_config[i];
		if (mem_block->player_type == player_type) {
			return mem_block;
		}
	}

	return NULL;
}

static media_memory_cell_t *find_memory_cell(media_memory_block_t *mem_block, int mem_type)
{
	media_memory_cell_t *mem_cell = NULL;

	for (int i = 0; i < ARRAY_SIZE(mem_block->mem_cell) ; i++) {
		mem_cell = &mem_block->mem_cell[i];
		if (mem_cell->mem_type == mem_type) {
			return mem_cell;
		}
	}

	return NULL;
}

void *media_player_get_memory(int player_type, int mem_type)
{
	media_memory_block_t *mem_block = NULL;
	media_memory_cell_t *mem_cell = NULL;
	void *addr = NULL;

	if (mem_type == MEM_FOR_MONITOR) {
        return (void *)SHARE_MEM_ITEM_ENTRY(LL_DEBUG_LOG);
	}

	mem_block = find_memory_block(player_type);

	if (!mem_block) {
		goto exit;
	}

	mem_cell = find_memory_cell(mem_block, mem_type);

	if (!mem_cell) {
		goto exit;
	}

	return (void *)mem_cell->mem_base;

exit:
	return addr;
}

int media_player_get_memory_size(int player_type, int mem_type)
{
	media_memory_block_t *mem_block = NULL;
	media_memory_cell_t *mem_cell = NULL;
	int mem_size = 0;

	mem_block = find_memory_block(player_type);

	if (!mem_block) {
		goto exit;
	}

	mem_cell = find_memory_cell(mem_block, mem_type);

	if (!mem_cell) {
		goto exit;
	}

	return mem_cell->mem_size;

exit:
	return mem_size;
}

int media_player_get_memory_id(int player_type, int mem_type)
{
	media_memory_block_t *mem_block = NULL;
	media_memory_cell_t *mem_cell = NULL;
	int mem_id = 0;

	mem_block = find_memory_block(player_type);

	if (!mem_block) {
		goto exit;
	}

	mem_cell = find_memory_cell(mem_block, mem_type);

	if (!mem_cell) {
		goto exit;
	}

	return mem_cell->mem_id;

exit:
	return mem_id;
}


