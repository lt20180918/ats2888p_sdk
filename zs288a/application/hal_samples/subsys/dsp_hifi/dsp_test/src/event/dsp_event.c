/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <dsp.h>
#include <dsp_hal.h>
#include "dsp_event_port.h"


/* --------------------------------------------------- */
/* Internal state                                      */
/* --------------------------------------------------- */

/* OS objects */
static dsp_event_msgq_t   *event_msgq = NULL;
static dsp_event_thread_t *event_thread = NULL;

/* thread_running flag */
static volatile bool event_thread_running = false;


/* --------------------------------------------------- */
/* Event handler table                                 */
/* --------------------------------------------------- */

typedef void (*dsp_event_handler_t)(const struct dsp_event *evt);

static dsp_event_handler_t event_handlers[DSP_EVENT_MAX_ID];


/* --------------------------------------------------- */
/* DSP callback                                        */
/* --------------------------------------------------- */

/*
 * Common event callback registered to per DSP instance.
 * This function must be non-blocking.
 * Business logic is not allowed to be implemented.
 */
void dsp_event_callback(const struct dsp_event *evt)
{
    /* Push event into application-owned message queue */
    dsp_event_msgq_put(event_msgq, evt);
}


/* --------------------------------------------------- */
/* DSP event thread                                    */
/* --------------------------------------------------- */

static inline void dsp_event_log(const struct dsp_event *evt)
{
    printf("[DSP] event=%d dsp=%d\n", evt->event, evt->dsp_id);
}

static void dsp_event_thread_fn(void *arg)
{
    struct dsp_event evt;

    (void)arg;

    while (event_thread_running) {

        memset(&evt, 0, sizeof(evt));

        /* Block here until an event is available */
        dsp_event_msgq_get(event_msgq, &evt);

        /* Check exit condition immediately after wakeup */
        if (!event_thread_running) {
            break;
        }

        dsp_event_log(&evt);

        if (evt.event < DSP_EVENT_MAX_ID && event_handlers[evt.event]) {
            event_handlers[evt.event](&evt);
        } else {
            printf("[DSP] Unhandled event %d\n", evt.event);
        }
    }

    printf("DSP event thread exit\n");
}


/* --------------------------------------------------- */
/* Public APIs                                         */
/* --------------------------------------------------- */

int dsp_event_register_handler(uint32_t event_id, void (*handler)(const struct dsp_event *evt))
{
    if (event_id >= DSP_EVENT_MAX_ID) {
        return -1;
    }

    event_handlers[event_id] = handler;
    return 0;
}

void dsp_event_init()
{
    memset(event_handlers, 0, sizeof(event_handlers));

    /* Message queue depth 8: maximum number of pending events */
    dsp_event_msgq_init(&event_msgq, sizeof(struct dsp_event), 8);

    event_thread_running = true;

    /* 
     * Create event processing thread
     * Stack size and priority can be modified according to actual scene.
     */
    dsp_event_thread_create(&event_thread, "dsp_event", dsp_event_thread_fn, NULL, 1024, 5);
}

void dsp_event_deinit()
{
    struct dsp_event dummy_evt = {0};

    /* Stop event thread */
    if (event_thread) {
        event_thread_running = false;
        /* Wake up event thread if blocked */
        dsp_event_msgq_put(event_msgq, &dummy_evt);
        dsp_event_thread_deinit(event_thread);
        event_thread = NULL;
    }

    /* Deinit message queue */
    if (event_msgq) {
        dsp_event_msgq_deinit(event_msgq);
        event_msgq = NULL;
    }

    memset(event_handlers, 0, sizeof(event_handlers));
}

