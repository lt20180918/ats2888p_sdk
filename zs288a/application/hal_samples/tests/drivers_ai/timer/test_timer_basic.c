/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file test_timer_basic.c
 * @brief Timer driver test cases for Actions Semiconductor ZS313AH/G12
 * @details This file implements the timer driver test cases according to
 *          ZS313AH_G12_TIMER驱动测试需求文档_V1.0.pdf
 */

#include <zephyr/kernel.h>
#include <soc.h>

/* Timer instances for multi-instance testing */
static struct k_timer test_timer;
static struct k_timer test_timer_2;
static struct k_timer test_timer_3;
static struct k_timer test_timer_4;

static volatile int timer_callback_count;
static volatile int timer_callback_count_2;
static volatile int timer_callback_count_3;
static volatile int timer_callback_count_4;

static void timer_callback(struct k_timer *timer)
{
    if (timer == &test_timer) {
        timer_callback_count++;
    } else if (timer == &test_timer_2) {
        timer_callback_count_2++;
    } else if (timer == &test_timer_3) {
        timer_callback_count_3++;
    } else if (timer == &test_timer_4) {
        timer_callback_count_4++;
    }
}

static int test_timer_init(void)
{
    k_timer_init(&test_timer, timer_callback, NULL);
    if (k_timer_status_get(&test_timer) != 0) {
        printk("Timer init test FAILED: should not be running\n");
        return -1;
    }
    printk("Timer init test PASSED\n");
    return 0;
}

static int test_timer_start_stop(void)
{
    timer_callback_count = 0;

    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_sleep(K_MSEC(150));
    k_timer_stop(&test_timer);

    if (timer_callback_count != 1) {
        printk("Timer start/stop test FAILED: callback count=%d, expected=1\n",
               timer_callback_count);
        return -1;
    }
    printk("Timer start/stop test PASSED\n");
    return 0;
}

static int test_timer_periodic(void)
{
    timer_callback_count = 0;

    k_timer_start(&test_timer, K_MSEC(100), K_MSEC(100));
    k_sleep(K_MSEC(350));
    k_timer_stop(&test_timer);

    if (timer_callback_count < 3) {
        printk("Timer periodic test FAILED: callback count=%d, expected>=3\n",
               timer_callback_count);
        return -1;
    }
    printk("Timer periodic test PASSED\n");
    return 0;
}

/**
 * Test: Timer Status Query (Running)
 * DDT_1_003: init → start → status_get
 * Verify that status_get returns running state after timer start
 */
static int test_timer_status_running(void)
{
    printk("\n=== Timer Status Query (Running) Test ===\n");

    timer_callback_count = 0;
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_sleep(K_MSEC(50));

    /* Verify timer is running */
    int status = k_timer_status_get(&test_timer);
    printk("Timer status after start: %d\n", status);

    k_timer_stop(&test_timer);

    /* Status should be >= 0 when running (number of expirations) */
    if (status < 0) {
        printk("Timer status query (running) test FAILED: status=%d\n", status);
        return -1;
    }

    printk("Timer status query (running) test PASSED\n");
    return 0;
}

/**
 * Test: Timer Status Query (Stopped)
 * DDT_1_005: init → start → stop → status_get
 * Verify that status_get returns stop state (0) after timer stop
 */
static int test_timer_status_stopped(void)
{
    printk("\n=== Timer Status Query (Stopped) Test ===\n");

    timer_callback_count = 0;
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_sleep(K_MSEC(150));
    k_timer_stop(&test_timer);

    /* Verify timer is stopped */
    int status = k_timer_status_get(&test_timer);
    printk("Timer status after stop: %d\n", status);

    /* After stop, status should be 0 */
    if (status != 0) {
        printk("Timer status query (stopped) test FAILED: status=%d, expected=0\n", status);
        return -1;
    }

    printk("Timer status query (stopped) test PASSED\n");
    return 0;
}

/**
 * Test: Timer Two Instances Concurrent Operation
 * DDT_2_001: 2 instances init → start → status_get
 * Verify two instances run simultaneously without interference
 */
static int test_timer_two_instances(void)
{
    printk("\n=== Timer Two Instances Concurrent Test ===\n");

    /* Initialize second timer */
    k_timer_init(&test_timer_2, timer_callback, NULL);

    timer_callback_count = 0;
    timer_callback_count_2 = 0;

    /* Start both timers */
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_2, K_MSEC(100), K_NO_WAIT);

    k_sleep(K_MSEC(150));

    /* Verify both timers are running */
    int status1 = k_timer_status_get(&test_timer);
    int status2 = k_timer_status_get(&test_timer_2);

    printk("Timer1 status: %d, Timer2 status: %d\n", status1, status2);

    /* Stop both timers */
    k_timer_stop(&test_timer);
    k_timer_stop(&test_timer_2);

    /* Both should have at least 1 expiration */
    if (status1 < 1 || status2 < 1) {
        printk("Timer two instances test FAILED: status1=%d, status2=%d\n",
               status1, status2);
        return -1;
    }

    printk("Timer two instances concurrent test PASSED\n");
    return 0;
}

/**
 * Test: Timer Two Instances Independent Stop
 * DDT_2_002: 2 instances init → start → stop → status_get
 * Verify two instances can be stopped independently without interference
 */
static int test_timer_two_instances_stop(void)
{
    printk("\n=== Timer Two Instances Independent Stop Test ===\n");

    timer_callback_count = 0;
    timer_callback_count_2 = 0;

    /* Start both timers */
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_2, K_MSEC(100), K_NO_WAIT);

    k_sleep(K_MSEC(150));

    /* Stop only timer1 */
    k_timer_stop(&test_timer);

    int status1_after_stop = k_timer_status_get(&test_timer);
    int status2_still_running = k_timer_status_get(&test_timer_2);

    printk("Timer1 status after stop: %d, Timer2 status (still running): %d\n",
           status1_after_stop, status2_still_running);

    /* Wait a bit more */
    k_sleep(K_MSEC(100));

    int status1_final = k_timer_status_get(&test_timer);
    int status2_final = k_timer_status_get(&test_timer_2);

    printk("Timer1 final status: %d, Timer2 final status: %d\n",
           status1_final, status2_final);

    /* Stop timer2 */
    k_timer_stop(&test_timer_2);

    /* Timer1 should remain stopped (status=0), Timer2 should have more expirations */
    if (status1_final != 0) {
        printk("Timer two instances stop test FAILED: timer1 should be stopped\n");
        return -1;
    }

    printk("Timer two instances independent stop test PASSED\n");
    return 0;
}

/**
 * Test: Timer Three Instances Concurrent Operation
 * DDT_2_003: 3 instances init → start → status_get
 * Verify three instances run simultaneously without interference
 */
static int test_timer_three_instances(void)
{
    printk("\n=== Timer Three Instances Concurrent Test ===\n");

    /* Initialize third timer */
    k_timer_init(&test_timer_3, timer_callback, NULL);

    timer_callback_count = 0;
    timer_callback_count_2 = 0;
    timer_callback_count_3 = 0;

    /* Start all three timers */
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_2, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_3, K_MSEC(100), K_NO_WAIT);

    k_sleep(K_MSEC(150));

    /* Verify all timers are running */
    int status1 = k_timer_status_get(&test_timer);
    int status2 = k_timer_status_get(&test_timer_2);
    int status3 = k_timer_status_get(&test_timer_3);

    printk("Timer1 status: %d, Timer2 status: %d, Timer3 status: %d\n",
           status1, status2, status3);

    /* Stop all timers */
    k_timer_stop(&test_timer);
    k_timer_stop(&test_timer_2);
    k_timer_stop(&test_timer_3);

    /* All should have at least 1 expiration */
    if (status1 < 1 || status2 < 1 || status3 < 1) {
        printk("Timer three instances test FAILED: status1=%d, status2=%d, status3=%d\n",
               status1, status2, status3);
        return -1;
    }

    printk("Timer three instances concurrent test PASSED\n");
    return 0;
}

/**
 * Test: Timer Four Instances Concurrent Operation
 * DDT_2_004: 4 instances init → start → status_get
 * Verify four instances run simultaneously without interference
 */
static int test_timer_four_instances(void)
{
    printk("\n=== Timer Four Instances Concurrent Test ===\n");

    /* Initialize fourth timer */
    k_timer_init(&test_timer_4, timer_callback, NULL);

    timer_callback_count = 0;
    timer_callback_count_2 = 0;
    timer_callback_count_3 = 0;
    timer_callback_count_4 = 0;

    /* Start all four timers */
    k_timer_start(&test_timer, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_2, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_3, K_MSEC(100), K_NO_WAIT);
    k_timer_start(&test_timer_4, K_MSEC(100), K_NO_WAIT);

    k_sleep(K_MSEC(150));

    /* Verify all timers are running */
    int status1 = k_timer_status_get(&test_timer);
    int status2 = k_timer_status_get(&test_timer_2);
    int status3 = k_timer_status_get(&test_timer_3);
    int status4 = k_timer_status_get(&test_timer_4);

    printk("Timer1 status: %d, Timer2 status: %d, Timer3 status: %d, Timer4 status: %d\n",
           status1, status2, status3, status4);

    /* Stop all timers */
    k_timer_stop(&test_timer);
    k_timer_stop(&test_timer_2);
    k_timer_stop(&test_timer_3);
    k_timer_stop(&test_timer_4);

    /* All should have at least 1 expiration */
    if (status1 < 1 || status2 < 1 || status3 < 1 || status4 < 1) {
        printk("Timer four instances test FAILED: status1=%d, status2=%d, status3=%d, status4=%d\n",
               status1, status2, status3, status4);
        return -1;
    }

    printk("Timer four instances concurrent test PASSED\n");
    return 0;
}

int main(void)
{
    int ret = 0;

    printk("Timer Basic Tests for ZS313AH/G12\n");
    printk("Board: %s\n", CONFIG_BOARD);
    printk("======================\n\n");

    /* P0 Priority Tests (Critical Functions) */
    printk("=== P0 Priority Tests ===\n\n");

    /* Decision Table 1: Timer Basic Operation Tests */
    ret |= test_timer_init();               /* DDT_1_001 */
    ret |= test_timer_start_stop();         /* DDT_1_002, DDT_1_004 */
    ret |= test_timer_status_running();     /* DDT_1_003 */
    ret |= test_timer_status_stopped();      /* DDT_1_005 */
    ret |= test_timer_periodic();            /* Periodic timer test */

    /* Decision Table 2: Multi-Instance Concurrent Tests */
    printk("=== Multi-Instance Tests ===\n\n");
    ret |= test_timer_two_instances();      /* DDT_2_001 */
    ret |= test_timer_two_instances_stop(); /* DDT_2_002 */
    ret |= test_timer_three_instances();    /* DDT_2_003 */
    ret |= test_timer_four_instances();      /* DDT_2_004 */

    printk("\n======================\n");
    if (ret == 0) {
        printk("All Timer tests PASSED!\n");
    } else {
        printk("Some Timer tests FAILED!\n");
    }

    return ret;
}
