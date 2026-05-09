/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service main task.
 */

/*BT Common header files*/
#include "bt_debug.h"
#include "bt_timer.h"

/*BT Service header files*/
#include "btsrv_inner.h"
#include "btsrv_base_internal.h"
#include "btsrv_message.h"

#define BTSRV_TASK_USE_OS_API

#ifdef BTSRV_TASK_USE_OS_API
#include "bt_os.h"
#include "btsrv_timer.h"
typedef void (*btsrv_task_msgq_callback)(void *param, uint16_t len);

typedef struct btsrv_task_msg 
{
	uint16_t sender;
	uint16_t len;
	void *param;
	btsrv_task_msgq_callback cb;
} btsrv_task_msg_t;

#define BTSRV_TASK_MSG_COUNT 20
char __aligned(BT_ARCH_STACK_PTR_ALIGN) btsrv_task_stack_buf[CONFIG_BTSRV_STACKSIZE];
uint8_t __aligned(BT_ARCH_STACK_PTR_ALIGN) btsrv_task_msgq_buf[sizeof(btsrv_task_msg_t) * BTSRV_TASK_MSG_COUNT] = {0};

bt_thread_handle_t btsrv_task_handle = BT_OS_INVALID_HANDLE;
bt_msgq_handle_t btsrv_msgq_handle = BT_OS_INVALID_HANDLE;

static void btsrv_task_message_callback(void* param, uint16_t len)
{
	if (param) {
		BT_LOG_DBG("[BTSRV][MAIN] msg free: 0x%x", param);
		bt_mem_free(param);
	}
}

static void btsrv_task_main_loop(void *parama)
{
	bt_status_t ret = BT_STATUS_FAIL;
	btsrv_task_msg_t os_msg = {0};

	BT_LOG_INF("[BTSRV][MAIN] entry loop");

	while (btsrv_base_is_init()) {
		ret = bt_os_msg_receive(btsrv_msgq_handle, &os_msg, BT_OS_FOREVER);
		if (ret != BT_STATUS_SUCCESS) {
			BT_LOG_ERR("[BTSRV][main] receive fail");
		} else if (os_msg.sender == BT_OS_MSG_SENDER_TIMER) {
			ret = btsrv_timer_message_receive_dispatch(os_msg.param);
		} else {
			BT_LOG_DBG("[BTSRV][main] receive, param:0x%x, len: %d", os_msg.param, os_msg.len);
			ret = btsrv_message_receive_dispatch(os_msg.param);

			if (os_msg.cb) {
				os_msg.cb(os_msg.param, os_msg.len);
			}
		}
	}
}

bt_status_t btsrv_main_task_init(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (btsrv_task_handle == BT_OS_INVALID_HANDLE) {
		btsrv_msgq_handle = bt_os_msg_queue_create(btsrv_task_msgq_buf, sizeof(btsrv_task_msg_t), BTSRV_TASK_MSG_COUNT);
		btsrv_task_handle = bt_os_thread_create("BT_SRV", btsrv_task_stack_buf, CONFIG_BTSRV_STACKSIZE, btsrv_task_main_loop, NULL, CONFIG_BTSRV_PRIORITY);
		BT_LOG_INF("[BTSRV][MAIN] create task hdl:0x%x, msgq:0x%x", btsrv_task_handle, btsrv_msgq_handle);
	}
	return ret;
}

bt_status_t btsrv_main_task_deinit(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	BT_LOG_WRN("[BTSRV][MAIN] task deinit: 0x%x", ret);
	btsrv_task_msg_t os_msg;
	while (1) {
		ret = bt_os_msg_receive(btsrv_msgq_handle, &os_msg, BT_OS_NO_WAIT);
		if (ret) {
			break;
		}
	}
	return ret;
}

bt_status_t btsrv_main_send_message(void *ptr)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	btsrv_task_msg_t os_msg = {0};

	if (btsrv_msgq_handle == BT_OS_INVALID_HANDLE){
		BT_LOG_WRN("[BTSRV][MAIN] handle invalid");
		return BT_STATUS_FAIL;
	}

	os_msg.sender = 0;
	os_msg.len = 0;
	os_msg.param = ptr;
	os_msg.cb = &btsrv_task_message_callback;

	ret = bt_os_msg_send(btsrv_msgq_handle, (void*)&os_msg, BT_OS_FOREVER);
	BT_LOG_DBG("[BTSRV][MAIN] send msg: 0x%x, len:%d, ret:0x%x" ,ptr, os_msg.len, ret);

	return ret;
}

bt_status_t btsrv_main_send_message_by_timer(void* param)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	btsrv_task_msg_t os_msg = {0};

	os_msg.sender = BT_OS_MSG_SENDER_TIMER;
	os_msg.len = 0;
	os_msg.param = param;
	os_msg.cb = NULL;

	ret = bt_os_msg_send(btsrv_msgq_handle, (void*)&os_msg, BT_OS_NO_WAIT);

	return ret;
}


#else /*BTSRV_TASK_USE_OS_API*/
/*Depend on other freamwork modules header files*/
#include <srv_manager.h>
#include <msg_manager.h>

#define BTSRV_MAIN_MESSGE_TYPE    MSG_APP_MESSAGE_START + 54
#define BTSRV_MAIN_MESSGE_CMD     0xFF

static void btsrv_main_message_callback(struct app_msg *msg, int result, void *param)
{
	if (msg->ptr) {
		BT_LOG_DBG("[BTSRV][MSG]free: 0x%x", msg->ptr);
		bt_mem_free(msg->ptr);
	}
}

bt_status_t btsrv_main_send_message(void *ptr)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	struct app_msg msg = {0};

	msg.type = BTSRV_MAIN_MESSGE_TYPE;
	msg.cmd = BTSRV_MAIN_MESSGE_CMD;
	msg.reserve = 0;
	msg.ptr = ptr;
	msg.callback = &btsrv_main_message_callback;

	//BT_LOG_INF("[BTSRV][MSG]OS send, type %d, cmd %d, ptr:0x%x", msg.type, msg.cmd, msg.ptr);

	if (!send_async_msg(BLUETOOTH_SERVICE_NAME, &msg)) {
		ret = BT_STATUS_FAIL;
	}

	return ret;
}

bt_status_t btsrv_main_receive_message(struct app_msg *msg)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (msg == NULL) {
		return BT_STATUS_INVALID_PARAM;
	}

	if (msg->type != BTSRV_MAIN_MESSGE_TYPE && msg->cmd != BTSRV_MAIN_MESSGE_CMD) {
		BT_LOG_WRN("[BTSRV][MSG]OS receive ignore msg: type: %d, cmd:%d", msg->type , msg->cmd);
		return BT_STATUS_UNSUPPORT;
	}

	ret = btsrv_message_receive_dispatch(msg->ptr);

	//BT_LOG_INF("[BTSRV][MSG]OS receive, ret:0x%x", ret);
	return ret;
}

bt_status_t btsrv_main_task_init(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (!srv_manager_check_service_is_actived(BLUETOOTH_SERVICE_NAME)) {
		if (!srv_manager_active_service(BLUETOOTH_SERVICE_NAME)) {
			ret = BT_STATUS_FAIL;
			BT_LOG_ERR("[BTSRV] task create fail!!");
		}
	}

	return ret;
}

bt_status_t btsrv_main_task_deinit(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (!srv_manager_check_service_is_actived(BLUETOOTH_SERVICE_NAME)) {
		ret = BT_STATUS_INVALID_STATE;
	} else {
		srv_manager_thread_exit(BLUETOOTH_SERVICE_NAME);
	}

	BT_LOG_INF("[BTSRV][MAIN] task deinit: 0x%x", ret);
	return ret;
}

void btsrv_main_loop(void *parama1, void *parama2, void *parama3)
{
	struct app_msg msg = {0};
	int result = 0;

	BT_LOG_INF("[BTSRV] main loop");

	while (btsrv_base_is_init()) {
		if (receive_msg(&msg, bt_timer_get_next_expired_time())) {
			//BT_LOG_INF("[BTSRV][MAIN]type %d, cmd %d.", msg.type, msg.cmd);
			btsrv_main_receive_message(&msg);

			if (msg.callback) {
				msg.callback(&msg, result, NULL);
			}
		}
	}
}

char __aligned(BT_ARCH_STACK_PTR_ALIGN) btsrv_stack_area[CONFIG_BTSRV_STACKSIZE];

SERVICE_DEFINE(bluetooth, \
				btsrv_stack_area,	CONFIG_BTSRV_STACKSIZE, \
				CONFIG_BTSRV_PRIORITY, BACKGROUND_APP, \
				NULL, NULL, NULL, \
				btsrv_main_loop);

#endif /*BTSRV_TASK_USE_OS_API*/

