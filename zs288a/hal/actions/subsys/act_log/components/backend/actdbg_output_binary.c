/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"

int actdbg_output_binary_init(actdbg_backend_t *handle)
{
    // init storage buf
    if ((handle->stg_rb_cache != NULL) && (handle->stg_rb_size > 0)) {
        actdbg_rb_init(&handle->stg_rb, handle->stg_rb_size, handle->stg_rb_cache);
    }

    return 0;
}

int actdbg_output_binary_sync(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
    uint32_t free_space;
    if (handle->stg_rb_cache != NULL) {
        free_space = actdbg_rb_space_get(&handle->stg_rb);
        if (len > free_space) {
            /* all cache buffer write data, must flush buffer to flash */
            actdbg_stg_sync(handle);
        }
        actdbg_rb_put(&handle->stg_rb, data, len);

    }
   
    return len;
}

int actdbg_output_binary_direct(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
	return actdbg_stg_direct(handle, data, len);
}


int actdbg_output_binary_flush(actdbg_backend_t *handle)
{
    for (int i = 0; i < ACTDBG_STG_NUM; i++) {
        actdbg_output_flush_enable(handle, i, 1);
    }

    /* all cache buffer write data, must flush buffer to flash */
    if (handle->stg_rb_cache != NULL) {
        actdbg_stg_sync(handle);
    } 
    return 0;
}

int actdbg_output_flush_enable(actdbg_backend_t *handle, int file_id, int enable)
{
    return actdbg_stg_flush_enable(handle, file_id, enable);
}

int actdbg_output_binary_get_used_size(actdbg_backend_t *handle, int file_id)
{
    return actdbg_stg_get_used_size(handle, file_id);
}

int actdbg_output_binary_traverse(actdbg_backend_t *handle, int file_id, actdbg_dump_callback_t dump_cb, uint8_t *buf, uint32_t len)
{
    int32_t used_size;
    uint32_t read_addr;

    if (!buf || !len || ((uint32_t) buf % 4) || (len % 4)) {
        return -ACTDBG_ERR_INVAL;
    }

    used_size = actdbg_output_binary_get_used_size(handle, file_id);
    
    if (used_size < 0) {
        return -ACTDBG_ERR_INVAL;
    }

    read_addr = 0;

    while (1) {
        if (used_size < len) {
            len = used_size;
        }

        len = actdbg_stg_read(handle, file_id, read_addr, (uint32_t *) buf, len);

        if (len == 0) {
            break;
        }

        if (dump_cb) {
            dump_cb(handle, buf, len);
        }

        read_addr += len;
        used_size -= len;

        if (used_size == 0) {
            break;
        }
    }
  
    return read_addr;
}

int actdebugger_output_binary_clear(actdbg_backend_t *handle, int file_id)
{
    return actdbg_stg_clear(handle, file_id);
}
