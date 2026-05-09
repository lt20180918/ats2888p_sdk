/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include <zephyr/storage/disk_access.h>
#include "usbh_core.h"
#include "usbh_msc.h"
#include "usbh_msc_hal.h"

extern int disk_usbh_plugin(struct usbh_msc *msc_class);
extern int disk_usbh_plugout(struct usbh_msc *msc_class);
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
extern int usbh_hotplug_host_plugin(uint8_t busid);
extern int usbh_hotplug_host_plugout(uint8_t busid);
#endif

static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {
    .type = FS_FATFS,
    .fs_data = &fat_fs,
};

static bool mount_flag = false;
static const char *disk_mount_pt = "/USB:";
struct usbh_msc *cur_msc_class_ptr;

void usbh_disk_run(const char *diskname, struct usbh_msc *msc_class)
{
    int ret = 0;

    mp.mnt_point = disk_mount_pt;

    ret = fs_mount(&mp);
    if (ret == 0) {
        mount_flag = true;
    }

    cur_msc_class_ptr = msc_class;
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    usbh_hotplug_host_plugin(0);
#endif
}

void usbh_disk_stop(const char *diskname, struct usbh_msc *msc_class)
{
    if (mount_flag == true) {
        mount_flag = false;
    }
#if (CONFIG_CHERRYUSB_HOST) && (USB_HOST_DTS_SELECT_HOTPLUG)
    usbh_hotplug_host_plugout(0);
#endif
}

void usbh_fs_unmount(void)
{
    fs_unmount(&mp);
}