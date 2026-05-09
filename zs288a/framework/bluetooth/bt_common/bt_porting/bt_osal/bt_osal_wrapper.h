/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt OS wrapper.
 */

#ifndef __BT_OSAL_WRAPPER_H__
#define __BT_OSAL_WRAPPER_H__

#include "os_common_api.h"

/*Thread*/
typedef os_tid_t bt_osal_thread_id_t;
typedef void (*bt_osal_thread_entry_t)(void *param1, void *param2, void*param3);
#define bt_osal_thread_priority_get(thread_id)              os_thread_priority_get(thread_id)
#define bt_osal_thread_priority_set(thread_id, prio)        os_thread_priority_set(thread_id, prio)
#define bt_osal_thread_current_get()                        os_current_get()
#define bt_osal_thread_sched_lock()                         os_sched_lock()
#define bt_osal_thread_sched_unlock()                       os_sched_unlock()
#define bt_osal_thread_yield()                              os_yield()
#define bt_osal_thread_sleep(timeout)                       os_sleep(timeout)

extern bt_osal_thread_id_t bt_osal_thread_create(const char *name, char *stack, uint32_t stack_size,
			bt_osal_thread_entry_t entry, void *p1, void *p2, void *p3, int prio);
extern int32_t bt_osal_thread_config_coop_prio(int32_t prio);
extern int32_t bt_osal_thread_set_negative_prio(void);
extern void bt_osal_thread_revert_prio(int32_t prio);
extern bool bt_osal_thread_current_compare_coop_prio(int32_t prio);

/*Mutex*/
typedef os_mutex bt_osal_mutex_t;
#define bt_osal_mutex_init(mutex)                           os_mutex_init(mutex)
#define bt_osal_mutex_lock(mutex, timeout)                  os_mutex_lock(mutex, timeout)
#define bt_osal_mutex_lock_forever(mutex)                   os_mutex_lock(mutex, OS_FOREVER)
#define bt_osal_mutex_unlock(mutex)                         os_mutex_unlock(mutex)

/*Semaphore*/
typedef os_sem bt_osal_sem_t;
#define bt_osal_sem_init(sem, initial_count, limit)         os_sem_init(sem, initial_count, limit)
#define bt_osal_sem_take(sem, timeout)                      os_sem_take(sem, timeout)
#define bt_osal_sem_take_forever(sem)                       os_sem_take(sem, OS_FOREVER)
#define bt_osal_sem_give(sem)                               os_sem_give(sem)
#define bt_osal_sem_count_get(sem)                          os_sem_count_get(sem)
#define bt_osal_sem_deinit(sem)

/*Fifo*/
typedef os_fifo bt_osal_fifo_t;
#define bt_osal_fifo_init(fifo)                             os_fifo_init(fifo)
#define bt_osal_fifo_put(fifo, data)                        os_fifo_put(fifo, data)
#define bt_osal_fifo_get(fifo, timeout)                     os_fifo_get(fifo, timeout)
#define bt_osal_fifo_get_forever(fifo)                      os_fifo_get(fifo, OS_FOREVER)
#define bt_osal_fifo_is_empty(fifo)                         os_fifo_is_empty(fifo)
#define bt_osal_fifo_cnt_sum(fifo)                          os_fifo_cnt_sum(fifo)
extern int32_t bt_osal_fifo_queue_cnt_sum(bt_osal_fifo_t *q);
extern void bt_osal_fifo_put_prepend(os_fifo *fifo, void *data);
extern int32_t bt_osal_fifo_put_list(os_fifo *fifo, void *head, void *tail);

/*Lifo*/
typedef os_lifo bt_osal_lifo_t;
#define bt_osal_lifo_init(lifo)                             k_lifo_init(lifo)
#define bt_osal_lifo_put(lifo, data)                        k_lifo_put(lifo, data)
extern void *bt_osal_lifo_get(os_lifo *lifo, uint32_t timeout);

/*Signal*/
typedef struct k_poll_signal bt_osal_signal_t;
#define bt_osal_signal_init(signal)                         k_poll_signal_init(signal)
#define bt_osal_signal_reset(signal)                        k_poll_signal_reset(signal)
#define bt_osal_signal_raise(signal, result)                k_poll_signal_raise(signal, result)
#define bt_osal_signal_raise_success(signal)                k_poll_signal_raise(signal, 0)

extern void bt_osal_signal_set_signaled(bt_osal_signal_t *signal, uint32_t signaled);

/*Event*/
typedef struct k_poll_event bt_osal_event_t;
#define BT_OSAL_EVENT_TYPE_SIGNAL                           Z_POLL_TYPE_BIT(_POLL_TYPE_SIGNAL)
#define BT_OSAL_EVENT_TYPE_FIFO_DATA_AVAILABLE              Z_POLL_TYPE_BIT(_POLL_TYPE_DATA_AVAILABLE)
#define bt_osal_event_init(event, type, mode, obj)          k_poll_event_init(event, type, mode, obj)
#define bt_osal_event_notify_init(event, type, obj)         k_poll_event_init(event, type, K_POLL_MODE_NOTIFY_ONLY, obj)
#define bt_osal_wait_event(events, num_events, timeout)     k_poll(events, num_events, timeout)
#define bt_osal_wait_event_forever(events, num_events)      k_poll(events, num_events, K_FOREVER)

extern void bt_osal_event_set_tag(bt_osal_event_t *event, uint8_t tag);
extern uint8_t bt_osal_event_get_tag(bt_osal_event_t *event);

#define BT_OSAL_POLL_STATE_NOT_READY                        K_POLL_STATE_NOT_READY
#define BT_OSAL_POLL_STATE_SIGNALED                         K_POLL_STATE_SIGNALED
#define BT_OSAL_POLL_STATE_FIFO_DATA_AVAILABLE              K_POLL_STATE_FIFO_DATA_AVAILABLE
typedef uint32_t bt_osal_event_state_t;
extern bt_osal_event_state_t bt_osal_event_get_state(bt_osal_event_t *event);

/*Work*/
typedef os_work bt_osal_work_t;
typedef os_work_delayable bt_osal_work_delayable_t;
typedef os_work_q bt_osal_work_q_t;
#define bt_osal_work_init(work, handler)                             os_work_init(work, handler)
#define bt_osal_work_submit(work)                                    os_work_submit(work)
#define bt_osal_work_submit_to_queue(work_q, work)                   os_work_submit_to_queue(work_q, work)
#define bt_osal_work_pending(work)                                   os_work_pending(work)
#define bt_osal_delayed_work_init(work, handler)                     k_work_init_delayable(work, handler)
#define bt_osal_delayed_work_submit(work, delay)                     os_delayed_work_submit(work, delay)
#define bt_osal_delayed_work_submit_to_queue(work_q, work, delay)    os_delayed_work_submit_to_queue(work_q, work, delay)
#define bt_osal_delayed_work_cancel(work)                            k_work_cancel_delayable(work)
#define bt_osal_delayed_work_is_pending(work)                        os_delayed_work_is_pending(work)

extern bool bt_osal_work_is_pending(bt_osal_work_t *work);
extern void bt_osal_delayed_work_cancel_sync(bt_osal_work_delayable_t *work);
extern int32_t bt_osal_delayed_work_remaining_get(bt_osal_work_delayable_t *work);
extern bt_osal_work_t * bt_osal_delayed_work_get_work(bt_osal_work_delayable_t *work);
extern bool bt_osal_delayed_work_pending_queued(bt_osal_work_delayable_t *work);
extern bool bt_osal_delayed_work_pending_delayed(bt_osal_work_delayable_t *work);
extern void bt_osal_work_q_start(bt_osal_work_q_t *work_q, uint8_t *stack, uint32_t stack_size, int32_t prio);
extern bool bt_osal_work_q_is_current_thread(void);

/*Message Queue*/
typedef os_msgq bt_osal_msgq_t;
#define bt_osal_msgq_init(msgq, buffer,msg_size, max_msgs)           os_msgq_init(msgq, buffer,msg_size, max_msgs)
#define bt_osal_msgq_put(msgq, data, timeout)                        os_msgq_put(msgq, data, timeout)
#define bt_osal_msgq_get(msgq, data, timeout)                        os_msgq_get(msgq, data, timeout)
#define bt_osal_msgq_put_forever(msgq, data)                         os_msgq_put(msgq, data, K_FOREVER)
#define bt_osal_msgq_get_forever(msgq, data)                         os_msgq_get(msgq, data, K_FOREVER)
#define bt_osal_msgq_cleanup(msgq)                                   os_msgq_cleanup(msgq)

#if 0
/*Thread timer*/
#include "thread_timer.h"
typedef struct thread_timer bt_osal_thread_timer_t;
#define bt_osal_thread_timer_init(ttimer, expiry_fn, expiry_fn_arg)  thread_timer_init(ttimer, expiry_fn, expiry_fn_arg)
#define bt_osal_thread_timer_start(ttimer, duration, period)         thread_timer_start(ttimer, duration, period)
#define bt_osal_thread_timer_stop(ttimer)                            thread_timer_stop(ttimer)
#define bt_osal_thread_timer_is_running(ttimer)                      thread_timer_is_running(ttimer)
#define bt_osal_thread_timer_next_timeout()                          thread_timer_next_timeout()
#endif

/*OS timer*/
typedef os_timer bt_osal_timer_t;
#define bt_osal_timer_init(timer, expiry_fn, stop_fn)                os_timer_init(timer, expiry_fn, stop_fn)
#define bt_osal_timer_start(timer, duration, period)                 os_timer_start(timer, SYS_TIMEOUT_MS(duration), SYS_TIMEOUT_MS(period))
#define bt_osal_timer_stop(timer)                                    os_timer_stop(timer)

/*Clock*/
#define bt_osal_get_hw_clock()                                       k_cycle_get_32()
#define bt_osal_get_system_uptime()                                  k_uptime_get()
#define bt_osal_get_hw_clock_frequency()                             sys_clock_hw_cycles_per_sec()
#define bt_osal_get_clock_tick()                                     os_clock_tick_get() //sys_clock_tick_get()

extern uint64_t bt_osal_clock_timeout_end_calc(uint32_t timeout_ticks);
extern uint32_t bt_osal_timeout_ms_to_ticks(uint32_t timeout_ms);

/*Slab Memory*/
typedef struct k_mem_slab bt_osal_mem_slab;
#define bt_osal_mem_slab_init(slab, buff, block_size, num_blocks)    k_mem_slab_init(slab, buff, block_size, num_blocks)
#define bt_osal_mem_slab_alloc(slab, mem, timeout)                   k_mem_slab_alloc(slab, mem, K_MSEC(timeout))
#define bt_osal_mem_slab_free(slab, mem)                             k_mem_slab_free(slab, mem)
#define bt_osal_mem_slab_get_free_num(slab)                          k_mem_slab_num_free_get(slab)
#define bt_osal_mem_slab_get_used_num(slab)                          k_mem_slab_num_used_get(slab)

/*Others*/
#define bt_osal_is_in_isr()                                          os_is_in_isr()
#define bt_osal_irq_lock()                                           os_irq_lock()
#define bt_osal_irq_unlock(key)                                      os_irq_unlock(key)

#endif /*__BT_OSAL_WRAPPER_H__*/

