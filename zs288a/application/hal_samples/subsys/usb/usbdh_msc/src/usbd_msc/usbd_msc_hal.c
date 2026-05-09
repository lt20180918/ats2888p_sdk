/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/storage/disk_access.h>
#include "usbd_msc_hal.h"
#include "usbd_core.h"
#include "usbd_msc.h"
#include "usbd_msc_hal.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_msc_hal, LOG_LEVEL);

static const char *disk_pdrv = "SD";
u64_t memory_size_mb;
u32_t blk_count;
u32_t blk_size;

const uint8_t msc_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0200, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x01, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    MSC_DESCRIPTOR_INIT(0x00, MSC_OUT_EP, MSC_IN_EP, MSC_MAX_MPS, 0x02),

    ///////////////////////////////////////
    /// string0 descriptor
    ///////////////////////////////////////
    USB_LANGID_INIT(USBD_LANGID_STRING),
    ///////////////////////////////////////
    /// string1 descriptor
    ///////////////////////////////////////
    0x10,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'A', 0x00,                  /* wcChar0 */
    'c', 0x00,                  /* wcChar1 */
    't', 0x00,                  /* wcChar2 */
    'i', 0x00,                  /* wcChar3 */
    'o', 0x00,                  /* wcChar4 */
    'n', 0x00,                  /* wcChar5 */
    's', 0x00,                  /* wcChar6 */

    ///////////////////////////////////////
    /// string2 descriptor
    ///////////////////////////////////////
    0x1a,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'U', 0x00,                  /* wcChar0 */
    'S', 0x00,                  /* wcChar1 */
    'B', 0x00,                  /* wcChar2 */
    ' ', 0x00,                  /* wcChar3 */
    'M', 0x00,                  /* wcChar4 */
    'S', 0x00,                  /* wcChar5 */
    'C', 0x00,                  /* wcChar6 */
    ' ', 0x00,                  /* wcChar7 */
    'D', 0x00,                  /* wcChar8 */
    'E', 0x00,                  /* wcChar9 */
    'M', 0x00,                  /* wcChar10 */
    'O', 0x00,                  /* wcChar11 */

    ///////////////////////////////////////
    /// string3 descriptor
    ///////////////////////////////////////
    0x16,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    '2', 0x00,                  /* wcChar0 */
    '0', 0x00,                  /* wcChar1 */
    '2', 0x00,                  /* wcChar2 */
    '2', 0x00,                  /* wcChar3 */
    '1', 0x00,                  /* wcChar4 */
    '2', 0x00,                  /* wcChar5 */
    '3', 0x00,                  /* wcChar6 */
    '4', 0x00,                  /* wcChar7 */
    '5', 0x00,                  /* wcChar8 */
    '6', 0x00,                  /* wcChar9 */
#ifdef CONFIG_USB_HS
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x00, 0x00, 0x00, 0x40, 0x01, 0x00,
#endif
    0x00};

static void usbd_event_handler(uint8_t busid, uint8_t event)
{
    switch (event) {
    case USBD_EVENT_RESET:
        break;
    case USBD_EVENT_CONNECTED:
        break;
    case USBD_EVENT_DISCONNECTED:
        break;
    case USBD_EVENT_RESUME:
        break;
    case USBD_EVENT_SUSPEND:
        break;
    case USBD_EVENT_CONFIGURED:
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

void usbd_msc_get_cap(uint8_t busid, uint8_t lun, uint32_t *block_num, uint32_t *block_size)
{
    printf("");
    *block_num = blk_count;
    *block_size = blk_size;
}

int usbd_msc_sector_read(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer,
                         uint32_t length)
{
    int ret = 0;
    if (sector < blk_count) {
        ret = disk_access_read(disk_pdrv, buffer, sector, length / blk_size);
    }
    return ret;
}

int usbd_msc_sector_write(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer,
                          uint32_t length)
{
    int ret = 0;
    //	printf("usbd_msc_sector_write:0x%x, len:%d, blk_cnt:%d\n", sector, length, length /
    //blk_size);
    if (sector < blk_count) {
        ret = disk_access_write(disk_pdrv, buffer, sector, length / blk_size);
    }
    return ret;
}

static struct usbd_interface msc_intf;

void usbd_msc_dev_init(uint8_t busid, uintptr_t reg_base)
{
    u64_t tmp, memory_size;

    /* init Storage medium */
    if (disk_access_init(disk_pdrv) != 0) {
        printf("Storage init ERROR!\n");
    }

    if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_COUNT, &blk_count)) {
        printf("Unable to get sector count\n");
    }
    printf("Block count %u\n", blk_count);

    if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_SIZE, &blk_size)) {
        printf("Unable to get sector size\n");
    }
    printf("Sector size %u\n", blk_size);

    memory_size_mb = (u64_t)blk_count * blk_size;

    tmp = blk_count;
    memory_size = tmp * blk_size;
    printf("Memory Size 0x%x%x\n", (u32_t)(memory_size >> 32), (u32_t)(memory_size & 0xffffffff));

    usbd_desc_register(busid, msc_descriptor);

    usbd_add_interface(busid, usbd_msc_init_intf(busid, &msc_intf, MSC_OUT_EP, MSC_IN_EP));

    usbd_msc_disk_ready(busid, 1);

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int usbd_msc_dev_deinit(void)
{
    usbd_deinitialize(0);
    return 0;
}
