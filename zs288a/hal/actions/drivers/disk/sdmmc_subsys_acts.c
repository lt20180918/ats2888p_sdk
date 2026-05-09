/*
 * Copyright 2022 NXP
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * SDMMC disk driver using zephyr SD subsystem
 */
#define DT_DRV_COMPAT actions_sdmmc_disk

#include <sd/sdmmc_acts.h>
#include <zephyr/drivers/disk.h>
#include <partition/partition.h>

typedef enum
{
	SDMMC_INST0 = 0,
	SDMMC_INST1,
	MAX_SDMMC_DISK_NUM,
} sdmmc_disk_no_t;

struct sdmmc_config {
	const struct device *host_controller;
	uint32_t inst;
};

struct sdmmc_data {
	struct sd_card card;
	char *name;
	uint16_t sector_size;
	uint32_t sector_offset;
	uint32_t sector_cnt;
};

static int disk_sdmmc_access_init(struct disk_info *disk)
{
	const struct device *dev = disk->dev;
	const struct sdmmc_config *cfg = dev->config;
	struct sdmmc_data *data = dev->data;
	int ret;

	ret = sd_init(cfg->host_controller, &data->card);
	return ret;
}

static int disk_sdmmc_access_status(struct disk_info *disk)
{
	const struct device *dev = disk->dev;
	const struct sdmmc_config *cfg = dev->config;
	struct sdmmc_data *data = dev->data;

	if (!sd_poll_card_status(cfg->host_controller, &data->card)) {
		return DISK_STATUS_NOMEDIA;
	}

	return DISK_STATUS_OK;
}

static int disk_sdmmc_access_read(struct disk_info *disk, uint8_t *buf,
				 uint32_t sector, uint32_t count)
{
	const struct device *dev = disk->dev;
	struct sdmmc_data *data = dev->data;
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

	return sdmmc_read_blocks(&data->card, buf, sector, count);
}

static int disk_sdmmc_access_write(struct disk_info *disk, const uint8_t *buf,
				 uint32_t sector, uint32_t count)
{
	const struct device *dev = disk->dev;
	struct sdmmc_data *data = dev->data;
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

	return sdmmc_write_blocks(&data->card, buf, sector, count);
}

static int disk_sdmmc_access_ioctl(struct disk_info *disk, uint8_t cmd, void *buf)
{
	const struct device *dev = disk->dev;
	struct sdmmc_data *data = dev->data;
	const struct partition_entry *parti;

	switch (cmd) {
	case DISK_IOCTL_CTRL_INIT:
		return disk_sdmmc_access_init(disk);
	case DISK_IOCTL_CTRL_DEINIT:
		sdmmc_ioctl(&data->card, DISK_IOCTL_CTRL_SYNC, NULL);
		/* sd_init() will toggle power to SDMMC, so we can just mark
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
		return sdmmc_ioctl(&data->card, cmd, buf);
	}

	return 0;
}

static const struct disk_operations sdmmc_disk_ops = {
	.init = disk_sdmmc_access_init,
	.status = disk_sdmmc_access_status,
	.read = disk_sdmmc_access_read,
	.write = disk_sdmmc_access_write,
	.ioctl = disk_sdmmc_access_ioctl,
};

static struct disk_info sdmmc_disk[MAX_SDMMC_DISK_NUM] = {
	{.ops = &sdmmc_disk_ops},
	{.ops = &sdmmc_disk_ops},
};

static int disk_sdmmc_init(const struct device *dev)
{
	struct sdmmc_data *data = dev->data;
	const struct sdmmc_config *config = dev->config;
	const struct partition_entry *parti;
	struct disk_info *disk_ptr;

	if (config->inst == SDMMC_INST0) {
		sdmmc_disk[0].dev = dev;
		sdmmc_disk[0].name = data->name;
		disk_ptr = &sdmmc_disk[0];
	} else if (config->inst == SDMMC_INST1) {
		sdmmc_disk[1].dev = dev;
		sdmmc_disk[1].name = data->name;
		disk_ptr = &sdmmc_disk[1];
	} else {
		printk("sdmmc disk inst is not allowed > 2\n");
		return -EIO;
	}

	parti = partition_get_stf_part(STORAGE_ID_SD, PARTITION_FILE_ID_UDISK);
	if (parti != NULL) {
		data->sector_offset = parti->offset >> 9;
		data->sector_cnt    = parti->size >> 9;
		printk("sdmmc disk pati, sectors=%d, sector_offset=%d\n",
				data->sector_cnt, data->sector_offset);
	}

	return disk_access_register(disk_ptr);
}

#define DISK_ACCESS_SDMMC_INIT(n)						\
	static const struct sdmmc_config sdmmc_config_##n = {			\
		.inst = n,                                                  \
		.host_controller = DEVICE_DT_GET(DT_INST_PARENT(n)),		\
	};									\
										\
	static struct sdmmc_data sdmmc_data_##n = {				\
		.name = CONFIG_SDMMC_VOLUME##n##_NAME,				\
		.sector_size = CONFIG_SD_SECTOR_SIZE,           \
	};									\
										\
	DEVICE_DT_INST_DEFINE(n,						\
			&disk_sdmmc_init,					\
			NULL,							\
			&sdmmc_data_##n,					\
			&sdmmc_config_##n,					\
			POST_KERNEL,						\
			CONFIG_SD_INIT_PRIORITY,				\
			NULL);

DT_INST_FOREACH_STATUS_OKAY(DISK_ACCESS_SDMMC_INIT)
