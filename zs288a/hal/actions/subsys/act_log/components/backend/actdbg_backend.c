/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"

size_t actdbg_strnlen(const char *s, size_t maxlen)
{
	size_t n = 0;

	while (*s != '\0' && n < maxlen) {
		s++;
		n++;
	}

	return n;
}

int actdbg_backend_init(actdbg_backend_t *handle)
{
    int ret_val = 0;
    if (handle->output_mode & ACTDBG_OUTPUT_MODE_FLOW) {
        ret_val |= actdbg_output_flow_init(handle);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        ret_val |= actdbg_output_binary_init(handle);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        ret_val |= actdbg_output_textfile_init(handle);
    }

    return ret_val;
}
// put data to ringbuf
int actdbg_backend_sync(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
    int ret_val = 0;

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_FLOW) {
        ret_val |= actdbg_output_flow(handle, data, actdbg_strnlen((const char*)data, len));
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        ret_val |= actdbg_output_binary_sync(handle, data, len);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        ret_val |= actdbg_output_textfile(handle, data, actdbg_strnlen((const char*)data, len));
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_USER) {
        if (handle->user_backend_cb) {
            handle->user_backend_cb(data, len, handle->user_backend_data);
        }
    }
    return ret_val;
}

// quickly flush ringbuf to backend
int actdbg_backend_flush(actdbg_backend_t *handle)
{
    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        return actdbg_output_binary_flush(handle);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        return actdbg_output_textfile_flush(handle);
    }

    return 0;
}

// put data to backend without ringbuf
int actdbg_backend_direct(actdbg_backend_t *handle, uint8_t *data, uint32_t len) {
     int ret_val = 0;

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_FLOW) {
        ret_val |= actdbg_output_flow(handle, data, actdbg_strnlen((const char*)data, len));
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        ret_val |= actdbg_output_binary_direct(handle, data, len);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        ret_val |= actdbg_output_textfile(handle, data, actdbg_strnlen((const char*)data, len));
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_USER) {
        if (handle->user_backend_cb) {
            handle->user_backend_cb(data, len, handle->user_backend_data);
        }
    }
    return ret_val;
}

int actdbg_backend_get_used_size(actdbg_backend_t *handle, int file_id)
{
    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        return actdbg_output_binary_get_used_size(handle, file_id);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        return actdbg_output_textfile_get_used_size(file_id);
    }

    return 0;
}

int actdbg_backend_traverse(actdbg_backend_t *handle, int file_id, actdbg_dump_callback_t dump_cb, uint8_t *buf, uint32_t len)
{
    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        return actdbg_output_binary_traverse(handle, file_id, dump_cb, buf, len);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        return actdbg_output_textfile_traverse(file_id, dump_cb, buf, len);
    }

    return 0;
}

int actdbg_backend_clear(actdbg_backend_t *handle, int file_id)
{
    if (handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) {
        return actdebugger_output_binary_clear(handle, file_id);
    }

    if (handle->output_mode & ACTDBG_OUTPUT_MODE_TEXT) {
        return actdbg_output_textfile_clear(file_id);
    }

    return 0;
}

int actdbg_backend_user_register(actdbg_backend_t *handle, uint8_t mode, actdbg_backend_callback_t callback, void *user_data)
{
    if (mode != ACTDBG_OUTPUT_MODE_USER) {
        return -ACTDBG_ERR_INVAL;
    }

    handle->user_backend_data = user_data;
    handle->user_backend_cb = callback;
    return 0;
}

int actdbg_backend_user_unregister(actdbg_backend_t *handle, uint8_t mode)
{
    if (mode != ACTDBG_OUTPUT_MODE_USER) {
        return -ACTDBG_ERR_INVAL;
    }

    handle->user_backend_cb = NULL;
    handle->user_backend_data = NULL;
    return 0;
}

