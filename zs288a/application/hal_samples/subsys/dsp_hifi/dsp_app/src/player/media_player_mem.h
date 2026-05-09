#ifndef __MEDIA_PLAYER_MEM_H__
#define __MEDIA_PLAYER_MEM_H__
#include "dsp_session_hal.h"

//#define MEM_ALLOCATE_STATICAL

typedef enum {
    MEM_ID_DUMP_DATA = 0,
    MEM_ID_BTMUSIC_INDATA,
    MEM_ID_BTCALL_INDATA,
    MEM_ID_BTCALL_OUTDATA,
    MEM_ID_VERIFY_INDATA,
} player_mem_id_e;
 
typedef enum {
    MEM_FOR_BT_INDATA = 0,
    MEM_FOR_BT_INPUT_RINGBUF,
    MEM_FOR_BT_OUTDATA,
    MEM_FOR_BT_OUTPUT_RINGBUF,
    MEM_FOR_MONITOR_RINGBUF,
    MEM_FOR_MONITOR,
    MEM_FOR_VERIFY_INDATA,
} player_mem_type_e;

typedef struct {
	player_mem_type_e mem_type;
	uint32_t mem_base;
	uint32_t mem_size;
	player_mem_id_e mem_id;
} media_memory_cell_t;;

typedef struct {
	player_type_e player_type;
	media_memory_cell_t mem_cell[24];
} media_memory_block_t;

extern void *media_player_get_memory(int player_type, int mem_type);
extern int media_player_get_memory_size(int player_type, int mem_type);
extern int media_player_get_memory_id(int player_type, int mem_type);

#endif
