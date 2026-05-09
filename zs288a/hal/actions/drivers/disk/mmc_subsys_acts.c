/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * MMC disk driver using zephyr SD subsystem
 */
#define DT_DRV_COMPAT actions_mmc_disk

#include <sd/mmc_acts.h>
#include <zephyr/drivers/disk.h>
#include <partition/partition.h>

typedef enum
{
	MMC_INST0 = 0,
	MMC_INST1,
	MAX_MMC_DISK_NUM,
} mmc_disk_no_t;

struct mmc_config {
	const struct device *host_controller;
	uint32_t inst;
};

struct mmc_data {
	struct sd_card card;
	char *name;
	uint16_t sector_size;
	uint32_t sector_offset;
	uint32_t sector_cnt;
};

static int disk_mmc_access_init(struct disk_info *disk)
{
	const struct device *dev = disk->dev;
	const struct mmc_config *cfg = dev->config;
	struct mmc_data *data = dev->data;
	int ret;

	ret = sd_init(cfg->host_controller, &data->card);
	return ret;
}

static int disk_mmc_access_status(struct disk_info *disk)
{
	const struct device *dev = disk->dev;
	const struct mmc_config *cfg = dev->config;
	struct mmc_data *data = dev->data;

	if (!sd_poll_card_status(cfg->host_controller, &data->card)) {
		return DISK_STATUS_NOMEDIA;
	}

	return DISK_STATUS_OK;
}

static int disk_mmc_access_read(struct disk_info *disk, uint8_t *buf,
				 uint32_t sector, uint32_t count)
{
	const struct device *dev = disk->dev;
	struct mmc_data *data = dev->data;
	struct sd_card *card = &data->card;

	/* If no udisk partition in xml, we use the whole disk as udisk partition */
	if ((data->sector_cnt == 0) && (data->sector_offset == 0)) {
		if (card->status == CARD_INITIALIZED) {
			data->sector_cnt = card->block_count;
		} else {
			printk("Need initialize sd before reading disk\n");
			return -EIO;
		}
	}

	if ((sector >= data->sector_cnt) || (count == 0)) {
		return -EIO;
	}

	if (sector + count > data->sector_cnt) {
		count = data->sector_cnt - sector;
	}

	sector += data->sector_offset;

	return mmc_read_blocks(&data->card, buf, sector, count);
}

static int disk_mmc_access_write(struct disk_info *disk, const uint8_t *buf,
				 uint32_t sector, uint32_t count)
{
	const struct device *dev = disk->dev;
	struct mmc_data *data = dev->data;
	struct sd_card *card = &data->card;

	/* If no udisk partition in xml, we use the whole disk as udisk partition */
	if ((data->sector_cnt == 0) && (data->sector_offset == 0)) {
		if (card->status == CARD_INITIALIZED) {
			data->sector_cnt = card->block_count;
		} else {
			printk("Need initialize sd before writing disk\n");
			return -EIO;
		}
	}

	if ((sector >= data->sector_cnt) || (count == 0)) {
		return -EIO;
	}

	if (sector + count > data->sector_cnt) {
		count = data->sector_cnt - sector;
	}

	sector += data->sector_offset;

	return mmc_write_blocks(&data->card, buf, sector, count);
}

static int disk_mmc_access_ioctl(struct disk_info *disk, uint8_t cmd, void *buf)
{
	const struct device *dev = disk->dev;
	struct mmc_data *data = dev->data;
	const struct partition_entry *parti;

	switch (cmd) {
	case DISK_IOCTL_CTRL_INIT:
		return disk_mmc_access_init(disk);
	case DISK_IOCTL_CTRL_DEINIT:
		mmc_ioctl(&data->card, DISK_IOCTL_CTRL_SYNC, NULL);
		/* sd_init() will toggle power to MMC, so we can just mark
		 * disk as uninitialized
		 */
		return 0;
	case DISK_IOCTL_GET_SECTOR_COUNT:
		/* If it exists udisk partition in xml, output xml udisk info */
		parti = partition_get_stf_part(STORAGE_ID_SD, PARTITION_FILE_ID_UDISK);
		if (parti != NULL) {
			*(uint32_t *)buf = data->sector_cnt;
			return 0;
		}
	default:
		return mmc_ioctl(&data->card, cmd, buf);
	}

	return 0;
}

static const struct disk_operations mmc_disk_ops = {
	.init = disk_mmc_access_init,
	.status = disk_mmc_access_status,
	.read = disk_mmc_access_read,
	.write = disk_mmc_access_write,
	.ioctl = disk_mmc_access_ioctl,
};

static struct disk_info mmc_disk[MAX_MMC_DISK_NUM] = {
	{.ops = &mmc_disk_ops},
	{.ops = &mmc_disk_ops},
};

static int disk_mmc_init(const struct device *dev)
{
	struct mmc_data *data = dev->data;
	const struct mmc_config *config = dev->config;
	const struct partition_entry *parti;
	struct disk_info *disk_ptr;

	if (config->inst == MMC_INST0) {
		mmc_disk[0].dev = dev;
		mmc_disk[0].name = data->name;
		disk_ptr = &mmc_disk[0];
	} else if (config->inst == MMC_INST1) {
		mmc_disk[1].dev = dev;
		mmc_disk[1].name = data->name;
		disk_ptr = &mmc_disk[1];
	} else {
		printk("mmc disk inst is not allowed > 2\n");
		return -EIO;
	}

	parti = partition_get_stf_part(STORAGE_ID_SD, PARTITION_FILE_ID_UDISK);
	if (parti != NULL){
		data->sector_offset = parti->offset >> 9;
		data->sector_cnt    = parti->size >> 9;
		printk("mmc disk pati, sectors=%d, sector_offset=%d\n",
				data->sector_cnt, data->sector_offset);
	}

	return disk_access_register(disk_ptr);
}

#define DISK_ACCESS_MMC_INIT(n)						\
	static const struct mmc_config mmc_config_##n = {			\
		.inst = n,                                                  \
		.host_controller = DEVICE_DT_GET(DT_INST_PARENT(n)),		\
	};									\
										\
	static struct mmc_data mmc_data_##n = {				\
		.name = CONFIG_MMC_VOLUME##n##_NAME,			\
		.sector_size = CONFIG_SD_SECTOR_SIZE,       \
	};									\
										\
	DEVICE_DT_INST_DEFINE(n,						\
			&disk_mmc_init,					\
			NULL,							\
			&mmc_data_##n,					\
			&mmc_config_##n,					\
			POST_KERNEL,						\
			CONFIG_SD_INIT_PRIORITY,				\
			NULL);

DT_INST_FOREACH_STATUS_OKAY(DISK_ACCESS_MMC_INIT)
