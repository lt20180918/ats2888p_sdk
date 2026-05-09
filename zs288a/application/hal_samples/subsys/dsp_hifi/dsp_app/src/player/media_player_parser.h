#ifndef __MEDIA_PLAYER_PARSER_H__
#define __MEDIA_PLAYER_PARSER_H__
#include "dsp_session_hal.h"
#include "as_audio_codec.h"
#include "media_player.h"

#define PARSER_PRIORITY   1
#define PARSER_STACK_SIZE  2048

#define MAX_CHUNK_SIZE (2048)
#define PARSER_CHUNK_BUF_SIZE MAX_CHUNK_SIZE + 8
#define PARSER_MAX_SAMPLE_RATE  48000

#define CHUNK_TYPE_SHIFT (15)
#define CHUNK_TYPE_MASK  BIT(CHUNK_TYPE_SHIFT)
#define CHUNK_SIZE_MASK  BIT_MASK(CHUNK_TYPE_SHIFT)

#define CHUNK_TYPE(head) ((head) & CHUNK_TYPE_MASK)
#define CHUNK_SIZE(head) ((head) & CHUNK_SIZE_MASK)

enum {
	CHUNK_TYPE_DATA = 0 << CHUNK_TYPE_SHIFT,
	CHUNK_TYPE_REST = 1 << CHUNK_TYPE_SHIFT,
};

typedef struct {
	uint16_t head; /* 16-bit header */
	uint8_t  data[MAX_CHUNK_SIZE];
} __packed parser_chunk_t;

/* chunk header size */
#define CHUNK_HDRSZ (offsetof(parser_chunk_t, data))

typedef enum {
    PARSER_STATUS_INIT = 0,
    PARSER_STATUS_CREATE,
    PARSER_STATUS_START,
    PARSER_STATUS_STOP,
    PARSER_STATUS_DESTROY,
} player_parser_status_e;

typedef struct {
    uint32_t stream_type;
    as_parser_ops_t al_parser_ops;
} player_parser_ops_t;

typedef struct {
    player_parser_param_t param;
    player_parser_ops_t *parser_ops;
    player_parser_status_e status;

    struct k_thread thread_handle;
    k_tid_t thread_id;

    void *parser_lib;
    storage_io_t *input_storage;
    parser_chunk_t *parser_chunk;
	asparse_info_t    ap_info;
	asparse_bs_info_t bs_info;

	uint32_t input_eof;
    
} player_parser_t;


#endif
