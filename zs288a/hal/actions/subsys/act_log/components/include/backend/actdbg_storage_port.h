#ifndef __ACTDBG_STORAGE_PORT_H
#define __ACTDBG_STORAGE_PORT_H

#include <stdio.h>
#include <stdlib.h>
#include "actdbg_backend.h"
#include "actdbg_def.h"
#define ACTDBG_STG_NUM  (CONFIG_ACTDBG_STORAGE_NUM)
//#define ACTDBG_STG_BUF_SIZE (CONFIG_ACTLOG_STORAGE_CACHE_SIZE)

#define ACTDBG_FLZ_MAGIC   (0x205a4c46)

#define STG_WRITE_PAGE_SIZE    (128)
#define STG_WRITE_MIN_SIZE     (4)

typedef void *actdbg_stgdev_t;

struct actdbg_stg_operations {
	int (*read)(const actdbg_stgdev_t *stgdev, uint8_t *buf, uint32_t addr, size_t size);
	int (*write)(const actdbg_stgdev_t *stgdev,const uint8_t *buf, uint32_t addr, size_t size);
	int (*erase)(const actdbg_stgdev_t *stgdev, uint32_t addr, size_t size);
};

struct actdbg_stgdev_reg {
    /* choice stgdev instance handle name */
    const char *name;
    /*stgdev function name eg:paniclog/runtimelog*/
    char *type_name;
    /* get storage device handle ptr */
    const actdbg_stgdev_t *stgdev;
    /* storage base address */
    uint32_t base_addr;
    /* storage total size, bytes unit */
    uint32_t total_size;
    /* storage enable/disable use easyflash manager, 1:enable 0:disable  */
    uint8_t bypass_enable;
    /* storage enable/disable to write , 1: enable 0: disable */
    uint8_t flush_enable;
    /*storage write/read/earse function callback*/
    const struct actdbg_stg_operations *ops;
} __attribute__((aligned(4)));

typedef struct __attribute__((aligned(4))) {

    struct actdbg_stgdev_reg *stgdev_reg;
    /* storage enable/disable to erase , 1: enable 0: disable */
    uint8_t erase_enable;
    /* storage mark the initialization as complete*/
    uint8_t init_flag;
    /* storage current write address, bytes unit*/
    uint32_t log_start_addr;
    uint32_t log_end_addr;
} actdbg_stg_t;

/* compress stream header */
typedef struct __attribute__((aligned(4))){
	uint32_t magic;     /* magic (file format) */
	uint32_t hdr_size;  /* Size of header (bytes) */
	uint32_t img_sz;    /* Size of image body (bytes). */
	uint32_t org_sz;    /* Size of origin data (bytes) */
} actdbg_cmphead_t;

/* out api, user can register stgdev */
int actdbg_stg_register(struct actdbg_stgdev_reg *stgdev_reg);
int actdbg_stg_unregister(struct actdbg_stgdev_reg *stgdev_reg);

/* inner api */
const struct actdbg_stgdev_reg *actdbg_stgdev_find(actdbg_backend_t *handle, char *type_name);
int actdbg_stgdev_get_index(actdbg_backend_t *handle, char *type_name);
int actdbg_stg_flush_enable(actdbg_backend_t *handle, int file_id, int enable);
int actdbg_stg_sync(actdbg_backend_t *handle);
int actdbg_stg_direct(actdbg_backend_t *handle, uint8_t *buf, uint32_t len);
int actdbg_stg_get_used_size(actdbg_backend_t *handle, int file_id);
int actdbg_stg_get_total_size(actdbg_backend_t *handle, int file_id);
int actdbg_stg_write(actdbg_backend_t *handle, int file_id, uint8_t *buf, uint32_t len);
int actdbg_stg_read(actdbg_backend_t *handle, int file_id, uint32_t addr, uint32_t *buf, uint32_t len);
int actdbg_stg_clear(actdbg_backend_t *handle, int file_id);

void flash_buffer_init(struct actdbg_stgdev_reg *stgdev_reg, const char *name, char *type_name, int file_id, bool bp_mode, bool flush_enable);
void flash_buffer_release(struct actdbg_stgdev_reg *stgdev_reg);

#endif
