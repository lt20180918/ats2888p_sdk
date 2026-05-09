/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <dsp.h>
#include <string.h>
#include <mem_manager.h>
#include <sdfs.h>
#ifdef CONFIG_LOAD_IMAGE_FROM_FS
#include <fs/fs.h>
#endif /* LOAD_IMAGE_FROM_FS */

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(dsphal_img, CONFIG_LOG_DEFAULT_LEVEL);

int dsp_create_image(const char *name, struct dsp_imageinfo *image)
{
#ifdef CONFIG_LOAD_IMAGE_FROM_FS
	char dsp_image_path[32];

	snprintf(dsp_image_path, sizeof(dsp_image_path), "%s%s", CONFIG_DSP_IMAGE_PATH, name);
	if (fs_open(&image->filp, dsp_image_path, FS_O_READ)) {
		LOG_ERR("cannot find dsp image \"%s\"", dsp_image_path);
		image->size = 0;
		return -1;
	}
	image->size = 0x1000;
#else
	char sdfs_k_name[23];

	memcpy(sdfs_k_name, "/NOR:K/", sizeof("/NOR:K/"));
	strcat(sdfs_k_name, name);
	if (sd_fmap(sdfs_k_name, (void **)&image->ptr, (int *)&image->size)) {
		if (sd_fmap(name, (void **)&image->ptr, (int *)&image->size)) {
			LOG_ERR("cannot find dsp image \"%s\"", name);
			return -1;
		}
	}
#endif

	image->name = name;
	return 0;
}

void dsp_free_image(const struct dsp_imageinfo *image)
{
#ifdef CONFIG_LOAD_IMAGE_FROM_FS
	if (fs_close((struct fs_file_t *)&image->filp)) {
		LOG_ERR("cannot close file \"%s\"", image->name);
	}
#endif
}


