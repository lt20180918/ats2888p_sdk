/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Kernel thread timer support
 *
 * This module provides thread timer support.
 */

#include <zephyr/kernel.h>
#include <zephyr/kernel_structs.h>
#include <thread_timer.h>
#include <string.h>
#include <mem_manager.h>
#include <os_common_api.h>

#define TIMER_INITED (uint32_t)0x1F2E3C4B

static sys_dlist_t thread_timer_array[32] = {0};
static os_tid_t thread_map[32] = {0};

#undef THREAD_TIMER_DEBUG
//#define CONFIG_THREAD_TIMER_DEBUG
//#define THREAD_TIMER_DEBUG

#ifdef THREAD_TIMER_DEBUG
#include <zephyr/sys/printk.h>
#define TT_DEBUG(fmt, ...) printk("[%d] thread %p: " fmt, k_uptime_get_32(), \
				(void *)_current, ##__VA_ARGS__)
#else
#define TT_DEBUG(fmt, ...)
#endif

#define compare_time(a, b) ((int)((u32_t)(a) - (u32_t)(b)))

#ifdef CONFIG_THREAD_TIMER_DEBUG
static void _dump_thread_timer(struct thread_timer *ttimer)
{
	printk("timer %p, prev: %p, next: %p\n",
		ttimer, ttimer->node.prev, ttimer->node.next);

	printk("\tthread: %p, period %d ms, delay %d ms\n",
		_current, ttimer->period, ttimer->duration);

	printk("\texpiry_time: %u, expiry_fn: %p, arg %p\n\n",
		ttimer->expiry_time,
		ttimer->expiry_fn, ttimer->expiry_fn_arg);
}

void _dump_thread_timer_q(sys_dlist_t *cur_ttimer_q)
{
	sys_dlist_t *thread_timer_q = cur_ttimer_q;
	struct thread_timer *ttimer;

	printk("thread: %p, thread_timer_q: %p, head: %p, tail: %p\n",
		_current, thread_timer_q, thread_timer_q->head,
		thread_timer_q->tail);

	SYS_DLIST_FOR_EACH_CONTAINER(thread_timer_q, ttimer, node) {
		_dump_thread_timer(ttimer);
	}
}
#endif

static int _thread_timer_find_location(void)
{
	int location = -1;
	for(int loop = 0; loop < 32; loop++){
		if(_current == thread_map[loop]){
			location = loop;
			break;
		}
	}
	return location;
}

/* 将指定的thread timer从当前线程中剔除 */
static void _thread_timer_remove(sys_dlist_t *cur_ttimer_q, struct thread_timer *ttimer)
{
	struct thread_timer *in_q, *next;

	SYS_DLIST_FOR_EACH_CONTAINER_SAFE(cur_ttimer_q, in_q, next, node) {
		if (ttimer == in_q) {
			sys_dlist_remove(&in_q->node);
			return;
		}
	}
}

static void _thread_timer_insert(sys_dlist_t *cur_ttimer_q, struct thread_timer *ttimer)
{
	sys_dlist_t *thread_timer_q = cur_ttimer_q;
	struct thread_timer *in_q;

	SYS_DLIST_FOR_EACH_CONTAINER(thread_timer_q, in_q, node) {
		if (compare_time(ttimer->expiry_time, in_q->expiry_time) < 0) {
			sys_dlist_insert(&in_q->node, &ttimer->node);
			return;
		}
	}

	sys_dlist_append(thread_timer_q, &ttimer->node);
}

void thread_timer_init(struct thread_timer *ttimer, thread_timer_expiry_t expiry_fn, void *expiry_fn_arg)
{
	__ASSERT(ttimer != NULL, "");

	if (!ttimer) {
		return;
	}

	//TT_DEBUG
	SYS_LOG_INF("%p: func %p, arg 0x%p, tid %p", ttimer,
		expiry_fn, expiry_fn_arg, _current);

	int location = _thread_timer_find_location();

	/* remove thread timer if already submited */
	if(location != -1)
		_thread_timer_remove(&thread_timer_array[location], ttimer);

	memset(ttimer, 0, sizeof(struct thread_timer));
	ttimer->expiry_fn = expiry_fn;
	ttimer->expiry_fn_arg = expiry_fn_arg;
	sys_dlist_init(&ttimer->node);
	ttimer->inited = TIMER_INITED;
}

/* thread timer start */
void thread_timer_start(struct thread_timer *ttimer, s32_t duration, s32_t period)
{
	u32_t cur_time;

	if (!ttimer || TIMER_INITED != ttimer->inited) {
		printk("thread_timer_start: thread_timer_did_not_init\n");
		if(ttimer != NULL) {
			printk("ttimer->inited: %d\n",ttimer->inited);
		}
		return;
	}

	__ASSERT((ttimer != NULL) && (ttimer->expiry_fn != NULL), "");

	os_sched_lock();
	//find the location corresponds to tid
	int location = _thread_timer_find_location();

	if(-1 == location)
	{
		for(int loop = 0; loop < 32; loop++)
		{
			if(thread_map[loop] == NULL)
			{
				location = loop;
				thread_map[location] = _current;
				sys_dlist_init(&thread_timer_array[location]);
				break;
			}
		}
		if(-1 == location)
		{
			SYS_LOG_ERR("thread num expire 32\n");
			os_sched_unlock();
			return;
		}
	}
	else
		_thread_timer_remove(&thread_timer_array[location], ttimer);

	cur_time = k_uptime_get_32();
	ttimer->expiry_time = cur_time + duration;
	ttimer->period = period;
	ttimer->duration = duration;

	TT_DEBUG("timer %p: start duration %d period %d, expiry_time %d\n",
		ttimer, duration, period, ttimer->expiry_time);

	_thread_timer_insert(&thread_timer_array[location], ttimer);
	os_sched_unlock();
}

void thread_timer_stop(struct thread_timer *ttimer)
{
	__ASSERT(ttimer != NULL, "");

	TT_DEBUG("timer %p: stop\n", ttimer);

	os_sched_lock();
	int location = _thread_timer_find_location();

	if(-1 == location)
	{
		TT_DEBUG("thread_timer_did_not_init\n");
		os_sched_unlock();
		return;
	}
	_thread_timer_remove(&thread_timer_array[location], ttimer);
	/*if there is no thread_timer at all in the thread，free the occupied array index*/
	if(sys_dlist_is_empty(&thread_timer_array[location]))
	{
		thread_map[location] = NULL;
	}
	TT_DEBUG("thread_map[%d]: %p\n", location, thread_map[location]);
	os_sched_unlock();
}

void thread_timer_free_thread(void)
{
	os_sched_lock();

	int location = _thread_timer_find_location();
	if(-1 == location)
	{
		TT_DEBUG("no thread timer exists on this thread\n");
		os_sched_unlock();
		return;
	}
	thread_map[location] = NULL;
	sys_dlist_init(&thread_timer_array[location]);

	os_sched_unlock();
}

bool thread_timer_is_running(struct thread_timer *ttimer)
{
	int location = _thread_timer_find_location();
	if(-1 == location)
		return false;

	struct thread_timer *in_q;

	__ASSERT(ttimer != NULL, "");

	SYS_DLIST_FOR_EACH_CONTAINER(&thread_timer_array[location], in_q, node) {
		if (ttimer == in_q)
			return true;
	}
	return false;
}

int thread_timer_next_timeout(void)
{
	int location = _thread_timer_find_location();
	if(-1 == location)
		return -1;

	struct thread_timer *ttimer;
	int timeout;

	ttimer = SYS_DLIST_PEEK_HEAD_CONTAINER(&thread_timer_array[location], ttimer, node);
	if (ttimer) {
		timeout = (int)((u32_t)ttimer->expiry_time - k_uptime_get_32());
		return (timeout < 0) ? 0 : timeout;
	}

	return -1;
}

void thread_timer_handle_expired(void)
{
	struct thread_timer *ttimer, *next;
	u32_t cur_time;
	int location = _thread_timer_find_location();
	if(-1 == location)
		return;

	cur_time = k_uptime_get_32();

	SYS_DLIST_FOR_EACH_CONTAINER_SAFE(&thread_timer_array[location], ttimer, next, node) {
		if (compare_time(ttimer->expiry_time, cur_time) > 0) {
			/* no expired thread timer */
			return;
		}

		/* remove this expiry thread timer */
		sys_dlist_remove(&ttimer->node);

		if (ttimer->expiry_fn) {
			/* resubmit this thread timer if it is a period timer */
			if (ttimer->period != 0) {
				thread_timer_start(ttimer, ttimer->period, ttimer->period);
			}

			TT_DEBUG("timer %p: call %p\n", ttimer, ttimer->expiry_fn);

			/* invoke thread timer expiry function */
			ttimer->expiry_fn(ttimer, ttimer->expiry_fn_arg);
		}
	}
}
