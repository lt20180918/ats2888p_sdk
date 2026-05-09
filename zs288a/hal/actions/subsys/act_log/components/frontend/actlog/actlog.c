/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"
#include "actlog_frontend.h"

actlog_inst_t actlog_inst;

char __aligned(ARCH_STACK_PTR_ALIGN) actlog_stack_area[CONFIG_ACTDBG_STACKSIZE];

#ifdef CONFIG_ACTDBG_OSAL_FREERTOS
static void actlog_task_entry(void *p)
#else
static void actlog_task_entry(void *p1, void *p2, void *p3)
#endif
{
    actlog_inst.task_ready = true;

    while(1){
		actdbg_osal_sem_take(actlog_inst.log_sem, ACTDBG_OSAL_FOREVER);
		actlog_handler(&actlog_inst);
    }
}

int actlog_init(actdbg_backend_t *handle)
{  
    //only init once
    if (actlog_inst.init_flag) {
        return 0;
    }

    actlog_inst.handle = handle;

    actlog_inst.log_sem = actdbg_osal_sem_create(0);

    if (handle->fr_rb_cache == NULL) {
        return -ACTDBG_ERR_INVAL;     
    }

    actdbg_rb_init(&handle->fr_rb, handle->fr_rb_size, handle->fr_rb_cache);

    actlog_inst.module_cnt = actlog_module_num_get();

    actlog_inst.task_ready = false;

    actlog_inst.level = 3;

    actdbg_backend_init(handle);

    actlog_module_level_init(&actlog_inst);

    actlog_inst.thread_id = actdbg_osal_thread_create("actlog", actlog_stack_area, CONFIG_ACTDBG_STACKSIZE, CONFIG_ACTDBG_PRIO, actlog_task_entry);
    
    actlog_inst.init_flag = true;

    return 0;
}

int actlog_register_output_backend(uint32_t mode, actdbg_backend_callback_t callback, void *user_data)
{
    int ret;

    if (callback == NULL) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actlog_inst.handle->output_mode & mode) {
        return -ACTDBG_ERR_READY;
    }

    ret = actdbg_backend_user_register(actlog_inst.handle, mode, callback, user_data);
    if (ret == 0) {
        actlog_inst.handle->output_mode |= mode;
    }

    return ret;
}

int actlog_unregister_output_backend(uint32_t mode)
{
    if (actlog_inst.handle->output_mode & mode) {
        actdbg_backend_user_unregister(actlog_inst.handle, mode);
        actlog_inst.handle->output_mode &= ~mode;
        return 0;
    }

    return -ACTDBG_ERR_INVAL;
}

void actlog_increase_thread_priority(void)
{
	actdbg_osal_thread_priority_set(actlog_inst.thread_id, 4);
}

void actlog_decrease_thread_priority(void)
{
	actdbg_osal_thread_priority_set(actlog_inst.thread_id, CONFIG_ACTDBG_PRIO);
}

