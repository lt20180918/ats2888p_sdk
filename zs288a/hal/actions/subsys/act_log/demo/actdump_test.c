/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "components.h"
#include <zephyr/init.h>
#include <printk_dma.h>
#include <mem_manager.h>
#include <partition/partition.h>

#define ACTDUMP_PRINT_BUF_SIZE (512)

static ACTDUMP_SECTION struct actdbg_stgdev_reg dump_stg;
static ACTDUMP_SECTION struct actdbg_streamdev_reg dump_stream;

void actdump_test(uint32_t delay, uint32_t max_count)
{
    int count = 0;

    uint8_t *print_buf = mem_malloc(ACTDUMP_PRINT_BUF_SIZE);

    if (!print_buf) {
        return;
    }

    if (delay > 100000) {
        delay = 100;
    }

    if (max_count > 0xFFFFFFFF) {
        max_count = 20;
    }

    while (count < max_count) {
        count++;
        printf("[INFO][actdump_test]cur count %d\n", count);
        actdbg_osal_ms_sleep(delay);

        // count 2-10 test register storage
        if (count % 20 == 1) {
            flash_buffer_init(&dump_stg, actdump_inst.handle->name, "panic",
                              PARTITION_FILE_ID_RAMDUMP, false, true);
        }

        // count 11-20 test override register storage
        if (count % 20 == 3) {
            flash_buffer_init(&dump_stg, actdump_inst.handle->name, "panic",
                              PARTITION_FILE_ID_RAMDUMP, false, true);
        }

        if (count % 20 == 5) {
            actdump_save(NULL, 0, NULL);
        }

        if (count % 20 == 7) {
            actdump_dump(NULL, print_buf, ACTDUMP_PRINT_BUF_SIZE, NULL);
        }

        // count 41-50 test storage unregsiter
        if (count % 20 == 9) {
            flash_buffer_release(&dump_stg);
        }

        // count 51-60 test storage unregister override
        if (count % 20 == 11) {
            flash_buffer_release(&dump_stg);
        }

        if (count % 20 == 13) {
            actdump_save(NULL, 0, NULL);
        }

        if (count % 20 == 15) {
            actdump_dump(NULL, print_buf, ACTDUMP_PRINT_BUF_SIZE, NULL);
        }

        if (count % 20 == 19) {
            flash_buffer_init(&dump_stg, actdump_inst.handle->name, "panic",
                              PARTITION_FILE_ID_RAMDUMP, false, true);
        }
    }

    mem_free(print_buf);
}


#ifdef CONFIG_SOC_EAGLE
#define TEST_BUF_SIZE     512
#define TEST_FLZ_OUT_SIZE (8192)
#else
#define TEST_BUF_SIZE     1024
#define TEST_FLZ_OUT_SIZE (4 * 1024)
#endif

/* Length of buffer of printable size */
#define LOG_BUF_SZ 64

/* Length of buffer of printable size plus \n\0 */
#define LOG_BUF_SZ_RAW (LOG_BUF_SZ + 2)

#define LOG_DATA_BUF_SZE (256)

static ACTDUMP_SECTION char data_buf[LOG_DATA_BUF_SZE];

static ACTDUMP_SECTION char log_buf[LOG_BUF_SZ_RAW];

static ACTDUMP_SECTION uint8_t flz_cache_dump[TEST_BUF_SIZE] ACTDBG_ALIGNED(2) = {0};
static ACTDUMP_SECTION uint8_t flz_out_buf[TEST_FLZ_OUT_SIZE] ACTDBG_ALIGNED(1) = {0};

static ACTDUMP_SECTION struct actdbg_block_stream_ctx dump_uart_stream_ctx;

static int actdump_uart_stream_output(uint8_t *data, uint32_t len)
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

static void actdump_uart_stream_init(void)
{
    memset(&dump_uart_stream_ctx, 0, sizeof(dump_uart_stream_ctx));
    dump_uart_stream_ctx.data_buf = data_buf;
    dump_uart_stream_ctx.data_buf_size = LOG_DATA_BUF_SZE;
    dump_uart_stream_ctx.log_buf = log_buf;
    dump_uart_stream_ctx.log_buf_size = LOG_BUF_SZ;
    dump_uart_stream_ctx.stream_cb = actdump_uart_stream_output;
    dump_uart_stream_ctx.prefix = "#CD:";
}

static void actdump_uart_stream_user_output(const uint8_t *data, uint32_t len, void *user_data)
{
    struct actdbg_block_stream_ctx *ctx = (struct actdbg_block_stream_ctx *)user_data;
    actdbg_output_block(ctx, (uint8_t *)data, len);
}

actdbg_backend_t actdump_handle = {
    .name = "actdump_flash_with_uart",
    .output_mode = ACTDBG_OUTPUT_MODE_BINARY | ACTDBG_OUTPUT_MODE_USER,

    .flz_enable = 1,
    .flz_cache = flz_cache_dump, // notice: It is recommended to use linker script configurations
                                 // like __ramdump_sram_end to define memory space.
    .flz_cache_size = TEST_BUF_SIZE,

    .flz_out_buf = flz_out_buf, // notice: It is recommended to use linker script configurations
                                // like __ramdump_sram_end to define memory space.
    .flz_out_buf_size =
        TEST_FLZ_OUT_SIZE / 2, // notice: AHB/PPH need 1/2 size copy to ram , use 64k /2  size

    .rb_drop_cb = NULL,
    .traverse_cb = NULL,
    .user_backend_cb = actdump_uart_stream_user_output,
    .user_backend_data = (void *)&dump_uart_stream_ctx};

int actdump_init_ref(void)
{
    actdump_uart_stream_init();

    // eg: stream init, to actdump_test use
    stream_init(&dump_stream, (char *)actdump_handle.name, "uart", actdump_uart_stream_output);

    // eg: flash store init
    flash_buffer_init(&dump_stg, actdump_handle.name, "panic", PARTITION_FILE_ID_RAMDUMP, false,
                      true);

    // eg: actdump instance init
    actdump_init(&actdump_handle);
    return 0;
}

SYS_INIT(actdump_init_ref, POST_KERNEL, 99);