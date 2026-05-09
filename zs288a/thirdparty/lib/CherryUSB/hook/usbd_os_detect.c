/*
* Copyright (c) 2025, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbd_hook.h"
#include "usbd_os_detect.h"

struct usbd_os_detect {
    uint8_t os_type;
    uint8_t busid;
    // uint16_t req_type;
    uint16_t last_req_type;
    bool set_address;
    bool devdesc_first;
    usbd_os_detect_cb_t cb;
} os_detect[CONFIG_USBDEV_MAX_BUS];

const char *usbd_os_type_names[USB_OS_MAX] = {
    [USB_OS_UNKNOWN] = "UNKNOWN",
    [USB_OS_WIN] = "WIN",
    [USB_OS_APPLE] = "APPLE",
    [USB_OS_ANDROID] = "ANDROID",
    [USB_OS_SWITCH] = "SWITCH",
};

void usbd_os_detect_reset(usbd_hook_context_t *ctx, void *user_data)
{
    struct usbd_os_detect *detect = (struct usbd_os_detect *)user_data;
    detect->os_type = USB_OS_UNKNOWN;
    //detect->req_type = 0;
    detect->devdesc_first = false;
    detect->last_req_type = 0;
    detect->set_address = false;
}

void usbd_os_detect_handle(struct usbd_os_detect *detect, struct usb_setup_packet *setup)
{
    uint8_t type = 0U;
    uint8_t index = 0U;
//    usbd_print_setup(setup);
    if (detect->os_type != USB_OS_UNKNOWN) {
        return;
    }
    if (setup->bRequest == USB_REQUEST_SET_ADDRESS) {
        detect->set_address = true;
        return;
    }
    if (setup->bRequest == USB_REQUEST_GET_DESCRIPTOR) {
        type = HI_BYTE(setup->wValue);
        index = LO_BYTE(setup->wValue);
        switch (type) {
            case USB_DESCRIPTOR_TYPE_STRING:
                if(detect->last_req_type == USB_DESCRIPTOR_TYPE_DEVICE) {
                    detect->os_type = USB_OS_APPLE;
                }
            break;
            case USB_DESCRIPTOR_TYPE_CONFIGURATION:
                if (setup->wLength == 0xff) {
                    detect->os_type = USB_OS_WIN;
                }
                else if (detect->devdesc_first) {
                    detect->os_type = USB_OS_SWITCH;
                }
                else {
                    detect->os_type = USB_OS_ANDROID;
                }
            break;
            case USB_DESCRIPTOR_TYPE_DEVICE:
                if (!detect->set_address) {
                    detect->devdesc_first = true;
                }
                break;
            default:
                break;
        }
        detect->last_req_type = type;
    }
    if (detect->os_type != USB_OS_UNKNOWN) {
        USB_LOG_DBG("USB%d host os type: %d\n", detect->busid,detect->os_type);
       if (detect->cb != NULL) {
           detect->cb(detect->busid, detect->os_type);
       }
    }
}

void usbd_os_detect_std_dev_req_hook(usbd_hook_context_t *ctx, void *user_data)
{
    if (ctx == NULL) {
        USB_LOG_ERR("ctx is NULL\r\n");
        return;
    }
    struct usb_setup_packet *setup = ctx->setup;
    usbd_os_detect_handle(user_data, setup);
}

void usbd_os_detect_init(uint8_t busid, usbd_os_detect_cb_t cb)
{
    if (busid >= CONFIG_USBDEV_MAX_BUS) {
        USB_LOG_ERR("Invalid bus id %d\r\n", busid);
        return;
    }
    struct usbd_os_detect *detect = &os_detect[busid];
    detect->os_type = USB_OS_UNKNOWN;
    detect->busid = busid;
    detect->last_req_type = 0;
    detect->set_address = false;
    detect->devdesc_first = false;
    detect->cb = cb;

    usbd_hook_register(busid, USBD_HOOK_STD_DEV_REQ, "os_detect",\
                       usbd_os_detect_std_dev_req_hook, detect);
    usbd_hook_register(busid, USBD_HOOK_RESET, "os_detect_rst",\
                       usbd_os_detect_reset, detect);
}

uint8_t usbd_os_detect_get_type(uint8_t busid)
{
    return os_detect[busid].os_type;
}

const char *usbd_os_detect_get_name(uint8_t os_type)
{
    if (os_type >= USB_OS_MAX) {
        return "INVALID";
    }
    else {
        return usbd_os_type_names[os_type];
    }
}