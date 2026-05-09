/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service base function
 */

/*BT Common header files*/
#include "bt_memory.h"
#include "bt_debug.h"
#include "bt_bytes.h"
#include "bt_timer.h"
#include "bt_property.h"
#include "bt_os.h"

/*BT Stack header files*/
#include "host_interface.h"

/*BT Service header files*/
#include "btsrv_message.h"
#include "btsrv_base_internal.h"
#include "btif_base.h"
#include "btsrv_base.h"

#include "btsrv_br_conn.h"

uint8_t btstack_ready_flag;

extern void btsrv_dm_init(void);

static bt_status_t btsrv_base_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

typedef struct btsrv_base_cntx {
	bool inited; /**< bt service is inited. */
	bool btstack_ready_flag; /*bt stack is inited.*/
	btsrv_base_callback user_cb; /*user callback for btsrv base module.*/
} btsrv_base_cntx_t;

btsrv_base_cntx_t btsrv_base_context = {0};

bool btsrv_base_is_init(void)
{
	return btsrv_base_context.inited;
}
bt_status_t btsrv_base_start(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (!btsrv_base_context.inited) {
		btsrv_base_context.inited = true;
		bt_os_init();
		bt_timer_init();
		btsrv_dm_init();
		ret = btsrv_main_task_init();
		ret = btsrv_message_handler_register(BTSRV_MSG_MODULE_BASE, btsrv_base_message_handler);
	} else {
		BT_LOG_WRN("[BTSRV][BASE]Already started.");
	}

	return ret;
}

bt_status_t btsrv_base_stop(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (btsrv_base_context.inited) {
		hostif_bt_disable();
		ret = btsrv_main_task_deinit();
		btsrv_base_context.inited = false;
	} else {
		BT_LOG_WRN("[BTSRV][BASE]Already stopped.");
	}
	return ret;
}

static bt_status_t btsrv_base_user_callback(btsrv_base_event_t event, void *param)
{
	if (btsrv_base_context.user_cb) {
		BT_LOG_INF("[BTSRV][BASE] user cb, event: 0x%x", event);
		return btsrv_base_context.user_cb(event, param);
	}
	return BT_STATUS_UNSUPPORT;
}

static void btsrv_base_stack_ready_cb(int err)
{
	if (err) {
		BT_LOG_ERR("Bt init failed %d", err);
		return;
	}

	BT_LOG_INF("[BTSRV][BASE] stack ready");
	btstack_ready_flag = 1;
	btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_STACK_READY, NULL, 0);
}

bt_status_t btsrv_base_stack_init(btsrv_base_callback cb)
{
	//int times = 0;
	int err;
	btstack_ready_flag = 0;

	BT_LOG_INF("[BTSRV][BASE]stack init, cb:0x%x", cb);

	btsrv_base_context.user_cb = cb;

	err = hostif_bt_enable(btsrv_base_stack_ready_cb);

	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_base_notify_flush_property(const char *key)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	uint8_t len = 0;
	uint8_t* msg = NULL;

	BT_LOG_INF("[BTSRV][BASE] flush key:%s", key);

	if (key) {
		len = strlen(key) + 1;
		msg = btsrv_message_alloc(len);
		if (!msg) {
			BT_LOG_ERR("OOM, len: %d", len);
			return BT_STATUS_OOM;
		}
		bt_mem_set(msg, 0, len);
		strcpy(msg, key);
	}

	ret = btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_FLUSH_NVRAM_REQ, msg, len);

	return ret;
}

bt_status_t btsrv_base_set_system_performance(bool high)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	btsrv_base_event_t event = (high ? BTSRV_BASE_EVENT_REQ_HIGH_PERFORMANCE : BTSRV_BASE_EVENT_RELEASE_HIGH_PERFORMANCE);
	ret = btsrv_base_user_callback(event, NULL);
	return ret;
}

static bt_status_t btsrv_base_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{

	BT_LOG_DBG("[BTSRV][BASE]receive: msg id:0x%x, data:0x%x, len:%d", id, data, len);

	switch (id) {
		case BTSRV_MSG_ID_BASE_START:
		{
			struct bt_stack_config_param *stack_param = NULL;
			btsrv_base_callback user_cb = (btsrv_base_callback) bt_bytes_get_be32(data);

			data += sizeof(btsrv_base_callback);
			stack_param = (struct bt_stack_config_param *)data;

			if (stack_param) {
				hostif_bt_init_config_param(stack_param);
			}

			btsrv_base_stack_init(user_cb);
		}
		break;

		case BTSRV_MSG_ID_BASE_STACK_READY:
		{
			btsrv_base_user_callback(BTSRV_BASE_EVENT_READY, NULL);
		}
		break;

		case BTSRV_MSG_ID_BASE_STOP:
		{
			btsrv_base_stop();
		}
		break;

		case BTSRV_MSG_ID_BASE_FLUSH_NVRAM_REQ:
		{
			char * key = (char *)data;
			BT_LOG_INF("[BTSRV][BASE]flash, len:%d, key:%s", strlen(key), key);
			bt_property_flush_req(key);
		}
		break;

		case BTSRV_MSG_ID_BASE_DUMP_CNTX:
		{
			btsrv_br_conn_dump_info();
		}
		break;

		default:
		{
			BT_LOG_INF("[BTSRV][BASE]receive unsupport message id.");
		}
		break;
	}
	return BT_STATUS_SUCCESS;
}

