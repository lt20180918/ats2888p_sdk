/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief parser service
*/

#ifndef PARSER_SERVICE_INNER_H_
#define PARSER_SERVICE_INNER_H_

#include "parser_service.h"
#include "media_service_inner.h"
#include <arithmetic_storage_io.h>

#define MAX_CHUNK_SIZE (2048)

enum {
	PARSER_READY,
	PARSER_PLAYING,
	PARSER_PAUSED,
	PARSER_STOPPED,
	PARSER_ERROR,
};

typedef struct {
	uint16_t head; /* 16-bit header */
	uint8_t  data[MAX_CHUNK_SIZE];
} __packed parser_chunk_t;

/* chunk header size */
#define CHUNK_HDRSZ (offsetof(parser_chunk_t, data))

typedef struct parser_srv_handle {
	/* must place first */
	const media_srv_control_func_t *ops;
    heavy_process_func heavy_process;

	/** pointer of parent service handle */
	media_srv_handle_t *media_srv_handle;

	void *hlib;
	unsigned int chunkcnt;
	parser_chunk_t *chunk;
	parser_public_info_t info;
	const parser_config_info_t *parser_cfg;
	os_tid_t tid;

	uint8_t flag;
	uint8_t format;
	uint8_t status;
	uint8_t input_eof : 1;
	uint8_t output_eof : 1;
	uint8_t only_parser : 1;
    uint8_t parser_supend : 1;
	unsigned int output_buf_level;
    int32_t base_time;
    uint32_t parser_start_time;

	io_stream_t output_stream;
	struct acts_ringbuf *output_rbuf;

	storage_io_t *input_storage;

#ifdef CONFIG_PARSER_SINGLE_THREAD
	char *thread_stack;
	os_sem thread_sem;
	os_mutex thread_mutex;
	bool thread_quited;
#endif
} parser_srv_handle_t;

typedef struct {
    parser_srv_handle_t handle[PARSER_SRV_MAX_HANDLE];
} parser_srv_context_t;

extern parser_srv_context_t parser_srv_ctx;

static inline parser_srv_context_t *parser_srv_get_ctx(void)
{
    return &parser_srv_ctx;
}

const parser_config_info_t *parser_get_config(enum media_type type);

static inline const as_parser_ops_t parser_get_ops(enum media_type type)
{
	const parser_config_info_t *config = parser_get_config(type);
	return config ? config->ops : NULL;
}

#endif /* PARSER_SERVICE_INNER_H_ */

