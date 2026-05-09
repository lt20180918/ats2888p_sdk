/*
* Copyright (c) 2025 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 * USB Hardware Abstraction Layer powered by CherryUSB & Actions USB hotplug.
 */
#include <soc.h>
#include <drivers/usb/usb_hal.h>

#ifdef CONFIG_CHERRYUSB_HOST
static struct usb_info *host_bus[CONFIG_USBHOST_MAX_BUS];
#endif
#ifdef CONFIG_CHERRYUSB_DEVICE
static struct usb_info *device_bus[CONFIG_USBDEV_MAX_BUS];
#endif

bool usb_driver_register(struct usb_info *usb)
{
#ifdef CONFIG_CHERRYUSB_HOST
    if (usb->role & USB_ROLE_HOST) {
        host_bus[usb->usbh_busid] = usb;
    }
#endif
#ifdef CONFIG_CHERRYUSB_DEVICE
    if (usb->role & USB_ROLE_DEVICE) {
        device_bus[usb->usbd_busid] = usb;
    }
#endif
    return true;
}
struct usb_info *usb_info_get(uint8_t busid, uint8_t role)
{
#ifdef CONFIG_CHERRYUSB_DEVICE
    if (role == USB_ROLE_DEVICE) {
        return device_bus[busid];
    }
#endif
#ifdef CONFIG_CHERRYUSB_HOST
    if (role == USB_ROLE_HOST) {
        return host_bus[busid];
    }
#endif
    return NULL;
}

#ifdef CONFIG_CHERRYUSB_HOST
int usb_hc_init(struct usbh_bus *bus)
{
    struct usb_info *usb_info = usb_info_get(bus->busid,USB_ROLE_HOST);
    if (usb_info == NULL) {
        USB_LOG_ERR("usb_info_get failed");
        return -1;
    }

    if ((!usb_info->host_initialized) && (!usb_info->device_initialized)) {
        usb_dev_init(usb_info->dev);
    }

#ifdef CONFIG_USB_HAL_HOTPLUG
    usb_hotplug_sm_init(&usb_info->sm);
    usb_hotplug_sm_start(&usb_info->sm);
#else
    usb_set_mode(usb_info->dev, USB_MODE_HOST);
#endif
    USB_LOG_INFO("usb_host_stack init success");
    usb_info->host_initialized = true;
    return 0;
}

int usb_hc_deinit(struct usbh_bus *bus)
{
    struct usb_info *usb_info = usb_info_get(bus->busid,USB_ROLE_HOST);
    if (usb_info == NULL) {
        USB_LOG_ERR("usb_info_get failed");
        return -1;
    }

    if (usb_info->role == USB_ROLE_HOST) {
        usb_set_mode(usb_info->dev, USB_MODE_NONE);
    }
    usb_info->host_initialized = false;

    if ((!usb_info->host_initialized) && (!usb_info->device_initialized)) {
        usb_dev_deinit(usb_info->dev);
    }
    return 0;
}
#endif

#ifdef CONFIG_CHERRYUSB_DEVICE
int usb_dc_init(uint8_t busid)
{
    struct usb_info *usb_info = usb_info_get(busid,USB_ROLE_DEVICE);
    if (usb_info == NULL) {
        USB_LOG_ERR("usb_info_get failed");
        return -1;
    }

    if ((!usb_info->host_initialized) && (!usb_info->device_initialized)) {
        usb_dev_init(usb_info->dev);
    }

#ifdef CONFIG_USB_HAL_HOTPLUG
    usb_hotplug_sm_init(&usb_info->sm);
    usb_hotplug_sm_start(&usb_info->sm);
#else
        usb_set_mode(usb_info->dev, USB_MODE_DEVICE);
#endif

    USB_LOG_INFO("usb_device_stack init success");
    usb_info->device_initialized = true;

    return 0;
}

int usb_dc_deinit(uint8_t busid)
{
    struct usb_info *usb_info = usb_info_get(busid,USB_ROLE_DEVICE);
    if (usb_info == NULL) {
        USB_LOG_ERR("usb_info_get failed");
        return -1;
    }

    if (usb_info->role == USB_ROLE_DEVICE) {
        usb_set_mode(usb_info->dev, USB_MODE_NONE);
    }
    usb_info->device_initialized = false;

    if ((!usb_info->host_initialized) && (!usb_info->device_initialized)) {
        usb_dev_deinit(usb_info->dev);
    }
    return 0;
}
#endif

int usb_board_ops_register(struct usb_info *usb, const void *board_handle,const struct usb_board_operations *board_ops)
{
    if (!usb || !board_ops) {
        return -EFAULT;
    }

    usb->board_ops = board_ops;
    usb->board_handle = board_handle;

    USB_LOG_INFO("USB board operations registered\r\n");
    if (board_ops->name) {
        USB_LOG_INFO("Name: %s\r\n", board_ops->name);
    }
    return 0;
}