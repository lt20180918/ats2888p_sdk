/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "components.h"
#include <zephyr/init.h>
#include <printk_dma.h>

#ifdef CONFIG_SOC_FALCON
#define TRACE_FLASH_FILE_ID 0xFC
#endif
#ifdef CONFIG_SOC_EAGLE
#define TRACE_FLASH_FILE_ID 0xFC
#endif

extern void flash_buffer_init(struct actdbg_stgdev_reg *stgdev_reg, const char *name, char *type_name, int file_id, bool bp_mode, bool flush_enable);
extern void flash_buffer_release(struct actdbg_stgdev_reg *stgdev_reg);

// stg store
static struct actdbg_stgdev_reg trace_stg;
// uart store
static struct actdbg_streamdev_reg trace_stream;

void acttrace_test(uint32_t delay, uint32_t max_count)
{
    int count = 0;

    if (delay > 100000) {
        delay = 1000;
    }
    delay = 1000;
    if (max_count > 0xFFFFFFFF) {
        max_count = 10;
    }
    while (count < max_count) {
        count++;
        printf("[INFO][acttrace_test]cur count %d\n", count);
        ACTTRACE_EVENT(Test1);
        ACTTRACE_EVENT(SYSVIEW_EVTID_NOP);
        actdbg_osal_ms_sleep(delay);
        ACTTRACE_EVENT_WITH_STATUS(Test2, 0x12345678);
        actdbg_osal_ms_sleep(delay);
        ACTTRACE_EVENT_WITH_LOG(Test3, "A Trace Event with log %d", 4);
        actdbg_osal_ms_sleep(delay);
    }
}

#ifdef CONFIG_SOC_FALCON
#define TEST_BUF_SIZE 512
#endif
#ifdef CONFIG_SOC_EAGLE
#define TEST_BUF_SIZE 512
#endif

//init actlog full instance
static uint8_t fr_rb_cache[TEST_BUF_SIZE] ACTDBG_ALIGNED(1) = {0};
static uint8_t stg_rb_cache[TEST_BUF_SIZE] ACTDBG_ALIGNED(1) = {0};
static uint8_t flz_cache[TEST_BUF_SIZE] ACTDBG_ALIGNED(2)= {0};
static uint8_t stg_write_buf[TEST_BUF_SIZE] ACTDBG_ALIGNED(4)= {0};
static uint8_t flz_out_buf[TEST_BUF_SIZE] ACTDBG_ALIGNED(1) = {0};

actdbg_backend_t acttrace_handle = {
    .name = "acttrace",
    .output_mode = ACTDBG_OUTPUT_MODE_BINARY | ACTDBG_OUTPUT_MODE_FLOW,
    .fr_rb_cache = fr_rb_cache,
    .fr_rb_size = TEST_BUF_SIZE,

    .stg_rb_cache = stg_rb_cache,
    .stg_rb_size = TEST_BUF_SIZE,

    .flz_enable = 1,
    .flz_cache = flz_cache,
    .flz_cache_size = TEST_BUF_SIZE,
    
    .flz_out_buf = flz_out_buf,
    .flz_out_buf_size = TEST_BUF_SIZE,

    .stg_write_buf = stg_write_buf,
    .write_buf_size = TEST_BUF_SIZE,
    
    .rb_drop_cb = NULL,
    .traverse_cb = NULL,
};


int acttrace_uart_stream_output(uint8_t *data, uint32_t len)
{
#if defined(CONFIG_ACTIONS_PRINTK_DMA)
    return uart_dma_send_buf(data, len);
#elif defined(CONFIG_PRINTK)
    k_str_out((char *)data, len);
    return len;
#else
    return 0;
#endif
}
int acttrace_init_ref(void) 
{
    // eg: stream init
    stream_init(&trace_stream, (char *)acttrace_handle.name, "uart", acttrace_uart_stream_output);
    
    // eg: flash store init
    flash_buffer_init(&trace_stg, acttrace_handle.name, "runtime", TRACE_FLASH_FILE_ID, false, true);
    
    // eg: actlog instance init
    acttrace_init(&acttrace_handle);

    return 0;
}

SYS_INIT(acttrace_init_ref, POST_KERNEL, 99);
