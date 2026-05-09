#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <zephyr/shell/shell.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
// #include <os_api.h>
#include <errno.h>
#include <dsp.h>
#include "app_user.h"

#include "ipc.h"

extern ipc_handle_t ipchp_handle;
extern ipc_handle_t ipcll_handle;

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(rpmsglite_press_test, LOG_LEVEL_INF);

volatile uint32_t test_count = 0;
uint8_t press_test_run = 0;

#define TEST_SIZE 0x400

void check_data_valid(uint8_t *buf, uint32_t len, uint8_t from, uint8_t ch)
{

    if (len != TEST_SIZE) {
        LOG_INF("len is not enough !!!!!!! %s, %d \r\n", from == FROM_HP ? "HP" : "LL", ch);
        while (1)
            ;
    }

    uint32_t last_word = 0;
    uint32_t total = 0;
    for (uint32_t idx = 0; idx < TEST_SIZE - 4; idx++) {
        total += buf[idx];
    }
    memcpy((void *)&last_word, (void *)&buf[TEST_SIZE - 4], 4);

    // SYS_LOG_INF("result =%d %d\r\n", last_word, total);

    if (last_word != total) {
        LOG_INF("check the error in test [ %d , %d] FROM %s, chn:%d \r\n", last_word, total,
                from == FROM_HP ? "HP" : "LL", ch);
        while (1)
            ;
    }

    test_count++;
}

static void test_data_ch_init(void)
{
    ipc_data_channel_create(ipchp_handle, TEST_SIZE, TEST_CHANNEL0);
    ipc_data_channel_create(ipchp_handle, TEST_SIZE, TEST_CHANNEL1);

    ipc_data_channel_create(ipcll_handle, TEST_SIZE, TEST_CHANNEL0);
    ipc_data_channel_create(ipcll_handle, TEST_SIZE, TEST_CHANNEL1);
}

static void data_test_thread(void *arg)
{
    static uint8_t frame_buf[TEST_SIZE];
    while (1) {
        if (press_test_run == 1) {
            uint32_t rn_num = rand();
            memset(frame_buf, rn_num, sizeof(frame_buf));
            uint32_t last_word = 0;
            for (uint32_t idx = 0; idx < TEST_SIZE - 4; idx++) {
                last_word += frame_buf[idx];
            }
            memcpy((void *)&frame_buf[TEST_SIZE - 4], (void *)&last_word, 4);

            ipc_send_data(ipchp_handle, TEST_CHANNEL0, frame_buf, TEST_SIZE, true, IPC_BLOCK);
            ipc_send_data(ipchp_handle, TEST_CHANNEL1, frame_buf, TEST_SIZE, true, IPC_BLOCK);
            ipc_send_data(ipcll_handle, TEST_CHANNEL0, frame_buf, TEST_SIZE, true, IPC_BLOCK);
            ipc_send_data(ipcll_handle, TEST_CHANNEL1, frame_buf, TEST_SIZE, true, IPC_BLOCK);
        }

        k_msleep(1);
    }
}

struct k_thread test_thread;
#define USER_STACKSIZE 2048
K_THREAD_STACK_DEFINE(data_test_stack, USER_STACKSIZE);

void demo_rpm_press_test_init(void)
{
    test_data_ch_init();

    k_thread_create(&test_thread, (k_thread_stack_t *)data_test_stack, USER_STACKSIZE,
                    (k_thread_entry_t)data_test_thread, NULL, NULL, NULL, 8, 0, K_NO_WAIT);
}
