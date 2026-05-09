/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_osal.h"
#include "actdbg_config.h"
#include "os_type.h"
#include "os_api.h"

actdbg_osal_thread_t actdbg_osal_thread_create(const char *name, char *stack, uint32_t stack_size, uint32_t prio, actdbg_thread_entry_t entry)
{
	os_tid_t tid;
	
    tid = os_thread_create("actdbg", stack, stack_size, entry, NULL, prio);

    return (actdbg_osal_thread_t)tid;
}

actdbg_osal_sem_t actdbg_osal_sem_create(uint32_t initial_count)
{
	os_sem_t *sem = os_malloc_align(sizeof(os_sem_t), 32);
    if (sem == NULL) {
        CONFIG_ACTDBG_PRINTK("Create semaphore failed\r\n");
        return NULL;
    }
    os_sem_init(sem, initial_count, 1);
    return sem;
}

int actdbg_osal_sem_take(actdbg_osal_sem_t sem, int32_t timeout)
{
    return os_sem_take((os_sem_t*)sem, timeout);
}

int actdbg_osal_sem_give(actdbg_osal_sem_t sem)
{
	os_sem_give((os_sem_t*)sem);
    return 0;
}

uint32_t actdbg_osal_uptime_get_32(void)
{
    return (uint32_t)os_uptime_get();
}

int32_t actdbg_osal_ms_sleep(int timeout)
{
	os_msleep(timeout);
    return 0;
}

bool actdbg_osal_is_in_isr(void)
{
    if (os_is_in_irq()) {
		return true;
    } else {
        return false;
    }
}

size_t actdbg_osal_irq_lock(void)
{
	return os_irq_lock();
}

void actdbg_osal_irq_unlock(size_t flag)
{
	os_irq_unlock(flag);
}

void actdbg_osal_thread_priority_set(actdbg_osal_thread_t thread, int prio)
{
	os_thread_priority_set((os_tid_t)thread, prio);
}

void *actdbg_osal_malloc(size_t size)
{
    return os_malloc_align(size, 32);
}

void actdbg_osal_free(void *ptr)
{
	if(ptr != NULL) {
		os_free_align(ptr);
	}
}