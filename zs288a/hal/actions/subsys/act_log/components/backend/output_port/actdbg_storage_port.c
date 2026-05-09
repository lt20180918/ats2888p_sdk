/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <string.h>
#include "actdbg_storage_port.h"
#include "easyflash.h"
#include "actdbg_fastlz.h"

actdbg_stg_t actdbg_stg[ACTDBG_STG_NUM] = {0};

int actdbg_stg_flush_enable(actdbg_backend_t *handle, int file_id, int enable)
{
    if(file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    actdbg_stg[file_id].stgdev_reg->flush_enable = enable;
    return 0;
}

static int actdbg_buf_flz(actdbg_backend_t *handle, uint32_t write_size)
{
    actdbg_cmphead_t phead = {0};
    uint32_t flz_size = 0;
    uint32_t out_size = 0;
    

    if (!handle->flz_cache || !handle->flz_out_buf) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (handle->flz_out_buf_size < write_size) {
        return -ACTDBG_ERR_NOMEM;
    }

    flz_size = actdbg_flz_compress_level(1, handle->flz_cache, handle->flz_cache_size, handle->stg_write_buf, write_size, handle->flz_out_buf);

    if (flz_size <= 0) {
        return 0;
    }

    phead.magic = ACTDBG_FLZ_MAGIC;
    phead.hdr_size = sizeof(actdbg_cmphead_t);
    phead.org_sz = write_size;
    phead.img_sz = flz_size;

    memcpy(handle->stg_write_buf, &phead, sizeof(actdbg_cmphead_t));
    out_size = sizeof(actdbg_cmphead_t);
    memcpy(&handle->stg_write_buf[out_size], handle->flz_out_buf, flz_size);
    out_size += flz_size; 

    return out_size;
}

int actdbg_stg_get_total_size(actdbg_backend_t *handle, int file_id)
{
    if (file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    return actdbg_stg[file_id].stgdev_reg->total_size;
}


int actdbg_stg_get_used_size(actdbg_backend_t *handle, int file_id)
{
    if (file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg->bypass_enable) {
        return actdbg_stg[file_id].stgdev_reg->total_size;
    } else {
        return ef_log_get_used_size(&actdbg_stg[file_id]);
    }
    
}

static void actdbg_stg_bp_write(int file_id, uint8_t *buf, uint32_t size)
{
    actdbg_stg[file_id].stgdev_reg->ops->erase(actdbg_stg[file_id].stgdev_reg->stgdev, 
                                                actdbg_stg[file_id].stgdev_reg->base_addr, 
                                                actdbg_stg[file_id].stgdev_reg->total_size);

    actdbg_stg[file_id].stgdev_reg->ops->write(actdbg_stg[file_id].stgdev_reg->stgdev, 
                                                buf, 
                                                actdbg_stg[file_id].stgdev_reg->base_addr, 
                                                size);
}

static void actdbg_stg_ef_write(int file_id, uint8_t *buf, uint32_t len)
{
    int ret_val;
    int align_len;
    char write_allign_char[4] = { 0 };

    align_len = len / 4 * 4;

    /* write log to flash */
    ret_val = ef_log_write(&actdbg_stg[file_id], (uint32_t *)buf, align_len);

    /* write last word alignment data */
    if ((ret_val == 0) && (align_len != len)) {
        memcpy(write_allign_char, buf + align_len, len - align_len);
        ef_log_write(&actdbg_stg[file_id], (uint32_t *) write_allign_char, 4);
    }
}

int actdbg_stg_write(actdbg_backend_t *handle, int file_id, uint8_t *buf, uint32_t len)
{

    if(file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    if (!buf || !len) {
        return 0;
    }

    if (actdbg_stg[file_id].stgdev_reg->bypass_enable) {
        actdbg_stg_bp_write(file_id, buf, len);
    } else {
        actdbg_stg_ef_write(file_id, buf, len);
    }

    return len;
}

static int actdbg_stg_bp_read(int file_id, uint32_t addr, uint32_t *buf, uint32_t len)
{
    int ret_val;
    ret_val = actdbg_stg[file_id].stgdev_reg->ops->read(actdbg_stg[file_id].stgdev_reg->stgdev, 
                                                (uint8_t *)buf, 
                                                actdbg_stg[file_id].stgdev_reg->base_addr + addr, 
                                                len);
    if (ret_val != 0) {
        return 0;
    }
    return len;
}

static int actdbg_stg_ef_read(int file_id, uint32_t addr, uint32_t *buf, uint32_t len)
{
    
    int ret_val;
    int copy_len;
    int align_addr;
    char read_allign_buf[4];

    uint8_t *pdata = (uint8_t *) buf;

    align_addr = addr / 4 * 4;

    if (align_addr != addr) {
        copy_len = 4;
        ret_val = ef_log_read(&actdbg_stg[file_id], align_addr, (uint32_t *) read_allign_buf, (size_t *)&copy_len);
        if (ret_val != 0) {
            return 0;
        }
        if (len > (4 - (addr - align_addr))) {
            copy_len = 4 - (addr - align_addr);
        } else {
            copy_len = len;
        }
        memcpy(pdata, read_allign_buf + (addr - align_addr), copy_len);

        addr += copy_len;

        pdata += copy_len;

        len -= copy_len;
    }

    copy_len = len / 4 * 4;

    if (copy_len) {

        ret_val = ef_log_read(&actdbg_stg[file_id], addr, (uint32_t *) pdata, (size_t *)&copy_len);

        if (ret_val != 0) {
            return (pdata - (uint8_t *) buf);
        }

        addr += copy_len;

        pdata += copy_len;

        len -= copy_len;
    }

    if (len) {
        copy_len = 4;
        ret_val = ef_log_read(&actdbg_stg[file_id], addr, (uint32_t *) read_allign_buf, (size_t *)&copy_len);
        if (ret_val != 0) {
            return (pdata - (uint8_t *) buf);
        }

        memcpy(pdata, read_allign_buf, len);

        pdata += len;
    }

    return (pdata - (uint8_t *) buf);
}

//elog is 4bytes allign, support bytes read
int actdbg_stg_read(actdbg_backend_t *handle, int file_id, uint32_t addr, uint32_t *buf, uint32_t len)
{

    if(file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_INVAL;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    if (!buf || !len) {
        return 0;
    }

    if (actdbg_stg[file_id].stgdev_reg->bypass_enable) {
        return actdbg_stg_bp_read(file_id, addr, buf, len);
    } else {
        return actdbg_stg_ef_read(file_id, addr, buf, len);
    }

}

int actdbg_stg_clear(actdbg_backend_t *handle, int file_id)
{
    if(file_id >= ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg == NULL) {
        return -ACTDBG_ERR_EMPTY;
    }

    if (strcmp(actdbg_stg[file_id].stgdev_reg->name, handle->name)) {
        return -ACTDBG_ERR_INVAL;
    }

    if (actdbg_stg[file_id].stgdev_reg->bypass_enable) {
        return actdbg_stg[file_id].stgdev_reg->ops->erase(actdbg_stg[file_id].stgdev_reg->stgdev, 
                                                actdbg_stg[file_id].stgdev_reg->base_addr, 
                                                actdbg_stg[file_id].stgdev_reg->total_size);
    } else {
        return ef_log_clean(&actdbg_stg[file_id]);
    }
    
}

int actdbg_stg_sync(actdbg_backend_t *handle)
{
    int32_t write_size, temp_size;
    int32_t cur_len, total_len;
    cur_len = 0;
    total_len = 0;
    
    if (!handle->stg_write_buf) {
        return -ACTDBG_ERR_INVAL;
    }
    
    temp_size = ACTDBG_MIN(handle->write_buf_size, actdbg_rb_size_get(&handle->stg_rb));

    write_size = actdbg_rb_get(&handle->stg_rb, handle->stg_write_buf, temp_size);
    if (handle->flz_enable) {
        write_size = actdbg_buf_flz(handle, write_size);
    }
   
    if (write_size <= 0) {
        return write_size;
    }

    if (write_size < handle->write_buf_size) {
		memset(&handle->stg_write_buf[write_size], 0, handle->write_buf_size - write_size);
	}

    for (int i = 0; i < ACTDBG_STG_NUM; i++) {

        if (actdbg_stg[i].stgdev_reg == NULL) {
            continue;
        }

        if (!actdbg_stg[i].stgdev_reg->flush_enable) {
            continue;
        }
        
        if (strcmp(actdbg_stg[i].stgdev_reg->name, handle->name)) {
            continue;
        }

        // bypass 
        if(actdbg_stg[i].stgdev_reg->bypass_enable) {
            actdbg_stg_bp_write(i, handle->stg_write_buf, write_size);
            continue;
        } else {
            cur_len = write_size;
            total_len = 0;
            while (cur_len > 0) {
                if(cur_len > STG_WRITE_PAGE_SIZE) {
                    temp_size  = STG_WRITE_PAGE_SIZE;
                } else {
                    temp_size = ACTDBG_ROUND_UP(cur_len, STG_WRITE_MIN_SIZE);
                }

                ef_log_write(&actdbg_stg[i], (const uint32_t *)(&handle->stg_write_buf[total_len]), temp_size);

                cur_len -= temp_size;
                total_len += temp_size;
            }
        }
    }  
    return write_size;
}

int actdbg_stg_direct(actdbg_backend_t *handle, uint8_t *buf, uint32_t len)
{
    for (int i = 0; i < ACTDBG_STG_NUM; i++) {

        if (actdbg_stg[i].stgdev_reg == NULL) {
            continue;
        }

        if (!actdbg_stg[i].stgdev_reg->flush_enable) {
            continue;
        }
        
        if (strcmp(actdbg_stg[i].stgdev_reg->name, handle->name)) {
            continue;
        }

        actdbg_stg_write(handle, i, buf, len);
    }  
    
    return len;
}

const struct actdbg_stgdev_reg *actdbg_stgdev_find(actdbg_backend_t *handle, char *type_name) {
     for (int i = 0; i < ACTDBG_STG_NUM; i++) {
        
        if (actdbg_stg[i].stgdev_reg == NULL) {
            continue;
        }

        if (strcmp(actdbg_stg[i].stgdev_reg->name, handle->name)) {
            continue;
        }

        if (type_name != NULL) {
            if (strcmp(actdbg_stg[i].stgdev_reg->type_name,type_name)) {
                continue;
            }
        }
        
        return actdbg_stg[i].stgdev_reg;             
    }  
    
    return NULL;
}

int actdbg_stgdev_get_index(actdbg_backend_t *handle, char *type_name) {

    for (int i = 0; i < ACTDBG_STG_NUM; i++) {
        if (actdbg_stg[i].stgdev_reg == NULL) {
            continue;
        }

        if (strcmp(actdbg_stg[i].stgdev_reg->name, handle->name)) {
            continue;
        }

        if (type_name == NULL) {
            CONFIG_ACTDBG_PRINTK("storage name :%s, index :%d \n", actdbg_stg[i].stgdev_reg->type_name, i);
            continue;
        } else {
            if (strcmp(actdbg_stg[i].stgdev_reg->type_name, type_name)) {
                continue;
            }
        }

        return i;
    }

    return -ACTDBG_ERR_INVAL;
}

int actdbg_stg_register(struct actdbg_stgdev_reg *stgdev_reg)
{
    int i;
    int flag;
    if (!stgdev_reg) {
        return -ACTDBG_ERR_INVAL;
    }

    flag = actdbg_osal_irq_lock();
    for (i = 0; i < ACTDBG_STG_NUM; i++) {
        if (actdbg_stg[i].stgdev_reg == stgdev_reg) {
            actdbg_osal_irq_unlock(flag);
            return -ACTDBG_ERR_EXIST;
        }

        if ((actdbg_stg[i].stgdev_reg == NULL)) {
            actdbg_stg[i].stgdev_reg = stgdev_reg;
            break;
        } 
    }
    actdbg_osal_irq_unlock(flag);
    
    if (i == ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_NOMEM;
    }

    actdbg_stg[i].erase_enable = true;
    actdbg_stg[i].log_start_addr = 0;
    actdbg_stg[i].log_end_addr = 0;

    CONFIG_ACTDBG_PRINTK("fileid %d stoarge %p base %x size %d mode %s\n", i, 
                            actdbg_stg[i].stgdev_reg->stgdev, 
                            actdbg_stg[i].stgdev_reg->base_addr, 
                            actdbg_stg[i].stgdev_reg->total_size,
                            actdbg_stg[i].stgdev_reg->bypass_enable ? "bp" : "ef");
    
    if(!actdbg_stg[i].stgdev_reg->bypass_enable) {
        ef_log_init(&actdbg_stg[i]);
    }

    return 0;
    
}

int actdbg_stg_unregister(struct actdbg_stgdev_reg *stgdev_reg)
{
    int i;
    int flag;
    if (!stgdev_reg) {
        return -ACTDBG_ERR_INVAL;
    }

    flag = actdbg_osal_irq_lock();
    for (i = 0; i < ACTDBG_STG_NUM; i++) {
        if (actdbg_stg[i].stgdev_reg == stgdev_reg) {
            actdbg_stg[i].stgdev_reg = NULL;
            actdbg_stg[i].init_flag = false;
            break;
        }
    }
    actdbg_osal_irq_unlock(flag);
    
    if (i == ACTDBG_STG_NUM) {
        return -ACTDBG_ERR_EMPTY;
    }

    actdbg_stg[i].erase_enable = false;
    actdbg_stg[i].log_start_addr = 0;
    actdbg_stg[i].log_end_addr = 0;

    return 0;
}
