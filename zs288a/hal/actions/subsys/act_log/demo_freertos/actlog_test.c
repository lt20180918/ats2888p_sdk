/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "components.h"
#include <printk.h>
#include <init.h>
#include <partition.h>

#define LOG_FLASH_FILE_ID PARTITION_FILE_ID_RUNTIME_LOG //0xFA

ACTLOG_MODULE_REGISTER(ACTLOG_DEFAULT_NAME, CONFIG_ACTLOG2_LOG_LEVEL);

// stg store
static struct actdbg_stgdev_reg log_stg[2];
// uart store
static struct actdbg_streamdev_reg log_stream;

char *actlog_print_arr[8] = {"test", "0", "test", "1", "test", "2"};

extern int actdbg_stored_dump(actdbg_backend_t *handle, size_t argc, char **argv);
extern void actdbg_exception_run(void);

void actlog_test(uint32_t delay, uint32_t max_count)
{
    printk("log test:%ld\n", __actlog_level);
    printk("check module %s level LOG_LEVEL_INF:%d\n", actlog_name_get(ACTLOG_ID_GET()), ACTLOG_CONST_LEVEL_CHECK(ACTLOG_LEVEL_INFO));

    int count = 0;

    if (delay > 100000) {
        delay = 1000;
    }

    if (max_count > 0xFFFFFFFF) {
        max_count = 100;
    }

    while (count < max_count) {
        count++;
        printk("[INFO][actlog_test]cur count %d\n", count);
        ACTLOG_DBG("%s %s", "test1", "test2");
        ACTLOG_INF("%s %s %s", "test1", "test2", "test3");
        ACTLOG_WRN("%s %s %s %s", "test1", "test2", "test3", "test4");
        ACTLOG_ERR("%s %s %s %s %s", "test1", "test2", "test3", "test4", "test5");
        ACTLOG_INF("%s %s %s %s %s %s", "test1", "test2", "test3", "test4", "test5", "test6");
        ACTLOG_INF("%s %s %s %s %s %s %s", "test1", "test2", "test3", "test4", "test5", "test6", "test7");
        ACTLOG_INF("%s %s %s %s %s %s %s %s", "test1", "test2", "test3", "test4", "test5", "test6", "test7", "test8");
        ACTLOG_INF("%s %s %s %s %s %s %s %s %s", "test1", "test2", "test3", "test4", "test5", "test6", "test7", "test8", "test9");
        ACTLOG_INF("%s %s %s %s %s %s %s %s %s %s", "test1", "test2", "test3", "test4", "test5", "test6", "test7", "test8", "test9", "test10");
        actdbg_osal_ms_sleep(delay);

        // count 2-10 test register storage
        if (count % 100 == 2) {
            flash_buffer_init(&log_stg[0], actlog_inst.handle->name, "runtime_log", LOG_FLASH_FILE_ID, false, true);
        }
       
        // count 11-20 test override register storage
        if(count % 100 == 12) {
            flash_buffer_init(&log_stg[1], actlog_inst.handle->name, "panic_log", LOG_FLASH_FILE_ID, false, true);
        }
    
        // count 21-30 test flash print
        if(count % 100 == 22) {
            printk("actlog print 0\n");
            actdbg_stored_dump(actlog_inst.handle, 2, &actlog_print_arr[0]);
        }

        // count 31-39 test flash erase and writeback
        if(count % 100 == 32) {
            actdbg_backend_clear(actlog_inst.handle, 0);
            actdbg_stored_dump(actlog_inst.handle, 2, &actlog_print_arr[0]);
        }
    
        // count 40 test panic flush 
        if(count % 100 == 40) {
            actdbg_backend_clear(actlog_inst.handle, 0);
            actdbg_exception_run();
            printk("actlog print 0\n");
            actdbg_stored_dump(actlog_inst.handle, 2, &actlog_print_arr[0]);
        }
   
        // count 41-50 test storage unregsiter
        if(count % 100 == 42) {
            flash_buffer_release(&log_stg[0]);
        }
       
        // count 51-60 test storage unregister override
        if(count % 100 == 52) {
            flash_buffer_release(&log_stg[1]);
        }

        // count 61-70 test flash unregister erase
        if(count % 100 == 62) {
            actdbg_backend_clear(actlog_inst.handle, 0);
            actdbg_stored_dump(actlog_inst.handle, 2, &actlog_print_arr[0]);
        }  
    }
}


#define TEST_BUF_SIZE 2048

//init actlog full instance
static uint8_t fr_rb_cache[TEST_BUF_SIZE] ACTDBG_ALIGNED(1) = {0};
static uint8_t stg_rb_cache[TEST_BUF_SIZE] ACTDBG_ALIGNED(1) = {0};
static uint8_t flz_cache[512] ACTDBG_ALIGNED(2) = {0};
static uint8_t stg_write_buf[TEST_BUF_SIZE] ACTDBG_ALIGNED(4) = {0};
static uint8_t flz_out_buf[TEST_BUF_SIZE] ACTDBG_ALIGNED(1)= {0};


/* actlog handle */
actdbg_backend_t actlog_handle = {
    .name = "actlog",
    .output_mode = ACTDBG_OUTPUT_MODE_BINARY | ACTDBG_OUTPUT_MODE_FLOW,
    .fr_rb_cache = fr_rb_cache,
    .fr_rb_size = TEST_BUF_SIZE,

    .stg_rb_cache = stg_rb_cache,
    .stg_rb_size = TEST_BUF_SIZE,

    .flz_enable = 1,
    .flz_cache = flz_cache,
    .flz_cache_size = 512,

    .flz_out_buf = flz_out_buf,
    .flz_out_buf_size = TEST_BUF_SIZE,

    .stg_write_buf = stg_write_buf,
    .write_buf_size = TEST_BUF_SIZE,
    
    .rb_drop_cb = NULL,
    .traverse_cb = NULL,
};

const char *log_painc_type = "panic_log";

#if defined(CONFIG_PRINTK)
extern void string_out(const char *str, int len);
#endif

int actlog_uart_stream_output(uint8_t *data, uint32_t len)
{
#if defined(CONFIG_PRINTK)
    string_out((const char *)data, len);
    return len;
#else
    return 0;
#endif
}


/* actlog init function */
int actlog_init_ref(struct device *dev)
{
	ARG_UNUSED(dev);
	
    // eg: stream init
    stream_init(&log_stream, (char *)actlog_handle.name, "uart", actlog_uart_stream_output);

    // eg: flash store init
    flash_buffer_init(&log_stg[0], actlog_handle.name, "runtime_log", LOG_FLASH_FILE_ID, false, true);
    flash_buffer_init(&log_stg[1], actlog_handle.name, (char *)log_painc_type, 0xFD, false, false);
    // eg: actlog instance init
    actlog_init(&actlog_handle);

    return 0;
}

void actlog_enable_flush_panic(void)
{
	int ret, file_id;

	file_id = actdbg_stgdev_get_index(&actlog_handle, (char *)log_painc_type);
	if(file_id < 0){
		printk("get id fail =%d\n", file_id);
		return;
	}
	ret = actdbg_stg_flush_enable(&actlog_handle, file_id, 1);
	if(ret){
		printk("flush_enable fail =%d\n", file_id);
	}else{
		printk("flush_enable OK =%d\n", file_id);
	}
}

SYS_INIT(actlog_init_ref, POST_KERNEL, 99);

