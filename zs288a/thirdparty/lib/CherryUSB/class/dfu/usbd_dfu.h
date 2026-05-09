/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef USBD_DFU_H
#define USBD_DFU_H

#include "usb_dfu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DFU_MODE_RUNTIME = 0,
    DFU_MODE_UPGRADE,
} dfu_mode_t;

typedef enum {
    DFU_DNLOAD_STATE_DONE = 0,
    DFU_DNLOAD_STATE_BUSY = 1,
    DFU_DNLOAD_STATE_ERROR,
} dfu_dnload_state_t;

/* Init dfu interface driver */
struct usbd_interface *usbd_dfu_init_intf(struct usbd_interface *intf);

/* Interface functions that need to be implemented by the user */
uint8_t *usbd_dfu_read_flash(uint8_t *src, uint8_t *dest, uint32_t len);
uint16_t usbd_dfu_write_flash(uint8_t *src, uint8_t *dest, uint32_t len);
uint16_t usbd_dfu_erase_flash(uint32_t add);
void usbd_dfu_leave(void);

void usbd_dfu_mode_set(uint8_t mode);
void usbd_dfu_dnload_state_set(uint8_t state);
void usbd_dfu_detach(void);

#ifdef __cplusplus
}
#endif

#endif /* USBD_DFU_H */
