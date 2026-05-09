/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_operation.h"
#include "actdbg_backend.h"

#define MAX_LINE_LENGTH_BYTES (64)
#define DEFAULT_LINE_LENGTH_BYTES (16)

#define ACTDBG_PREFIX_STR	"#LOG:"
#define ACTDBG_BEGIN_STR	"BEGIN#"
#define ACTDBG_END_STR	    "END#"
#define ACTDBG_ERROR_STR	"ERROR CANNOT DUMP#"

static int actdbg_dump_callback(actdbg_backend_t *handle, uint8_t *data, uint32_t len)
{
    if(handle->flz_enable) {
        if(handle->traverse_cb) {
            handle->traverse_cb(data, len);
        } else {
            actdbg_output_flow(handle, data, len);
        }
        actdbg_osal_ms_sleep(10);
    } else {
        uint32_t read_len = 0;
        uint32_t str_len ;
        while(read_len < len) {
            if(*data) {
    
                str_len = actdbg_strnlen((const char*)data, len - read_len);
                //flow output,do not use CONFIG_ACTDBG_PRINTK
                if(handle->traverse_cb) {
                    handle->traverse_cb(data, str_len);
                } else {
                    actdbg_output_flow(handle, data, str_len);
                }
                    
                read_len += str_len;
                data += str_len;
            } else {
                data++;
                read_len++;
            }
    
        }
    
        actdbg_osal_ms_sleep(1);
    
    }

    
    return 0;
}

int actdbg_transfer(actdbg_backend_t *handle, int file_id)
{
    int traverse_len;
    
    /* Print buffer */
    uint8_t print_buf[CONFIG_ACTDBG_TRANSBUF_SIZE] __attribute__((aligned(4)));
    
    
    if(handle->traverse_cb != NULL) {
        //flush flash ringbuf data to flash
	    actdbg_backend_flush(handle);    
    } 

    traverse_len = actdbg_backend_traverse(handle, file_id, actdbg_dump_callback, print_buf, sizeof(print_buf));
    return traverse_len;
}

int actdbg_stored_dump(actdbg_backend_t *handle, size_t argc, char **argv)
{
    int traverse_len;

    int file_len;

    if (argc < 2) {
        CONFIG_ACTDBG_PRINTK("usage: storage index \n");
        CONFIG_ACTDBG_PRINTK("Support storage list:   \n");
        actdbg_stgdev_get_index(handle, NULL);
        return -ACTDBG_ERR_INVAL;
    }

    uint32_t file_id = strtoul(argv[1], NULL, 16);

    CONFIG_ACTDBG_PRINTK("%s%s\n", ACTDBG_PREFIX_STR, ACTDBG_BEGIN_STR);

    traverse_len = actdbg_transfer(handle, file_id);

    CONFIG_ACTDBG_PRINTK("%s%s\n", ACTDBG_PREFIX_STR, ACTDBG_END_STR);

    file_len = actdbg_backend_get_used_size(handle, file_id);

    if (traverse_len > 0) {
        CONFIG_ACTDBG_PRINTK("Stored printed origin len %d print len %d.\n", file_len, traverse_len);
    } else {
        CONFIG_ACTDBG_PRINTK("Stored verification failed or there is no stored.\n");
    }

    return 0;
}

int actdbg_stored_erase(actdbg_backend_t *handle, size_t argc, char **argv)
{
    int ret = 0;

    if (argc < 2) {
        CONFIG_ACTDBG_PRINTK("usage: storage index \n");
        CONFIG_ACTDBG_PRINTK("Support storage list:   \n");
        actdbg_stgdev_get_index(handle, NULL);
        return -ACTDBG_ERR_INVAL;
    }

    uint32_t file_id = strtoul(argv[1], NULL, 16);

    ret = actdbg_backend_clear(handle, file_id);

    if (ret == 0) {
        CONFIG_ACTDBG_PRINTK("Stored %d erased.\n", file_id);
    } else {
        CONFIG_ACTDBG_PRINTK("Failed to perform erase command: %d\n", ret);
    }

    return 0;
}

int actdbg_stored_query(actdbg_backend_t *handle, size_t argc, char **argv)
{
    int ret = 0;

    if (argc < 2) {
        CONFIG_ACTDBG_PRINTK("usage: storage index \n");
        CONFIG_ACTDBG_PRINTK("Support storage list:   \n");
        actdbg_stgdev_get_index(handle, NULL);
        return -ACTDBG_ERR_INVAL;
    }

    uint32_t file_id = strtoul(argv[1], NULL, 16);

    ret = actdbg_backend_get_used_size(handle, file_id);

    if (ret >= 0) {
        CONFIG_ACTDBG_PRINTK("Stored found %d bytes.\n", ret);
    } else {
        CONFIG_ACTDBG_PRINTK("Failed to perform query: %d\n", ret);
    }
  
    return 0;
}

int actdbg_stored_flush_enable(actdbg_backend_t *handle, size_t argc, char **argv)
{
	if (argc < 3) {
		CONFIG_ACTDBG_PRINTK("usage: storage index enable/disable\n");
        CONFIG_ACTDBG_PRINTK("[warn]Support storage list:   \n");
        actdbg_stgdev_get_index(handle, NULL);
		return -ACTDBG_ERR_INVAL;
	}

	int ret = 0;
    int file_id = strtoul(argv[1], NULL, 10);
	if (!strcmp(argv[2], "enable")) {
		ret = actdbg_output_flush_enable(handle, file_id, 1);
	}else{
		ret = actdbg_output_flush_enable(handle, file_id, 0);
	}

    if (ret == 0) {
        CONFIG_ACTDBG_PRINTK("set %d storage %s\n", file_id, argv[2]);
    } else {
        CONFIG_ACTDBG_PRINTK("Failed to set storage: %d\n", ret);
    }
    
	return 0;

}
