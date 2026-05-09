/*
* Copyright (c) 2025, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef USBD_OS_DETECT_H
#define USBD_OS_DETECT_H
#include "usbd_hook.h"

enum usb_os_type {
    USB_OS_UNKNOWN   =  0,
    USB_OS_WIN       =  1,
    USB_OS_APPLE     =  2,
    USB_OS_ANDROID   =  3,
    USB_OS_SWITCH    =  4,
    USB_OS_MAX
};

typedef void (*usbd_os_detect_cb_t)(uint8_t busid, uint8_t os_type);

void usbd_os_detect_init(uint8_t busid, usbd_os_detect_cb_t cb);
uint8_t usbd_os_detect_get_type(uint8_t busid);
const char *usbd_os_detect_get_name(uint8_t os_type);

#endif //USBD_OS_DETECT_H
