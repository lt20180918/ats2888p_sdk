/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA Disk (USB flash and SD Card) backend interface
 */


#include <zephyr/fs/fs.h>
#include <file_stream.h>
#include <string.h>
#include <mem_manager.h>
#include "ota_backend_disk.h"

#undef CONFIG_OTA_DISK_DYNAMIC_DETECT

struct ota_backend_disk {
	ota_backend_t backend;
	io_stream_t stream;
	int stream_opened;
	const char *fpath;
};

static int disk_file_is_exist(const char* f_path)
{
	struct fs_dirent *entry;
	int err;

	entry = (struct fs_dirent *)mem_malloc(sizeof(struct fs_dirent));
	if (!entry) {
		return 0;
	}

	err = fs_stat(f_path, entry);
	mem_free(entry);
	if (err) {
		SYS_LOG_INF("file %s not found ", f_path);
		return 0;
	}
	SYS_LOG_INF("file %s found", f_path);
	return 1;
}

int ota_backend_disk_ioctl(void *ota_backend, int cmd, unsigned int param)
{
	ota_backend_t *backend = (ota_backend_t *)ota_backend;
	SYS_LOG_INF("cmd 0x%x: param %d", cmd, param);

	switch (cmd) {
	case OTA_BACKEND_IOCTL_REPORT_PROCESS:
		backend->cb(backend, OTA_BACKEND_UPGRADE_PROGRESS, param);
		break;
	case OTA_BACKEND_IOCTL_REPORT_IMAGE_VALID:
		SYS_LOG_INF("disk image is vaild cmd 0x%X", cmd);
		break;
	default:
		SYS_LOG_ERR("unknow cmd 0x%x", cmd);
		return -EINVAL;
	}
	return 0;
}

int ota_backend_disk_read(void *ota_backend, int offset, uint8_t *buf, int size)
{
	ota_backend_t *backend = (ota_backend_t *)ota_backend;
	struct ota_backend_disk *backend_disk = CONTAINER_OF(backend, struct ota_backend_disk, backend);
	int err;
	int read_size = 0;

	SYS_LOG_INF("offset 0x%x, size %d, buf %p", offset, size, buf);

	err = stream_seek(backend_disk->stream, offset, SEEK_DIR_BEG);
	if (err < 0) {
		SYS_LOG_INF("seek err %d", err);
		return -EIO;
	}

	read_size = stream_read(backend_disk->stream, buf, size);
	if(read_size != size) {
		SYS_LOG_INF("read data err %d", err);
		return -EIO;
	}
	return 0;
}

int ota_backend_disk_open(void *ota_backend)
{
	ota_backend_t *backend = (ota_backend_t *)ota_backend;
	struct ota_backend_disk *backend_disk = CONTAINER_OF(backend, struct ota_backend_disk, backend);
	int err;

	if (!disk_file_is_exist(backend_disk->fpath)) {
		SYS_LOG_ERR("cannot found ota file \'%s\' in disk", backend_disk->fpath);
		return -ENOENT;
	}

	backend_disk->stream = file_stream_create((char *)backend_disk->fpath);
	if (!backend_disk->stream) {
		SYS_LOG_ERR("stream create failed \n");
		return -EIO;
	}

	SYS_LOG_INF("create stream %p", backend_disk->stream);
	err = stream_open(backend_disk->stream, MODE_IN);
	if (err) {
		SYS_LOG_ERR("stream open failed \n");
		return err;
	}

	backend_disk->stream_opened = 1;
	SYS_LOG_INF("open stream %p", backend_disk->stream);
	return 0;
}

int ota_backend_disk_close(void *ota_backend)
{
	ota_backend_t *backend = (ota_backend_t *)ota_backend;
	struct ota_backend_disk *backend_disk = CONTAINER_OF(backend, struct ota_backend_disk, backend);
	int err;

	SYS_LOG_INF("close: type %d", backend->type);

	if (backend_disk->stream)
	{
		err = stream_close(backend_disk->stream);
		if (err)
		{
			SYS_LOG_ERR("stream_close Failed");
			return err;
		}
		stream_destroy(backend_disk->stream);
		backend_disk->stream = NULL;
		SYS_LOG_INF("stream %p closed", backend_disk->stream);
	}

	backend_disk->stream_opened = 0;
	return 0;
}

const ota_backend_api_t ota_backend_api_disk = {
	.open = ota_backend_disk_open,
	.close = ota_backend_disk_close,
	.read = ota_backend_disk_read,
	.ioctl = ota_backend_disk_ioctl,
};





/**
 * @brief Initialize the OTA backend for disk (USB flash and SD Card)
 *
 * @param cb Callback function to notify OTA backend events
 * @param param Parameters for disk backend initialization
 * @return Pointer to the initialized OTA backend, or NULL on failure
 */
void *ota_backend_disk_init(ota_backend_notify_cb_t cb, ota_backend_disk_param_t *param)
{
	/* Check if the disk file path is valid */
	if (!param || !param->fpath) 
	{
		SYS_LOG_ERR("Invalid parameters for disk backend initialization");
		return NULL;
	}

	/* Define the backend structure of disk */
	struct ota_backend_disk *backend_disk;

	/* Allocate memory for the backend_disk structure */
	backend_disk = mem_malloc(sizeof(struct ota_backend_disk));
	if (!backend_disk) {
		SYS_LOG_ERR("malloc failed");
		return NULL;
	}

	/* Initialize the backend_disk structure */
	memset(backend_disk, 0x0, sizeof(struct ota_backend_disk));

	/* ota file path */
	backend_disk->fpath = param->fpath;

	/* Initialize the OTA backend structure */
	ota_backend_init(&backend_disk->backend, OTA_BACKEND_TYPE_CARD, (ota_backend_api_t *) &ota_backend_api_disk, cb);

	/* Check if the disk file exists */
	if (disk_file_is_exist(backend_disk->fpath))
	{
		SYS_LOG_INF("found ota file \'%s\' in disk", backend_disk->fpath);
	}
#ifndef CONFIG_OTA_DISK_DYNAMIC_DETECT
	else 
	{	
		/* If the disk file does not exist, log an error and free the memory */
		SYS_LOG_ERR("cannot found ota file \'%s\' in disk", backend_disk->fpath);
		mem_free(&backend_disk->backend);
		return NULL;
	}
#endif
	return &backend_disk->backend;
}



/* Release the memory corresponding to backend_disk */
void ota_backend_disk_exit(void *ota_backend)
{
	ota_backend_t *backend = (ota_backend_t *)ota_backend;
	struct ota_backend_disk *backend_disk = CONTAINER_OF(backend, struct ota_backend_disk, backend);
	mem_free(backend_disk);
}
