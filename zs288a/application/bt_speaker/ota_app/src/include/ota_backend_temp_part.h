/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA temp part backend interface
 */

#ifndef _OTA_BACKEND_TEMP_PART_H__
#define _OTA_BACKEND_TEMP_PART_H__

#include <ota_backend.h>


#define LZMA_MAGIC      0x414d5a4c

typedef struct lzma_head {
	uint32_t  ih_magic;
	uint32_t ih_hdr_size;    /* Size of image header (bytes). */
	uint32_t ih_img_size;    /* Size of image body (bytes). */
	uint32_t ih_org_size;   /* Size of origin data (bytes) */ 
}lzma_head_t;


/** structure of ota backend temp part init param, Initialized by the user*/
typedef struct {
	/** device name */
	const char *dev_name;
}ota_backend_temp_part_param_t;

/**
 * @brief ota backend temp part init.
 *
 * This routine init backend temp part,calls by ota app.
 *
 * @param cb call back function,to tell ota app start stop upgrade,and upgrade progress.
 * @param param backend temp part init param.
 *
 *return backend if init success.
 *return NULL if init fail.
 */

void *ota_backend_temp_part_init(ota_backend_notify_cb_t cb,
		ota_backend_temp_part_param_t *param);

void ota_backend_temp_part_exit(void *ota_backend);


#endif /* _OTA_BACKEND_TEMP_PART_H__ */
