/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bluetooth mem interface
 */
#include "bt_platform_wrapper.h"

#include "bt_os.h"
#include "bt_types.h"
#include "bt_debug.h"

#define CONFIG_BT_MEM_DEBUG		0

#if CONFIG_BT_MEM_DEBUG
#define BT_MEM_DEBUG_MAX	100
static uint32_t bt_max_malloc_cut = 0;
static uint32_t bt_cur_malloc_cut = 0;
static uint32_t bt_max_memory_used = 0;
static uint32_t bt_cur_memory_used = 0;

static uint32_t bt_mem_debug[BT_MEM_DEBUG_MAX][2];

static void bt_mem_debug_malloc(void *addr, uint32_t size)
{
	uint32_t i;

	bt_os_thread_sched_lock();

	bt_cur_malloc_cut++;
	if (bt_cur_malloc_cut > bt_max_malloc_cut) {
		bt_max_malloc_cut = bt_cur_malloc_cut;
	}

	bt_cur_memory_used += size;
	if (bt_cur_memory_used > bt_max_memory_used) {
		bt_max_memory_used = bt_cur_memory_used;
	}

	for (i=0; i<BT_MEM_DEBUG_MAX; i++) {
		if (bt_mem_debug[i][0] == 0) {
			bt_mem_debug[i][0] = (uint32_t)addr;
			bt_mem_debug[i][1] = size;
			bt_os_thread_sched_unlock();
			return;
		}
	}

	bt_os_thread_sched_unlock();
	BT_LOG_INF("No index for debug addr %p", addr);
}

static void bt_mem_debug_free(void *addr)
{
	uint32_t i;

	bt_os_thread_sched_lock();
	bt_cur_malloc_cut--;

	for (i=0; i<BT_MEM_DEBUG_MAX; i++) {
		if (bt_mem_debug[i][0] == (uint32_t)addr) {
			bt_mem_debug[i][0] = 0;
			bt_cur_memory_used -= bt_mem_debug[i][1];
			os_sched_unlock();
			return;
		}
	}

	bt_os_thread_sched_unlock();
	BT_LOG_INF("Unknow addr %p", addr);
}

void bt_mem_debug_print(void)
{
	uint32_t i, flag = 0;

	BT_LOG_INF("bt mem max malloc cnt:%d, bt_cur_malloc_cut:%d", bt_max_malloc_cut, bt_cur_malloc_cut);
	BT_LOG_INF("bt bt_max_memory_used:%d, bt_cur_memory_used:%d", bt_max_memory_used, bt_cur_memory_used);

	for (i=0; i<BT_MEM_DEBUG_MAX; i++) {
		if (bt_mem_debug[i][0] != 0) {
			bt_printf("Unfree mem addr:0x%x, size:%d\n", bt_mem_debug[i][0], bt_mem_debug[i][1]);
			flag = 1;
		}
	}

	if (!flag) {
		bt_printf("All mem free!\n");
	}
}
#endif

void *bt_mem_malloc(int size)
{
	void *p = bt_platform_mem_malloc(size);

	if (!p) {
		BT_LOG_ERR("bt_mem_malloc %d failed!!", size);
	}

	if (size >= 512) {
		BT_LOG_INF("bt_mem_malloc block %d", size);
	}

#if CONFIG_BT_MEM_DEBUG
	if (p) {
		bt_mem_debug_malloc(p, size);
	}
#endif

	return p;
}

void bt_mem_free(void *ptr)
{
#if CONFIG_BT_MEM_DEBUG
	if (ptr) {
		bt_mem_debug_free(ptr);
	}
#endif

	if (ptr != NULL) {
		bt_platform_mem_free(ptr);
	}
}

void bt_mem_set(void *ptr, uint8_t val, uint32_t size)
{
	memset(ptr, val, size);
}

void *bt_mem_cpy(void *dest,const void *source, uint32_t size)
{
	return memcpy(dest, source, size);
}

int bt_mem_cmp(const void *p1, const void *p2, uint32_t size)
{
	return memcmp(p1, p2, size);
}

