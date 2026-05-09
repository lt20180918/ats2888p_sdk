/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA Disk (USB flash and SD Card) backend interface
 */


#ifndef _OTA_BACKEND_DISK_H__
#define _OTA_BACKEND_DISK_H__

#include <ota_backend.h>


typedef struct {
	const char *fpath;
} ota_backend_disk_param_t;


void *ota_backend_disk_init(ota_backend_notify_cb_t cb, ota_backend_disk_param_t *param);
void ota_backend_disk_exit(void *ota_backend);



#endif
