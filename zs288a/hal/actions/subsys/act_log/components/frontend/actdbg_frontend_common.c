/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdio.h>
#include <stdbool.h>
#include "actdbg_backend.h"
#ifdef CONFIG_ACTTRACE
#include "acttrace_frontend.h"
#endif

#ifdef CONFIG_ACTLOG2
#include "actlog_frontend.h"
#endif

bool actdbg_panic = false;

#if defined(CONFIG_ACTTRACE) || defined(CONFIG_ACTLOG2)
static void excption_func(actdbg_backend_t *handle)
{
    if ((handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) == 0) {
        actdbg_output_binary_init(handle);
    }

    handle->output_mode = ACTDBG_OUTPUT_MODE_FLOW | ACTDBG_OUTPUT_MODE_BINARY;

    CONFIG_ACTDBG_PRINTK("%s %s ringbuf size %d\n", __FUNCTION__, handle->name,
                         actdbg_rb_size_get(&handle->fr_rb));

    actdbg_panic = true;
}
#endif

void actdump_print_rtc_to_log(void);
void actdbg_exception_run(void)
{
#ifdef CONFIG_ACTDUMP
    actdump_print_rtc_to_log();
#endif

#ifdef CONFIG_ACTLOG2
    if (actlog_inst.handle) {
        excption_func(actlog_inst.handle);
        actlog_handler(&actlog_inst);
        actdbg_backend_flush(actlog_inst.handle);
    }
#endif

#ifdef CONFIG_ACTTRACE
    if (acttrace_inst.handle) {
        excption_func(acttrace_inst.handle);
        acttrace_handler(&acttrace_inst);
        actdbg_backend_flush(acttrace_inst.handle);
    }
#endif
}

void actdbg_exception_start(void)
{
#ifdef CONFIG_ACTLOG2
    CONFIG_ACTDBG_PRINTK("%s %s ringbuf size %d\n", __FUNCTION__, actlog_inst.handle->name,
                         actdbg_rb_size_get(&actlog_inst.handle->fr_rb));
    actlog_handler(&actlog_inst);
    actdbg_backend_flush(actlog_inst.handle);

    // extra data only print by flow, not save in flash
    actlog_inst.handle->output_mode = ACTDBG_OUTPUT_MODE_FLOW;
#endif

#ifdef CONFIG_ACTTRACE
    CONFIG_ACTDBG_PRINTK("%s %s ringbuf size %d\n", __FUNCTION__, acttrace_inst.handle->name,
                         actdbg_rb_size_get(&acttrace_inst.handle->fr_rb));
    acttrace_handler(&acttrace_inst);
    actdbg_backend_flush(acttrace_inst.handle);

    // extra data only print by flow, not save in flash
    acttrace_inst.handle->output_mode = ACTDBG_OUTPUT_MODE_FLOW;
#endif
}
