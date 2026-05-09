/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTTRACE_FRONTEND_H
#define __ACTTRACE_FRONTEND_H


#include <stdio.h>
#include <stdlib.h>
#include "actdbg_backend.h"
#include "actdbg_config.h"
#include "actdbg_def.h"
#include "actdbg_osal.h"
#include "actdbg_ringbuf.h"
#include "actdbg_compact_help.h"
#include "actdbg_serializer_helper.h"

#define ACTTRACE_REASON_DEFINE(reason) kActTraceReasonUser_##reason,
#define ACTDBG_TRACE_REASON(reason) kActTraceReasonUser_##reason

#define TRACE_EVENT_OPT_FIELD_STATUS_MASK (1 << 0)
#define TRACE_EVENT_OPT_FIELD_LOG_MASK (1 << 1)

typedef enum {
    ACTTRACE_REASON_DEFINE(Unknown)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_NOP)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_OVERFLOW)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_ISR_ENTER)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_ISR_EXIT)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_START_EXEC)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_STOP_EXEC)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_START_READY)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_STOP_READY)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_CREATE)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_INFO)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TRACE_START)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TRACE_STOP)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_SYSTIME_CYCLES)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_SYSTIME_US)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_SYSDESC)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_MARK_START)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_MARK_STOP)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_IDLE)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_ISR_TO_SCHEDULER)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TIMER_ENTER)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TIMER_EXIT)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_STACK_INFO)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_MODULEDESC)
    ACTTRACE_REASON_DEFINE(Reserve24)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_INIT)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_NAME_RESOURCE)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_PRINT_FORMATTED)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_NUMMODULES)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_END_CALL)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_TASK_TERMINATE)
    ACTTRACE_REASON_DEFINE(Reserve31)
    ACTTRACE_REASON_DEFINE(SYSVIEW_EVTID_EX)
#ifndef CONFIG_ACTTRACE_DISABLE_USER_REASONS
    #include "actdbg_trace_reason_config.def"
#endif
    kActTraceReasonUser_NumReasons,
} acttrace_reasonuser_e;

typedef struct {
    acttrace_reasonuser_e reason;
    void *pc_addr;
    void *return_addr;
    uint32_t opt_fields;
    int32_t status_code;
    const void *log;
    size_t log_len;
  } acttrace_eventinfo_t;

typedef struct {
    uint32_t reason;
    acttrace_eventinfo_t info;
  #if CONFIG_ACTTRACE_EVENT_WITH_LOG_FROM_ISR_ENABLED
    char log[CONFIG_ACTTRACE_FMT_DATA_SIZE];
  #endif
  } acttrace_isr_event_t;

typedef struct {
    /** FIFO uses first word itself, reserve space */
    uint32_t type;
    uint32_t timestamp;
    uint32_t data_len;
}__packed trace_message_head_t;

typedef enum
{
    ACTTRACE_MSG_HEXDUMP = 1,
    ACTTRACE_MAX_MSG_TYPE,
} acttrace_message_type_e;

typedef struct
{
    uint32_t type;
    uint32_t timestamp;
    uint32_t data_len;
    char data[CONFIG_ACTTRACE_FMT_DATA_SIZE + 1];
} hexdump_trace_message_t;

typedef union
{
    hexdump_trace_message_t hex;
} trace_message_t;

typedef struct
{
    uint8_t init_flag :1;
    uint8_t task_ready :1;
    uint32_t drop_cnt;
    uint32_t irq_cnt;
    uint32_t err_cnt;
    actdbg_osal_sem_t trace_sem;
    actdbg_osal_thread_t thread_id;
    actdbg_backend_t *handle;
} acttrace_inst_t;

extern acttrace_inst_t acttrace_inst;

void acttrace_handler(acttrace_inst_t *trace_inst);
void acttrace_put_data(void *data, uint32_t len);
int acttrace_event_try_flush_isr_event(void);

int acttrace_event_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr);
int acttrace_event_with_status_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, int32_t status);

int acttrace_event_with_log_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, const char *fmt, ...) ACTDBG_PRINTF_LIKE_FUNC(4, 5);

int acttrace_event_with_compact_log_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, uint32_t log_id, uint32_t fmt, ...);

#endif