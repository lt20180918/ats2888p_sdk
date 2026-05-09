
/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __DSP_EVENT_H__
#define __DSP_EVENT_H__

#include <dsp.h>

/**
 * @brief Initialize the DSP event framework.
 *
 * This function sets up the internal event handler table, creates the
 * application-owned message queue used to transfer events from the DSP
 * drv to the application context, and starts the dedicated DSP
 * event processing thread.
 *
 * It must be called before any DSP events are expected to be handled.
 */
void dsp_event_init();

/**
 * @brief Deinitialize the DSP event framework.
 *
 * This function stops the DSP event processing thread, wakes it up if it is
 * blocked on the message queue, and releases all resources related to the
 * event message queue and thread.
 *
 * After this call, no further DSP events should be delivered to
 * dsp_event_callback().
 */
void dsp_event_deinit();

/**
 * @brief Common callback function for DSP events (ISR/low-level context).
 *
 * This function is registered to the DSP driver as the event callback.
 * It must be non-blocking and should not contain business logic.
 *
 * The implementation only forwards the event to an application-owned
 * message queue, so that it can be processed later in a normal thread
 * context.
 *
 * @param evt Pointer to the DSP event structure provided by the DSP driver.
 */
void dsp_event_callback(const struct dsp_event *evt);

/**
 * @brief Register a handler for a specific DSP event ID.
 *
 * Each DSP event ID can have one application-level handler. When the
 * DSP event processing thread receives an event from the message queue,
 * it will look up the corresponding handler and invoke it in thread
 * context.
 *
 * @param event_id DSP event ID (must be less than DSP_EVENT_MAX_ID).
 * @param handler  Callback function to handle the event. Passing NULL
 *                 clears the handler for this event.
 *
 * @return 0 on success, negative value if the event_id is invalid.
 */
int dsp_event_register_handler(uint32_t event_id, void (*handler)(const struct dsp_event *evt));

#endif /* __DSP_EVENT_H__ */

