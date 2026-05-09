/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt os APIs for Bluetooth internal used.
 */

#ifndef __BT_OS_H__
#define __BT_OS_H__

#include <stdbool.h>
#include "bt_status.h"

/** number of milliseconds per second */
#define BT_OS_MSEC_PER_SEC 1000U  //MSEC_PER_SEC

#define BT_OS_INVALID_HANDLE 0
#define BT_OS_FOREVER        (-1)
#define BT_OS_NO_WAIT        (0)
#define BT_OS_SEC(s)         ((s) * BT_OS_MSEC_PER_SEC)

#define BT_OS_MSG_SENDER_TIMER  (1)

typedef uint32_t bt_mutex_handle_t;
typedef uint32_t bt_thread_handle_t;
typedef uint32_t bt_sem_handle_t;
typedef uint32_t bt_fifo_handle_t;
typedef uint32_t bt_lifo_handle_t;
typedef uint32_t bt_signal_handle_t;
typedef uint32_t bt_event_handle_t;
typedef uint32_t bt_msgq_handle_t;
typedef uint32_t bt_mem_slab_handle_t;
typedef uint32_t bt_work_handle_t;
typedef uint32_t bt_delayed_work_handle_t;
typedef uint32_t bt_work_q_handle_t;

/*Init APIs*/
void bt_os_init(void);

/*Thread APIs*/
typedef void (*bt_os_thread_entry_t)(void *param);

bt_thread_handle_t bt_os_thread_create(const char *name, char *stack, uint32_t stack_size,
			bt_os_thread_entry_t entry, void *param, int32_t prio);
void bt_os_thread_delete(bt_thread_handle_t handle);
int32_t bt_os_thread_set_negative_prio(void);
void bt_os_thread_revert_prio(int32_t prio);
void bt_os_thread_sched_lock(void);
void bt_os_thread_sched_unlock(void);

/**
 * @brief Yield the current thread.
 * This routine causes the current thread to yield execution to another
 * thread of the same or higher priority. If there are no other ready threads
 * of the same or higher priority, the routine returns immediately.
 */
void bt_os_thread_yield(void);

/**
 * @brief Put the current thread to sleep.
 * This routine puts the current thread to sleep for @a duration
 * milliseconds.
 * @param duration Number of milliseconds to sleep.
 */
void bt_os_thread_sleep(int32_t timeout);

/**
 * @brief Compare the coop priority with the the current thread priority.
 * @param prio, the compared proority.
 * @retval true if current thread priority less than the coop priority, other false.
 */
bool bt_os_thread_current_compare_coop_prio(int32_t prio);


/*Mutex APIs*/
bt_mutex_handle_t bt_os_mutex_create(void);
bt_status_t bt_os_mutex_lock(bt_mutex_handle_t handle);
bt_status_t bt_os_mutex_unlock(bt_mutex_handle_t handle);

/*Semaphore APIs*/
bt_sem_handle_t bt_os_sem_create(uint32_t initial_count, uint32_t limit);
bt_status_t bt_os_sem_take_forever(bt_sem_handle_t handle);
uint32_t bt_os_sem_get_count(bt_sem_handle_t handle);
uint32_t bt_os_sem_get_limit(bt_sem_handle_t handle);
void bt_os_sem_destroy(bt_sem_handle_t handle);

/**
 * @brief Take a semaphore.
 * @note Can be called by ISRs, but @a timeout must be set to BT_OS_NO_WAIT.
 * @param handle,  Address of the semaphore.
 * @param block time Waiting period to take the semaphore (in milliseconds),
 *  or one of the special values BT_OS_NO_WAIT and BT_OS_FOREVER.
 * @retval BT_SATTUS_SUCESS Semaphore taken, other fail
 */
bt_status_t bt_os_sem_take(bt_sem_handle_t handle, int32_t block_time);
bt_status_t bt_os_sem_give(bt_sem_handle_t handle);

/*FIFO APIs*/
bt_fifo_handle_t bt_os_fifo_create(void);
bt_status_t bt_os_fifo_put(bt_fifo_handle_t handle, void* data);
bt_status_t bt_os_fifo_put_prepend(bt_fifo_handle_t handle, void *data);
bt_status_t bt_os_fifo_put_list(bt_fifo_handle_t handle, void *head, void *tail);
void* bt_os_fifo_get(bt_fifo_handle_t handle, uint32_t timeout);
int32_t bt_os_fifo_queue_cnt_sum(bt_fifo_handle_t handle);
bool bt_os_fifo_is_empty(bt_fifo_handle_t handle);
bt_status_t bt_os_fifo_delete(bt_fifo_handle_t handle);


/*LIFO APIs*/
bt_lifo_handle_t bt_os_lifo_create(void);
bt_status_t bt_os_lifo_put(bt_lifo_handle_t handle, void* data);
/**
 * @brief get a data buf from lifo.
 * @param handle,  handle of the lifo.
 * @param block time Waiting period to take the data (in milliseconds),
 * @retval get the addr of the data buf, other NULL.
 */
void* bt_os_lifo_get(bt_lifo_handle_t handle, uint32_t timeout);

/*Signal APIs*/
bt_signal_handle_t bt_os_signal_create(void);
bt_status_t bt_os_signal_reset(bt_signal_handle_t handle);
bt_status_t bt_os_signal_raise(bt_signal_handle_t handle);
bt_status_t bt_os_signal_set_signaled(bt_signal_handle_t handle, uint32_t signaled);

/*Event APIs*/
#define BT_OS_EVENT_TYPE_SIGNAL  0x00
#define BT_OS_EVENT_TYPE_FIFO    0x01
typedef uint32_t bt_os_event_type_t;

#define BT_OS_EVENT_STATE_NOT_READY              0x00
#define BT_OS_EVENT_STATE_SIGNALED               0x01
#define BT_OS_EVENT_STATE_FIFO_DATA_AVAILABLE    0x02
#define BT_OS_EVENT_STATE_INVALID                0xFFFFFFFF
typedef uint32_t bt_os_event_state_t;

bt_event_handle_t bt_os_event_create(void);
bt_status_t bt_os_event_multi_create(bt_event_handle_t handle_out[], uint8_t count);
bt_status_t bt_os_event_set_obj(bt_event_handle_t handle, bt_os_event_type_t type, uint32_t obj_handle);
uint32_t bt_os_event_get_obj(bt_event_handle_t handle);
bt_status_t bt_os_event_wait(uint32_t handle[], uint32_t num_events);
bt_status_t bt_os_event_set_user_data(bt_event_handle_t handle, uint8_t user_data);
uint8_t bt_os_event_get_user_data(bt_event_handle_t handle);
bt_os_event_state_t bt_os_event_get_state(bt_event_handle_t handle);

/*Message APIs*/
bt_msgq_handle_t bt_os_msg_queue_create(uint8_t *buffer, uint16_t msg_len, uint32_t msgs_num);
bt_msgq_handle_t bt_os_msg_queue_delete(bt_msgq_handle_t handle);
bt_status_t bt_os_msg_send(bt_msgq_handle_t handle, const void *msg, int32_t timeout);
bt_status_t bt_os_msg_receive(bt_msgq_handle_t handle, void *msg, int32_t timeout);

/*Work APIs*/
typedef void (*bt_work_callback_t)(bt_work_handle_t work);
bt_work_handle_t bt_os_work_create(bt_work_callback_t callback);
bt_status_t bt_os_work_delete(bt_work_handle_t handle);
bt_status_t bt_os_work_submit(bt_work_handle_t handle);
bool bt_os_work_is_pending(bt_work_handle_t handle);
bt_status_t bt_os_work_set_user_data(bt_work_handle_t handle, uint32_t data);
uint32_t bt_os_work_get_user_data(bt_work_handle_t handle);

/*Work queue APIs*/
bt_work_q_handle_t bt_os_work_q_create(uint8_t *stack, uint32_t stack_size, int32_t prio);
bool bt_os_work_q_is_current_thread(void);

/*Delayed Work APIs*/
typedef void (*bt_delayed_work_callback_t)(bt_delayed_work_handle_t work);
bt_delayed_work_handle_t bt_os_delayed_work_create(bt_delayed_work_callback_t callback);
bt_status_t bt_os_delayed_work_delete(bt_delayed_work_handle_t handle);
bt_status_t bt_os_delayed_work_submit(bt_delayed_work_handle_t handle, uint32_t delay);
bt_status_t bt_os_delayed_work_submit_to_queue(bt_work_q_handle_t work_q, bt_delayed_work_handle_t work, uint32_t delay);
bt_status_t bt_os_delayed_work_cancel(bt_delayed_work_handle_t handle);
bt_status_t bt_os_delayed_work_cancel_sync(bt_delayed_work_handle_t handle);
int32_t bt_os_delayed_work_get_remaining(bt_delayed_work_handle_t handle);
bool bt_os_delayed_work_is_pending(bt_delayed_work_handle_t handle);
bool bt_os_delayed_work_pending_queued(bt_delayed_work_handle_t handle);
bool bt_os_delayed_work_pending_delayed(bt_delayed_work_handle_t handle);
bt_status_t bt_os_delayed_work_set_user_data(bt_delayed_work_handle_t handle, uint32_t data);
uint32_t bt_os_delayed_work_get_user_data(bt_delayed_work_handle_t handle);

/*Clock APIs*/

/**
 * @brief Read the hardware clock.
 * @ This routine returns the current time, as measured by the system's hardware clock.
 * @return Current hardware clock up-counter (in cycles).
 */
uint32_t bt_os_get_hw_clock(void);

/**
 * @brief Get system uptime.
 * This routine returns the elapsed time since the system booted in milliseconds.
 * @return Current uptime in milliseconds.
 */
uint32_t bt_os_get_system_uptime(void);

/**
 * @brief Get the system timer frequency.
 * @return system timer frequency in Hz
 */
uint32_t bt_os_get_hw_clock_frequency(void);

int64_t bt_os_get_clock_tick(void);
uint64_t bt_os_clock_timeout_end_calc(uint32_t timeout_ticks);

/**
 ** @brief System-wide macro to convert milliseconds to kernel timeouts
 */
uint32_t bt_os_timeout_ms_to_ticks(uint32_t timeout_ms);

/* memory slab */

bt_mem_slab_handle_t bt_os_mem_slab_create(uint8_t* buffer, uint32_t block_size, uint32_t num_blocks);

bt_status_t bt_os_mem_slab_delete(bt_mem_slab_handle_t slab);

void* bt_os_mem_slab_alloc(bt_mem_slab_handle_t slab, uint32_t timeout_ms);

bt_status_t bt_os_mem_slab_free(bt_mem_slab_handle_t slab, void* mem);

uint32_t bt_os_mem_slab_get_free_num(bt_mem_slab_handle_t slab);

uint32_t bt_os_mem_slab_get_used_num(bt_mem_slab_handle_t slab);

/*Other APIs*/
bool bt_os_is_in_isr(void);
int32_t bt_os_irq_lock(void);
void bt_os_irq_unlock(uint32_t key);

#endif /*__BT_OS_H__ */

