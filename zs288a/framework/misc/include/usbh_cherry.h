#ifndef USBH_CHERRY_H
#define USBH_CHERRY_H

#ifdef CONFIG_CHERRYUSB_HOST

typedef void (*usb_host_hotplug_cb)(uint8_t busid, bool usbh_plugin);
int usb_host_register_cb(usb_host_hotplug_cb call_back);

#endif

#endif  //USBH_CHERRY_H