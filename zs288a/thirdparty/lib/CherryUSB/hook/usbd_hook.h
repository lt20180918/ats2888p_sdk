/*
* Copyright (c) 2025, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef USBD_HOOK_H
#define USBD_HOOK_H

#include "usbd_core.h"

//==============================================================================
// USB Device (USBD) Hooks
//==============================================================================
//#define CONFIG_USBD_HOOK_MAX  (2)

typedef enum {
    USBD_HOOK_RESET,
    USBD_HOOK_STD_DEV_REQ,
//    USBD_HOOK_CLASS_REQ,
//    USBD_HOOK_INTF_REQ,
//    USBD_HOOK_VENDOR_REQ,
    USBD_HOOK_MAX
} usbd_hook_point_t;

typedef struct {
    union{
    struct usb_setup_packet *setup;
    void *data;
    };
} usbd_hook_context_t;

typedef void (*usbd_hook_func_t)(usbd_hook_context_t *ctx, void *user_data);


typedef struct usbd_hook_entry {
    struct usbd_hook_entry *next;
    bool enabled;
    usbd_hook_point_t hook_point;
    usbd_hook_func_t func;
    usbd_hook_func_t reset_func;
    void *user_data;
    char name[16];
} usbd_hook_entry_t;

// USBD Hook Public API
int usbd_hook_register(uint8_t busid, usbd_hook_point_t point, const char *name,
                      usbd_hook_func_t func, void *user_data);
int usbd_hook_unregister(uint8_t busid, usbd_hook_point_t point, const char *name);

uint32_t usbd_hook_get_count(uint8_t busid, usbd_hook_point_t point);
int usbd_hook_enable(uint8_t busid, usbd_hook_point_t point,
                     const char *name, bool enable);

// USBD Hook private API
void usbd_hook_execute(uint8_t busid, usbd_hook_point_t point, usbd_hook_context_t *ctx);

#endif //USBD_HOOK_H
