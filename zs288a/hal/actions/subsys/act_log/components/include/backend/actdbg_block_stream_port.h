#ifndef __ACTDBG_BLOCK_STREAM_PORT_H
#define __ACTDBG_BLOCK_STREAM_PORT_H

#include <stdio.h>
#include <stdlib.h>
#include "actdbg_backend.h"
#include "actdbg_def.h"

typedef int (*actdbg_block_stream_cb)(uint8_t *data, uint32_t len);

struct actdbg_block_stream_ctx{
	int error;
	char *data_buf;
	char *log_buf;
	uint32_t data_buf_size;
	uint32_t log_buf_size;
	uint32_t crc_value;
	uint32_t crc_block_value;
	uint16_t item_cnt;
	uint16_t block_cnt;
	const char *prefix;
	actdbg_block_stream_cb stream_cb;
};

void actdbg_output_block_start(struct actdbg_block_stream_ctx *ctx);

void actdbg_output_block_end(struct actdbg_block_stream_ctx *ctx);

void actdbg_output_block(struct actdbg_block_stream_ctx *ctx, uint8_t *buf, uint32_t buflen);

#endif
