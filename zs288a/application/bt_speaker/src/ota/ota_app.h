/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief OTA application interface
 */

#ifndef __OTA_APP_H__
#define __OTA_APP_H__
#include <zephyr/kernel.h>

#ifdef CONFIG_OTA_BACKEND_DISK
#define OTA_FILE_IN_SDCARD	"/SD:/zs288a_ota.bin"
#define OTA_FILE_IN_UDISK	"/USB:/zs288a_ota.bin"
#endif

#ifdef CONFIG_OTA_APP
#define OTA_BATTERY_LOW_VOLTAGE		(7100000)	/* 7.1V, 30% battery */
#endif

typedef enum {
    OTA_TYPE_BLUETOOTH,
    OTA_TYPE_DISK,
    OTA_TYPE_UART,
} ota_type_t;

typedef enum {
    OTA_STATE_FAILED,
    OTA_STATE_OK,
} ota_state_t;


int ota_app_init_bluetooth(void);
bool ota_is_in_process(void);
void ota_set_process(bool flag);

void ota_app_main(void);
void ota_enter(ota_type_t type);
int ota_start(ota_type_t type);
#ifdef CONFIG_OTA_BACKEND_DISK
bool check_ota_file_exist(char *path);
#endif

#endif
