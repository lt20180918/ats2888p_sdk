/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "components.h"
#include <mem_manager.h>

actdbg_osal_thread_t actdbg_osal_thread_create(const char *name, char *stack, uint32_t stack_size, uint32_t prio, actdbg_thread_entry_t entry)
{
	k_tid_t tid = NULL;
    struct k_thread *thread = (struct k_thread *)k_malloc(sizeof(struct k_thread));

    if (thread == NULL) {
        CONFIG_ACTDBG_PRINTK("Create thread failed\r\n");
        return NULL;
    }

    tid = k_thread_create(thread, (k_thread_stack_t *)stack,
                            stack_size,
                            (k_thread_entry_t)entry,
                            NULL, NULL, NULL,
                            prio,
                            0,
                            K_NO_WAIT);
#if defined(CONFIG_THREAD_NAME)
    k_thread_name_set(tid ,name);
#endif
    return (actdbg_osal_thread_t)tid;
}

actdbg_osal_sem_t actdbg_osal_sem_create(uint32_t initial_count)
{
	struct k_sem *sem = k_malloc(sizeof(struct k_sem));
    if (sem == NULL) {
        CONFIG_ACTDBG_PRINTK("Create semaphore failed\r\n");
        return NULL;
    }
    k_sem_init(sem, initial_count, 1);
    return sem;
}

int actdbg_osal_sem_take(actdbg_osal_sem_t sem, int32_t timeout)
{
	return k_sem_take((struct k_sem *)sem, SYS_TIMEOUT_MS(timeout));
}

int actdbg_osal_sem_give(actdbg_osal_sem_t sem)
{
    k_sem_give((struct k_sem *)sem);
    return 0;
}

uint32_t actdbg_osal_uptime_get_32(void)
{
	return (uint32_t)k_uptime_get_32();
}

int32_t actdbg_osal_ms_sleep(int timeout)
{
	return k_sleep(SYS_TIMEOUT_MS(timeout));
}

bool actdbg_osal_is_in_isr(void)
{
	return k_is_in_isr();
}

size_t actdbg_osal_irq_lock(void)
{
    return irq_lock();
}

void actdbg_osal_irq_unlock(size_t flag)
{
    return irq_unlock(flag);
}

void actdbg_osal_thread_priority_set(actdbg_osal_thread_t thread, int prio)
{
    return k_thread_priority_set((k_tid_t)thread, prio);
}

actdbg_osal_spinlock_t actdbg_osal_spinlock_create(void)
{
    struct k_spinlock *spinlock = (struct k_spinlock *)k_malloc(sizeof(struct k_spinlock));
    if (spinlock == NULL) {
        CONFIG_ACTDBG_PRINTK("Create spinlock failed\r\n");
        return NULL;
    }
    return spinlock;
}

actdbg_osal_spinlock_key_t actdbg_osal_spin_lock(actdbg_osal_spinlock_t spinlock)
{
    k_spinlock_key_t *key = k_malloc(sizeof(k_spinlock_key_t));
    if (key == NULL) {
        CONFIG_ACTDBG_PRINTK("Create key failed\r\n");
        return NULL;
    }
    
    *key = k_spin_lock((struct k_spinlock *)spinlock);
    return (actdbg_osal_spinlock_key_t)key;
}

void actdbg_osal_spin_unlock(actdbg_osal_spinlock_t spinlock, actdbg_osal_spinlock_key_t key)
{
    k_spin_unlock((struct k_spinlock *)spinlock, *(k_spinlock_key_t *)key);
    k_free(key);
}

void *actdbg_osal_malloc(size_t size)
{
    return k_aligned_alloc(sizeof(void *), size);
}