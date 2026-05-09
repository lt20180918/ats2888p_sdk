/** @file bt_os.c
 * @brief BT OS releated function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_osal_wrapper.h"

#include "bt_memory.h"
#include "bt_debug.h"

#include "bt_os.h"

//#define CONFIG_BT_WORK_QUEUE

#define BT_OS_THREAD_MAX_COUNT      5
#define BT_OS_MUTEX_MAX_COUNT       8
#define BT_OS_SEM_MAX_COUNT         8
#define BT_OS_FIFO_MAX_COUNT        (25 * 2)
#define BT_OS_LIFO_MAX_COUNT        16
#define BT_OS_SIGNAL_MAX_COUNT      5
#define BT_OS_MSGQ_MAX_COUNT        BT_OS_THREAD_MAX_COUNT
#define BT_OS_MEM_SLAB_MAX_COUNT    3

#define BT_OS_WORK_MAX_COUNT        (1/*1 connection*/ * CONFIG_BT_MAX_CONN + \
	13 * (CONFIG_BT_MAX_CONN - CONFIG_BT_MAX_BR_CONN) /*2 ecc + 11 l2cap*/ + 3/*1(gatt) + 1(bt_dev)+ 1(property)*/)
#define BT_OS_WORK_DELAYABLE_COUNT  (1/*1 connection*/ * CONFIG_BT_MAX_CONN + \
	14/* 6(att)+ 6(l2cap)+ 1(smp) + 1(tbs)*/ * (CONFIG_BT_MAX_CONN - CONFIG_BT_MAX_BR_CONN)+ CONFIG_BT_EXT_ADV_MAX_ADV_SET + \
	4/*1( broadcast) + 1(csis) +3(gatt)*/ + 10/*5(L2CAP_BR) + 3(AVDTP) + 1(AVRCP) + 1(RCOMM)*/ * CONFIG_BT_MAX_BR_CONN + \
	1/*1(HFP_HF)*/ + 1/*1(hfp rfcomm dlc)*/ *CONFIG_BT_MAX_BR_CONN)

#ifdef CONFIG_BT_WORK_QUEUE
#define BT_OS_WORK_Q_MAX_COUNT      1 
#endif

#if defined(CONFIG_BT_ISO)
/* command FIFO + conn_change signal + MAX_CONN + ISO_MAX_CHAN */
#define BT_OS_EVENT_MAX_COUNT (2 + CONFIG_BT_MAX_CONN + CONFIG_BT_ISO_MAX_CHAN)
#else
/* command FIFO + conn_change signal + MAX_CONN */
#define BT_OS_EVENT_MAX_COUNT (2 + CONFIG_BT_MAX_CONN)
#endif /* CONFIG_BT_ISO */

typedef struct bt_thread_node {
	bt_osal_thread_id_t tid;
	bt_os_thread_entry_t cb;
	bool used;
} bt_thread_node_t;

typedef struct bt_mutex_node {
	bt_osal_mutex_t os_mutex;
	bool used;
} bt_mutex_node_t;

typedef struct bt_sem_node {
	bt_osal_sem_t os_sem;
	uint32_t limit;
	bool used;
} bt_sem_node_t;

typedef struct bt_fifo_node {
	bt_osal_fifo_t os_fifo;
	bool used;
} bt_fifo_node_t;

typedef struct bt_lifo_node {
	bt_osal_lifo_t os_lifo;
	bool used;
} bt_lifo_node_t;

typedef struct bt_signal_node {
	bt_osal_signal_t os_signal;
	bool used;
} bt_signal_node_t;

typedef struct bt_event_node {
	bt_osal_event_t* os_event;
	uint32_t obj_handle;
} bt_event_node_t;

typedef struct bt_msgq_node {
	bt_osal_msgq_t os_msgq;
	bool used;
} bt_msgq_node_t;

typedef struct {
	bt_osal_mem_slab slab;
	bool used;
} bt_mem_slab_node_t;

typedef struct bt_work_node {
	bt_osal_work_t os_work;
	bt_work_callback_t cb;
	uint32_t user_data;
	bool used;
} bt_work_node_t;

typedef struct bt_work_delayable_node {
	bt_osal_work_delayable_t os_work_delayable;
	bt_delayed_work_callback_t cb;
	uint32_t user_data;
	bool used;
} bt_work_delayable_node_t;

typedef struct bt_work_q_node {
	bt_osal_work_q_t os_work_q;
	bool used;
} bt_work_q_node_t;

static bt_thread_node_t bt_os_thread_list[BT_OS_THREAD_MAX_COUNT] = {0};
static bt_mutex_node_t bt_os_mutex_list[BT_OS_MUTEX_MAX_COUNT] = {0};
static bt_sem_node_t bt_os_sem_list[BT_OS_SEM_MAX_COUNT] = {0};
static bt_fifo_node_t bt_os_fifo_list[BT_OS_FIFO_MAX_COUNT] = {0};
static bt_lifo_node_t bt_os_lifo_list[BT_OS_LIFO_MAX_COUNT] = {0};
static bt_signal_node_t bt_os_signal_list[BT_OS_SIGNAL_MAX_COUNT] = {0};

static bt_event_node_t bt_os_event_list[BT_OS_EVENT_MAX_COUNT] = {0};
static bt_osal_event_t bt_osal_events[BT_OS_EVENT_MAX_COUNT] = {0};

static bt_msgq_node_t bt_os_msgq_list[BT_OS_MSGQ_MAX_COUNT] = {0};
static bt_mem_slab_node_t bt_os_mem_slab_list[BT_OS_MEM_SLAB_MAX_COUNT] = {0};

static bt_work_node_t bt_os_work_list[BT_OS_WORK_MAX_COUNT] = {0};
static bt_work_delayable_node_t bt_os_work_delayable_list[BT_OS_WORK_DELAYABLE_COUNT] = {0};
#ifdef CONFIG_BT_WORK_QUEUE
static bt_work_q_node_t bt_os_work_q_list[BT_OS_WORK_Q_MAX_COUNT] = {0};
#endif /*CONFIG_BT_WORK_QUEUE*/

/********************Thread********************/
static bt_thread_node_t* bt_os_thread_alloc_node(void)
{
	bt_thread_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_THREAD_MAX_COUNT; i++) {
		if (!bt_os_thread_list[i].used) {
			node = &bt_os_thread_list[i];
			break;
		}
	}

	BT_ASSERT(node);

	return node;
}

static void bt_os_thread_free_node(bt_thread_node_t* node)
{
	//node->used = false;
	bt_mem_set((void*)node, 0x00, sizeof(bt_thread_node_t));
}

static void bt_osal_thread_entry_function(void *param1, void *param2, void*param3)
{
	if (param2) {
		bt_thread_node_t* thread_node = (bt_thread_node_t*)param2;
		BT_LOG_INF("[BT][OS]thread entry, tid:0x%x, node:0x%x", bt_osal_thread_current_get(), thread_node);
		if (thread_node) {
			thread_node->cb(param1);
		}
	} else {
		BT_ASSERT(0);
	}
}

bt_thread_handle_t bt_os_thread_create(const char *name, char *stack, uint32_t stack_size, bt_os_thread_entry_t entry, void *params, int32_t prio)
{
	bt_thread_node_t *thread_node = bt_os_thread_alloc_node();
	if (thread_node) {
		thread_node->cb = entry;
		thread_node->used = true;
		thread_node->tid = bt_osal_thread_create(name, stack, stack_size, bt_osal_thread_entry_function, params, (void*)thread_node, NULL, prio);

		if (thread_node->tid == 0) {
			BT_LOG_ERR("[BT][OS] create thread fail!!");
			bt_os_thread_free_node(thread_node);
		}
	}

	return (bt_thread_handle_t) thread_node;
}

void bt_os_thread_delete(bt_thread_handle_t handle)
{
	bt_thread_node_t *thread_node = (bt_thread_node_t *)handle;
	if (thread_node) {
		bt_os_thread_free_node(thread_node);
	}
}

int32_t bt_os_thread_set_negative_prio(void)
{
	return bt_osal_thread_set_negative_prio();
}

void bt_os_thread_revert_prio(int32_t prio)
{
	bt_osal_thread_revert_prio(prio);
}

void bt_os_thread_sched_lock(void)
{
	bt_osal_thread_sched_lock();
}

void bt_os_thread_sched_unlock(void)
{
	bt_osal_thread_sched_unlock();
}

void bt_os_thread_yield(void)
{
	bt_osal_thread_yield();
}

void bt_os_thread_sleep(int32_t timeout)
{
	bt_osal_thread_sleep(timeout);
}

bool bt_os_thread_current_compare_coop_prio(int32_t prio)
{
	return bt_osal_thread_current_compare_coop_prio(prio);
}

/********************Mutex********************/
static bt_mutex_node_t* bt_os_mutex_node_alloc(void)
{
	bt_mutex_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_MUTEX_MAX_COUNT; i++) {
		if (!bt_os_mutex_list[i].used) {
			node = &bt_os_mutex_list[i];
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);

	return node;
}

#if 0
static void bt_os_mutex_node_free(bt_mutex_node_t* node)
{
	//node->used = false;
	bt_mem_set((void*)node, 0x00, sizeof(bt_mutex_node_t));
}
#endif

bt_mutex_handle_t bt_os_mutex_create(void)
{
	bt_mutex_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_mutex_node_t *node = bt_os_mutex_node_alloc();

	if (node) {
		bt_osal_mutex_init(&(node->os_mutex));
		handle = (bt_mutex_handle_t) node;
	}
	return handle;
}

bt_status_t bt_os_mutex_lock(bt_mutex_handle_t handle)
{
	bt_mutex_node_t *node = (bt_mutex_node_t *)handle;

	bt_osal_mutex_lock_forever(&(node->os_mutex));
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_mutex_unlock(bt_mutex_handle_t handle)
{
	bt_mutex_node_t *node = (bt_mutex_node_t *)handle;
	bt_osal_mutex_unlock(&(node->os_mutex));
	return BT_STATUS_SUCCESS;
}

/********************Semaphore********************/
static bt_sem_node_t* bt_os_sem_node_alloc(void)
{
	bt_sem_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_SEM_MAX_COUNT; i++) {
		if (!bt_os_sem_list[i].used) {
			node = &bt_os_sem_list[i];
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);


	return node;
}

static void bt_os_sem_node_free(bt_sem_node_t* node)
{
	node->used = false;
	memset((void*)node, 0x00, sizeof(bt_sem_node_t));
}

bt_sem_handle_t bt_os_sem_create(uint32_t initial_count, uint32_t limit)
{
	bt_sem_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_sem_node_t *node = bt_os_sem_node_alloc();

	if (node) {
		bt_osal_sem_init(&(node->os_sem), initial_count, limit);
		handle = (bt_mutex_handle_t) node;
		node->limit = limit;
	}
	return handle;
}

void bt_os_sem_destroy(bt_sem_handle_t handle)
{
	bt_sem_node_t *node = (bt_sem_node_t *)handle;
	if (node) {
		bt_osal_sem_deinit(&(node->os_sem));
		bt_os_sem_node_free(node);
	}
}

bt_status_t bt_os_sem_take_forever(bt_sem_handle_t handle)
{
	int ret = 0;
	bt_sem_node_t *node = (bt_sem_node_t *)handle;

	ret = bt_osal_sem_take_forever(&(node->os_sem));
	if (ret) {
		BT_LOG_DBG("[BT][OS][sem] take fail:%d", ret);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_sem_take(bt_sem_handle_t handle, int32_t block_time)
{
	int ret = 0;
	bt_sem_node_t *node = (bt_sem_node_t *)handle;
	ret = bt_osal_sem_take(&(node->os_sem), block_time);
	if (ret) {
		BT_LOG_DBG("[BT][OS][sem] take(time:%d) fail:%d", block_time, ret);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_sem_give(bt_sem_handle_t handle)
{
	bt_sem_node_t *node = (bt_sem_node_t *)handle;
	bt_osal_sem_give(&(node->os_sem));
	return BT_STATUS_SUCCESS;
}

uint32_t bt_os_sem_get_count(bt_sem_handle_t handle)
{
	bt_sem_node_t *node = (bt_sem_node_t *)handle;
	return bt_osal_sem_count_get(&(node->os_sem));
}

uint32_t bt_os_sem_get_limit(bt_sem_handle_t handle)
{
	bt_sem_node_t *node = (bt_sem_node_t *)handle;
	return node->limit;
}

/********************FIFO********************/
static bool bt_os_fifo_check_valid_handle(bt_fifo_handle_t handle)
{
	bool ret = false;
	for (uint8_t i = 0; i < BT_OS_FIFO_MAX_COUNT; i++) {
		if ((bt_fifo_handle_t)&bt_os_fifo_list[i] == handle && bt_os_fifo_list[i].used) {
			ret = true;
			break;
		}
	}
	return ret;
}

static bt_fifo_node_t* bt_os_fifo_node_alloc(void)
{
	bt_fifo_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_FIFO_MAX_COUNT; i++) {
		if (!bt_os_fifo_list[i].used) {
			node = &bt_os_fifo_list[i];
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);
	return node;
}

bt_fifo_handle_t bt_os_fifo_create(void)
{
	bt_fifo_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_fifo_node_t *node = bt_os_fifo_node_alloc();

	if (node) {
		bt_osal_fifo_init(&node->os_fifo);
		handle = (bt_fifo_handle_t) node;
	}

	return handle;
}

bt_status_t bt_os_fifo_put(bt_fifo_handle_t handle, void* data)
{
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;

	bt_osal_fifo_put(&(node->os_fifo), data);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_fifo_put_prepend(bt_fifo_handle_t handle, void *data)
{
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	bt_osal_fifo_put_prepend(&(node->os_fifo), data);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_fifo_put_list(bt_fifo_handle_t handle, void *head, void *tail)
{
	int32_t ret = 0;
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	ret = bt_osal_fifo_put_list(&(node->os_fifo), head, tail);
	if (ret) {
		return BT_STATUS_FAIL;
	}
	return BT_STATUS_SUCCESS;
}

void* bt_os_fifo_get(bt_fifo_handle_t handle, uint32_t timeout)
{
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	return bt_osal_fifo_get(&(node->os_fifo), timeout);
}

int32_t bt_os_fifo_queue_cnt_sum(bt_fifo_handle_t handle)
{
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	return bt_osal_fifo_queue_cnt_sum(&(node->os_fifo));
}

bool bt_os_fifo_is_empty(bt_fifo_handle_t handle)
{
	int32_t ret = 0;
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	ret = bt_osal_fifo_is_empty(&(node->os_fifo));
	return ret? 1 : 0;
}

bt_status_t bt_os_fifo_delete(bt_fifo_handle_t handle)
{
	bt_fifo_node_t *node = (bt_fifo_node_t *)handle;
	node->used = false;

	return BT_STATUS_SUCCESS;
}

/********************LIFO********************/
static bt_lifo_node_t* bt_os_lifo_node_alloc(void)
{
	bt_lifo_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_LIFO_MAX_COUNT; i++) {
		if (!bt_os_lifo_list[i].used) {
			node = &bt_os_lifo_list[i];
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);
	return node;
}

bt_lifo_handle_t bt_os_lifo_create(void)
{
	bt_lifo_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_lifo_node_t *node = bt_os_lifo_node_alloc();

	if (node) {
		bt_osal_lifo_init(&node->os_lifo);
		handle = (bt_lifo_handle_t) node;
	}
	return handle;
}

bt_status_t bt_os_lifo_put(bt_lifo_handle_t handle, void* data)
{
	bt_lifo_node_t *node = (bt_lifo_node_t *)handle;

	bt_osal_lifo_put(&(node->os_lifo), data);
	return BT_STATUS_SUCCESS;
}

void* bt_os_lifo_get(bt_lifo_handle_t handle, uint32_t timeout)
{
	bt_lifo_node_t *node = (bt_lifo_node_t *)handle;
	void* data = bt_osal_lifo_get(&(node->os_lifo), timeout);
	return data;
}

/********************Singal********************/
static bool bt_os_signal_check_valid_handle(bt_signal_handle_t handle)
{
	bool ret = false;
	for (uint8_t i = 0; i < BT_OS_SIGNAL_MAX_COUNT; i++) {
		if ((bt_signal_handle_t)&bt_os_signal_list[i] == handle && bt_os_signal_list[i].used) {
			ret = true;
			break;
		}
	}
	return ret;
}

static bt_signal_node_t* bt_os_signal_node_alloc(void)
{
	bt_signal_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_SIGNAL_MAX_COUNT; i++) {
		if (!bt_os_signal_list[i].used) {
			node = &bt_os_signal_list[i];
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);
	return node;
}

bt_signal_handle_t bt_os_signal_create(void)
{
	bt_signal_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_signal_node_t *node = bt_os_signal_node_alloc();

	if (node) {
		bt_osal_signal_init(&node->os_signal);
		handle = (bt_signal_handle_t) node;
	}
	return handle;
}

bt_status_t bt_os_signal_reset(bt_signal_handle_t handle)
{
	bt_signal_node_t *node = (bt_signal_node_t *)handle;

	bt_osal_signal_reset(&(node->os_signal));
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_signal_raise(bt_signal_handle_t handle)
{
	bt_signal_node_t *node = (bt_signal_node_t *)handle;
	bt_osal_signal_raise_success(&(node->os_signal));
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_signal_set_signaled(bt_signal_handle_t handle, uint32_t signaled)
{
	bt_signal_node_t *node = (bt_signal_node_t *)handle;
	bt_osal_signal_set_signaled(&(node->os_signal), signaled);
	return BT_STATUS_SUCCESS;
}

/********************Events********************/
static bt_event_node_t* bt_os_event_node_alloc(void)
{
	bt_event_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_EVENT_MAX_COUNT; i++) {
		if (!bt_os_event_list[i].os_event) {
			bt_os_event_list[i].os_event = &bt_osal_events[i];
			node = &bt_os_event_list[i];
			break;
		}
	}

	BT_ASSERT(node);
	return node;
}

#if 0
static void bt_os_event_node_free(bt_event_node_t* node)
{
	BT_ASSERT(node && node->os_event);

	bt_mem_set((void*)node->os_event, 0x00, sizeof(bt_osal_event_t));
	node->os_event = NULL;
}
#endif

bt_event_handle_t bt_os_event_create(void)
{
	bt_event_handle_t event_handle = BT_OS_INVALID_HANDLE;
	bt_event_node_t *event_node = bt_os_event_node_alloc();

	event_handle = (bt_event_handle_t) event_node;

	return event_handle;
}

bt_status_t bt_os_event_multi_create(bt_event_handle_t handle_out[], uint8_t count)
{
	uint8_t idx = 0;
	for (idx = 0; idx < count; idx++) {
		bt_event_node_t *event_node = bt_os_event_node_alloc();
		handle_out[idx] = (bt_event_handle_t) event_node;
	}

	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_event_set_obj(bt_event_handle_t handle, bt_os_event_type_t type, uint32_t obj_handle)
{
	bt_event_node_t *event_node = (bt_event_node_t *)handle;
	BT_ASSERT(event_node);

	if (type == BT_OS_EVENT_TYPE_SIGNAL) {
		if (bt_os_signal_check_valid_handle(obj_handle)) {
			bt_signal_node_t *signal_node = (bt_signal_node_t *)obj_handle;
			bt_osal_event_notify_init(event_node->os_event, BT_OSAL_EVENT_TYPE_SIGNAL, (void*)&signal_node->os_signal);
		}
	} else if (type == BT_OS_EVENT_TYPE_FIFO) {
		if (bt_os_fifo_check_valid_handle(obj_handle)) {
			bt_fifo_node_t *fifo_node = (bt_fifo_node_t *)obj_handle;
			bt_osal_event_notify_init(event_node->os_event, BT_OSAL_EVENT_TYPE_FIFO_DATA_AVAILABLE, (void*)&fifo_node->os_fifo);
		}
	} else {
		BT_ASSERT(0);
	}

	event_node->obj_handle = obj_handle;

	return BT_STATUS_SUCCESS;
}

uint32_t bt_os_event_get_obj(bt_event_handle_t handle)
{
	bt_event_node_t *node = (bt_event_node_t *)handle;
	return node->obj_handle;
}

bt_status_t bt_os_event_wait(bt_event_handle_t handle[], uint32_t num_events)
{
	bt_event_node_t *node = (bt_event_node_t *)handle[0];
	bt_osal_wait_event_forever(node->os_event, num_events);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_event_set_user_data(bt_event_handle_t handle, uint8_t user_data)
{
	bt_event_node_t *node = (bt_event_node_t *)handle;
	bt_osal_event_set_tag(node->os_event, user_data);
	return BT_STATUS_SUCCESS;
}

uint8_t bt_os_event_get_user_data(bt_event_handle_t handle)
{
	bt_event_node_t *node = (bt_event_node_t *)handle;
	return bt_osal_event_get_tag(node->os_event);
}

bt_os_event_state_t bt_os_event_get_state(bt_event_handle_t handle)
{
	bt_event_node_t *node = (bt_event_node_t *)handle;
	bt_osal_event_state_t state = bt_osal_event_get_state(node->os_event);
	switch (state) {
	case BT_OSAL_POLL_STATE_NOT_READY:
		return BT_OS_EVENT_STATE_NOT_READY;
	case BT_OSAL_POLL_STATE_SIGNALED:
		return BT_OS_EVENT_STATE_SIGNALED;
	case BT_OSAL_POLL_STATE_FIFO_DATA_AVAILABLE:
		return BT_OS_EVENT_STATE_FIFO_DATA_AVAILABLE;

	default:
		break;
	}

	return BT_OS_EVENT_STATE_INVALID;
}

/********************Message Queue********************/
static bt_msgq_node_t* bt_os_msgq_node_alloc(void)
{
	bt_msgq_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_MSGQ_MAX_COUNT; i++) {
		if (!bt_os_msgq_list[i].used) {
			node = &bt_os_msgq_list[i];
			node->used = true;
			break;
		}
	}
	BT_ASSERT(node);
	return node;
}

static void bt_os_msgq_node_free(bt_msgq_node_t* node)
{
	BT_ASSERT(node);

	bt_mem_set((void*)&(node->os_msgq), 0x00, sizeof(bt_msgq_node_t));
	node->used = false;
}

bt_msgq_handle_t bt_os_msg_queue_create(uint8_t *buffer, uint16_t msg_len, uint32_t msgs_num)
{
	bt_msgq_handle_t handle = BT_OS_INVALID_HANDLE;
	bt_msgq_node_t *node = bt_os_msgq_node_alloc();

	if (node) {
		bt_osal_msgq_init(&(node->os_msgq), buffer, msg_len, msgs_num);
		handle = (bt_msgq_handle_t) node;
	}

	return handle;
}

bt_msgq_handle_t bt_os_msg_queue_delete(bt_msgq_handle_t handle)
{
	bt_msgq_node_t *node = (bt_msgq_node_t *)handle;
	bt_osal_msgq_cleanup(&(node->os_msgq));
	bt_os_msgq_node_free(node);
	return handle;
}

bt_status_t bt_os_msg_send(bt_msgq_handle_t handle, const void *msg, int32_t timeout)
{
	bt_msgq_node_t *node = (bt_msgq_node_t *)handle;
	bt_status_t result = BT_STATUS_SUCCESS;

	int32_t ret = bt_osal_msgq_put(&(node->os_msgq), msg, timeout);

	if (ret != 0) {
		result = BT_STATUS_FAIL;
		BT_LOG_WRN("[BT][OS] msg send fail, %d", ret);
	}

	return result;
}

bt_status_t bt_os_msg_receive(bt_msgq_handle_t handle, void *msg, int32_t timeout)
{
	bt_msgq_node_t *node = (bt_msgq_node_t *)handle;
	bt_status_t result = BT_STATUS_SUCCESS;

	int32_t ret = bt_osal_msgq_get(&(node->os_msgq), msg, timeout);

	if (ret != 0) {
		result = BT_STATUS_FAIL;
		BT_LOG_WRN("[BT][OS] msg receive fail, %d", ret);
	}

	return result;
}

/********************work********************/
static bt_work_node_t* bt_os_work_alloc_node(void)
{
	bt_work_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_WORK_MAX_COUNT; i++) {
		if (!bt_os_work_list[i].used) {
			node = &bt_os_work_list[i];
			break;
		}
	}

	BT_ASSERT(node);

	return node;
}

static void bt_os_work_free_node(bt_work_node_t* node)
{
	uint8_t i = 0;

	for (; i < BT_OS_WORK_MAX_COUNT; i++) {
		if (bt_os_work_list[i].used && node == &bt_os_work_list[i]) {
			break;
		}
	}

	BT_ASSERT(i < BT_OS_WORK_MAX_COUNT);

	bt_mem_set((void*)node, 0x00, sizeof(bt_work_node_t));
}

static bt_work_node_t* bt_os_work_find_node(bt_osal_work_t *work)
{
	bt_work_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_WORK_MAX_COUNT; i++) {
		if (bt_os_work_list[i].used && work == &bt_os_work_list[i].os_work) {
			node = &bt_os_work_list[i];
			break;
		}
	}
	BT_ASSERT(node);

	return node;
}

static void bt_os_work_callback(bt_osal_work_t *work)
{
	bt_work_node_t* node = bt_os_work_find_node(work);
	bt_work_handle_t handle = (bt_work_handle_t)node;
	node->cb(handle);
}

bt_work_handle_t bt_os_work_create(bt_work_callback_t callback)
{
	bt_work_node_t *work_node = bt_os_work_alloc_node();
	BT_ASSERT(callback);
	if (work_node) {
		work_node->cb = callback;
		work_node->used = true;
		bt_osal_work_init(&work_node->os_work, bt_os_work_callback);
	}

	return (bt_work_handle_t) work_node;
}

bt_status_t bt_os_work_delete(bt_work_handle_t handle)
{
	BT_ASSERT(handle);

	bt_work_node_t *work_node = (bt_work_node_t *)handle;
	if (bt_os_work_is_pending(handle)) {
		os_work_cancel(&work_node->os_work);
		BT_LOG_INF("[BT][OS]work cancel cb [&%x] hdl:%x", work_node->cb, handle);
	}
	bt_os_work_free_node(work_node);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_work_submit(bt_work_handle_t handle)
{
	BT_ASSERT(handle);
	int ret = 0;

	bt_work_node_t *work_node = (bt_work_node_t *)handle;
	ret = bt_osal_work_submit(&work_node->os_work);
	if (ret) {
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}

bool bt_os_work_is_pending(bt_work_handle_t handle)
{
	BT_ASSERT(handle);

	bt_work_node_t *work_node = (bt_work_node_t *)handle;
	return bt_osal_work_is_pending(&work_node->os_work);
}

bt_status_t bt_os_work_set_user_data(bt_work_handle_t handle, uint32_t data)
{
	BT_ASSERT(handle);

	bt_work_node_t *work_node = (bt_work_node_t *)handle;
	work_node->user_data = data;
	return BT_STATUS_SUCCESS;
}

uint32_t bt_os_work_get_user_data(bt_work_handle_t handle)
{
	BT_ASSERT(handle);

	bt_work_node_t *work_node = (bt_work_node_t *)handle;
	return work_node->user_data;
}

#ifdef CONFIG_BT_WORK_QUEUE
static bt_work_q_node_t* bt_os_work_q_alloc_node(void)
{
	bt_work_q_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_WORK_Q_MAX_COUNT; i++) {
		if (!bt_os_work_q_list[i].used) {
			node = &bt_os_work_q_list[i];
			break;
		}
	}

	BT_ASSERT(node);

	return node;
}
#endif /*CONFIG_BT_WORK_QUEUE*/

bt_work_q_handle_t bt_os_work_q_create(uint8_t *stack, uint32_t stack_size, int32_t prio)
{
	bt_work_q_node_t *work_q_node = NULL;

#ifdef CONFIG_BT_WORK_QUEUE
	work_q_node = bt_os_work_q_alloc_node();
	BT_ASSERT(stack);
	bt_osal_work_q_start(&work_q_node->os_work_q, stack, stack_size, prio);
#endif /*CONFIG_BT_WORK_QUEUE*/

	return (bt_work_q_handle_t) work_q_node;
}

bool bt_os_work_q_is_current_thread(void)
{
	return bt_osal_work_q_is_current_thread();
}

static bt_work_delayable_node_t* bt_os_delayed_work_alloc_node(void)
{
	bt_work_delayable_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_WORK_DELAYABLE_COUNT; i++) {
		if (!bt_os_work_delayable_list[i].used) {
			node = &bt_os_work_delayable_list[i];
			//bt_mem_set((void*)node, 0x00, sizeof(bt_work_delayable_node_t));
			node->used = true;
			break;
		}
	}

	BT_ASSERT(node);
	return node;
}

static void bt_os_delayed_work_free_node(bt_work_delayable_node_t* node)
{
	uint8_t i = 0;

	for (; i < BT_OS_WORK_DELAYABLE_COUNT; i++) {
		if (bt_os_work_delayable_list[i].used && node == &bt_os_work_delayable_list[i]) {
			node->used = false;
			node->cb = NULL;
			node->user_data = 0;
			break;
		}
	}

	BT_ASSERT(i < BT_OS_WORK_DELAYABLE_COUNT);
}

static bt_work_delayable_node_t* bt_os_delayed_work_find_node(bt_osal_work_t *work)
{
	bt_work_delayable_node_t* node = NULL;

	for (uint8_t i = 0; i < BT_OS_WORK_DELAYABLE_COUNT; i++) {
		if (bt_os_work_delayable_list[i].used &&
			work == bt_osal_delayed_work_get_work(&bt_os_work_delayable_list[i].os_work_delayable)) {
			node = &bt_os_work_delayable_list[i];
			break;
		}
	}
	BT_ASSERT_MSG(node, "Not Find : %x", (uint32_t)work);

	return node;
}

static void bt_os_delayed_work_callback(bt_osal_work_t *work)
{
	bt_work_delayable_node_t* node = bt_os_delayed_work_find_node(work);
	bt_delayed_work_handle_t handle = (bt_delayed_work_handle_t)node;
	node->cb(handle);
}

bt_delayed_work_handle_t bt_os_delayed_work_create(bt_delayed_work_callback_t callback)
{
	int32_t prio = bt_os_thread_set_negative_prio();
	bt_work_delayable_node_t *work_node = bt_os_delayed_work_alloc_node();
	BT_ASSERT(callback);
	if (work_node) {
		BT_LOG_INF("node: %x cb: [&%x]",(uint32_t)work_node, (uint32_t)callback);
		work_node->cb = callback;
		bt_osal_delayed_work_init(&work_node->os_work_delayable, bt_os_delayed_work_callback);
	}
	bt_os_thread_revert_prio(prio);
	return (bt_delayed_work_handle_t) work_node;
}

bt_status_t bt_os_delayed_work_delete(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);

	int32_t prio = bt_os_thread_set_negative_prio();
	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (bt_os_delayed_work_is_pending(handle)) {
		BT_LOG_INF("cancel %x, cb: [&%x]", (uint32_t)handle, (uint32_t)work_node->cb);
		bt_os_delayed_work_cancel(handle);
	}
	BT_LOG_INF("delete: %x, cb: [&%x]", (uint32_t)handle, (uint32_t)work_node->cb);
	bt_os_delayed_work_free_node(work_node);
	bt_os_thread_revert_prio(prio);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_delayed_work_submit(bt_delayed_work_handle_t handle, uint32_t delay)
{
	int ret = 0;

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node || !work_node->used) {
		BT_LOG_WRN("No used: %x", (uint32_t)work_node);
		return BT_STATUS_INVALID_PARAM;
	}

	BT_LOG_INF("submit: %x, cb: [&%x]", (uint32_t)handle, (uint32_t)work_node->cb);
	int32_t prio = bt_os_thread_set_negative_prio();

	ret = bt_osal_delayed_work_submit(&work_node->os_work_delayable, delay);
	if (ret) {
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_FAIL;
	}

	bt_os_thread_revert_prio(prio);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_delayed_work_submit_to_queue(bt_work_q_handle_t work_q, bt_delayed_work_handle_t work, uint32_t delay)
{
	BT_ASSERT(work_q);
	BT_ASSERT(work);
	int ret = 0;

	int32_t prio = bt_os_thread_set_negative_prio();
	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)work;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}

	bt_work_q_node_t *work_q_node = (bt_work_q_node_t *)work_q;
	ret = bt_osal_delayed_work_submit_to_queue(&work_q_node->os_work_q, &work_node->os_work_delayable, delay);
	if (ret) {
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_FAIL;
	}

	bt_os_thread_revert_prio(prio);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_delayed_work_cancel(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);

	int32_t prio = bt_os_thread_set_negative_prio();
	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}

	bt_osal_delayed_work_cancel(&work_node->os_work_delayable);
	bt_os_thread_revert_prio(prio);
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_os_delayed_work_cancel_sync(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);

	int32_t prio = bt_os_thread_set_negative_prio();
	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}
	bt_osal_delayed_work_cancel_sync(&work_node->os_work_delayable);

	bt_os_thread_revert_prio(prio);

	return BT_STATUS_SUCCESS;
}

int32_t bt_os_delayed_work_get_remaining(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);
	int32_t rem = 0;
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return 0;
	}
	rem = bt_osal_delayed_work_remaining_get(&work_node->os_work_delayable);
	bt_os_thread_revert_prio(prio);
	return rem;
}

bool bt_os_delayed_work_is_pending(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);
	bool pending = false;
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}
	pending = bt_osal_delayed_work_is_pending(&work_node->os_work_delayable);
	bt_os_thread_revert_prio(prio);

	return pending;
}

bool bt_os_delayed_work_pending_queued(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);
	bool pending = false;
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}
	pending = bt_osal_delayed_work_pending_queued(&work_node->os_work_delayable);
	bt_os_thread_revert_prio(prio);

	return pending;
}

bool bt_os_delayed_work_pending_delayed(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);
	bool pending = false;
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}
	pending = bt_osal_delayed_work_pending_delayed(&work_node->os_work_delayable);

	bt_os_thread_revert_prio(prio);
	return pending;
}

bt_status_t bt_os_delayed_work_set_user_data(bt_delayed_work_handle_t handle, uint32_t data)
{
	BT_ASSERT(handle);
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return BT_STATUS_INVALID_PARAM;
	}

	work_node->user_data = data;
	bt_os_thread_revert_prio(prio);

	return BT_STATUS_SUCCESS;
}

uint32_t bt_os_delayed_work_get_user_data(bt_delayed_work_handle_t handle)
{
	BT_ASSERT(handle);
	uint32_t user_data = 0;
	int32_t prio = bt_os_thread_set_negative_prio();

	bt_work_delayable_node_t *work_node = (bt_work_delayable_node_t *)handle;
	if (!work_node->used) {
		BT_LOG_ERR("No used: %x, cb: [&%x]", (uint32_t)work_node, work_node->cb);
		bt_os_thread_revert_prio(prio);
		return 0;
	}
	user_data = work_node->user_data;
	bt_os_thread_revert_prio(prio);

	return user_data;
}

/********************Clocks********************/
uint32_t bt_os_get_hw_clock(void)
{
	return bt_osal_get_hw_clock();
}

uint32_t bt_os_get_system_uptime(void)
{
	return bt_osal_get_system_uptime();
}

uint32_t bt_os_get_hw_clock_frequency(void)
{
	return bt_osal_get_hw_clock_frequency();
}

int64_t bt_os_get_clock_tick(void)
{
	return bt_osal_get_clock_tick();
}

uint64_t bt_os_clock_timeout_end_calc(uint32_t timeout_ticks)
{
	return bt_osal_clock_timeout_end_calc(timeout_ticks);
}

uint32_t bt_os_timeout_ms_to_ticks(uint32_t timeout_ms)
{
	return bt_osal_timeout_ms_to_ticks(timeout_ms);
}

static bt_mem_slab_node_t* bt_os_mem_slab_node_alloc()
{
	bt_mem_slab_node_t* node = NULL;
	for (uint32_t i = 0; i <  BT_OS_MEM_SLAB_MAX_COUNT; i++){
		if (!bt_os_mem_slab_list[i].used) {
			bt_os_mem_slab_list[i].used = true;
			node = &bt_os_mem_slab_list[i];
			break;
		}
	}
	BT_ASSERT(node);
	return node;
}

static void bt_os_mem_slab_node_free(bt_mem_slab_node_t* node)
{
	if (node) {
		node->used = false;
	}
}

bt_mem_slab_handle_t bt_os_mem_slab_create(uint8_t* buffer, uint32_t block_size, uint32_t num_blocks)
{
	bt_mem_slab_node_t* node = bt_os_mem_slab_node_alloc();
	if (node) {
		int ret = bt_osal_mem_slab_init(&node->slab, buffer, block_size, num_blocks);
		if (ret) {
			BT_LOG_ERR("init mem slab failed: %d", ret);
			bt_os_mem_slab_node_free(node);
			return 0;
		}
	}
	return (bt_mem_slab_handle_t)node;
}

bt_status_t bt_os_mem_slab_delete(bt_mem_slab_handle_t slab)
{
	bt_mem_slab_node_t* node = (bt_mem_slab_node_t*) slab;
	if (node) {
		bt_os_mem_slab_node_free(node);
	}
	return BT_STATUS_SUCCESS;
}

void* bt_os_mem_slab_alloc(bt_mem_slab_handle_t slab, uint32_t timeout_ms)
{
	void* buff = NULL;
	bt_mem_slab_node_t* node = (bt_mem_slab_node_t*) slab;
	if (node) {
		int ret = bt_osal_mem_slab_alloc(&node->slab, &buff, timeout_ms);
		if (ret) {
			BT_LOG_ERR("Alloc Slab Failed: %d", ret);
			return NULL;
		}
	}
	return buff;
}

bt_status_t bt_os_mem_slab_free(bt_mem_slab_handle_t slab, void* mem)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	bt_mem_slab_node_t* node = (bt_mem_slab_node_t*) slab;
	if (node) {
		bt_osal_mem_slab_free(&node->slab, mem);
	} else {
		ret = BT_STATUS_INVALID_PARAM;
	}
	return ret;
}

uint32_t bt_os_mem_slab_get_free_num(bt_mem_slab_handle_t slab)
{
	bt_mem_slab_node_t* node = (bt_mem_slab_node_t*) slab;
	if (node) {
		return bt_osal_mem_slab_get_free_num(&node->slab);
	}
	return 0;
}

uint32_t bt_os_mem_slab_get_used_num(bt_mem_slab_handle_t slab)
{
	bt_mem_slab_node_t* node = (bt_mem_slab_node_t*) slab;
	if (node) {
		return bt_osal_mem_slab_get_used_num(&node->slab);
	}
	return 0;
}

/********************Others*********************/
bool bt_os_is_in_isr(void)
{
	return bt_osal_is_in_isr();
}

int32_t bt_os_irq_lock(void)
{
	return bt_osal_irq_lock();
}

void bt_os_irq_unlock(uint32_t key)
{
	bt_osal_irq_unlock(key);
}

/********************Initialize********************/
void bt_os_init(void)
{
	BT_LOG_INF("[BTOS] Init.");

	bt_mem_set((void*)&bt_os_thread_list, 0x00, sizeof(bt_thread_node_t)*BT_OS_THREAD_MAX_COUNT);
	bt_mem_set((void*)&bt_os_mutex_list, 0x00, sizeof(bt_mutex_node_t)*BT_OS_MUTEX_MAX_COUNT);
	bt_mem_set((void*)&bt_os_sem_list, 0x00, sizeof(bt_sem_node_t)*BT_OS_SEM_MAX_COUNT);
	bt_mem_set((void*)&bt_os_fifo_list, 0x00, sizeof(bt_fifo_node_t)*BT_OS_FIFO_MAX_COUNT);
	bt_mem_set((void*)&bt_os_lifo_list, 0x00, sizeof(bt_lifo_node_t)*BT_OS_LIFO_MAX_COUNT);
	bt_mem_set((void*)&bt_os_signal_list, 0x00, sizeof(bt_signal_node_t)*BT_OS_SIGNAL_MAX_COUNT);
	bt_mem_set((void*)&bt_os_event_list, 0x00, sizeof(bt_event_node_t)*BT_OS_EVENT_MAX_COUNT);
	bt_mem_set((void*)&bt_osal_events, 0x00, sizeof(bt_osal_event_t)*BT_OS_EVENT_MAX_COUNT);
	bt_mem_set((void*)&bt_os_msgq_list, 0x00, sizeof(bt_osal_msgq_t)*BT_OS_MSGQ_MAX_COUNT);
	bt_mem_set((void*)&bt_os_mem_slab_list, 0x00, sizeof(bt_mem_slab_node_t)*BT_OS_MEM_SLAB_MAX_COUNT);
	bt_mem_set((void*)&bt_os_work_list, 0x00, sizeof(bt_work_node_t)*BT_OS_WORK_MAX_COUNT);
	bt_mem_set((void*)&bt_os_work_delayable_list, 0x00, sizeof(bt_work_delayable_node_t)*BT_OS_WORK_DELAYABLE_COUNT);
#ifdef CONFIG_BT_WORK_QUEUE
	bt_mem_set((void*)&bt_os_work_q_list, 0x00, sizeof(bt_work_q_node_t)*BT_OS_WORK_Q_MAX_COUNT);
#endif /*CONFIG_BT_WORK_QUEUE*/
	return;
}

