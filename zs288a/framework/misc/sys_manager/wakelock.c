/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#include <wakelock.h>
#include <mem_manager.h>
#include <os_common_api.h>
#include <string.h>

//#define DDDBUG

#ifdef DDDBUG
#define WK_DEBUG(fmt, ...) 	printk(fmt, ##__VA_ARGS__)
#define PRINT_MUTEX() 		printk("cur_func: %s, owner_addr: %p, onwer_name: %s, ref_count: %d\n", \
								__func__, wakelock_context.wakelock_mutex.owner, \
								wakelock_context.wakelock_mutex.owner->name, wakelock_context.wakelock_mutex.lock_count)
#define PRINT_REF_COUNT() 	for(int i=0;i<wakelock_context.num_state;i++) {\
								printk("state_name: %d, level: %d, ref_count: %d\n",wakelock_context.wakelock_state_array[i].lock_state, \
								wakelock_context.sorted_level[i], wakelock_context.lock_count[i]); \
							}
#else
#define WK_DEBUG(fmt, ...)
#define PRINT_MUTEX()
#define PRINT_REF_COUNT()
#endif

#define INVALID_STATE -1

typedef struct
{
	wakelock_state_t *wakelock_state_array;
	int *lock_count; 			 		/*sorted_level的索引*/ 	/*上锁数量计数*/
	int *sorted_level;				  	/*level排序数组，最高level位于sort_level[num_state-1]*/
	int cur_state;					  	/*sorted_level的索引*/
	int tar_state_up;					/*sorted_level的索引*/		
	int tar_state_down;					/*sorted_level的索引*/		
	int num_state;
	wakelock_callback user_callback;
	os_mutex wakelock_mutex;
	os_work_delayable work_handle_up_state;
	os_work_delayable work_handle_down_state;
} sys_wakelock_context_t;

static sys_wakelock_context_t wakelock_context = {0};

static inline wakelock_state_t *_find_state_on_sorted_index(int index)
{
	return &wakelock_context.wakelock_state_array[wakelock_context.sorted_level[index]];
}

sys_wakelock_context_t *sys_wakelock_get_context(void)
{
	return &wakelock_context;
}

static void _sys_wakelock_up_state(struct k_work *work)
{
	os_mutex_lock(&wakelock_context.wakelock_mutex, OS_FOREVER);
	PRINT_MUTEX();

	if (wakelock_context.tar_state_up == wakelock_context.cur_state){
		WK_DEBUG("wakelock handle up state: do nothing\n");
		wakelock_context.tar_state_up = INVALID_STATE;
		os_mutex_unlock(&wakelock_context.wakelock_mutex);
		PRINT_MUTEX();
		return;
	}
	if (wakelock_context.tar_state_up < wakelock_context.cur_state 
		|| wakelock_context.tar_state_up == INVALID_STATE)
	{
		SYS_LOG_ERR("wakelock handle up state: wrong state\n");
		wakelock_context.tar_state_up = INVALID_STATE;
		os_mutex_unlock(&wakelock_context.wakelock_mutex);
		PRINT_MUTEX();
		return;
	}

	wakelock_state_t *tar_state = _find_state_on_sorted_index(wakelock_context.tar_state_up);
	wakelock_state_t *cur_state = _find_state_on_sorted_index(wakelock_context.cur_state);

	/*用户自行实现状态间切换*/
	WK_DEBUG("wakelock handle up state: cur_state: %d ---> %d\n", wakelock_context.cur_state, wakelock_context.tar_state_up);
	wakelock_context.cur_state = wakelock_context.tar_state_up;
	wakelock_context.tar_state_up = INVALID_STATE;

	os_mutex_unlock(&wakelock_context.wakelock_mutex);
	PRINT_MUTEX();
	wakelock_context.user_callback(cur_state, tar_state);

	WK_DEBUG("wakelock handle up state: end\n");
}

static void _sys_wakelock_down_state(struct k_work *work)
{
	os_mutex_lock(&wakelock_context.wakelock_mutex, OS_FOREVER);
	PRINT_MUTEX();
	if (wakelock_context.tar_state_down == INVALID_STATE){
		WK_DEBUG("wakelock handle down state: do nothing\n");
		os_mutex_unlock(&wakelock_context.wakelock_mutex);
		PRINT_MUTEX();
		return;
	}

	if(INVALID_STATE != wakelock_context.tar_state_up && (wakelock_context.tar_state_up == wakelock_context.tar_state_down + 1))
	{
		WK_DEBUG("reschedule down work\n");
		
		wakelock_state_t *down_state =  _find_state_on_sorted_index(wakelock_context.tar_state_up);
		WK_DEBUG("rescheduled state_name: %d, remain_time: %d\n", down_state->lock_state, down_state->remain_time);
		os_low_prio_work_reschedule(&wakelock_context.work_handle_down_state, down_state->remain_time);
		os_mutex_unlock(&wakelock_context.wakelock_mutex);
		PRINT_MUTEX();
		return;
	}
	
	if (wakelock_context.tar_state_down != wakelock_context.cur_state - 1 
		|| wakelock_context.tar_state_down == wakelock_context.cur_state)
	{
		wakelock_context.tar_state_down = INVALID_STATE;
		SYS_LOG_ERR("wakelock handle down state: wrong state\n");
		os_mutex_unlock(&wakelock_context.wakelock_mutex);
		PRINT_MUTEX();
		return;
	}

	wakelock_state_t *tar_state = _find_state_on_sorted_index(wakelock_context.tar_state_down);
	wakelock_state_t *cur_state = _find_state_on_sorted_index(wakelock_context.cur_state);

	/*用户自行实现状态间切换*/
	WK_DEBUG("wakelock handle down state: cur_state: %d ---> %d\n", wakelock_context.cur_state, wakelock_context.tar_state_down);
	wakelock_context.cur_state = wakelock_context.tar_state_down;
	wakelock_context.tar_state_down = INVALID_STATE;
	
	os_mutex_unlock(&wakelock_context.wakelock_mutex);
	PRINT_MUTEX();
	wakelock_context.user_callback(cur_state, tar_state);

	os_mutex_lock(&wakelock_context.wakelock_mutex, OS_FOREVER);
	PRINT_MUTEX();

	if(wakelock_context.tar_state_down == INVALID_STATE)
	{
		if (wakelock_context.cur_state != 0 && 0 == wakelock_context.lock_count[wakelock_context.cur_state])
		{
			wakelock_context.tar_state_down = wakelock_context.cur_state - 1;
			cur_state = _find_state_on_sorted_index(wakelock_context.cur_state);
			WK_DEBUG("wakelock handle down state: submit work: cur_state: %d, tar_state_down: %d, timer: %d\n", 
				wakelock_context.cur_state, wakelock_context.tar_state_down, cur_state->remain_time);
			os_low_prio_work_reschedule(&wakelock_context.work_handle_down_state, cur_state->remain_time);
		}
	}

	os_mutex_unlock(&wakelock_context.wakelock_mutex);
	PRINT_MUTEX();
	WK_DEBUG("wakelock handle down state: end\n");
}

/*更高的index对应的level也越大*/
static bool _sys_wakelock_sort_level(int *array, int num_state)
{
	if(1 == num_state)
		return true;

	for (int gap = num_state / 2; gap >= 1; gap = gap / 2)
	{
		for (int i = gap; i < num_state; i++)
		{
			int temp_index = array[i];
			int j = i;
			while (j >= gap && _find_state_on_sorted_index(j - gap)->level > _find_state_on_sorted_index(j)->level)
			{
				array[j] = array[j - gap];
				j -= gap;
			}
			array[j] = temp_index;
		}
	}

#ifdef DDDBUG
	printk("sorted state level: ");
	for(int i=0; i<num_state; i++)
		printk("%d ", _find_state_on_sorted_index(i)->level) ;
	printk("\n");
#endif

	while(--num_state)
	{
		if(_find_state_on_sorted_index(num_state)->level == _find_state_on_sorted_index(num_state-1)->level )
			return false;
	}

	return true;
}

static bool _sys_wakelock_state_name_check(int num_state)
{
	if(1 == num_state)
		return true;

	int *temp_state_array = (int *)mem_malloc(num_state * sizeof(int));
	for (int i = 0; i < num_state; i++){
		temp_state_array[i] = wakelock_context.wakelock_state_array[i].lock_state;
	}

	
	for (int gap = num_state / 2; gap >= 1; gap = gap / 2)
	{
		for (int i = gap; i < num_state; i++)
		{
			int temp_index = temp_state_array[i];
			int j = i;
			while (j >= gap && temp_state_array[j - gap] > temp_state_array[j])
			{
				temp_state_array[j] = temp_state_array[j - gap];
				j -= gap;
			}
			temp_state_array[j] = temp_index;
		}
	}

#ifdef DDDBUG
	printk("sorted state name: ");
	for(int i=0; i<num_state; i++)
		printk("%d ", temp_state_array[i]);
	printk("\n");
#endif

	while(--num_state)
	{
		if(temp_state_array[num_state] == temp_state_array[num_state-1]){
			mem_free(temp_state_array);
			return false;
		}
	}

	mem_free(temp_state_array);
	return true;
}

int sys_wakelock_lock(int lock_state)
{
	sys_wakelock_context_t *wakelock_ctx = sys_wakelock_get_context();
	if (!wakelock_ctx->wakelock_state_array){
		SYS_LOG_ERR("wakelock not init\n");
		return -1;
	}
	bool does_match = false;

	os_mutex_lock(&wakelock_ctx->wakelock_mutex, OS_FOREVER);
	PRINT_MUTEX();
	wakelock_state_t *state = NULL;

	for (int loop = 0; loop < wakelock_ctx->num_state; loop++)
	{
		state = _find_state_on_sorted_index(loop);
		if (lock_state == state->lock_state)
		{
			does_match = true;
			wakelock_ctx->lock_count[loop]++;

			if(1 == wakelock_ctx->lock_count[loop])
			{
				if((INVALID_STATE == wakelock_ctx->tar_state_up && loop >= wakelock_ctx->cur_state)
					|| (INVALID_STATE != wakelock_ctx->tar_state_up && loop >= wakelock_ctx->tar_state_up))
				{
					if(wakelock_ctx->tar_state_down != INVALID_STATE)
						wakelock_ctx->tar_state_down = INVALID_STATE;

					WK_DEBUG("LOCK: tar_state_up(level index): %d, state_name: %d\n", loop, lock_state);
					wakelock_ctx->tar_state_up = loop;
					os_low_prio_work_reschedule(&wakelock_context.work_handle_up_state, OS_NO_WAIT);
				}
			}
			WK_DEBUG("lock state_name:%d,   sorted_level_index:%d   level:%d   lock_count[%d]:%d\n", 
				lock_state, loop, state->level, loop, wakelock_ctx->lock_count[loop]);
			WK_DEBUG("cur_state: %d, tar_state_up: %d, tar_state_down: %d\n", 
				wakelock_ctx->cur_state, wakelock_ctx->tar_state_up, wakelock_ctx->tar_state_down);
			break;
		}
	}
	PRINT_REF_COUNT();
	os_mutex_unlock(&wakelock_ctx->wakelock_mutex);
	PRINT_MUTEX();
	
	if(!does_match)
		return -1;
	
	return 0;
}

int sys_wakelock_unlock(int lock_state)
{
	sys_wakelock_context_t *wakelock_ctx = sys_wakelock_get_context();
	if (!wakelock_ctx->wakelock_state_array){
		SYS_LOG_ERR("wakelock not init\n");
		return -1;
	}
	bool does_match = false;
	
	os_mutex_lock(&wakelock_ctx->wakelock_mutex, OS_FOREVER);
	PRINT_MUTEX();
	wakelock_state_t *state = NULL;

	for (int loop = 0; loop < wakelock_ctx->num_state; loop++)
	{
		state = _find_state_on_sorted_index(loop);
		if (lock_state == state->lock_state)
		{
			does_match = true;
			if (wakelock_ctx->lock_count[loop] > 0) /*允许unlock次数大于Lock次数*/
			{
				wakelock_ctx->lock_count[loop]--;
				if(0 == wakelock_ctx->lock_count[loop])
				{
					if((INVALID_STATE == wakelock_ctx->tar_state_up && loop == wakelock_ctx->cur_state) ||
						(INVALID_STATE != wakelock_ctx->tar_state_up && loop == wakelock_ctx->tar_state_up))
					{
						wakelock_ctx->tar_state_down = loop - 1;
						WK_DEBUG("submit work: cur_state: %d, tar_state_down: %d, timer: %d\n", 
							wakelock_ctx->cur_state, wakelock_ctx->tar_state_down, state->remain_time);
						os_low_prio_work_reschedule(&wakelock_ctx->work_handle_down_state, state->remain_time);
					}
				}
			}

			WK_DEBUG("unlock state_name:%d,   sorted_level_index:%d   level:%d   lock_count[%d]:%d\n", 
				lock_state, loop, state->level, loop, wakelock_ctx->lock_count[loop]);
			WK_DEBUG("cur_state: %d, tar_state_up: %d, tar_state_down: %d\n", 
				wakelock_ctx->cur_state, wakelock_ctx->tar_state_up, wakelock_ctx->tar_state_down);
			break;
		}
	}
	PRINT_REF_COUNT();
	os_mutex_unlock(&wakelock_ctx->wakelock_mutex);
	PRINT_MUTEX();

	if(!does_match)
		return -1;
	
	return 0;
}

int sys_wakelock_check_lock_count(int lock_state)
{
	sys_wakelock_context_t *wakelock_ctx = sys_wakelock_get_context();
	if (!wakelock_ctx->wakelock_state_array){
		SYS_LOG_ERR("wakelock not init\n");
		return -1;
	}

	os_mutex_lock(&wakelock_ctx->wakelock_mutex, OS_FOREVER);
	//PRINT_MUTEX();
	wakelock_state_t *state = NULL;
	int count = -1;

	for (int loop = 0; loop < wakelock_ctx->num_state; loop++)
	{
		state = _find_state_on_sorted_index(loop);
		if (lock_state == state->lock_state)
		{
			count = wakelock_ctx->lock_count[loop];
			break;
		}
	}
	os_mutex_unlock(&wakelock_ctx->wakelock_mutex);
	//PRINT_MUTEX();
	return count;
}

int sys_wakelock_init(wakelock_state_t *states, int num_state, wakelock_callback cb)
{
	if (wakelock_context.wakelock_state_array){
		SYS_LOG_ERR("wakelock already inited\n");
		return -1;
	}
	if (!states || num_state <= 0 || !cb){
		SYS_LOG_ERR("wakelock init failed: wrong paramters\n");
		return -1;
	}
		
	os_mutex_init(&wakelock_context.wakelock_mutex);
	os_delayed_work_init(&wakelock_context.work_handle_up_state, _sys_wakelock_up_state);
	os_delayed_work_init(&wakelock_context.work_handle_down_state, _sys_wakelock_down_state);

	wakelock_context.wakelock_state_array = states;
	wakelock_context.num_state = num_state;
	wakelock_context.user_callback = cb;
	wakelock_context.sorted_level = (int *)mem_malloc(num_state * sizeof(int));
	wakelock_context.lock_count = (int *)mem_malloc(num_state * sizeof(int));
	memset(wakelock_context.lock_count, 0, num_state * sizeof(int));
	for (int i = 0; i < num_state; i++){
		wakelock_context.sorted_level[i] = i;
	}

	if(!_sys_wakelock_state_name_check(num_state))
	{
		SYS_LOG_ERR("wakelock init failed: duplicated state name\n");
		sys_wakelock_deinit();
		return -1;
	}
	if(!_sys_wakelock_sort_level(wakelock_context.sorted_level, num_state))
	{
		SYS_LOG_ERR("wakelock init failed: duplicated state level\n");
		sys_wakelock_deinit();
		return -1;
	}

	/*cur_state默认处于level最高的状态*/
	wakelock_context.cur_state = num_state - 1;
	wakelock_context.tar_state_up = INVALID_STATE;
	wakelock_context.tar_state_down = num_state - 2;
	wakelock_state_t *state = _find_state_on_sorted_index(num_state - 1);

	WK_DEBUG("submit work: cur: %d, tar: %d, timer: %d\n", wakelock_context.cur_state, wakelock_context.tar_state_down, state->remain_time);
	os_low_prio_work_reschedule(&wakelock_context.work_handle_down_state, state->remain_time);

	for (int i = 0; i < num_state; i++){
		state = _find_state_on_sorted_index(i);
		WK_DEBUG("lock_state: %d,  level: %d,  lock_count: %d, remain_time: %d\n", state->lock_state, state->level,
				 wakelock_context.lock_count[i], state->remain_time);
	}

	return 0;
}

int sys_wakelock_deinit(void)
{
	if (!wakelock_context.wakelock_state_array || wakelock_context.num_state <= 0 || !wakelock_context.user_callback){
		SYS_LOG_ERR("wakelock not init\n");
		return -1;
	}

	os_delayed_work_cancel(&wakelock_context.work_handle_up_state);
	os_delayed_work_cancel(&wakelock_context.work_handle_down_state);
	mem_free(wakelock_context.sorted_level);
	mem_free(wakelock_context.lock_count);
	return 0;
}

