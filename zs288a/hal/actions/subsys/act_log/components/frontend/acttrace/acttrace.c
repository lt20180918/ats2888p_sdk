#include "actdbg_backend.h"
#include "acttrace_frontend.h"

acttrace_inst_t acttrace_inst;

static char __aligned(ARCH_STACK_PTR_ALIGN) acttrace_stack_area[CONFIG_ACTDBG_STACKSIZE];

#ifdef CONFIG_ACTDBG_OSAL_FREERTOS
static void acttrace_task_entry(void *p)
#else
static void acttrace_task_entry(void *p1, void *p2, void *p3)
#endif
{
    acttrace_inst.task_ready = true;

    while(1){
		actdbg_osal_sem_take(acttrace_inst.trace_sem, ACTDBG_OSAL_FOREVER);
		acttrace_handler(&acttrace_inst);
    }
}

int acttrace_init(actdbg_backend_t *handle)
{  
    //only init once
    if (acttrace_inst.init_flag) {
        return 0;
    }

    acttrace_inst.handle = handle;

    acttrace_inst.trace_sem = actdbg_osal_sem_create(0);

    if (handle->fr_rb_cache == NULL) {
        return -ACTDBG_ERR_INVAL;     
    }

    actdbg_rb_init(&handle->fr_rb, handle->fr_rb_size, handle->fr_rb_cache);

    acttrace_inst.task_ready = false;

    actdbg_backend_init(handle);

    acttrace_inst.thread_id = actdbg_osal_thread_create("acttrace", acttrace_stack_area, CONFIG_ACTDBG_STACKSIZE, CONFIG_ACTDBG_PRIO, acttrace_task_entry);

    acttrace_inst.init_flag = true;

    actdbg_osal_ms_sleep(500);

    return 0;
}

