/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief mem pool manager.
*/

#include <mem_manager.h>
#include <string.h>
#include "mem_inner.h"
#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <zephyr/sys/iterable_sections.h>


#ifdef CONFIG_SOC_NO_PSRAM
__in_section_unique(sys.noinit.heap)
#else
__in_section_unique(bss.common.ram)
#endif
__aligned(4) static char sys_pool_buffer[SYS_MEM_POOL_SIZE];

#ifdef CONFIG_SIMULATOR
#include <kheap.h>
struct k_heap sys_mem_pool = {
				.heap = {
					.init_mem = sys_pool_buffer,
					.init_bytes = SYS_MEM_POOL_SIZE,
				},
};
void* mem_pool_malloc(unsigned int num_bytes)
{
	void* ptr = k_heap_aligned_alloc(&sys_mem_pool, sizeof(void*), num_bytes, OS_FOREVER);
	if (ptr == NULL) {
		sys_heap_print_info(&sys_mem_pool.heap, true);
	}
	else {
		memset(ptr, 0, num_bytes);
	}
	return ptr;
}
#else

STRUCT_SECTION_ITERABLE(k_heap, sys_mem_pool) = {
				.heap = {
					.init_mem = sys_pool_buffer,
					.init_bytes = SYS_MEM_POOL_SIZE,
				},
};

void *mem_pool_malloc(unsigned int num_bytes)
{
	void *ptr =  k_heap_aligned_alloc(&sys_mem_pool, sizeof(void *), num_bytes, K_MSEC(CONFIG_RAM_POOL_MALLOC_TIMEOUT));
	if (ptr == NULL) {
		printk("malloc :%d\n", num_bytes);
#ifdef CONFIG_STACK_BACKTRACE
		extern void dump_stack(void);
		dump_stack();
#endif
		mem_manager_dump();
		//sys_heap_print_info(&sys_mem_pool.heap, true);
	} else {
		memset(ptr, 0, num_bytes);
	}
	return ptr;
}
#endif

void mem_pool_free(void *ptr)
{
	if (ptr) {
		k_heap_free(&sys_mem_pool, ptr);
	}
}

void mem_pool_dump(void)
{
#ifdef	CONFIG_SYS_HEAP_INFO
	sys_heap_print_info(&sys_mem_pool.heap, true);
#endif
	printk("total size of pool %d \n", SYS_MEM_POOL_SIZE);

#if defined(CONFIG_SYS_HEAP_RUNTIME_STATS)
	int err;
	struct sys_memory_stats stats;

	err = sys_heap_runtime_stats_get(&sys_mem_pool.heap, &stats);
	if (err) {
		printk("Failed to read kernel system heap statistics (err %d)", err);
		return;
	}
	printk("free:  %zu  ", stats.free_bytes);
	printk("allocated:  %zu  ", stats.allocated_bytes);
	printk("max allocated: %zu\n", stats.max_allocated_bytes);
#endif
}

void mem_pool_init(void)
{
#ifdef CONFIG_SIMULATOR
	k_heap_init(&sys_mem_pool, sys_pool_buffer, SYS_MEM_POOL_SIZE);
#endif
}
