/** @file bt_timer.c
 * @brief Bluetooth timer function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_osal_wrapper.h"
#include "bt_timer.h"
#include "bt_list.h"
#include "bt_memory.h"
#include "bt_debug.h"

#define BT_TIMER_MAX_COUNT 10

typedef struct bt_timer_node {
	bt_node_t node;
	bt_timer_expired_callback_t cb;
	uint32_t duration;
	void *user_data;
	bool period;
	bool running;
	bt_osal_timer_t os_timer;
} bt_timer_node_t;

bt_list_t g_bt_timer_list = {0};
bt_list_t *g_bt_timer_list_ptr = &g_bt_timer_list;

/*Thread timer*/
#if 0
void bt_timer_os_timer_expiry_handler(bt_osal_timer_t *timer, void *expiry_fn_arg)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)expiry_fn_arg;
	timer_node->cb((bt_timer_handle_t)timer_node, timer_node->user_data);
}

bt_timer_handle_t bt_timer_create(bt_timer_expired_callback_t cb, void *user_data)
{
	bt_timer_node_t *timer_node = bt_mem_malloc(sizeof(bt_timer_node_t));

	timer_node->cb = cb;
	timer_node->user_data = user_data;
	bt_osal_thread_timer_init(&timer_node->os_timer, bt_timer_os_timer_expiry_handler, (void*)timer_node);
	BT_LOG_DBG("[BT][TIMER]create:0x%x", &timer_node->os_timer);
	bt_list_insert_node(g_bt_timer_list_ptr, (bt_node_t *)timer_node, BT_LIST_INSERT_BACK);

	return (bt_timer_handle_t) timer_node;
}


void bt_timer_start(bt_timer_handle_t handle, uint32_t duration, bool period)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;
	uint32_t period_intv = 0;

	if (period) {
		period_intv = duration;
	}

	BT_LOG_DBG("[BT][TIMER]start:0x%x, dur:%d, per:%d", &timer_node->os_timer, duration, period_intv);
	bt_osal_thread_timer_start(&(timer_node->os_timer), duration, period_intv);
}

void bt_timer_stop(bt_timer_handle_t handle)
{

	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;
	BT_LOG_DBG("[BT][TIMER]stop:0x%x", &timer_node->os_timer);
	bt_osal_thread_timer_stop(&(timer_node->os_timer));
}

uint32_t bt_timer_get_next_expired_time(void)
{
	return bt_osal_thread_timer_next_timeout();
}
#else

void bt_timer_os_timer_expiry_handler(bt_osal_timer_t *timer)
{
	bt_node_t *temp = NULL;
	bt_timer_node_t *timer_node = NULL;

	if (bt_list_is_empty(g_bt_timer_list_ptr)) {
		BT_LOG_ERR("[BT][TIMER]cb, No timer!");
		return;
	}

	for (temp = g_bt_timer_list_ptr->head; temp != NULL; temp = temp->next) {
		timer_node = (bt_timer_node_t *)temp;
		if (&(timer_node->os_timer) == timer) {
			/* Stop the non-period expiry timer */
			if (!timer_node->period) {
				BT_LOG_DBG("[BT][TIMER]cb, del list:0x%x, node:0x%x, cb:0x%x", g_bt_timer_list_ptr, timer_node, timer_node->cb);
				timer_node->running = false;
			}
			timer_node->cb((bt_timer_handle_t)timer_node, timer_node->user_data);
		}
	}
}

bt_timer_handle_t bt_timer_create(bt_timer_expired_callback_t cb, void *user_data)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)bt_mem_malloc(sizeof(bt_timer_node_t));
	bt_mem_set((void *)timer_node, 0x00, sizeof(bt_timer_node_t));

	timer_node->cb = cb;
	timer_node->user_data = user_data;

	bt_osal_timer_init(&timer_node->os_timer, bt_timer_os_timer_expiry_handler, NULL);
	bt_list_insert_node(g_bt_timer_list_ptr, (bt_node_t *)timer_node, BT_LIST_INSERT_BACK);
	BT_LOG_DBG("[BT][TIMER]create:0x%x", &timer_node->os_timer);

	return (bt_timer_handle_t) timer_node;
}

void bt_timer_start(bt_timer_handle_t handle, uint32_t duration, bool period)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;
	uint32_t period_intv = 0;

	if (!bt_list_node_is_exist(g_bt_timer_list_ptr, (bt_node_t *) timer_node)) {
		BT_LOG_WRN("[BT][TIMER]start fail, not created.");
		return;
	} else if (timer_node->running) {
		BT_LOG_WRN("[BT][TIMER]start fail, already start!");
		return;
	}

	timer_node->period = period;
	timer_node->running = true;

	if (period) {
		period_intv = duration;
	}

	BT_LOG_INF("[BT][TIMER]start:0x%x, dur:%d, per:%d", &timer_node->os_timer, duration, period_intv);
	bt_osal_timer_start(&(timer_node->os_timer), duration, period_intv);
}

void bt_timer_stop(bt_timer_handle_t handle)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;
	BT_LOG_DBG("[BT][TIMER]stop:0x%x", &timer_node->os_timer);

	if (!bt_list_node_is_exist(g_bt_timer_list_ptr, (bt_node_t *) timer_node)) {
		BT_LOG_WRN("[BT][TIMER]stop fail, not created.");
		return;
	} else if (!timer_node->running) {
		BT_LOG_WRN("[BT][TIMER]stop fail, not started.");
		return;
	}
	
	bt_osal_timer_stop(&(timer_node->os_timer));
	timer_node->running = false;
}

uint32_t bt_timer_get_next_expired_time(void)
{
	BT_LOG_WRN("[BT][TIMER]TODO!!!");
	return -1;
}
#endif

void bt_timer_init(void)
{
	BT_LOG_INF("[BT][TIMER] Init.");
	bt_list_init(g_bt_timer_list_ptr);
}

void bt_timer_destroy(bt_timer_handle_t handle)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;

	if (!bt_list_node_is_exist(g_bt_timer_list_ptr, (bt_node_t *) timer_node)) {
		BT_LOG_WRN("[BT][TIMER]destroy fail, not created!");
		return;
	} else if (timer_node->running) {
		BT_LOG_WRN("[BT][TIMER]destroy fail, not stop!");
		return;
	}

	bt_list_delete_node(g_bt_timer_list_ptr, (bt_node_t *)timer_node);
	bt_mem_free((void*)timer_node);
}

bool bt_timer_is_exist(bt_timer_handle_t handle)
{
	bt_timer_node_t *timer_node = (bt_timer_node_t *)handle;
	bool ret = false;

	if (bt_list_node_is_exist(g_bt_timer_list_ptr, (bt_node_t *) timer_node) && timer_node->running) {
		ret = true;
	}

	BT_LOG_DBG("[BT][TIMER] exist :%d", ret);

	return ret;
}

