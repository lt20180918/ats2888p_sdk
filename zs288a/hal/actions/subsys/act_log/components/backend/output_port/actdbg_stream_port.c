#include "actdbg_stream_port.h"

struct actdbg_streamdev_reg *actdbg_stream[ACTDBG_STREAM_NUM];

int actdbg_stream_output(actdbg_backend_t *handle, uint8_t *data, uint32_t len) 
{
    for (int i = 0; i < ACTDBG_STREAM_NUM; i++) {
        
        if (actdbg_stream[i] == NULL) {
            continue;
        }

        if (strcmp(actdbg_stream[i]->name, handle->name)) {
            continue;
        }

        if (actdbg_stream[i]->stream_cb) {
            actdbg_stream[i]->stream_cb(data, len);
        }
    }
    return 0;
}

int actdbg_stream_register(struct actdbg_streamdev_reg *streamdev_reg) 
{
    int i;
    int flag;
    if (!streamdev_reg) {
        return -ACTDBG_ERR_INVAL;
    }

    flag = actdbg_osal_irq_lock();
    for (i = 0; i < ACTDBG_STREAM_NUM; i++) {
        if (actdbg_stream[i] == streamdev_reg) {
            actdbg_osal_irq_unlock(flag);
            return -ACTDBG_ERR_EXIST;
        }

        if ((actdbg_stream[i] == NULL)) {
            actdbg_stream[i] = streamdev_reg;
            break;
        } 
    }
    actdbg_osal_irq_unlock(flag);
    
    if (i == ACTDBG_STREAM_NUM) {
        return -ACTDBG_ERR_NOMEM;
    }


    CONFIG_ACTDBG_PRINTK("flow %p\n", actdbg_stream[i]);
    return 0;
}

int actdbg_stream_unregister(struct actdbg_streamdev_reg *streamdev_reg)
{
    int i;
    int flag;
    if (!streamdev_reg) {
        return -ACTDBG_ERR_INVAL;
    }

    flag = actdbg_osal_irq_lock();
    for (i = 0; i < ACTDBG_STREAM_NUM; i++) {
        if (actdbg_stream[i] == streamdev_reg) {
            actdbg_stream[i] = NULL;
            break;
        }
    }
    actdbg_osal_irq_unlock(flag);
    
    if (i == ACTDBG_STREAM_NUM) {
        return -ACTDBG_ERR_EMPTY;
    }

    return 0;
}