/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#ifndef __OTA_BACKEND_UART_H
#define __OTA_BACKEND_UART_H
#include <ota_backend.h>



typedef struct {
    int (*write)(uint8_t *data, uint32_t size);
    int (*read)(void *buf, uint32_t size, uint32_t timeout_ms);
    void (*clear)(void);
} ota_backend_uart_param_t;


ota_backend_t *ota_backend_uart_init(ota_backend_notify_cb_t cb, ota_backend_uart_param_t *param);
void ota_backend_uart_exit(ota_backend_t *backend);

#endif

