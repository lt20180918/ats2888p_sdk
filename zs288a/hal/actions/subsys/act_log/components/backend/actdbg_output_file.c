/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"

int actdbg_output_textfile_init(actdbg_backend_t *handle)
{
    //Todo
    return 0;
}

int actdbg_output_textfile(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
    //Todo
    return 0;
}
int actdbg_output_textfile_flush(actdbg_backend_t *handle)
{
    //Todo
    return 0;
}


int actdbg_output_textfile_get_used_size(int file_id)
{
    //Todo
    return 0;
}

int actdbg_output_textfile_traverse(int file_id, int (*traverse_cb)(actdbg_backend_t *handle, uint8_t *data, uint32_t max_len), uint8_t *buf,
        uint32_t len)
{
    //Todo
    return 0;
}


int actdbg_output_textfile_clear(int file_id)
{
    //Todo
    return 0;
}
