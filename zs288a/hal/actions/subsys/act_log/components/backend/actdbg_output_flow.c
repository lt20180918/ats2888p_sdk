/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"

int actdbg_output_flow_init(actdbg_backend_t *handle)
{
    //Todo
    return 0;
}
extern int actdbg_stream_output(actdbg_backend_t *handle, uint8_t *data, uint32_t len);
int actdbg_output_flow(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
    return actdbg_stream_output(handle, data, len);
}

