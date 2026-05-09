/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __DSP_HAL_H__
#define __DSP_HAL_H__

#include <zephyr/kernel.h>
#include <mem_manager.h>
#include <string.h>
#include <errno.h>
#include <soc_dsp.h>
#include <dsp.h>

#ifdef __cplusplus
extern "C" {
#endif

struct dsp_session;

enum {
    DSP_CMD_XIP_LOCK,
    DSP_CMD_INIT,
    DSP_CMD_USER_DEFINED = 0x100,
};

struct dsp_command {
	/* command id */
	uint16_t cmd;
    uint16_t sub_cmd;
	/* sequence in command buffer */
	uint16_t seq;
	/* size of data in bytes */
	uint16_t size;
	/* semaphore handle (dsp will not touch) if synchronization needed */
	uint32_t sem;
	uint32_t data[0];
};


/* dsp session ops */
/**
 * @brief open the global session
 *
 * session can be open multiple times, thus, the parameter "info" will be
 * ignored if this is not the first open.
 *
 * @param 
 *
 * @return Address of global session
 */
struct dsp_session *dsp_open_global_session(const char *main_dsp);

/**
 * @brief close the global session
 *
 * @return N/A
 */
void dsp_close_global_session(struct dsp_session *session);

/**
 * @brief get session (task) state
 *
 * @param session Address of session
 *
 * @return the state (DSP_TASK_x) of session
 */
int dsp_session_get_state(struct dsp_session *session);

/**
 * @brief get session run error
 *
 * @param session Address of session
 *
 * @return the error code of session
 */
int dsp_session_get_error(struct dsp_session *session);

/**
 * @brief get address of debug info
 *
 * @param session Address of session
 *
 * @return base addr of debug info
 */
uint32_t dsp_session_get_debug_info(struct dsp_session *session);

/**
 * @brief get address of app info
 *
 * @param session Address of session
 *
 * @return base addr of app info
 */
uint32_t dsp_session_get_app_info(struct dsp_session *session);

/**
 * @brief kick dsp, since data ready
 *
 * @param session Address of session
 *
 * @return 0 if succeed, the others if failed
 */
int dsp_session_kick(struct dsp_session *session);

/**
 * @brief register dsp irq1 callback
 *
 * @param cb irq   callback function
 * @param usr_data callback param
 *
 * @return 0 if succeed, the others if failed
 */
void dsp_session_register_irq1_handler(struct dsp_session *session, dsp_irq_callback cb, void *usr_data);

/**
 * @brief submit session command
 *
 * @param session Address of session
 * @param command Command to submit, command.size should no large then 64
 *
 * @return 0 if succeed, the others if failed
 */
int dsp_session_submit_command(struct dsp_session *session, uint16_t cmd, uint16_t sub_cmd, void *data, int len, struct k_sem *sem);

typedef int (*dsp_session_buf_read_fn)(void *, void *, unsigned int);
typedef int (*dsp_session_buf_write_fn)(void *, const void *, unsigned int);
struct dsp_session_buf;


/* dsp session buffer ops */
/**
 * @brief Initialiize a dsp session buffer.
 *
 * This routine initialize a dsp session buffer with external buffer backstore.
 *
 * @param session Address of session.
 * @param data Address of external buffer backstore.
 * @param size Size of session buffer, must be mutiple of 2.
 *
 * @return Address of session buffer
 */
struct dsp_session_buf *dsp_session_buf_init(struct dsp_session *session, void *data, unsigned int size);

/* dsp session buffer ops */
/**
 * @brief clone a dsp session buffer.
 *
 * This routine clone a dsp session buffer from external buffer backstore.
 *
 * @param session Address of session.
 * @param buf external dsp session buf
 *
 * @return Address of new session buffer
 */
struct dsp_session_buf *dsp_session_buf_clone(struct dsp_session *session, struct dsp_session_buf *buf);

/**
 * @brief Destroy a dsp session buffer
 *
 * This routine dstroy a dsp session buffer, which has external buffer backstore.
 *
 * @param session Address of session.
 *
 * @return Address of session buffer
 */
void dsp_session_buf_destroy(struct dsp_session_buf *buf);

/* dsp session buffer ops */
/**
 * @brief Allocate a dsp session buffer.
 *
 * This routine allocate a dsp session buffer.
 *
 * @param session Address of session.
 * @param size Size of session buffer, must be mutiple of 2.
 *
 * @return Address of session buffer
 */
struct dsp_session_buf *dsp_session_buf_alloc(struct dsp_session *session, unsigned int size);

/**
 * @brief Free a dsp session buffer.
 *
 * This routine free a dsp session buffer.
 *
 * @param buf Address of session buffer.
 *
 * @return N/A
 */
void dsp_session_buf_free(struct dsp_session_buf *buf);

/**
 * @brief Reset a dsp session buffer.
 *
 * This routine reset a dsp session buffer.
 *
 * @param buf Address of session buffer.
 *
 * @return N/A.
 */
void dsp_session_buf_reset(struct dsp_session_buf *buf);

/**
 * @brief Read a dsp session buffer.
 *
 * This routine read a dsp session buffer.
 *
 * @param buf Address of session buffer.
 * @param data Address of data buffer.
 * @param size Size of data.
 *
 * @return number of bytes successfully read.
 */
int dsp_session_buf_read(struct dsp_session_buf *buf, void *data, unsigned int size);

/**
 * @brief Write a dsp session buffer.
 *
 * This routine write a dsp session buffer.
 *
 * @param buf Address of session buffer.
 * @param data Address of data buffer.
 * @param size Size of data..
 *
 * @return number of bytes successfully written.
 */
int dsp_session_buf_write(struct dsp_session_buf *buf, const void *data, unsigned int size);

/**
 * @brief Read a dsp session buffer to stream.
 *
 * This routine read a dsp session buffer.
 *
 * @param buf Address of session buffer.
 * @param stream Handle of stream.
 * @param size Size of data.
 * @param stream_write Stream write ops.
 *
 * @return number of bytes successfully read.
 */
int dsp_session_buf_read_to_stream(struct dsp_session_buf *buf,
		void *stream, unsigned int size,
		dsp_session_buf_write_fn stream_write);

/**
 * @brief Write a dsp session buffer from stream.
 *
 * This routine read a dsp session buffer.
 *
 * @param buf Address of session buffer.
 * @param stream Handle of stream.
 * @param size Size of data.
 * @param stream_write Stream read ops.
 *
 * @return number of bytes successfully written.
 */
int dsp_session_buf_write_from_stream(struct dsp_session_buf *buf,
		void *stream, unsigned int size,
		dsp_session_buf_read_fn stream_read);

/**
 * @brief Determine size of a dsp session buffer.
 *
 * @param buf Address of session buffer.
 *
 * @return Session buffer size.
 */
unsigned int dsp_session_buf_size(struct dsp_session_buf *buf);

/**
 * @brief Determine free space a dsp session buffer.
 *
 * @param buf Address of session buffer.
 *
 * @return Session buffer free space.
 */
unsigned int dsp_session_buf_space(struct dsp_session_buf *buf);

/**
 * @brief Determine length of a dsp session buffer.
 *
 * @param buf Address of session buffer.
 *
 * @return Session buffer data length.
 */
unsigned int dsp_session_buf_length(struct dsp_session_buf *buf);

/**
 * @brief Drop all data of a dsp session buffer
 *
 * @param buf Address of ring buffer.
 *
 * @return number of elements dropped in elements.
 */
size_t dsp_session_buf_drop_all(struct dsp_session_buf *buf);


int dsp_session_buf_read_to_buffer(struct dsp_session_buf *buf, void *buffer, unsigned int size);

int dsp_session_buf_write_from_buffer(struct dsp_session_buf *buf, void *buffer, unsigned int size);

#ifdef __cplusplus
}
#endif

#endif /* __DSP_HAL_H__ */
