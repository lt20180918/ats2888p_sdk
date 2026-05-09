#include <os_common_api.h>
#include <msg_manager.h>
#include <mem_manager.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <drivers/usb/usb_aotg_dc.h>

#include "usbd_core.h"
#include "usbh_core.h"
#include "usbh_msc.h"

#include <zephyr/logging/log.h>
#include <usbh_cherry.h>


static usb_host_hotplug_cb hotplug_notify = NULL;

extern int disk_usbh_plugin(struct usbh_msc *msc_class);
extern int disk_usbh_plugout(struct usbh_msc *msc_class);

#ifndef CONFIG_SOC_SERIES_FALCON
void usbh_msc_run(struct usbh_msc *msc_class)
{
	disk_usbh_plugin(msc_class);

	if(hotplug_notify){
		hotplug_notify(msc_class->hport->bus->busid, true);
	}
	else{
		printk("no usb host hotplug callback registered\n");
	}
}

void usbh_msc_stop(struct usbh_msc *msc_class)
{
	disk_usbh_plugout(msc_class);

	if(hotplug_notify){
		hotplug_notify(msc_class->hport->bus->busid, false);
	}
	else{
		printk("no usb host hotplug callback registered\n");
	}
}
#endif

int usb_host_register_cb(usb_host_hotplug_cb call_back)
{
	int ret = -1;
	if(!hotplug_notify){
		ret = 0;
	}

	hotplug_notify = call_back;

	return ret;
}

