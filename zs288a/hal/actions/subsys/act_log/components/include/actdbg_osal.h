/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_OSAL_H
#define __ACTDBG_OSAL_H


#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <autoconf.h>

#define ACTDBG_OSAL_FOREVER 				(-1)
#define ACTDBG_OSAL_NO_WAIT 				(0)

typedef void *actdbg_osal_thread_t;
typedef void *actdbg_osal_sem_t;
typedef void *actdbg_osal_spinlock_t;
typedef void *actdbg_osal_spinlock_key_t;

#ifdef CONFIG_ACTDBG_OSAL_FREERTOS
typedef void (*actdbg_thread_entry_t)(void *p1);
#else
typedef void (*actdbg_thread_entry_t)(void *p1, void *p2, void *p3);
#endif

actdbg_osal_thread_t actdbg_osal_thread_create(const char *name, char *stack, uint32_t stack_size, \
	uint32_t prio, actdbg_thread_entry_t entry);

actdbg_osal_sem_t actdbg_osal_sem_create(uint32_t initial_count);
int actdbg_osal_sem_take(actdbg_osal_sem_t sem, int32_t timeout);
int actdbg_osal_sem_give(actdbg_osal_sem_t sem);

uint32_t actdbg_osal_uptime_get_32(void);
int32_t actdbg_osal_ms_sleep(int timeout);

bool actdbg_osal_is_in_isr(void);

size_t actdbg_osal_irq_lock(void);
void actdbg_osal_irq_unlock(size_t flag);

void actdbg_osal_thread_priority_set(actdbg_osal_thread_t thread, int prio);

actdbg_osal_spinlock_t actdbg_osal_spinlock_create(void);
actdbg_osal_spinlock_key_t actdbg_osal_spin_lock(actdbg_osal_spinlock_t spinlock);
void actdbg_osal_spin_unlock(actdbg_osal_spinlock_t spinlock, actdbg_osal_spinlock_key_t key);

void *actdbg_osal_malloc(size_t size);
void actdbg_osal_free(void *ptr);

#endif
