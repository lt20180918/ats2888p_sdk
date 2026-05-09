/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
// #include <os_api.h>
#include <errno.h>
#include <dsp.h>
#include <dsp_hal.h>
#include "app_user.h"
#include "ipc.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(rpmsglite_perf_test, LOG_LEVEL_INF);

#define FRAME_SIZE      PERF_TEST_PKT_SIZE              /* 496U, 1008U or 2032U – pick one */
#define TOTAL_DATA_SIZE ((uint64_t)10U * 1024U * 1024U) /* 10 MiB   */

static inline uint32_t rpmsglite_min_len(uint32_t a, uint32_t b)
{
    return (a < b) ? a : b;
}

void point_at(uint8_t idx);
static void rpmsglite_send_perf_test(ipc_handle_t handle)
{
    int32_t ret = -EINVAL;
    uint64_t bytes_sent = 0U;
    uint32_t frame_cnt = 0U;
    uint32_t to_send = 0U;
    int64_t start_time = 0;
    int64_t end_time = 0;
    int64_t elapsed_ms = 0;
    double throughput_kb_s = 0.0;
    uint8_t frame_buf[FRAME_SIZE] = {[0 ... FRAME_SIZE - 1] = 0xA5};

    k_msleep(1000);

    LOG_INF("=== DSP Send performance test start ===");
    LOG_INF("Total data: %llu bytes, Frames: %u cnt, Frame size: %u bytes",
            (unsigned long long)TOTAL_DATA_SIZE,
            (unsigned)((unsigned long long)TOTAL_DATA_SIZE / (unsigned)FRAME_SIZE),
            (unsigned)FRAME_SIZE);

    // point_at(88);
    start_time = k_uptime_get_32();

    /* send frames until 10 MiB have been transmitted */
    while (bytes_sent < TOTAL_DATA_SIZE) {
        to_send = rpmsglite_min_len(FRAME_SIZE, (uint32_t)(TOTAL_DATA_SIZE - bytes_sent));

        // point_at(89);

        memcpy(frame_buf, &frame_cnt, sizeof(frame_cnt));
        ret = ipc_send_data(handle, PERF_DATA_CHANNEL, frame_buf, to_send, true, IPC_BLOCK);

        if (ret < 0) {
            LOG_ERR("dsp_send_data failed, ret=%d", ret);
            break; /* abort on error */
        }

        bytes_sent += to_send;
        ++frame_cnt;
    }
    // point_at(88);

    end_time = k_uptime_get_32();

    elapsed_ms = end_time - start_time;

    if (elapsed_ms != 0) {
        /* Throughput (KB/s) = TotalBytes / Elapsed_s
                        = (TOTAL_DATA_SIZE / 1024) / (elapsed_ms / 1000)
                        = TOTAL_DATA_SIZE * 1000 / (elapsed_ms * 1024) */
        throughput_kb_s = ((double)bytes_sent * 1000.0) / ((double)elapsed_ms * 1024.0);
    }

    LOG_INF("=== DSP Send performance test end ===");
    LOG_INF("Frames Send  : %u", (unsigned)frame_cnt);
    LOG_INF("Bytes Send   : %llu", (unsigned long long)bytes_sent);
    LOG_INF("Elapsed time : %lld ms", (long long)elapsed_ms);
    LOG_INF("Throughput   : %.2f KB/s", throughput_kb_s);
}

void rpmsg_performance_test_entry(ipc_handle_t handle)
{
    rpmsglite_send_perf_test(handle);
}

uint32_t perf_test_total_cnt_get(void)
{
    return (TOTAL_DATA_SIZE / FRAME_SIZE);
}
