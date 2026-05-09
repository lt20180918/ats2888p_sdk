/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __ACTDBG_BACKEND_H
#define __ACTDBG_BACKEND_H

#include "actdbg_def.h"
#include "actdbg_config.h"
#include "actdbg_osal.h"
#include "actdbg_ringbuf.h"

typedef enum{
    ACTDBG_OUTPUT_MODE_FLOW     = (1 << 1),
    ACTDBG_OUTPUT_MODE_BINARY   = (1 << 2),
    ACTDBG_OUTPUT_MODE_TEXT     = (1 << 3),
    ACTDBG_OUTPUT_MODE_USER     = (1 << 4),
}actdbg_output_mode_e;
typedef void (* actdbg_backend_callback_t)(const uint8_t *data, uint32_t len, void *user_data);
typedef struct __attribute__((aligned(4))){
    const char *name;
    uint32_t output_mode;

    struct actdbg_rb fr_rb;
    uint8_t *fr_rb_cache;
    uint32_t fr_rb_size;

    struct actdbg_rb stg_rb;
    uint8_t *stg_rb_cache;
    uint32_t stg_rb_size;

    uint8_t flz_enable;
    uint8_t *flz_cache;
    uint32_t flz_cache_size;

    uint8_t *flz_out_buf;
    uint32_t flz_out_buf_size;
    
    uint8_t *stg_write_buf;
    uint32_t write_buf_size;
    
    void (* rb_drop_cb)(uint32_t rb_drop_cnt);
    void (* traverse_cb)(uint8_t *data, uint32_t max_len);

    actdbg_backend_callback_t user_backend_cb;
    void *user_backend_data;
} actdbg_backend_t;

#include "actdbg_storage_port.h"
#include "actdbg_stream_port.h"
#include "actdbg_block_stream_port.h"

typedef int (* actdbg_dump_callback_t)(actdbg_backend_t *handle, uint8_t *data, uint32_t max_len);
size_t actdbg_strnlen(const char *s, size_t maxlen);

int actdbg_backend_init(actdbg_backend_t *handle);
int actdbg_backend_sync(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_backend_flush(actdbg_backend_t *handle);
int actdbg_backend_direct(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_backend_get_used_size(actdbg_backend_t *handle, int file_id);
int actdbg_backend_traverse(actdbg_backend_t *handle, int file_id, actdbg_dump_callback_t dump_cb, uint8_t *buf, uint32_t len);
int actdbg_backend_clear(actdbg_backend_t *handle, int file_id);
int actdbg_backend_user_register(actdbg_backend_t *handle, uint8_t mode, actdbg_backend_callback_t callback, void *user_data);
int actdbg_backend_user_unregister(actdbg_backend_t *handle, uint8_t mode);

int actdbg_output_binary_init(actdbg_backend_t *handle);
int actdbg_output_binary_sync(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_output_binary_flush(actdbg_backend_t *handle);
int actdbg_output_binary_direct(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_output_flush_enable(actdbg_backend_t *handle, int file_id, int enable);
int actdbg_output_binary_get_used_size(actdbg_backend_t *handle, int file_id);
int actdbg_output_binary_traverse(actdbg_backend_t *handle, int file_id, actdbg_dump_callback_t dump_cb, uint8_t *buf, uint32_t len);
int actdebugger_output_binary_clear(actdbg_backend_t *handle, int file_id);

int actdbg_output_textfile_init(actdbg_backend_t *handle);
int actdbg_output_textfile(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_output_textfile_flush(actdbg_backend_t *handle);
int actdbg_output_textfile_get_used_size(int file_id);
int actdbg_output_textfile_traverse(int file_id, actdbg_dump_callback_t dump_cb, uint8_t *buf, uint32_t len);
int actdbg_output_textfile_clear(int file_id);

int actdbg_output_flow_init(actdbg_backend_t *handle);
int actdbg_output_flow(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
#endif