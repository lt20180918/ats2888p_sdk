/** @file bt osal_timer.c
 * @brief Bluetooth base function.
 *
 * Copyright (c) 2023 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdlib.h>
#include <stdio.h>
#include "bt_manager_timer.h"
#include <os_common_api.h>
#include <bt_manager_mem.h>
#include <list.h>

typedef struct k_work_delayable bt_manager_work_delayable_t;
typedef struct k_work			bt_manager_work_t;
typedef struct k_work_q 		bt_manager_work_q_t;

#define bt_manager_delayed_work_init(dwork, handler) k_work_init_delayable(dwork, handler)

enum OSAL_TIMER_STATE
{
    OSAL_TIMER_STATE_CREATED = 0,
    OSAL_TIMER_STATE_RUNNING,
    OSAL_TIMER_STATE_STOPPED,
    OSAL_TIMER_STATE_DELETED,
};

typedef struct{
	struct list_head  node;
	bt_manager_timer_proc_t timer_proc;
	void* param;
	uint32_t interval_ms;
    uint32_t last_time_ms;
	uint32_t period_ms;

    uint32_t delay_proc:1;
    uint32_t state :2;
}osal_timer_t;

typedef struct{
	bt_manager_work_delayable_t work;
	struct list_head  timer_list;
    uint32_t exit :1;
}osal_timer_context_t;

static osal_timer_context_t osal_ctx;
static uint8_t _already_init = 0;

static inline int bt_manager_delayed_work_submit(bt_manager_work_delayable_t *dwork, int32_t delay)
{
	return os_low_prio_work_schedule(dwork, delay);
}

static inline int bt_manager_delayed_work_cancel(bt_manager_work_delayable_t *dwork)
{
	struct k_work_sync work_sync;
	k_work_cancel_delayable_sync(dwork, &work_sync);
	//k_work_cancel_delayable(dwork)
	return 0;
}


static inline int32_t bt_manager_delayed_work_remaining_get(bt_manager_work_delayable_t *dwork)
{
	k_ticks_t rem = k_work_delayable_remaining_get(dwork);

	/* Probably should be ceil32, but was floor32 */
	return k_ticks_to_ms_floor32(rem);
}

static osal_timer_context_t* get_osal_ctx(void)
{
	return &osal_ctx;
}

static uint32_t get_diff_time(uint32_t end_time, uint32_t begin_time)
{
    uint32_t  diff_time;

    if (end_time >= begin_time)
    {
        diff_time = (end_time - begin_time);
    }
    else
    {
        diff_time = ((uint32_t)-1 - begin_time + end_time + 1);
    }

    return diff_time;
}

static bool _timer_proc(osal_timer_t* timer, uint32_t curr_time_ms)
{
    if (timer->state != OSAL_TIMER_STATE_RUNNING)
    {
        return false;
    }

    if (get_diff_time(curr_time_ms, timer->last_time_ms) < timer->interval_ms)
    {
        return false;
    }

    timer->last_time_ms = curr_time_ms;

    if (timer->period_ms != 0)
    {
        timer->interval_ms = timer->period_ms;
    }
    else
    {
        timer->state = OSAL_TIMER_STATE_STOPPED;
    }

    /* 自动删除延迟处理定时器
     */
    if (timer->delay_proc)
    {
        timer->state = OSAL_TIMER_STATE_DELETED;
    }

    timer->timer_proc(timer->param, (uint32_t)timer);

    return true;
}


/* 定时器处理例程
 * 返回当前时间
 */
static uint32_t _timer_routine(osal_timer_context_t* ctx)
{
	osal_timer_t* timer;
	osal_timer_t* next;

	uint32_t	curr_time_ms = os_uptime_get_32();

    list_for_each_entry_safe(timer, next, &ctx->timer_list, node)
    {
        if (ctx->exit == 1)
        {
            break;
        }

        if (!_timer_proc(timer, curr_time_ms))
        {
            continue;
        }

        curr_time_ms = os_uptime_get_32();
    }
    return curr_time_ms;
}

static void timer_routine(bt_manager_work_t *work)
{
	osal_timer_context_t* ctx =  CONTAINER_OF((bt_manager_work_delayable_t *)work, osal_timer_context_t, work);
	osal_timer_t* timer;
	osal_timer_t* next;
    uint32_t  curr_time_ms;
    uint32_t  next_time_ms;

	os_sched_lock();
	curr_time_ms = _timer_routine(ctx);

    /* 下次定时器到期时间, 最长可挂起 1 秒
     */
    next_time_ms = 1000;

    list_for_each_entry_safe(timer, next, &ctx->timer_list, node)
    {
        uint32_t  diff_time_ms;

        /* 释放已删除定时器
         */
        if (timer->state == OSAL_TIMER_STATE_DELETED)
        {
            list_del(&timer->node);
            bt_manager_mem_free(timer);
            continue;
        }

        if (timer->state != OSAL_TIMER_STATE_RUNNING)
        {
            continue;
        }

        /* 计算下次定时器到期时间
         */
        if (curr_time_ms >= timer->last_time_ms + timer->interval_ms)
        {
            diff_time_ms = 1;
        }
        else
        {
            diff_time_ms = timer->last_time_ms + timer->interval_ms - curr_time_ms;
        }

        if (next_time_ms > diff_time_ms)
        {
            next_time_ms = diff_time_ms;
        }
    }

    if (ctx->exit == 1)
    {
        next_time_ms = 0;
    }

	if (next_time_ms)
	{
		bt_manager_delayed_work_submit(&ctx->work, next_time_ms);
	}

	os_sched_unlock();
}

int bt_manager_timer_module_init(void)
{
	osal_timer_context_t* ctx =  get_osal_ctx();

	if (_already_init){
		SYS_LOG_WRN("already Init.");
		return 0;
	}

	memset(ctx, 0, sizeof(osal_timer_context_t));

    INIT_LIST_HEAD(&ctx->timer_list);

	bt_manager_delayed_work_init(&ctx->work, timer_routine);
	bt_manager_delayed_work_submit(&ctx->work, 10);

	_already_init = 1;
	return 0;
}


int bt_manager_timer_module_deinit(void)
{
	osal_timer_context_t* ctx =  get_osal_ctx();
	osal_timer_t* timer;
	osal_timer_t* next;

	if (!_already_init){
		SYS_LOG_WRN("already deInit.");
		return 0;
	}

	bt_manager_delayed_work_cancel(&ctx->work);

    list_for_each_entry_safe(timer, next, &ctx->timer_list, node)
    {
        list_del(&timer->node);
        bt_manager_mem_free(timer);
    }

	_already_init = 0;

	return 0;
}


static osal_timer_t* timer_get_context(bt_manager_timer_id_t timer_id)
{
    osal_timer_t*  timer = NULL;
    osal_timer_t*  tmp;
	osal_timer_context_t* ctx =  get_osal_ctx();

    os_sched_lock();
    list_for_each_entry(tmp, &ctx->timer_list, node)
    {
        if ((bt_manager_timer_id_t)tmp  == timer_id)
        {
            timer = tmp;
            break;
        }
    }

    os_sched_unlock();

    return timer;
}



bt_manager_timer_id_t bt_manager_timer_create(bt_manager_timer_proc_t timer_proc, void* param)
{
	osal_timer_context_t* ctx =  get_osal_ctx();
	osal_timer_t* timer =  bt_manager_mem_malloc(sizeof(osal_timer_t));

    memset(timer, 0, sizeof(osal_timer_t));
	timer->timer_proc = timer_proc;
	timer->param = param;
	timer->state = OSAL_TIMER_STATE_CREATED;

    os_sched_lock();
    list_add_tail(&timer->node, &ctx->timer_list);
    os_sched_unlock();

	return (bt_manager_timer_id_t)timer;
}


bool bt_manager_timer_delete(bt_manager_timer_id_t timer_id)
{
    osal_timer_t*  timer;

    if ((timer = timer_get_context(timer_id)) == NULL)
    {
        return false;
    }

    timer->state = OSAL_TIMER_STATE_DELETED;
	return true;
}



bool bt_manager_timer_start(bt_manager_timer_id_t timer_id, uint32_t duration, uint32_t period)
{
	osal_timer_context_t* ctx =  get_osal_ctx();
    osal_timer_t*  timer;

    if ((timer = timer_get_context(timer_id)) == NULL)
    {
        return false;
    }

    os_sched_lock();
	timer->interval_ms = duration;
	timer->period_ms = period;
	timer->last_time_ms = os_uptime_get_32();
	timer->state = OSAL_TIMER_STATE_RUNNING;
    os_sched_unlock();

	bt_manager_delayed_work_submit(&ctx->work, 1);

	return true;
}


bool bt_manager_timer_stop(bt_manager_timer_id_t timer_id)
{
    osal_timer_t*  timer;
    if ((timer = timer_get_context(timer_id)) == NULL)
    {
        return false;
    }

    timer->state = OSAL_TIMER_STATE_STOPPED;

	return true;
}

bool bt_manager_timer_restart(bt_manager_timer_id_t timer_id, uint32_t duration, uint32_t period)
{
	return bt_manager_timer_start(timer_id, duration, period);
}


bool bt_manager_timer_submit(bt_manager_timer_id_t timer_id, uint32_t duration)
{
	return bt_manager_timer_start(timer_id, duration, 0);
}


bt_manager_timer_id_t bt_manager_timer_oneshot(uint32_t delay_ms, bt_manager_timer_proc_t delay_proc, void* param)
{
	osal_timer_context_t* ctx =  get_osal_ctx();
	osal_timer_t* timer =  bt_manager_mem_malloc(sizeof(osal_timer_t));

    memset(timer, 0, sizeof(osal_timer_t));
	timer->timer_proc = delay_proc;
	timer->param = param;
	timer->interval_ms = delay_ms;
	timer->last_time_ms = os_uptime_get_32();
	timer->delay_proc = 1;

	timer->state = OSAL_TIMER_STATE_RUNNING;

    os_sched_lock();

    list_add_tail(&timer->node, &ctx->timer_list);
	bt_manager_delayed_work_submit(&ctx->work, 1);

    os_sched_unlock();

	return (bt_manager_timer_id_t)timer;
}


bool bt_manager_timer_is_running(bt_manager_timer_id_t timer_id)
{
    osal_timer_t*  timer;
    if ((timer = timer_get_context(timer_id)) == NULL)
    {
        return false;
    }

    if (timer->state == OSAL_TIMER_STATE_RUNNING)
    {
		return true;
    }
	return false;
}



