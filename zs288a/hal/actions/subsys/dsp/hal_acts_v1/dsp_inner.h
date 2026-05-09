/*
 * Copyright (c) 2013-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __DSP_INNER_H__
#define __DSP_INNER_H__

#include <zephyr/kernel.h>
#include <dsp_hal.h>
#include <soc.h>
#include <acts_ringbuf.h>

#ifdef __cplusplus
extern "C" {
#endif

/**********************************************************************************/
/*  command buffer unidirectional communication (bound to specific session)     */
/*    - Based on message mechanism and buffer pooling                             */
/**********************************************************************************/
#define DSP_SESSION_COMMAND_BUFFER_SIZE		(256)

struct dsp_command_buffer {
	/* sequence of current command (counted from 1) */
	uint16_t cur_seq;
	/* sequence to be allocated */
	uint16_t alloc_seq;
	/* buffer object address (struct dsp_ringbuf) to store commands */
	uint32_t cpu_bufptr;
	uint32_t dsp_bufptr;
};

struct dsp_session_buf {
	struct acts_ringbuf buf;
#if CONFIG_DSP_ACTIVE_POWER_LATENCY_MS >= 0
	struct dsp_session *session;
#endif
};

struct dsp_session {
	/* dsp device */
	struct device *dev;
	/* dsp command buffer */
	struct dsp_command_buffer cmdbuf;
	/* mutex in case of multi-thread */
	struct k_mutex mutex;
    struct k_mutex mutex_xip;
	/* reference count */
	atomic_t open_refcnt;
    uint8_t xip_locked;
};

int dsp_create_image(const char *name, struct dsp_imageinfo *image);
void dsp_free_image(const struct dsp_imageinfo *image);

#ifdef __cplusplus
}
#endif

#endif /* __DSP_INNER_H__ */
