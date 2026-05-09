/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA backend interface
 */

#ifndef __OTA_BACKEND_H__
#define __OTA_BACKEND_H__

#include <stream.h>

#define OTA_BACKEND_IOCTL_REPORT_IMAGE_VALID	(0x10001)
#define OTA_BACKEND_IOCTL_REPORT_PROCESS		(0x10002)

#define OTA_BACKEND_UPGRADE_STATE	(1)
#define OTA_BACKEND_UPGRADE_PROGRESS	(2)

/** type of backend*/
typedef enum {
	OTA_BACKEND_TYPE_UNKNOWN,
	OTA_BACKEND_TYPE_CARD,
	OTA_BACKEND_TYPE_BLUETOOTH,
	OTA_BACKEND_TYPE_UART,
	OTA_BACKEND_TYPE_TEMP_PART,
}ota_backend_type_e;

typedef void (*ota_backend_notify_cb_t)(void *backend, int cmd, int state);

/**
 * @brief Logger backend API.
 */
typedef struct {
	/** ota backend init operation Function pointer*/
	//void * (*init)(ota_backend_notify_cb_t cb, void *init_param);
	/** ota backend exit operation Function pointer*/
	//void (*exit)(void *backend);
	/** ota backend open operation Function pointer*/
	int (*open)(void *backend);
	/** ota backend pre read operation Function pointer*/
	int (*pre_read)(void *backend, int offset, unsigned char *buf, int size);
	/** ota backend read operation Function pointer*/
	int (*read)(void *backend, int offset, unsigned char *buf, int size);
	/** ota backend ioctl operation Function pointer*/
	int (*ioctl)(void *backend, int cmd, unsigned int param);
	/** ota backend close operation Function pointer*/
	int (*close)(void *backend);
}ota_backend_api_t;

/** structure of backend*/
typedef struct ota_backend {
	ota_backend_api_t *api;
	ota_backend_type_e type;
	ota_backend_notify_cb_t cb;
}ota_backend_t;

/** enum, ota type*/
typedef enum {
	PROT_OTA_PHONE_APP,
	PROT_OTA_FACTORY_OFFLINE,
	PROT_OTA_DONGLE_PC_CONDIF,
}ota_device_type_e;


/**
 * @brief get backend type
 *
 * This routine provides get backend type
 *
 * @param backend backend of ota
 *
 * @return backend type
 */

static inline int ota_backend_get_type(void *backend)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	return bk->type;
}

/**
 * @brief backend ioctl calls by libota to tell user about ota state or progress.
 *
 * @param backend backend of ota
 *
 * @param cmd user define comand
 *
 * @param param comand value
 *
 * @return 0: success.
 *
 * @return other: fail.

 */

static inline int ota_backend_ioctl(void *backend, int cmd,
				    unsigned int param)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	 if (bk->api->ioctl) {
		 return bk->api->ioctl(backend, cmd, param);
	 }

	return 0;
}

/**
 * @brief read data by backend,calls by libota.
 *
 * @param backend pointer to backend
 *
 * @param offs starting offset to read
 *
 * @param buf out put data buffer pointer
 *
 * @param size bytes user want to read
 *
 * @return 0: read success.
 *
 * @return other: read fail.
 */

static inline int ota_backend_read(void *backend, int offset,
				   unsigned char *buf, int size)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	return bk->api->read(backend, offset, buf, size);
}

static inline int ota_backend_pre_read(void *backend, int offset,
				  unsigned char *buf, int size)
{
	__ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	if (bk->api->pre_read){
		return bk->api->pre_read(backend, offset, buf, size);
	}
	return 0;
}

				   

/**
 * @brief backend open.
 *
 * @param backend pointer to backend
 *
 * @return 0: open success.
 *
 * @return other: open fail.
 */

static inline int ota_backend_open(void *backend)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	return bk->api->open(backend);
}
/**
 * @brief backend close.
 *
 * @param backend pointer to backend
 *
 * @return 0: close success.
 *
 * @return other: close fail.
 */

static inline int ota_backend_close(void *backend)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	return bk->api->close(backend);
}

/**
 * @brief backend init.
 *
 * @param backend pointer to backend
 */

static inline int ota_backend_init(void *backend, ota_backend_type_e type,
				   ota_backend_api_t *api,
				   ota_backend_notify_cb_t cb)
{
	 __ASSERT_NO_MSG(backend);

	ota_backend_t *bk = (ota_backend_t *)backend;
	bk->type = type;
	bk->api = api;
	bk->cb = cb;

	return 0;
}

#endif /* __OTA_BACKEND_H__ */
