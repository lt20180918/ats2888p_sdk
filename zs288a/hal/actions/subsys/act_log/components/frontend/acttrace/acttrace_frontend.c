//! @file
//!
//! Copyright (c) Memfault, Inc.
//! See License.txt for details

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "acttrace_frontend.h"
extern bool actdbg_panic;
static uint8_t trace_line_buf[CONFIG_ACTTRACE_LINEBUF_SIZE];
static acttrace_isr_event_t isr_trace_event;

ACTDBG_WEAK void actdbg_platform_get_device_info(actdbg_deviceinfo_t *info) 
{
    return;
}

static uint32_t trace_hex_dump_data(const char *data, int length, char *trace_buffer, uint32_t buffer_size)
{
    int index = 0;
    uint32_t curr_index;

    curr_index = 0;
    for (index = 0; (index < length) && (index < buffer_size / 3); index++) {

        curr_index += CONFIG_ACTDBG_SNPRINTK(&trace_buffer[curr_index], (buffer_size - curr_index), "%02X", (uint8_t)(data[index]));

        if (index + 1 != length) {
            curr_index += CONFIG_ACTDBG_SNPRINTK(&trace_buffer[curr_index], (buffer_size - curr_index), " ");
        }

    }
    if (0 != index) {
        if (curr_index >= buffer_size - 2) {
            trace_buffer[buffer_size - 2] = '\n';
            trace_buffer[buffer_size - 1] = '\0';
            curr_index = buffer_size;
        } else {
            trace_buffer[curr_index++] = '\n';
            trace_buffer[curr_index++] = '\0';
        }
    }
    return curr_index;
}

static uint32_t process_trace_linebuf(trace_message_t *trace_msg, char *trace_buffer, uint32_t buffer_size) 
{
    uint32_t curr_index;

    curr_index = 0;

#if defined(CONFIG_ACTTRACE_SHOW_TIMESTAMP)
    curr_index += CONFIG_ACTDBG_SNPRINTK(&trace_buffer[curr_index], buffer_size, "[%u]", trace_msg->hex.timestamp);
#endif

    curr_index += CONFIG_ACTDBG_SNPRINTK(&trace_buffer[curr_index], buffer_size, "[t][cpt]: ");
 
    if(trace_msg->hex.type == ACTTRACE_MSG_HEXDUMP){
        curr_index += trace_hex_dump_data(trace_msg->hex.data, trace_msg->hex.data_len, &trace_buffer[curr_index], (buffer_size - curr_index));
    }

    if (curr_index >= CONFIG_ACTTRACE_LINEBUF_SIZE) {
        CONFIG_ACTDBG_PRINTK("[warn] Linebuf overlay, check Linebuf configure\n");
        return CONFIG_ACTTRACE_LINEBUF_SIZE;
    }
    return curr_index;
}

static void process_trace_message(actdbg_backend_t *handle, trace_message_t *trace_msg)
{
    uint32_t trace_line_cnt;

    trace_line_cnt = process_trace_linebuf(trace_msg, (char*)trace_line_buf, sizeof(trace_line_buf));

    actdbg_backend_sync(handle, trace_line_buf, trace_line_cnt);
}

static void acttrace_hexdump(const char *data, size_t size)
{

    int buf_size;

    hexdump_trace_message_t hexdump;

    memset(&hexdump, 0, sizeof(hexdump_trace_message_t));

    hexdump.type = ACTTRACE_MSG_HEXDUMP;

#if defined(CONFIG_ACTTRACE_SHOW_TIMESTAMP)
    hexdump.timestamp = actdbg_osal_uptime_get_32();
#endif

    buf_size = sizeof(hexdump.data);
    size = ACTDBG_MIN(size, buf_size);

    memcpy(hexdump.data, data, size);
    hexdump.data_len = size;
    acttrace_put_data(&hexdump, sizeof(trace_message_head_t) + size);
}

static bool acttrace_encode_cb(actdbg_cborencoder_t *encoder, void *ctx) 
{
    const acttrace_eventinfo_t *info = (const acttrace_eventinfo_t *)ctx;
    uint32_t extra_event_info_pairs = 0;
    const bool status_present = (info->opt_fields & TRACE_EVENT_OPT_FIELD_STATUS_MASK) != 0;
    if (status_present) {
      extra_event_info_pairs++;
    }

    const bool log_present = (info->opt_fields & TRACE_EVENT_OPT_FIELD_LOG_MASK) != 0;
    if (log_present) {
      extra_event_info_pairs++;
    }

    actdbg_eventhelperinfo_t helper_info = {
      .reason_key = kActdbginfoEventKey_UserReason,
      .reason_value = info->reason,
      .pc = (uint32_t)(uintptr_t)info->pc_addr,
      .lr = (uint32_t)(uintptr_t)info->return_addr,
      .extra_event_info_pairs = extra_event_info_pairs,
    };

    bool success = actdbg_serializer_helper_encode_trace_event(encoder, &helper_info);

    if (success && status_present) {
      success = actdbg_serializer_helper_encode_int32_kv_pair(
        encoder, kActdbginfoEventKey_StatusCode, info->status_code);
    }

    if (success && log_present) {
  #ifndef CONFIG_ACTLOG_LOG_FRONT_COMPACT
      success = actdbg_serializer_helper_encode_byte_string_kv_pair(encoder, kActdbginfoEventKey_Log, info->log, info->log_len);
  #else
      success =
        actdbg_cbor_encode_unsigned_integer(encoder, kActdbginfoEventKey_CompactLog) &&
        actdbg_cbor_join(encoder, info->log, info->log_len);
  #endif
    }

  return success;
}

static int acttrace_event_capture_from_isr(acttrace_eventinfo_t *trace_info) 
{
  uint32_t expected_reason = ACTDBG_TRACE_REASON(Unknown);
  const uint32_t desired_reason = (uint32_t)trace_info->reason;

  if (isr_trace_event.reason != expected_reason) {
    return -ACTDBG_ERR_INVAL;
  }

  // NOTE: It's perfectly fine to be interrupted by a higher priority interrupt at this point.
  // In the unlikely scenario where that exception also logged a trace event we will just wind
  // up overwriting it. The actual update of the reason (32 bit write) is an atomic op
  isr_trace_event.reason = desired_reason;

  isr_trace_event.info = *trace_info;

  if (isr_trace_event.info.log != NULL) {
#if CONFIG_ACTTRACE_EVENT_WITH_LOG_FROM_ISR_ENABLED
    memcpy(isr_trace_event.log, trace_info->log, trace_info->log_len);
    isr_trace_event.info.log = &isr_trace_event.log[0];
#endif
  }

  return 0;
}

static int prv_trace_event_capture(acttrace_eventinfo_t *info) 
{
    
    actdbg_cborencoder_t encoder = { 0 };
    bool success;
    char trace_buf[CONFIG_ACTTRACE_FMT_DATA_SIZE + 1];
    size_t bytes_written;

    actdbg_cbor_encoder_init(&encoder, actdbg_cbor_encoder_memcpy_write, trace_buf, sizeof(trace_buf));
    success = acttrace_encode_cb(&encoder, info);
    bytes_written = actdbg_cbor_encoder_deinit(&encoder);

    if (!success) {
      CONFIG_ACTDBG_PRINTK("acttrace encoder failed\n");
      return -ACTDBG_ERR_NOMEM;
    }

    if(!acttrace_inst.task_ready){
        CONFIG_ACTDBG_PRINTK("[t][cpt*]:");

        for (int i = 0; i < bytes_written; i++) {
            CONFIG_ACTDBG_PRINTK("%02X ", (uint8_t)trace_buf[i]);  // 打印每个字符的十六进制值
        }
        CONFIG_ACTDBG_PRINTK("\n");
        return -ACTDBG_ERR_READY;
    }
    acttrace_hexdump(trace_buf, bytes_written);

  return 0;
}

static int acttrace_capture_info(acttrace_eventinfo_t *info) {
    if (!acttrace_inst.init_flag) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_osal_is_in_isr()) {
        return acttrace_event_capture_from_isr(info);
    }

    const int rv = acttrace_event_try_flush_isr_event();
    if (rv != 0) {
        return rv;
    }

    return prv_trace_event_capture(info);
}

int acttrace_event_try_flush_isr_event(void) 
{
    if (isr_trace_event.reason == ACTDBG_TRACE_REASON(Unknown)) {
        return 0;
    }

    const int rv = prv_trace_event_capture(&isr_trace_event.info);
    if (rv == 0) {
        // we successfully flushed the ISR event, mark the space as free to use again
        isr_trace_event.reason = ACTDBG_TRACE_REASON(Unknown);
    }
    return rv;
}

void acttrace_handler(acttrace_inst_t *trace_inst)
{

    int len = 0;
    uint32_t irq_flag;
	uint32_t buf_size;
    trace_message_t trace_msg;

#if defined(CONFIG_ACTTRACE_PRINT_DROP_COUNT)
    uint32_t drop_cnt;

    irq_flag = actdbg_osal_irq_lock();
    drop_cnt = trace_inst->drop_cnt;
    if (trace_inst->drop_cnt) {
        trace_inst->drop_cnt = 0;
    }
    actdbg_osal_irq_unlock(irq_flag);

    if (drop_cnt){
        if (trace_inst->handle->rb_drop_cb) {
            trace_inst->handle->rb_drop_cb(drop_cnt);
        } 
        CONFIG_ACTDBG_PRINTK("\t\t>>>trace drop:%u\r\n\n", drop_cnt);
    }
#endif

    while (actdbg_rb_size_get(&trace_inst->handle->fr_rb) >= sizeof(trace_message_head_t)) {
		    buf_size = actdbg_rb_size_get(&trace_inst->handle->fr_rb);
        if (actdbg_rb_get(&trace_inst->handle->fr_rb, (uint8_t *)&trace_msg, sizeof(trace_message_head_t)) != sizeof(trace_message_head_t)) {
            CONFIG_ACTDBG_PRINTK("read head data err\n");
            continue;
        }

        if (trace_msg.hex.type >= ACTTRACE_MAX_MSG_TYPE) {
            CONFIG_ACTDBG_PRINTK("read head err:%x%x %x\n", trace_msg.hex.type, actdbg_rb_size_get(&trace_inst->handle->fr_rb), buf_size);
            irq_flag = actdbg_osal_irq_lock();
            actdbg_rb_reset(&trace_inst->handle->fr_rb);
            actdbg_osal_irq_unlock(irq_flag);
			      trace_inst->err_cnt++;
            break;
        }
       
        if(trace_msg.hex.type == ACTTRACE_MSG_HEXDUMP){
            len = trace_msg.hex.data_len;

            if (actdbg_rb_get(&trace_inst->handle->fr_rb, (uint8_t *)&trace_msg.hex.data, len) != len) {
                CONFIG_ACTDBG_PRINTK("read data err: %x\n", len);
                continue;
            }
        }else{
            continue;
        }
        process_trace_message(trace_inst->handle, &trace_msg);
    }
}

void acttrace_put_data(void *data, uint32_t len)
{
    int irq_flag;
    acttrace_inst_t *trace_inst = &acttrace_inst;

    irq_flag = actdbg_osal_irq_lock();

    uint32_t free_space = actdbg_rb_space_get(&trace_inst->handle->fr_rb);

    if (free_space >= len) {
        actdbg_rb_put(&trace_inst->handle->fr_rb, data, len);
    }else{
        trace_inst->drop_cnt++;
    }

    if (actdbg_osal_is_in_isr()){
        trace_inst->irq_cnt++;
    }

    actdbg_osal_irq_unlock(irq_flag);

    if(actdbg_panic){
        acttrace_handler(trace_inst);
    }else{
        actdbg_osal_sem_give(trace_inst->trace_sem);
    }
    return;
}


int acttrace_event_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr) 
{
    acttrace_eventinfo_t event_info = {
        .reason = reason,
        .pc_addr = pc_addr,
        .return_addr = lr_addr,
    };

    return acttrace_capture_info(&event_info);
}

int acttrace_event_with_status_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, int32_t status) 
{
    acttrace_eventinfo_t event_info = {
        .reason = reason,
        .pc_addr = pc_addr,
        .return_addr = lr_addr,
        .opt_fields = TRACE_EVENT_OPT_FIELD_STATUS_MASK,
        .status_code = status,
    };
    return acttrace_capture_info(&event_info);
}

#ifndef CONFIG_ACTLOG_LOG_FRONT_COMPACT

int acttrace_event_with_log_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, const char *fmt, ...) 
{
#ifndef CONFIG_ACTTRACE_EVENT_WITH_LOG_FROM_ISR_ENABLED
    // If a log capture takes place while in an ISR we just record a normal trace event
    if (actdbg_osal_is_in_isr()) {
        return acttrace_event_capture(reason, pc_addr, lr_addr);
    }
#endif

    // Note: By performing the vsnprintf in this function (rather than forward vargs in event_info),
    // the stdlib dependency only gets pulled in when using trace event logs and not for all trace
    // event types
    char log[CONFIG_ACTTRACE_FMT_DATA_SIZE] = { 0 };
    va_list args;
    va_start(args, fmt);
    int rv = vsnprintf(log, sizeof(log), fmt, args);
    size_t log_len = rv < 0 ? 0 : ACTDBG_MIN(sizeof(log) - 1, (size_t)rv);
    va_end(args);

    acttrace_eventinfo_t event_info = {
        .reason = reason,
        .pc_addr = pc_addr,
        .return_addr = lr_addr,
        .opt_fields = TRACE_EVENT_OPT_FIELD_LOG_MASK,
        .log = &log[0],
        .log_len = log_len,
    };
    return acttrace_capture_info(&event_info);
}

#else

int acttrace_event_with_compact_log_capture(acttrace_reasonuser_e reason, void *pc_addr, void *lr_addr, uint32_t log_id, uint32_t compressed_fmt, ...) 
{
    #ifndef CONFIG_ACTTRACE_EVENT_WITH_LOG_FROM_ISR_ENABLED
    // If a log capture takes place while in an ISR we just record a normal trace event
    if (actdbg_osal_is_in_isr()) {
        return acttrace_event_capture(reason, pc_addr, lr_addr);
    }
    #endif /* !MEMFAULT_TRACE_EVENT_WITH_LOG_FROM_ISR_ENABLED */

    va_list args;
    va_start(args, compressed_fmt);
    uint8_t log[CONFIG_ACTTRACE_FMT_DATA_SIZE] = { 0 };

    actdbg_cborencoder_t encoder;
    actdbg_cbor_encoder_init(&encoder, actdbg_cbor_encoder_memcpy_write, log, sizeof(log));
    actdbg_compact_log_serialize(&encoder, log_id, compressed_fmt, args);
    size_t log_len = actdbg_cbor_encoder_deinit(&encoder);

    acttrace_eventinfo_t event_info = {
        .reason = reason,
        .pc_addr = pc_addr,
        .return_addr = lr_addr,
        .opt_fields = TRACE_EVENT_OPT_FIELD_LOG_MASK,
        .log = &log[0],
        .log_len = log_len,
    };
    va_end(args);

    return acttrace_capture_info(&event_info);
}

#endif

