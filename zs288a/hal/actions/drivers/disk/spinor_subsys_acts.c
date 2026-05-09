/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * spinor disk driver using zephyr subsystem
 */

#include <string.h>
#include <zephyr/types.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>
#include <zephyr/drivers/disk.h>
#include <errno.h>
#include <zephyr/drivers/flash.h>
#include <partition/partition.h>

#define SPINOR	DT_NODELABEL(spinor)
#define SPINOR2	DT_NODELABEL(spinor2)

#define NOR_SECTOR_SIZE 512
#define NOR_ERASE_SIZE 4096
#define NOR_CACHE_NUM_SECTOR  (NOR_ERASE_SIZE/NOR_SECTOR_SIZE)

const struct device *spinor_dev;
/* lock to protect cache buf */
static struct k_mutex n_mutex;

static u8_t __aligned(4) nor_cache_data[NOR_ERASE_SIZE]  __in_section_unique(bss.common.ram);

static bool  b_cache_valid, b_write_valid;
static uint32_t nor_cache_start_sec;
int disk_spinor_uninit(void);

struct spinor_disk_config {
	char *name;
	const struct device *dev;
	const struct device *ext_dev;
	uint16_t sector_size;
	uint32_t sector_offset;
	uint32_t sector_cnt;
};

static struct spinor_disk_config nor_disk_config = {
	.name = "NOR",
#if IS_ENABLED(DT_NODE_HAS_STATUS(SPINOR, okay))
	.dev = DEVICE_DT_GET(SPINOR),
#endif
#if IS_ENABLED(DT_NODE_HAS_STATUS(SPINOR2, okay))
	.ext_dev = DEVICE_DT_GET(SPINOR2),
#endif
	.sector_size = NOR_SECTOR_SIZE,
	.sector_offset = 0,
	.sector_cnt	= 0,
};

static int disk_spinor_status(struct disk_info *disk)
{
	if (!spinor_dev) {
		return DISK_STATUS_NOMEDIA;
	}
	return DISK_STATUS_OK;
}

static int disk_spinor_initialize(struct disk_info *disk)
{
	if (spinor_dev) {
		return 0;
	}
	return -ENODEV;
}
static int nor_cache_flush(void)
{
	int ret = 0;
	if (b_write_valid) {
		ret =  flash_erase(spinor_dev, nor_cache_start_sec<<9, NOR_ERASE_SIZE);
		ret |= flash_write(spinor_dev, nor_cache_start_sec<<9, nor_cache_data, NOR_ERASE_SIZE);
		b_write_valid = false;
		//qprintk("nor flush off=0x%x\n", nor_cache_start_sec*512);
	}
	return ret;
}
static void nor_cache_buf_update(uint32_t off_sec)
{
	if (off_sec & (NOR_CACHE_NUM_SECTOR-1)) {
		printk("-----error, off_sec=0x%x not align to erase size-----\n", off_sec);
		return;
	}
	if (b_cache_valid) {
		if (off_sec != nor_cache_start_sec) {
			nor_cache_flush();
			nor_cache_start_sec = off_sec;
			flash_read(spinor_dev, nor_cache_start_sec<<9, nor_cache_data, NOR_ERASE_SIZE);
		}
	} else {
		nor_cache_start_sec = off_sec;
		flash_read(spinor_dev, nor_cache_start_sec<<9, nor_cache_data, NOR_ERASE_SIZE);
		b_cache_valid = true;
	}
}

static int disk_spinor_read(struct disk_info *disk, uint8_t *buff, uint32_t start_sector,
		     uint32_t sector_count)
{
	int ret = 0;
	uint32_t nsec, off_sec, sec_index;
	struct spinor_disk_config *cfg = &nor_disk_config;

	if (!spinor_dev) {
		return -ENODEV;
	}

	if ((start_sector >= cfg->sector_cnt) || (sector_count == 0)) {
		return -EIO;
	}
	if (start_sector + sector_count > cfg->sector_cnt) {
		sector_count = cfg->sector_cnt - start_sector;
	}
	start_sector += cfg->sector_offset;

	//printk("-nor disk read off=0x%x , sec=0x%x\n", start_sector , sector_count);
	k_mutex_lock(&n_mutex, K_FOREVER);

	if (b_cache_valid) {
		off_sec = start_sector & (~(NOR_CACHE_NUM_SECTOR-1));
		if (off_sec == nor_cache_start_sec) {
			sec_index = (start_sector & (NOR_CACHE_NUM_SECTOR-1));
			nsec = NOR_CACHE_NUM_SECTOR - sec_index;
			if (nsec > sector_count)
				nsec = sector_count;
			memcpy(buff, nor_cache_data+(sec_index<<9), nsec<<9);
			buff += nsec<<9;
			start_sector += nsec;
			sector_count -= nsec;
		}
	}

	if (sector_count) {
		//nor_cache_flush();
		ret = flash_read(spinor_dev, start_sector<<9, buff, sector_count<<9);
	}
	k_mutex_unlock(&n_mutex);
	if (ret)
		return -EIO;
	return 0;
}

static int disk_spinor_write(struct disk_info *disk, const uint8_t *buff, uint32_t start_sector,
		      uint32_t sector_count)
{
	int ret = 0;
	uint32_t nsec, off_sec, sec_index;
	struct spinor_disk_config *cfg = &nor_disk_config;

	if (!spinor_dev) {
		return -ENODEV;
	}

	if ((start_sector >= cfg->sector_cnt) || (sector_count == 0)){
		return -EIO;
	}
	if (start_sector + sector_count > cfg->sector_cnt) {
		sector_count = cfg->sector_cnt - start_sector;
	}
	start_sector += cfg->sector_offset;

	//printk("-nor disk write off=0x%x , sec=0x%x\n", start_sector*512 , sector_count);
	k_mutex_lock(&n_mutex, K_FOREVER);
	sec_index = (start_sector & (NOR_CACHE_NUM_SECTOR-1));
	if (sec_index) { // offset not align to erase sector
		off_sec = start_sector & (~(NOR_CACHE_NUM_SECTOR-1)) ;
		nor_cache_buf_update(off_sec);
		nsec = NOR_CACHE_NUM_SECTOR - sec_index;
		if (nsec > sector_count)
			nsec = sector_count;
		memcpy(nor_cache_data+(sec_index<<9), buff, nsec<<9);
		buff += nsec<<9;
		start_sector += nsec;
		sector_count -= nsec;
		b_write_valid = true;
		//printk("head off=0x%x\n", nor_cache_start_sec*512);
	}
	if (sector_count >= NOR_CACHE_NUM_SECTOR) {
		nsec = sector_count & (~(NOR_CACHE_NUM_SECTOR-1));
		ret = flash_erase(spinor_dev,  start_sector<<9, nsec<<9);
		ret |= flash_write(spinor_dev, start_sector<<9, buff, nsec<<9);
		if (b_cache_valid && (start_sector <= nor_cache_start_sec) && (nor_cache_start_sec <= start_sector +nsec)) {
			b_cache_valid = false;
			b_write_valid = false;
			printk("nor cache lost off=0x%x\n", nor_cache_start_sec*512);
		}
		buff += nsec<<9;
		start_sector += nsec;
		sector_count -= nsec;
	}

	if (sector_count) { // size  not align to erase sector
		nor_cache_buf_update(start_sector);
		memcpy(nor_cache_data, buff, sector_count<<9);
		//printk("tail off=0x%x\n", nor_cache_start_sec*512);
		b_write_valid = true;
	}

	k_mutex_unlock(&n_mutex);
	if (ret)
		return -EIO;
	return 0;
}

static int disk_spinor_ioctl(struct disk_info *disk, uint8_t cmd, void *buff)
{
	int ret = 0;
	struct spinor_disk_config *cfg = &nor_disk_config;

	if (!spinor_dev)
		return -ENODEV;

	switch (cmd) {
	case DISK_IOCTL_CTRL_INIT:
		return 0;
	case DISK_IOCTL_CTRL_DEINIT:
		return disk_spinor_uninit();
	case DISK_IOCTL_CTRL_SYNC:
		printk("-nor sync\n");
		k_mutex_lock(&n_mutex, K_FOREVER);
		nor_cache_flush();
		k_mutex_unlock(&n_mutex);
		break;
	case DISK_IOCTL_GET_SECTOR_COUNT:
		*(uint32_t *)buff = cfg->sector_cnt;
		break;
    case DISK_IOCTL_GET_SECTOR_SIZE:
        *(uint32_t *)buff = NOR_SECTOR_SIZE;
        break;
    case DISK_IOCTL_GET_ERASE_BLOCK_SZ:
        *(uint32_t *)buff  = NOR_SECTOR_SIZE;
        break;
	default:
		return -EINVAL;
	}

	return ret;
}

struct disk_operations disk_spinor_operation = {
	.init		= disk_spinor_initialize,
	.status		= disk_spinor_status,
	.read		= disk_spinor_read,
	.write		= disk_spinor_write,
	.ioctl		= disk_spinor_ioctl,
};

struct disk_info disk_nor_mass = {
	.ops		= &disk_spinor_operation,
};

static int disk_spinor_init(void)
{
	const struct partition_entry *parti;

	struct spinor_disk_config *cfg = &nor_disk_config;

	k_mutex_init(&n_mutex);
	b_write_valid = b_cache_valid = false;
	spinor_dev = NULL;
	parti = partition_get_stf_part(STORAGE_ID_DATA_NOR, PARTITION_FILE_ID_UDISK);
	if (parti == NULL) {
		printk("spinor disk: sys nor\n");
		parti = partition_get_stf_part(STORAGE_ID_NOR, PARTITION_FILE_ID_UDISK);
        if (parti) {
            spinor_dev = cfg->dev;
        }
    } else {
		printk("spinor disk: data nor\n");
        spinor_dev = cfg->ext_dev;
    }

	if (!spinor_dev) {
		printk("spinor disk: no nor dev\n");
		return -ENODEV;
	}

	if (parti != NULL) {
		cfg->sector_offset = parti->offset >> 9;
		cfg->sector_cnt = parti->size >> 9;
	} else {
		printk("spinor disk: don't exist udisk partition.\n");
		return -ENODEV;
    }
    cfg->sector_size = NOR_SECTOR_SIZE;
    disk_nor_mass.name = cfg->name;

	printk("%s, size=0x%x, off=0x%x secotr\n", __func__, cfg->sector_cnt, cfg->sector_offset);
	disk_access_register(&disk_nor_mass);
	return 0;
}

int disk_spinor_uninit(void)
{
    disk_access_unregister(&disk_nor_mass);

    return 0;
}

SYS_INIT(disk_spinor_init, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT);
