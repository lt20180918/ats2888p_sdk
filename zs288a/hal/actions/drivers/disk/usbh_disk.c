/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * usbh disk driver using zephyr subsystem
 */
#define DT_DRV_COMPAT actions_usbh_disk

#include <string.h>
#include <zephyr/types.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>
#include <zephyr/device.h>
#include <zephyr/drivers/disk.h>
#include <zephyr/kernel.h>
#include <errno.h>
#include "usbh_core.h"
#include "usbh_msc.h"

//#undef CONFIG_USB_DBG_LEVEL

struct usbh_disk_data {
	char *name;
	struct usbh_msc *msc_class;
	uint16_t sector_size;
	uint32_t sector_cnt;
#if CONFIG_USB_BUFFER_ALIGNMENT > 1
    struct k_mutex lock;
    uint8_t disk_buffer[CONFIG_USBH_DISK_BUFFER_SIZE]
        __aligned(CONFIG_USB_BUFFER_ALIGNMENT); /* MSC Disk internal buffer */
#endif
};

struct usbh_disk_config {
	const struct device *host_controller;
};

static struct usbh_disk_data usbh_cur_disk_data = {
	.name = "USB",
};

int disk_usbh_plugin(struct usbh_msc *msc_class)
{
	struct usbh_disk_data *data = &usbh_cur_disk_data;

    data->sector_size = msc_class->blocksize;
    data->sector_cnt = msc_class->blocknum;
    data->msc_class = msc_class;

	USB_LOG_DBG("%s, sector cnt=0x%x, size=0x%x\n", __func__, data->sector_cnt, data->sector_size);

	return 0;
}

int disk_usbh_plugout(struct usbh_msc *msc_class)
{
	struct usbh_disk_data *data = &usbh_cur_disk_data;

	USB_LOG_DBG("%s\n", __func__);
	data->msc_class = NULL;

	return 0;
}

static int disk_usbh_initialize(struct disk_info *disk)
{
#if CONFIG_USB_BUFFER_ALIGNMENT > 1
    const struct device *dev = disk->dev;
    struct usbh_disk_data*data = dev->data;
    k_mutex_init(&data->lock);
#else
    ARG_UNUSED(disk);
#endif
	return 0;
}

static int disk_usbh_status(struct disk_info *disk)
{
	const struct device *dev = disk->dev;
	struct usbh_disk_data *data = dev->data;

	if (data->msc_class == NULL)
		return DISK_STATUS_NOMEDIA;

	return DISK_STATUS_OK;
}

static int disk_usbh_read(struct disk_info *disk, uint8_t *buff, uint32_t start_sector,
		     uint32_t sector_count)
{
	const struct device *dev = disk->dev;
	struct usbh_disk_data*data = dev->data;

	int ret = 0;

	if ((start_sector >= data->sector_cnt) || (sector_count == 0) || (data->msc_class == NULL)) {
		return -EIO;
	}
	if (start_sector + sector_count > data->sector_cnt) {
		sector_count = data->sector_cnt - start_sector;
	}

	USB_LOG_DBG("-usbh disk read off=0x%x , sec=0x%x\n", start_sector , sector_count);

#if CONFIG_USB_BUFFER_ALIGNMENT > 1
    k_mutex_lock(&data->lock, K_FOREVER);
    if ((((uintptr_t)buff) & (CONFIG_USB_BUFFER_ALIGNMENT - 1)) != 0) {
        USB_LOG_DBG("Unaligned buffer access to USBH MSC may incur performance penalty");
        if (sizeof(data->disk_buffer) < data->sector_size) {
            USB_LOG_ERR("MSC buffer size needs to be increased for "
                "unaligned writes to work");
            k_mutex_unlock(&data->lock);
            return -ENOBUFS;
        }
        uint32_t rlen = sizeof(data->disk_buffer) / data->sector_size;
        uint32_t sector = 0;
        uint8_t *buf_offset = buff;
        while (sector < sector_count) {
            /* Read from disk to card buffer */
            ret = usbh_msc_scsi_read10(data->msc_class, sector + start_sector, data->disk_buffer, rlen);
            if (ret) {
                USB_LOG_ERR("Read failed");
                break;
            }
            /* Copy data from card buffer */
            memcpy(buf_offset, data->disk_buffer, rlen * data->sector_size);
            /* Increase sector count and buffer offset */
            sector += rlen;
            buf_offset += rlen * data->sector_size;
        }
    }
	else {
        ret = usbh_msc_scsi_read10(data->msc_class, start_sector, buff, sector_count);
    }
    k_mutex_unlock(&data->lock);
#else
    ret = usbh_msc_scsi_read10(data->msc_class, start_sector, buff, sector_count);
#endif
    if (ret)
		return -EIO;
	return 0;
}

static int disk_usbh_write(struct disk_info *disk, const uint8_t *buff, uint32_t start_sector,
		      uint32_t sector_count)
{
	const struct device *dev = disk->dev;
	struct usbh_disk_data*data = dev->data;

	int ret = 0;

	if ((start_sector >= data->sector_cnt) || (sector_count == 0) || (data->msc_class == NULL)){
		return -EIO;
	}
	if (start_sector + sector_count > data->sector_cnt) {
		sector_count = data->sector_cnt - start_sector;
	}

    USB_LOG_DBG("-usbh disk write off=0x%x , sec=0x%x\n", start_sector , sector_count);

#if CONFIG_USB_BUFFER_ALIGNMENT > 1
    k_mutex_lock(&data->lock, K_FOREVER);
    if ((((uintptr_t)buff) & (CONFIG_USB_BUFFER_ALIGNMENT - 1)) != 0) {
        USB_LOG_DBG("Unaligned buffer access to USBH MSC may incur performance penalty");
        if (sizeof(data->disk_buffer) < data->sector_size) {
            USB_LOG_ERR("MSC buffer size needs to be increased for "
                "unaligned writes to work");
            k_mutex_unlock(&data->lock);
            return -ENOBUFS;
        }
        uint32_t wlen = sizeof(data->disk_buffer) / data->sector_size;
        uint32_t sector = 0;
        const uint8_t *buf_offset = buff;
        while (sector < sector_count) {
            memcpy(data->disk_buffer, buf_offset, wlen * data->sector_size);
            ret = usbh_msc_scsi_write10(data->msc_class, sector + start_sector, data->disk_buffer, wlen);
            if (ret) {
                USB_LOG_ERR("Write failed");
                break;
            }
            /* Increase sector count and buffer offset */
            sector += wlen;
            buf_offset += wlen * data->sector_size;
        }
    }
    else {
        ret = usbh_msc_scsi_write10(data->msc_class, start_sector, buff, sector_count);
    }
    k_mutex_unlock(&data->lock);
#else
    ret = usbh_msc_scsi_write10(data->msc_class, start_sector, buff, sector_count);
#endif
    if (ret)
        return -EIO;
    return 0;
}

static int disk_usbh_ioctl(struct disk_info *disk, uint8_t cmd, void *buff)
{
	const struct device *dev = disk->dev;
	struct usbh_disk_data*data = dev->data;

	int ret = 0;

	switch (cmd) {
	case DISK_IOCTL_CTRL_INIT:
		disk_usbh_initialize(disk);
		break;
	case DISK_IOCTL_CTRL_DEINIT:
		break;
	case DISK_IOCTL_CTRL_SYNC:
		printk("-usbh sync\n");
		break;
	case DISK_IOCTL_GET_SECTOR_COUNT:
		*(uint32_t *)buff = data->sector_cnt;
		break;
    case DISK_IOCTL_GET_SECTOR_SIZE:
        *(uint32_t *)buff = data->sector_size;
        break;
    case DISK_IOCTL_GET_ERASE_BLOCK_SZ:
        *(uint32_t *)buff = data->sector_size;
        break;
	default:
		return -EINVAL;
	}

	return ret;
}

struct disk_operations disk_usbh_operation = {
	.init		= disk_usbh_initialize,
	.status		= disk_usbh_status,
	.read		= disk_usbh_read,
	.write		= disk_usbh_write,
	.ioctl		= disk_usbh_ioctl,
};

struct disk_info disk_usbh_mass = {
	.ops		= &disk_usbh_operation,
};

static int disk_usbh_init(const struct device *dev)
{
	struct usbh_disk_data*data = dev->data;

	disk_usbh_mass.dev = dev;
    disk_usbh_mass.name = data->name;

	disk_access_register(&disk_usbh_mass);

	return 0;
}

#define DISK_ACCESS_USB_INIT(n)								\
	static const struct usbh_disk_config usbh_disk_config_##n = {};	\
	DEVICE_DT_INST_DEFINE(n,								\
			&disk_usbh_init,								\
			NULL,											\
			&usbh_cur_disk_data,							\
			&usbh_disk_config_##n,								\
			POST_KERNEL,									\
			CONFIG_USBH_INIT_PRIORITY,						\
			NULL);

DT_INST_FOREACH_STATUS_OKAY(DISK_ACCESS_USB_INIT)

