/*
 * Copyright (c) 2013-2015 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for DSP drivers and applications
 */

#ifndef __DSP_H__
#define __DSP_H__

#include <stddef.h>
#include <stdint.h>
#include <types.h>
#include <zephyr/types.h>
#include <zephyr/device.h>

#ifdef CONFIG_LOAD_IMAGE_FROM_FS
#include <zephyr/fs/fs.h>
#endif /* LOAD_IMAGE_FROM_FS */

#ifdef __cplusplus
extern "C" {
#endif

/**********************************************************************************/
/* dsp image definition                                                           */
/**********************************************************************************/

struct dsp_imageinfo {
	const char *name;
#ifdef CONFIG_LOAD_IMAGE_FROM_FS
	struct fs_file_t filp;
#else
	const void *ptr;
#endif
	size_t size;
	uint32_t entry_point;
};


/**********************************************************************************/
/* 1. message bidirectional communication                                         */
/*    - Based on mailbox registers and interrupts                                 */
/**********************************************************************************/

/* message id */
enum dsp_msg_id {
	DSP_MSG_NULL = 0, /* empty message */

	/* from dsp */
	DSP_MSG_REQUEST_BOOTARGS,
	/* notify important state changing to cpu, parameter is enum dsp_task_state */
	DSP_MSG_STATE_CHANGED,
	DSP_MSG_PAGE_MISS,	/* parameter is epc */
    DSP_MSG_PAGE_FLUSH,  /* parameter is epc */

	/* to dsp */
	DSP_MSG_SUSPEND,	 	/* no parameter */
	DSP_MSG_RESUME,	 		/* no parameter */

	/* bidirection */
	DSP_MSG_KICK, /* parameter is enum dsp_msg_event */

	/* user-defined message id started from this */
	DSP_MSG_USER_DEFINED,
};

/* parameter of DSP_MSG_KICK */
enum dsp_msg_event {
	DSP_EVENT_NEW_CMD = 0,	/* new command in session command buffer */
	DSP_EVENT_NEW_DATA,		/* new data in session data buffer */
	DSP_EVENT_FENCE_SYNC,	/* sync signaled */

	DSP_EVENT_USER_DEFINED,
};

/* message handling result */
enum dsp_msg_result {
	DSP_NOACK = -2,		/* ack not received  */
	DSP_FAIL = -1,		/* ack received but failed to handled */
	DSP_NOTOUCH = 0,	/* not yet touched */
	DSP_INPROGRESS, 	/* not yet completed */
	DSP_DONE,			/* all requests done */
	DSP_REPLY,			/* all requests done, with reply present */
};

/* messsage struct */
struct dsp_message {
	/* message id */
	uint16_t id;
	/* message result */
	int16_t result;
	/* message owner */
	uint32_t owner;

	/* user-defined parameter */
	uint32_t param1;
	uint32_t param2;
};

/**********************************************************************************/
/* 2. directly shared bidirectional communication                                 */
/*    - Based on mailbox registers, for frequently requested information          */
/**********************************************************************************/

/* request type */
enum dsp_request_type {
	DSP_REQUEST_TASK_STATE,		/* task state */
	DSP_REQUEST_ERROR_CODE,		/* error code */
	DSP_REQUEST_DEBUG_INFO,	/* debug information */
	DSP_REQUEST_APP_INFO,	/* run time app information */
};

/* task state */
enum dsp_task_state {
	DSP_TASK_PRESTART = -1, /* has not yet started */
	DSP_TASK_STARTED  = 0,  /* started, prepare running */
	DSP_TASK_PENDING,		/* waiting for new command or data */
	DSP_TASK_RUNNING,		/* running */
	DSP_TASK_SUSPENDED,		/* suspended */
	DSP_TASK_DEAD,			/* terminated */

	DSP_TASK_IDLE = DSP_TASK_PENDING,
	DSP_TASK_RESUMED = DSP_TASK_RUNNING,
};

/* error code */
enum dsp_error {
	DSP_NO_ERROR = 0,
	DSP_BAD_BOOTARGS,
	DSP_BAD_COMMAND,
	DSP_BAD_PARAMETER,
	DSP_ERR_USER_DEFINED,
};


/**********************************************************************************/
/* dsp device driver api                                                          */
/**********************************************************************************/

typedef int (*dsp_message_handler)(struct dsp_message *msg);
typedef void (*dsp_irq_callback)(void *usr_data);

struct dsp_driver_api {
    int (*poweron)(struct device *dev, void *cmdbuf);
    int (*poweroff)(struct device *dev);
    int (*suspend)(struct device *dev);
    int (*resume)(struct device *dev);
    int (*kick)(struct device *dev, uint32_t owner, uint32_t event, uint32_t params);
    int (*register_message_handler)(struct device *dev, dsp_message_handler handler);
    int (*request_image)(struct device *dev, const struct dsp_imageinfo *image);
    int (*release_image)(struct device *dev);
    int (*send_message)(struct device *dev, struct dsp_message *msg);
    int (*request_userinfo)(struct device *dev, int request, void *info);
    void (*register_irq1_callback)(struct device *dev, dsp_irq_callback cb, void *usr_data);
};

/**
 * @endcond
 */

/**
 * @brief start the dsp device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param cmdbuf  Address of session command buffer.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_poweron(struct device *dev, void *cmdbuf)
{
	const struct dsp_driver_api *api = dev->api;

	return api->poweron(dev, cmdbuf);
}

/**
 * @brief stop the dsp device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_poweroff(struct device *dev)
{
	const struct dsp_driver_api *api = dev->api;

	return api->poweroff(dev);
}

/**
 * @brief suspend the dsp device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_suspend(struct device *dev)
{
	const struct dsp_driver_api *api = dev->api;

	return api->suspend(dev);
}

/**
 * @brief resume the dsp device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_resume(struct device *dev)
{
	const struct dsp_driver_api *api = dev->api;

	return api->resume(dev);
}

/**
 * @brief resume the dsp device
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param owner   Owner who send the event.
 * @param event   Event id.
 * @param params  Event params.
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_kick(struct device *dev, unsigned int owner, unsigned int event, unsigned int params)
{
	const struct dsp_driver_api *api = dev->api;

	return api->kick(dev, owner, event, params);
}

/**
 * @brief request the dsp image
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param image dsp image information
 * @param type dsp image filetype
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_request_image(struct device *dev, const struct dsp_imageinfo *image)
{
    const struct dsp_driver_api *api = dev->api;

    return api->request_image(dev, image);
}

/**
 * @brief release the dsp image
 *
 * @param dev  Pointer to the device structure for the driver instance.
 * @param type dsp image filetype
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_release_image(struct device *dev)
{
    const struct dsp_driver_api *api = dev->api;

    return api->release_image(dev);
}

/**
 * @brief register dsp message handler
 *
 * @param dev           Pointer to the device structure for the driver instance.
 * @param handler  message handler function
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_register_message_handler(struct device *dev, dsp_message_handler handler)
{
    const struct dsp_driver_api *api = dev->api;

	return api->register_message_handler(dev, handler);
}

/**
 * @brief send message to dsp
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param msg    message to send
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_send_message(struct device *dev, struct dsp_message *msg)
{
    const struct dsp_driver_api *api = dev->api;

	return api->send_message(dev, msg);
}

/**
 * @brief request user information writing by dsp
 *
 * @param dev     Pointer to the device structure for the driver instance.
 * @param info    information to store
 *
 * @retval 0 if successful.
 * @retval Negative errno code if failure.
 */
static inline int dsp_request_userinfo(struct device *dev, int request, void *info)
{
	const struct dsp_driver_api *api = dev->api;

	return api->request_userinfo(dev, request, info);
}

/**
 * @brief register dsp irq1 handler
 *
 * @param dev           Pointer to the device structure for the driver instance.
 * @param cb            irq1 callback
 *
 * @retval 
 */
static inline void dsp_register_irq1_handler(struct device *dev, dsp_irq_callback cb, void *usr_data)
{
    const struct dsp_driver_api *api = dev->api;

	return api->register_irq1_callback(dev, cb, usr_data);
}


/**
 * @}
 */

#ifdef __cplusplus
}
#endif

#endif /* __DSP_H__ */
