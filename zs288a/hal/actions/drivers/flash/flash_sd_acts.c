/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/drivers/flash.h>
#include <zephyr/logging/log.h>
#include <errno.h>
#include <soc.h>
#include <sd/sd_acts.h>

LOG_MODULE_REGISTER(flash_sd_acts, CONFIG_SD_LOG_LEVEL);

static const struct flash_parameters flash_sd_parameters = {
	.write_block_size = CONFIG_SD_SECTOR_SIZE,
	.erase_value = 0x00,
};

extern int card_read_blocks(struct sd_card *card,
                                uint8_t *rbuf,
                                uint32_t start_block,
                                uint32_t num_blocks);
extern int card_write_blocks(struct sd_card *card,
                                const uint8_t *wbuf,
                                uint32_t start_block,
                                uint32_t num_blocks);

static const struct flash_parameters *
flash_sd_acts_get_parameters(const struct device *dev)
{
	ARG_UNUSED(dev);

	return &flash_sd_parameters;
}

static int flash_sd_acts_read(const struct device *dev, off_t offset, void *data, size_t len)
{
	const struct device *sd_dev = device_get_binding("SD");
	struct sd_data *sd_data = sd_dev->data;
	struct sd_card *card = sd_data->card;

	LOG_DBG("%s, offset=0x%08x, len=0x%08x", __func__, (u32_t)offset, (u32_t)len);

	if ((sd_dev == NULL) || (sd_data == NULL) || (card == NULL)
	    || (sd_data->used_flag == 0)) {
		LOG_ERR("please init SD. sd_dev=%p, sd_data=%p, card=%p, used=%d",
		        sd_dev, sd_data, card, sd_data->used_flag);
        return -1;
	}

    if (((offset % CONFIG_SD_SECTOR_SIZE) != 0)
	    || ((len % CONFIG_SD_SECTOR_SIZE != 0))) {
        LOG_ERR("offset=0x%x; len=0x%x not sector align.\n", (u32_t)offset, (u32_t)len);
        return -1;
    }

	return card_read_blocks(card, data, offset >> 9, len >> 9);
}

static int flash_sd_acts_write(const struct device *dev, off_t offset, const void *data, size_t len)
{
	const struct device *sd_dev = device_get_binding("SD");
	struct sd_data *sd_data = sd_dev->data;
	struct sd_card *card = sd_data->card;

	LOG_DBG("%s, offset=0x%08x, len=0x%08x\n", __func__, (u32_t)offset, (u32_t)len);

	if ((sd_dev == NULL) || (sd_data == NULL) || (card == NULL)
	    || (sd_data->used_flag == 0)) {
		LOG_ERR("please init SD. sd_dev=%p, sd_data=%p, card=%p, used=%d",
		        sd_dev, sd_data, card, sd_data->used_flag);
        return -1;
	}

    if (((offset % CONFIG_SD_SECTOR_SIZE) != 0)
	    || ((len % CONFIG_SD_SECTOR_SIZE != 0))) {
		LOG_ERR("offset=0x%x; len=0x%x not sector align.\n", (u32_t)offset, (u32_t)len);
        return -1;
    }

	return card_write_blocks(card, data, offset >> 9, len >> 9);
}

static int flash_sd_acts_erase(const struct device *dev, off_t offset, size_t size)
{
	LOG_DBG("%s, offset=0x%08x, len=0x%08x", __func__, (u32_t)offset, (u32_t)size);

	return 0;
}

static struct flash_driver_api flash_sd_acts_api = {
	.read = flash_sd_acts_read,
	.write = flash_sd_acts_write,
	.erase = flash_sd_acts_erase,
	.get_parameters = flash_sd_acts_get_parameters,
};

DEVICE_DEFINE(flash_sd_acts, "flash_sd", NULL, NULL, NULL,
                    NULL, POST_KERNEL, 35, &flash_sd_acts_api);
