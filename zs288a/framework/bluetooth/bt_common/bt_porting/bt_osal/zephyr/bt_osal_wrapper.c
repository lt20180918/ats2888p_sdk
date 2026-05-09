/** @file bt_osal_wrapper.c
 * @brief BT os wrapper layer.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "bt_osal_wrapper.h"
#include "bt_debug.h"

bt_osal_thread_id_t bt_osal_thread_create(const char *name, char *stack, uint32_t stack_size,
					bt_osal_thread_entry_t entry, void *p1, void *p2, void *p3, int32_t prio)
{
	bt_osal_thread_id_t tid = (bt_osal_thread_id_t)os_thread_create(stack, (uint32_t)stack_size, entry, p1, p2, p3, prio, 0, OS_NO_WAIT);

	if (tid != NULL) {
		//os_yield();
		//os_thread_priority_set(tid, prio);
		k_thread_name_set(tid, name);
	}

	return tid;
}

int32_t bt_osal_thread_config_coop_prio(int32_t prio)
{
	return (-(CONFIG_NUM_COOP_PRIORITIES - (prio)));
}

int32_t bt_osal_thread_set_negative_prio(void)
{
    int prio = 0;

    if (!os_is_in_isr()) {
        prio = os_thread_priority_get(os_current_get());
        if (prio >= 0) {
            os_thread_priority_set(os_current_get(), -1);
        }
    }
    return prio;
}

void bt_osal_thread_revert_prio(int32_t prio)
{
    if (!os_is_in_isr()) {
        if (prio >= 0) {
            os_thread_priority_set(os_current_get(), prio);
        }
    }
}

void bt_osal_event_set_tag(bt_osal_event_t *event, uint8_t tag)
{
	event->tag = tag;
}

uint8_t bt_osal_event_get_tag(bt_osal_event_t *event)
{
	return event->tag;
}

bt_osal_event_state_t bt_osal_event_get_state(bt_osal_event_t *event)
{
	return event->state;
}

int32_t bt_osal_fifo_queue_cnt_sum(bt_osal_fifo_t *q)
{
    int cnt = 0;
    sys_sfnode_t *tmp, *tail;
    struct k_queue *queue = (struct k_queue *)q;
    unsigned int key = irq_lock();

    if (k_queue_is_empty(queue)){
        goto Exit;
    }

    tail = (sys_sfnode_t *)(queue->data_q.tail->next_and_flags & SYS_SFLIST_FLAGS_MASK);
    tmp = z_sfnode_next_peek(queue->data_q.head);
    while (tmp != tail) {
        cnt++;
        tmp = z_sfnode_next_peek(tmp);
    }

Exit:
    irq_unlock(key);
    return cnt;
}

void bt_osal_fifo_put_prepend(os_fifo *fifo, void *data)
{
	k_queue_prepend(&fifo->_queue, data);
}

int32_t bt_osal_fifo_put_list(os_fifo *fifo, void *head, void *tail)
{
	return k_queue_append_list(&fifo->_queue, head, tail);
}

uint64_t bt_osal_clock_timeout_end_calc(uint32_t timeout_ticks)
{
	k_timeout_t timeout = {0};
	k_timepoint_t tp = {0};

	timeout.ticks = timeout_ticks;
	tp = sys_timepoint_calc(timeout);

	return tp.tick;
}

void *bt_osal_lifo_get(os_lifo *lifo, uint32_t timeout)
{
	return k_lifo_get(lifo, SYS_TIMEOUT_MS(timeout));
}

void bt_osal_signal_set_signaled(bt_osal_signal_t *signal, uint32_t signaled)
{
	signal->signaled = signaled;
}

bool bt_osal_thread_current_compare_coop_prio(int32_t prio)
{
	bool ret = false;
	if (k_thread_priority_get(k_current_get()) < K_PRIO_COOP(prio)) {
		ret = true;
	}

	return ret;
}

bool bt_osal_work_is_pending(bt_osal_work_t *work)
{
	return k_work_is_pending(work);
}

void bt_osal_delayed_work_cancel_sync(bt_osal_work_delayable_t *work)
{
	struct k_work_sync sync;

	k_work_cancel_delayable_sync(work, &sync);
}

int32_t bt_osal_delayed_work_remaining_get(bt_osal_work_delayable_t *work)
{
	k_ticks_t rem = k_work_delayable_remaining_get(work);

	return k_ticks_to_ms_floor32(rem);
}

bt_osal_work_t * bt_osal_delayed_work_get_work(bt_osal_work_delayable_t *work)
{
	return &work->work;
}

bool bt_osal_delayed_work_pending_queued(bt_osal_work_delayable_t *work)
{
	return (k_work_delayable_busy_get(work) & K_WORK_QUEUED);

}

bool bt_osal_delayed_work_pending_delayed(bt_osal_work_delayable_t *work)
{
	return (k_work_delayable_busy_get(work) & K_WORK_DELAYED);
}

void bt_osal_work_q_start(bt_osal_work_q_t *work_q, uint8_t *stack, uint32_t stack_size, int32_t prio)
{
	//k_work_q_start(work_q, (os_thread_stack_t *)stack, stack_size, prio);
}

bool bt_osal_work_q_is_current_thread(void)
{
	return (k_current_get() == &k_sys_work_q.thread)? 1 : 0;
}

uint32_t bt_osal_timeout_ms_to_ticks(uint32_t timeout_ms)
{
	k_timeout_t timeout = SYS_TIMEOUT_MS(timeout_ms);
	return timeout.ticks;
}

