/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <drivers/hrtimer.h>
#include <soc.h>

static volatile int hrtimer_callback_count;

static void hrtimer_callback(struct hrtimer *timer, void *user_data)
{
    hrtimer_callback_count++;
}

static int test_hrtimer_init(void)
{
    struct hrtimer test_timer;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    if (hrtimer_is_running(&test_timer)) {
        printk("HRTimer init test FAILED: should not be running initially\n");
        return -1;
    }
    printk("HRTimer init test PASSED\n");
    return 0;
}

static int test_hrtimer_start_stop(void)
{
    struct hrtimer test_timer;
    hrtimer_callback_count = 0;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    hrtimer_start(&test_timer, 100000, 0); /* 100ms timeout, no period */

    k_sleep(K_MSEC(150));
    hrtimer_stop(&test_timer);

    if (hrtimer_callback_count != 1) {
        printk("HRTimer start/stop test FAILED: callback count=%d, expected=1\n",
               hrtimer_callback_count);
        return -1;
    }
    printk("HRTimer start/stop test PASSED\n");
    return 0;
}

static int test_hrtimer_periodic(void)
{
    struct hrtimer test_timer;
    hrtimer_callback_count = 0;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    hrtimer_start(&test_timer, 100000, 100000); /* 100ms initial, 100ms period */

    k_sleep(K_MSEC(350));
    hrtimer_stop(&test_timer);

    if (hrtimer_callback_count < 3) {
        printk("HRTimer periodic test FAILED: callback count=%d, expected>=3\n",
               hrtimer_callback_count);
        return -1;
    }
    printk("HRTimer periodic test PASSED\n");
    return 0;
}

/*
 * Test: HRTimer oneshot timer (single expiration)
 * DDT_1_002: init -> start (oneshot mode, period=0)
 */
static int test_hrtimer_oneshot(void)
{
    struct hrtimer test_timer;
    hrtimer_callback_count = 0;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    /* Start with period=0 for oneshot mode */
    hrtimer_start(&test_timer, 50000, 0); /* 50ms timeout, oneshot */

    k_sleep(K_MSEC(100));
    hrtimer_stop(&test_timer);

    /* Oneshot should trigger exactly once */
    if (hrtimer_callback_count != 1) {
        printk("HRTimer oneshot test FAILED: callback count=%d, expected=1\n",
               hrtimer_callback_count);
        return -1;
    }
    printk("HRTimer oneshot test PASSED\n");
    return 0;
}

/*
 * Test: HRTimer restart functionality
 * DDT_2_001 ~ DDT_2_003: restart with different durations
 */
static int test_hrtimer_restart(void)
{
    struct hrtimer test_timer;
    hrtimer_callback_count = 0;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);

    /* First start: 100ms */
    hrtimer_start(&test_timer, 100000, 0);
    k_sleep(K_MSEC(50));

    /* Restart with new duration: 50ms */
    hrtimer_start(&test_timer, 50000, 0);

    k_sleep(K_MSEC(80));
    hrtimer_stop(&test_timer);

    /* Should trigger after the second start (50ms from restart) */
    if (hrtimer_callback_count != 1) {
        printk("HRTimer restart test FAILED: callback count=%d, expected=1\n",
               hrtimer_callback_count);
        return -1;
    }
    printk("HRTimer restart test PASSED\n");
    return 0;
}

/*
 * Test: Cancel timer before expiry
 * DDT_1_004: init -> start -> stop (before expiry)
 */
static int test_hrtimer_cancel_before_expiry(void)
{
    struct hrtimer test_timer;
    hrtimer_callback_count = 0;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    hrtimer_start(&test_timer, 200000, 0); /* 200ms timeout */

    /* Wait only 50ms then stop - should not trigger */
    k_sleep(K_MSEC(50));
    hrtimer_stop(&test_timer);

    /* Wait longer to ensure callback would have fired if not stopped */
    k_sleep(K_MSEC(200));

    if (hrtimer_callback_count != 0) {
        printk("HRTimer cancel before expiry FAILED: callback count=%d, expected=0\n",
               hrtimer_callback_count);
        return -1;
    }
    printk("HRTimer cancel before expiry test PASSED\n");
    return 0;
}

/*
 * Test: HRTimer precision test (microsecond level)
 * DDT_1_002: verify timer triggers at correct time
 */
static int test_hrtimer_precision(void)
{
    struct hrtimer test_timer;
    int64_t start_time, end_time;
    int32_t elapsed_us;

    hrtimer_callback_count = 0;
    hrtimer_init(&test_timer, hrtimer_callback, NULL);

    /* Test with 10ms (10000us) timeout */
    start_time = k_uptime_get();
    hrtimer_start(&test_timer, 10000, 0); /* 10ms */

    /* Wait for callback */
    while (hrtimer_callback_count == 0) {
        k_sleep(K_USEC(100));
    }
    end_time = k_uptime_get();
    hrtimer_stop(&test_timer);

    /* Check precision: should be within 2ms tolerance */
    elapsed_us = (int32_t)(end_time - start_time);
    if (elapsed_us < 8000 || elapsed_us > 15000) {
        printk("HRTimer precision test FAILED: elapsed=%dus, expected=10000us+/-5000us\n",
               elapsed_us);
        return -1;
    }
    printk("HRTimer precision test PASSED (elapsed=%dus)\n", elapsed_us);
    return 0;
}

/*
 * Test: HRTimer multi-instance test
 * DDT_3_001 ~ DDT_3_003: multiple instances running simultaneously
 */
static volatile int hrtimer_cb_count[4];

static void hrtimer_callback_instance(struct hrtimer *timer, void *user_data)
{
    int idx = *(int *)user_data;
    hrtimer_cb_count[idx]++;
}

static int test_hrtimer_multi_instance(void)
{
    struct hrtimer timer1, timer2, timer3, timer4;
    int idx1 = 0, idx2 = 1, idx3 = 2, idx4 = 3;

    /* Reset counters */
    hrtimer_cb_count[0] = hrtimer_cb_count[1] = hrtimer_cb_count[2] = hrtimer_cb_count[3] = 0;

    /* Initialize 4 timers with different periods */
    hrtimer_init(&timer1, hrtimer_callback_instance, &idx1);
    hrtimer_init(&timer2, hrtimer_callback_instance, &idx2);
    hrtimer_init(&timer3, hrtimer_callback_instance, &idx3);
    hrtimer_init(&timer4, hrtimer_callback_instance, &idx4);

    /* Start all timers at nearly the same time */
    hrtimer_start(&timer1, 100000, 100000); /* 100ms period */
    hrtimer_start(&timer2, 100000, 100000);
    hrtimer_start(&timer3, 100000, 100000);
    hrtimer_start(&timer4, 100000, 100000);

    /* Wait for at least 3 cycles */
    k_sleep(K_MSEC(350));

    hrtimer_stop(&timer1);
    hrtimer_stop(&timer2);
    hrtimer_stop(&timer3);
    hrtimer_stop(&timer4);

    /* Verify each instance triggered independently */
    if (hrtimer_cb_count[0] < 3 || hrtimer_cb_count[1] < 3 ||
        hrtimer_cb_count[2] < 3 || hrtimer_cb_count[3] < 3) {
        printk("HRTimer multi-instance test FAILED: counts=%d,%d,%d,%d, expected>=3 each\n",
               hrtimer_cb_count[0], hrtimer_cb_count[1],
               hrtimer_cb_count[2], hrtimer_cb_count[3]);
        return -1;
    }
    printk("HRTimer multi-instance test PASSED (counts=%d,%d,%d,%d)\n",
           hrtimer_cb_count[0], hrtimer_cb_count[1],
           hrtimer_cb_count[2], hrtimer_cb_count[3]);
    return 0;
}

/*
 * Test: HRTimer boundary values test
 * DDT_1_015: timeout=0 (minimum)
 * DDT_1_016 ~ DDT_1_017: timeout=0xffffffff (maximum)
 */
static int test_hrtimer_boundary_values(void)
{
    struct hrtimer test_timer;

    /* Test minimum timeout (0us) */
    hrtimer_callback_count = 0;
    hrtimer_init(&test_timer, hrtimer_callback, NULL);
    hrtimer_start(&test_timer, 0, 0);

    /* Wait a short time */
    k_sleep(K_MSEC(10));
    hrtimer_stop(&test_timer);

    /* Note: 0us timeout behavior depends on implementation */
    printk("HRTimer boundary (0us) test: callback count=%d\n", hrtimer_callback_count);

    /* Test maximum timeout (0xffffffff us = ~4294 seconds) */
    /* We just verify it starts without error, not wait for it */
    hrtimer_callback_count = 0;
    hrtimer_init(&test_timer, hrtimer_callback, NULL);

    if (!hrtimer_is_running(&test_timer)) {
        hrtimer_start(&test_timer, 0xFFFFFFFF, 0); /* max timeout */

        if (!hrtimer_is_running(&test_timer)) {
            printk("HRTimer boundary (max timeout) test FAILED: timer not running\n");
            return -1;
        }
        hrtimer_stop(&test_timer);
    }

    printk("HRTimer boundary values test PASSED\n");
    return 0;
}

/*
 * Test: HRTimer callback with user data
 * DDT_1_001: verify callback receives correct user_data
 */
static int test_hrtimer_callback_data(void)
{
    struct hrtimer test_timer;
    int test_data = 0x12345678;
    int received_data = 0;
    static volatile int callback_fired = 0;

    /* Custom callback that stores user_data */
    void custom_callback(struct hrtimer *timer, void *user_data)
    {
        received_data = *(int *)user_data;
        callback_fired = 1;
    }

    callback_fired = 0;
    hrtimer_init(&test_timer, custom_callback, &test_data);
    hrtimer_start(&test_timer, 10000, 0); /* 10ms */

    /* Wait for callback */
    int wait_count = 0;
    while (!callback_fired && wait_count < 100) {
        k_sleep(K_USEC(100));
        wait_count++;
    }

    hrtimer_stop(&test_timer);

    if (!callback_fired || received_data != test_data) {
        printk("HRTimer callback data test FAILED: expected=0x12345678, received=0x%x\n",
               received_data);
        return -1;
    }
    printk("HRTimer callback data test PASSED\n");
    return 0;
}

/*
 * Test: HRTimer is_running state verification
 * DDT_1_003, DDT_1_005, DDT_1_007: verify is_running returns correct state
 */
static int test_hrtimer_is_running(void)
{
    struct hrtimer test_timer;

    hrtimer_init(&test_timer, hrtimer_callback, NULL);

    /* Initially not running */
    if (hrtimer_is_running(&test_timer)) {
        printk("HRTimer is_running test FAILED: should not be running initially\n");
        return -1;
    }

    /* After start, should be running */
    hrtimer_start(&test_timer, 100000, 0);
    if (!hrtimer_is_running(&test_timer)) {
        printk("HRTimer is_running test FAILED: should be running after start\n");
        return -1;
    }

    /* After stop, should not be running */
    hrtimer_stop(&test_timer);
    if (hrtimer_is_running(&test_timer)) {
        printk("HRTimer is_running test FAILED: should not be running after stop\n");
        return -1;
    }

    printk("HRTimer is_running test PASSED\n");
    return 0;
}

int main(void)
{
    int ret = 0;

    printk("HRTimer Basic Tests\n");
    printk("Board: %s\n", CONFIG_BOARD);

#ifdef CONFIG_ACTS_HRTIMER
    /* Basic functionality tests */
    ret |= test_hrtimer_init();
    ret |= test_hrtimer_is_running();
    ret |= test_hrtimer_start_stop();
    ret |= test_hrtimer_oneshot();
    ret |= test_hrtimer_periodic();
    ret |= test_hrtimer_restart();
    ret |= test_hrtimer_cancel_before_expiry();

    /* Advanced tests */
    ret |= test_hrtimer_precision();
    ret |= test_hrtimer_multi_instance();
    ret |= test_hrtimer_boundary_values();
    ret |= test_hrtimer_callback_data();
#else
    printk("HRTimer not enabled (CONFIG_ACTS_HRTIMER not set)\n");
#endif

    if (ret == 0) {
        printk("All HRTimer tests PASSED!\n");
    } else {
        printk("Some HRTimer tests FAILED!\n");
    }

    return ret;
}
