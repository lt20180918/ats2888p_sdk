/*
 * Copyright (c) 1997-2015, Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <assert.h>
#include <errno.h>
#include <zephyr/devicetree.h>
#include <string.h>
#include <mem_manager.h>
#include "dsp_inner.h"
#include <sdfs.h>
#include <zephyr/kernel.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(dsphal, CONFIG_LOG_DEFAULT_LEVEL);

#define  CONFIG_DSP_NAME                  "DSP"

static struct dsp_session *global_session = NULL;

static struct dsp_session static_globle_session  __in_section_unique(DSP_SHARE_RAM);
static struct acts_ringbuf cmd_buff  __in_section_unique(DSP_SHARE_RAM);
static u8_t dsp_cmd_buff[DSP_SESSION_COMMAND_BUFFER_SIZE] __in_section_unique(DSP_SHARE_RAM);

static void dsp_session_destroy(struct dsp_session *session);

typedef void (*spinor_callback_t)(uint8_t status);
void spinor_register_status_notify(spinor_callback_t cb);

//#define CONFIG_DSP_LOAD_ROM
#ifdef CONFIG_DSP_LOAD_ROM

#define DSP_PROM_ADDR 0x30000000
#define DSP_DROM_ADDR 0x2ff60000
#define DSP_PROM_NAME "DPROM.bin"
#define DSP_DROM_NAME "DDROM.bin"
static int rom_image_loaded = 0;

static int dsp_load_rom_image(const char *name, unsigned int addr)
{
    void *ptr;
    int size;

 	LOG_INF("dsp image \"%s\"\n", name);

    if (sd_fmap(name, (void **)&ptr, (int *)&size)) {
        LOG_ERR("cannot find dsp image \"%s\"\n", name);
        return -1;
    }

    memcpy((void *)addr, ptr, size);

    return 0;
}
#endif

int dsp_session_get_state(struct dsp_session *session)
{
	int state = 0;
	dsp_request_userinfo(session->dev, DSP_REQUEST_TASK_STATE, &state);
	return state;
}

int dsp_session_get_error(struct dsp_session *session)
{
	int error = 0;
	dsp_request_userinfo(session->dev, DSP_REQUEST_ERROR_CODE, &error);
	return error;
}

uint32_t dsp_session_get_debug_info(struct dsp_session *session)
{
    uint32_t base = 0;

	dsp_request_userinfo(session->dev, DSP_REQUEST_DEBUG_INFO, &base);
	return base;
}

uint32_t dsp_session_get_app_info(struct dsp_session *session)
{
    uint32_t base = 0;

	dsp_request_userinfo(session->dev, DSP_REQUEST_APP_INFO, &base);
	return base;
}

int dsp_session_kick(struct dsp_session *session)
{
	return dsp_kick(session->dev, 0, DSP_EVENT_NEW_DATA, 0);
}

void dsp_session_register_irq1_handler(struct dsp_session *session, dsp_irq_callback cb, void *usr_data)
{
    dsp_register_irq1_handler(session->dev, cb, usr_data);
}

int dsp_session_submit_command(struct dsp_session *session, uint16_t cmd, uint16_t sub_cmd, void *data, int len, struct k_sem *sem)
{
	struct acts_ringbuf *buf = (struct acts_ringbuf *)(session->cmdbuf.cpu_bufptr);
    struct dsp_command command;
	unsigned int size;
	unsigned int space;
	unsigned int wait_time = 500;

	if (!global_session){
        return -ENODEV;
	}

    command.cmd = cmd;
    command.sub_cmd = sub_cmd;
    command.size = len;
    command.sem = (uint32_t)sem;
    size = sizeof(command) + command.size;

	k_mutex_lock(&session->mutex, K_FOREVER);

    while(wait_time){
        space = acts_ringbuf_space(buf);
        if ((space < ACTS_RINGBUF_NELEM(size)) || session->xip_locked) {
            k_sleep(K_MSEC(10));
            wait_time -= 10;
            //LOG_WRN("wait cmd space %d %d %d", size, acts_ringbuf_head_offset(buf), acts_ringbuf_tail_offset(buf));
        }else{
            break;
        }
    }

    if (wait_time == 0){
        //LOG_ERR("No enough space (%u) for command (id=0x%04x, size=%u)",
        //        space, command->id, size);
        goto out_unlock;
    }

	/* alloc sequence number */
	command.seq = session->cmdbuf.alloc_seq++;

	/* insert command */
	acts_ringbuf_put(buf, &command, sizeof(command));
    if(len > 0) {
        acts_ringbuf_put(buf, data, len);
    }

	//LOG_INF("submit cmd %d %d %d seq %d totalsize %d buffer  %d \n",
    //	command.cmd, command.sub_cmd, command.size,command.seq,
    //	ACTS_RINGBUF_NELEM(size),acts_ringbuf_length(buf));
	/* kick dsp to process command */
	dsp_kick(session->dev, 0, DSP_EVENT_NEW_CMD, 0);

    if(cmd == DSP_CMD_XIP_LOCK) {
        session->xip_locked = 1;
    }

out_unlock:
	k_mutex_unlock(&session->mutex);
	return 0;
}

static inline int dsp_session_get(struct dsp_session *session)
{
	return atomic_inc(&session->open_refcnt);
}

static inline int dsp_session_put(struct dsp_session *session)
{
	return atomic_dec(&session->open_refcnt);
}

static int dsp_session_message_handler(struct dsp_message *message)
{
	if (!global_session || message->id != DSP_MSG_KICK)
		return -ENOTTY;

	switch (message->param1) {
	case DSP_EVENT_FENCE_SYNC:
		if (message->param2){
			if(k_sem_count_get((struct k_sem *)message->param2) > 1){
				LOG_ERR("invalid ksem %p", (struct k_sem *)message->param2);
			}else{
				k_sem_give((struct k_sem *)message->param2);
			}
		}
		break;
	case DSP_EVENT_NEW_CMD:
	case DSP_EVENT_NEW_DATA:
		break;
	default:
		return -ENOTTY;
	}

	return 0;
}

static struct dsp_session *dsp_session_create(void)
{
	struct dsp_session *session = NULL;

	session = &static_globle_session;
	memset(session, 0, sizeof(struct dsp_session));

	/* find dsp device */
	session->dev = (struct device *)device_get_binding(CONFIG_DSP_NAME);
	if (session->dev == NULL) {
		LOG_ERR("cannot find device \"%s\"", CONFIG_DSP_ACTS_DEV_NAME);
		goto fail_exit;
	}

	/* allocate command buffer */
	acts_ringbuf_init(&cmd_buff, dsp_cmd_buff, DSP_SESSION_COMMAND_BUFFER_SIZE);

	cmd_buff.dsp_ptr = mcu_to_dsp_address(cmd_buff.cpu_ptr, 0);

	session->cmdbuf.cur_seq = 0;
	session->cmdbuf.alloc_seq = 1;
	session->cmdbuf.cpu_bufptr = (uint32_t)&cmd_buff;
	session->cmdbuf.dsp_bufptr = mcu_to_dsp_address(session->cmdbuf.cpu_bufptr, 0);

	k_mutex_init(&session->mutex);
    k_mutex_init(&session->mutex_xip);
	atomic_set(&session->open_refcnt, 0);
	return session;

fail_exit:
	dsp_session_destroy(session);
	return NULL;
}

static void dsp_session_destroy(struct dsp_session *session)
{
	if (atomic_get(&session->open_refcnt) != 0)
		LOG_ERR("session not closed yet (ref=%ld)", atomic_get(&session->open_refcnt));

	LOG_INF("session destroyed\n");
}

static void spinor_xip_lock_callback(uint8_t status)
{
    struct dsp_session *session;

    if(k_is_in_isr()) {
        return;
    }

    session = dsp_open_global_session(NULL);
    if(!session) {
        return;
    }

    k_mutex_lock(&session->mutex_xip, K_FOREVER);

    if(status) {
        struct k_sem sem;

		k_sem_init(&sem, 0, 1);
        dsp_session_submit_command(session, DSP_CMD_XIP_LOCK, 0, NULL, 0, &sem);

        if (k_sem_take(&sem, K_MSEC(1000))) {
			LOG_ERR("wait xip lock timeout");
		}
    } else {
        session->xip_locked = 0;
    }

    k_mutex_unlock(&session->mutex_xip);
    dsp_close_global_session(session);
}

static int dsp_session_open(struct dsp_session *session, const char *main_dsp)
{
    struct dsp_imageinfo image;
	int res = 0;

	if (dsp_session_get(session) != 0) {
		//LOG_ERR("session is opened already!  uuid: 0x%x\n", session->uuid);
		return -EALREADY;
	}

    /* load dsp rom image */
#ifdef CONFIG_DSP_LOAD_ROM
    if( !rom_image_loaded ) {
        if(dsp_load_rom_image(DSP_PROM_NAME, DSP_PROM_ADDR) < 0) {
            res = -1;
            goto fail_out;
        }
        if(dsp_load_rom_image(DSP_DROM_NAME, DSP_DROM_ADDR) < 0) {
            res = -1;
            goto fail_out;
        }

        rom_image_loaded = 1;
    }
#endif

    /* find images */
	res = dsp_create_image(main_dsp, &image);
	if (res < 0) {
		goto fail_out;
	}

	/* load main dsp image */
	res = dsp_request_image(session->dev, &image);
    dsp_free_image(&image);

	if (res) {
		LOG_ERR("failed to load main image MAIN.dsp");
		goto fail_out;
	}

	/* reset and register command buffer */
	session->cmdbuf.cur_seq = 0;
	session->cmdbuf.alloc_seq = 1;
	acts_ringbuf_reset((struct acts_ringbuf *)(session->cmdbuf.cpu_bufptr));

	/* power on */
	res = dsp_poweron(session->dev, &session->cmdbuf);
	if (res) {
		LOG_ERR("dsp_poweron failed");
		goto fail_release_main;
	}

	/* register message handler only after everything OK */
	dsp_register_message_handler(session->dev, dsp_session_message_handler);
    spinor_register_status_notify(spinor_xip_lock_callback);

    dsp_session_submit_command(session, DSP_CMD_INIT, 0, NULL, 0, NULL);
	return 0;

fail_release_main:
	dsp_release_image(session->dev);
fail_out:
	dsp_session_put(session);
	return res;
}

static int dsp_session_close(struct dsp_session *session)
{
	if (dsp_session_put(session) != 1)
		return -EBUSY;

	if (session->cmdbuf.cur_seq + 1 != session->cmdbuf.alloc_seq)
		LOG_WRN("command not finished %d %d ", session->cmdbuf.cur_seq,session->cmdbuf.alloc_seq);

	dsp_register_message_handler(session->dev, NULL);
	dsp_poweroff(session->dev);
	dsp_release_image(session->dev);

	LOG_INF("closed");
	return 0;
}

struct dsp_session *dsp_open_global_session(const char *main_dsp)
{
	int res;

    if (global_session == NULL) {
        if(NULL == main_dsp) {
            return NULL;
        }
        global_session = dsp_session_create();
        if (global_session == NULL) {
            LOG_ERR("failed to create global session");
            return NULL;
        }
    }

    res = dsp_session_open(global_session, main_dsp);
    if (res < 0 && res != -EALREADY) {
        LOG_ERR("failed to open global session");
        dsp_session_destroy(global_session);
        global_session = NULL;
    }

	return global_session;
}

void dsp_close_global_session(struct dsp_session *session)
{
	if (global_session) {
		if (!dsp_session_close(global_session)) {
			dsp_session_destroy(global_session);
			global_session = NULL;
		}
	}
}

