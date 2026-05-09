
#include "actdbg_config.h"

#include <kernel.h>
#include <flash.h>

#include <string.h>
#include <errno.h>
#include <partition.h>

#include "components.h"

#define CONFIG_ACTLOG_STORAGE_NAME "spinor"
#define FLASH_DEV_NAME CONFIG_ACTLOG_STORAGE_NAME

/**
 * @brief Open the coredump storage.
 *
 * @return device: storage device
 */

/* 根据指定partition id, 获取对应的storage设备 */
static struct device *flash_buffer_storage_init(int partition_id)
{
    struct device *dev = NULL;
    const struct partition_entry *part;

    if (partition_id) {
		/* 根据partition id，在分区表中找到对应的分区 */
        part = partition_get_part(partition_id);
        if (!part) {
            return NULL;
        }

		if(part->storage_id == STORAGE_ID_NOR){
	        dev = (struct device *) device_get_binding(FLASH_DEV_NAME);
	        if (!dev) {
	            printk("init flash buffer failed spinor\n");
	            return NULL;
	        }
		}else if(part->storage_id == STORAGE_ID_NAND || part->storage_id == STORAGE_ID_BOOTNAND){
#ifdef CONFIG_BLOCK_DEV_FLASH_ACTS
			dev = (struct device *) device_get_binding(CONFIG_BLOCK_DEV_FLASH_NAME);
			if (!dev) {
				printk("init flash buffer failed %s\n", CONFIG_BLOCK_DEV_FLASH_NAME);
				return NULL;
			}
#endif
		}
    } else {
#if defined(CONFIG_SIM_FLASH_ACTS)
        dev = (struct device *)device_get_binding(CONFIG_SIM_FLASH_NAME);
        if (!dev) {
            printk("init flash buffer failed %s\n", CONFIG_SIM_FLASH_NAME);
            return NULL;
        }
#else
        return NULL;
#endif
    }
    return dev;
}

static int actlog_flash_read(const actdbg_stgdev_t *dev, uint8_t *data, uint32_t offset, size_t len) {
    return flash_read((const struct device *)dev, offset, data, len);
}

static int actlog_flash_write(const actdbg_stgdev_t *dev, const uint8_t *data, uint32_t offset, size_t len) {
    return flash_write((const struct device *)dev, offset, data, len);
}

static int actlog_flash_erase(const actdbg_stgdev_t *dev, uint32_t offset, size_t size) {
    return flash_erase((const struct device *)dev, offset, size);
}

/* flash operation */
const struct actdbg_stg_operations operations_instance = {
    .read = actlog_flash_read,
    .write = actlog_flash_write,
    .erase = actlog_flash_erase
};


/* flash buffer init */
void flash_buffer_init(struct actdbg_stgdev_reg *stgdev_reg, const char *name, char *type_name, int file_id, bool bp_mode, bool flush_enable)
{
    const struct partition_entry *part;

    if (!stgdev_reg) {
        return;
    }
    
    stgdev_reg->stgdev = (const actdbg_stgdev_t *)flash_buffer_storage_init(file_id);
    if (!stgdev_reg->stgdev) {
        return;
    }

    part = partition_get_part(file_id);
    if (!part) {
        return;
    }

    stgdev_reg->name = name;
    stgdev_reg->type_name = type_name;
    stgdev_reg->base_addr = part->offset; /* 分区在介质上的字节偏移 */
    stgdev_reg->total_size = part->size; /* 分区总大小 */
    stgdev_reg->ops = &operations_instance;
    stgdev_reg->bypass_enable = bp_mode;
    stgdev_reg->flush_enable = flush_enable;
    

    int ret = actdbg_stg_register(stgdev_reg);
    if (ret < 0) {
        printk("flash_dev 0x%p init failed %d\n", stgdev_reg, ret);
    }
}

void flash_buffer_release(struct actdbg_stgdev_reg *stgdev_reg) {
    int ret = 0;
    if (!stgdev_reg) {
        return;
    }
    ret = actdbg_stg_unregister(stgdev_reg);
    if (ret < 0) {
        printk("flash_dev %p release failed %d\n", stgdev_reg, ret);
        return;
    }
    memset(stgdev_reg, 0, sizeof(struct actdbg_stgdev_reg));
}
