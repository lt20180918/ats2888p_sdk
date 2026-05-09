/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * DSP event OS porting layer
 *
 * This file provides a minimal OS abstraction layer for dsp_event.c.
 *
 * Design goals:
 *  - dsp_event.c must be completely OS-agnostic
 *  - All RTOS-specific types and APIs are isolated here
 *  - Porting to a new OS should ONLY require modifying this file
 *
 * NOTE:
 *  - This is a SINGLE-INSTANCE port layer by design.
 *  - Static objects are used intentionally to match current system usage.
 */

#ifndef __DSP_EVENT_PORT_H__
#define __DSP_EVENT_PORT_H__

#include <stddef.h>
#include <stdint.h>


/* ============================================================
 * Port selection
 *
 * Select ONE port by defining one of the following macros:
 *   - DSP_EVENT_PORT_ZEPHYR
 *   - DSP_EVENT_PORT_FREERTOS
 *
 * This macro is expected to be defined either here or via
 * compiler flags.
 * ============================================================ */

#if 1
#define DSP_EVENT_PORT_ZEPHYR
#else
#define DSP_EVENT_PORT_FREERTOS
#endif

/* ============================================================
 * Common abstract types (opaque to dsp_event.c)
 * ============================================================ */

/* Thread entry function prototype used by dsp_event.c */
typedef void (*dsp_event_thread_entry_t)(void *arg);

/* Opaque message queue type */
typedef struct dsp_event_msgq dsp_event_msgq_t;

/* Opaque thread handle type */
typedef struct dsp_event_thread dsp_event_thread_t;


/* ============================================================
 * Zephyr implementation
 * ============================================================ */
#if defined(DSP_EVENT_PORT_ZEPHYR)

#include <zephyr/kernel.h>

/* ---------------- Message queue ---------------- */

/*
 * Zephyr message queue wrapper.
 *
 * NOTE:
 *  - We intentionally use k_msgq_init instead of K_MSGQ_DEFINE
 *    to keep runtime semantics consistent with FreeRTOS.
 *  - Buffer is dynamically allocated to avoid compile-time
 *    coupling and to keep this layer portable.
 */
struct dsp_event_msgq {
    struct k_msgq msgq;
    void *buffer;
};

static inline int dsp_event_msgq_init(dsp_event_msgq_t **q,
                                      size_t msg_size,
                                      uint32_t depth)
{
    static struct dsp_event_msgq q_inst;

    q_inst.buffer = k_malloc(msg_size * depth);
    if (q_inst.buffer == NULL) {
        return -1;
    }

    k_msgq_init(&q_inst.msgq, q_inst.buffer, msg_size, depth);

    *q = &q_inst;
    return 0;
}

static inline void dsp_event_msgq_deinit(dsp_event_msgq_t *q)
{
    if (q) {
        k_msgq_cleanup(&q->msgq);

        if (q->buffer) {
            k_free(q->buffer);
            q->buffer = NULL;
        }
    }
}

static inline int dsp_event_msgq_put(dsp_event_msgq_t *q,
                                     const void *msg)
{
    return k_msgq_put(&q->msgq, msg, K_NO_WAIT);
}

static inline int dsp_event_msgq_get(dsp_event_msgq_t *q,
                                     void *msg)
{
    return k_msgq_get(&q->msgq, msg, K_FOREVER);
}

/* ---------------- Thread ---------------- */

/*
 * Zephyr thread wrapper.
 *
 * NOTE:
 *  - Thread stack is statically allocated.
 *  - Single instance is assumed by design.
 *  - Thread termination must be cooperative.
 *  - dsp_event_thread_deinit() only joins an already-exited thread.
 */
struct dsp_event_thread {
    struct k_thread thread;
};

static inline int dsp_event_thread_create(dsp_event_thread_t **thread,
                                          const char *name,
                                          dsp_event_thread_entry_t entry,
                                          void *arg,
                                          uint32_t stack_size,
                                          uint32_t priority)
{
    static dsp_event_thread_t thread_inst;
    static K_THREAD_STACK_DEFINE(stack, 1024);

    k_thread_create(&thread_inst.thread,
                    stack,
                    stack_size,
                    (k_thread_entry_t)entry,
                    arg, NULL, NULL,
                    priority,
                    0,
                    K_NO_WAIT);

    k_thread_name_set(&thread_inst.thread, name);
    *thread = &thread_inst;
    return 0;
}

static inline void dsp_event_thread_deinit(dsp_event_thread_t *thread)
{
    /* Zephyr threads are typically not forcefully destroyed.
     * This API is provided for symmetry only.
     */
    if (thread) {
        /* Join only if thread function is designed to exit */
        (void)k_thread_join(&thread->thread, K_NO_WAIT);
    }
}

/* ---------------- Sleep ---------------- */

static inline void dsp_event_sleep_ms(uint32_t ms)
{
    k_sleep(K_MSEC(ms));
}

/* ============================================================
 * FreeRTOS implementation
 * ============================================================ */
#elif defined(DSP_EVENT_PORT_FREERTOS)

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

/* ---------------- Message queue ---------------- */

struct dsp_event_msgq {
    QueueHandle_t queue;
};

static inline int dsp_event_msgq_init(dsp_event_msgq_t **q,
                                      size_t msg_size,
                                      uint32_t depth)
{
    static struct dsp_event_msgq q_inst;

    q_inst.queue = xQueueCreate(depth, msg_size);
    if (q_inst.queue == NULL) {
        return -1;
    }

    *q = &q_inst;
    return 0;
}

static inline void dsp_event_msgq_deinit(dsp_event_msgq_t *q)
{
    if (q && q->queue) {
        vQueueDelete(q->queue);
        q->queue = NULL;
    }
}

static inline int dsp_event_msgq_put(dsp_event_msgq_t *q,
                                     const void *msg)
{
    return (xQueueSend(q->queue, msg, 0) == pdPASS) ? 0 : -1;
}

static inline int dsp_event_msgq_get(dsp_event_msgq_t *q,
                                     void *msg)
{
    return (xQueueReceive(q->queue, msg, portMAX_DELAY) == pdPASS) ? 0 : -1;
}

/* ---------------- Thread ---------------- */

struct dsp_event_thread {
    TaskHandle_t task;
};

static inline int dsp_event_thread_create(dsp_event_thread_t **thread,
                                          const char *name,
                                          dsp_event_thread_entry_t entry,
                                          void *arg,
                                          uint32_t stack_size,
                                          uint32_t priority)
{
    static struct dsp_event_thread thread_inst;

    /* FreeRTOS stack size is in words, not bytes */
    if (xTaskCreate(entry,
                    name,
                    stack_size / sizeof(StackType_t),
                    arg,
                    priority,
                    &thread_inst.task) != pdPASS) {
        return -1;
    }

    *thread = &thread_inst;
    return 0;
}

static inline void dsp_event_thread_deinit(dsp_event_thread_t *thread)
{
    if (thread && thread->task) {
        vTaskDelete(thread->task);
        thread->task = NULL;
    }
}

/* ---------------- Sleep ---------------- */

static inline void dsp_event_sleep_ms(uint32_t ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

#else
#error "Please define one of DSP_EVENT_PORT_ZEPHYR / DSP_EVENT_PORT_FREERTOS"
#endif

#endif /* __DSP_EVENT_PORT_H__ */

