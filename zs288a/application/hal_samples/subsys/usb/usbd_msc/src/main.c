/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/storage/disk_access.h>

#include "usbd_core.h"
#include "usbd_msc.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(_msc_main, LOG_LEVEL_INF);

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#define MSC_IN_EP  0x81
#define MSC_OUT_EP 0x01

#define USBD_VID           0x10D6
#define USBD_PID           0xFFFF
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#define USB_CONFIG_SIZE (9 + MSC_DESCRIPTOR_LEN)

#define MSC_HS_MAX_MPS  512
#define MSC_FS_MAX_MPS  64

#ifdef CONFIG_SOC_SERIES_EAGLE
#define RAM_BLOCK_SIZE  128
#else
#define RAM_BLOCK_SIZE  512
#endif /* CONFIG_SOC_SERIES_EAGLE */
#define RAM_BLOCK_COUNT 1024

u64_t memory_size_mb;
u32_t blk_count;
u32_t blk_size;
static bool disk_init = false;

#ifdef CONFIG_USB_MSC_USE_SD_CARD
static const char *disk_pdrv = "SD";
#else
typedef struct {
    __ALIGNED(4) uint8_t BlockSpace[RAM_BLOCK_SIZE];
} BLOCK_TYPE;
static BLOCK_TYPE mass_block[RAM_BLOCK_COUNT];
#endif

static const uint8_t device_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0200, 0x01)
};

static uint8_t fs_config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x01, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    MSC_DESCRIPTOR_INIT(0x00, MSC_OUT_EP, MSC_IN_EP, MSC_FS_MAX_MPS, 0x02),
};

static uint8_t hs_config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x01, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    MSC_DESCRIPTOR_INIT(0x00, MSC_OUT_EP, MSC_IN_EP, MSC_HS_MAX_MPS, 0x02),
};

static const uint8_t device_quality_descriptor[] = {
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x02, 0x02, 0x01, 0x40, 0x01, 0x00,
};

static const char *string_descriptors[] = {
    (const char[]){0x09, 0x04}, /* Langid */
    "Actions",                  /* Manufacturer */
    "MSC DEMO",                 /* Product */
    "20250807ABEF",             /* Serial Number */
};

static const uint8_t *device_descriptor_callback(uint8_t speed)
{
    struct usb_configuration_descriptor *other_desc = NULL;
    struct usb_configuration_descriptor *curr_desc = NULL;
    if (speed == USB_SPEED_HIGH) {
        other_desc = (void *)fs_config_descriptor;
        curr_desc = (void *)hs_config_descriptor;
    } else {
        other_desc = (void *)hs_config_descriptor;
        curr_desc = (void *)fs_config_descriptor;
    }
    other_desc->bDescriptorType = 0x07;
    curr_desc->bDescriptorType = 0x02;
    return device_descriptor;
}

#ifndef CONFIG_USB_MSC_USE_SD_CARD
static void *self_memcpy(void *dst, const void *src, size_t len);

#define COPY8                                                                                      \
    *d8 = *s8;                                                                                     \
    d8++;                                                                                          \
    s8++;

#define REPEAT8(expr) expr expr expr expr expr expr expr expr
#define REPEAT16(expr) REPEAT8(expr) REPEAT8(expr)

#if defined(UINTPTR_MAX) && UINTPTR_MAX > 0xFFFFFFFF
#define MEM_UNIT       uint64_t
#define ALIGN_MASK     0x7
#define COPY_MEM_UNIT  8
#else
#define MEM_UNIT       uint32_t
#define ALIGN_MASK     0x3
#define COPY_MEM_UNIT  4
#endif

#define COPY_MEM                                                                                   \
    *d_mem = *s_mem;                                                                               \
    d_mem++;                                                                                       \
    s_mem++;

static void *self_memcpy(void *dst, const void *src, size_t len)
{
    uint8_t *d8 = (uint8_t *)dst;
    const uint8_t *s8 = (const uint8_t *)src;

    if (dst == NULL || src == NULL || len == 0) {
        return dst;
    }

    uintptr_t d_align = (uintptr_t)d8 & ALIGN_MASK;
    uintptr_t s_align = (uintptr_t)s8 & ALIGN_MASK;
    MEM_UNIT *d_mem;
    const MEM_UNIT *s_mem;

    if (s_align != d_align) {
        while (len > 64) {
            REPEAT16(COPY8);
            len -= 64;
        }
        while (len > 32) {
            REPEAT8(COPY8);
            len -= 32;
        }

        switch (len) {
            case 31: COPY8;
            case 30: COPY8;
            case 29: COPY8;
            case 28: COPY8;
            case 27: COPY8;
            case 26: COPY8;
            case 25: COPY8;
            case 24: COPY8;
            case 23: COPY8;
            case 22: COPY8;
            case 21: COPY8;
            case 20: COPY8;
            case 19: COPY8;
            case 18: COPY8;
            case 17: COPY8;
            case 16: COPY8;
            case 15: COPY8;
            case 14: COPY8;
            case 13: COPY8;
            case 12: COPY8;
            case 11: COPY8;
            case 10: COPY8;
            case 9:  COPY8;
            case 8:  COPY8;
            case 7:  COPY8;
            case 6:  COPY8;
            case 5:  COPY8;
            case 4:  COPY8;
            case 3:  COPY8;
            case 2:  COPY8;
            case 1:  COPY8;
            default: break;
        }
        return dst;
    }

    uintptr_t align_bytes = (ALIGN_MASK + 1) - d_align;
    if (align_bytes > 0 && align_bytes <= len) {
        while (align_bytes--) {
            COPY8;
            len--;
        }
    }

    d_mem = (MEM_UNIT *)d8;
    s_mem = (const MEM_UNIT *)s8;
    while (len > (COPY_MEM_UNIT * 16)) {
        REPEAT16(COPY_MEM);
        len -= (COPY_MEM_UNIT * 16);
    }
    while (len > COPY_MEM_UNIT) {
        COPY_MEM;
        len -= COPY_MEM_UNIT;
    }

    d8 = (uint8_t *)d_mem;
    s8 = (const uint8_t *)s_mem;
    switch (len) {
        case 3: COPY8;
        case 2: COPY8;
        case 1: COPY8;
        default: break;
    }

    return dst;
}
#endif /* CONFIG_USB_MSC_USE_SD_CARD */

static const uint8_t *config_descriptor_callback(uint8_t speed)
{
    if (speed == USB_SPEED_HIGH) {
        return hs_config_descriptor;
    } else if (speed == USB_SPEED_FULL) {
        return fs_config_descriptor;
    }
    return NULL;
}

static const uint8_t *device_quality_descriptor_callback(uint8_t speed)
{
    return device_quality_descriptor;
}

static const char *string_descriptor_callback(uint8_t speed, uint8_t index)
{
    if (index > 3) {
        return NULL;
    }
    return string_descriptors[index];
}

static const uint8_t *other_speed_descriptor_callback(uint8_t speed)
{
    if (speed == USB_SPEED_HIGH) {
        return fs_config_descriptor;
    } else if (speed == USB_SPEED_FULL) {
        return hs_config_descriptor;
    }
    return NULL;
}

const struct usb_descriptor msc_descriptor = {
    .device_descriptor_callback = device_descriptor_callback,
    .config_descriptor_callback = config_descriptor_callback,
    .device_quality_descriptor_callback = device_quality_descriptor_callback,
    .string_descriptor_callback = string_descriptor_callback,
    .other_speed_descriptor_callback = other_speed_descriptor_callback
};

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
#ifndef CONFIG_USB_MSC_USE_SD_CARD
        if (!disk_init) {
            memset(mass_block, 0, sizeof(mass_block));
        }
#endif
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
    *block_num = blk_count;
    *block_size = blk_size;
}

int usbd_msc_sector_read(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer,
                         uint32_t length)
{
    if (sector >= blk_count) {
        return -1;
    }

#ifdef CONFIG_USB_MSC_USE_SD_CARD
    return disk_access_read(disk_pdrv, buffer, sector, length / blk_size);
#else
    self_memcpy(buffer, mass_block[sector].BlockSpace, length);
    return 0;
#endif
}

int usbd_msc_sector_write(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer,
                          uint32_t length)
{
    if (sector >= blk_count) {
        return -1;
    }

#ifdef CONFIG_USB_MSC_USE_SD_CARD
    LOG_DBG("usbd_msc_sector_write:0x%x, len:%d, blk_cnt:%d", sector, length, length / blk_size);
    return disk_access_write(disk_pdrv, buffer, sector, length / blk_size);
#else
    self_memcpy(mass_block[sector].BlockSpace, buffer, length);
    return 0;
#endif
}

void usbd_msc_is_ready(uint8_t busid, bool is_ready)
{
    if (is_ready && !disk_init) {
        disk_init = true;

#ifdef CONFIG_USB_MSC_USE_SD_CARD
        /* init Storage medium */
        if (disk_access_init(disk_pdrv) != 0) {
            LOG_ERR("Storage init ERROR!");
            disk_init = false;
            return;
        }

        if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_COUNT, &blk_count)) {
            LOG_ERR("Unable to get sector count");
            disk_init = false;
            return;
        }

        if (disk_access_ioctl(disk_pdrv, DISK_IOCTL_GET_SECTOR_SIZE, &blk_size)) {
            LOG_ERR("Unable to get sector size");
            disk_init = false;
            return;
        }

        LOG_INF("SD Card: Block count %u, Sector size %u", blk_count, blk_size);
#else
        blk_count = RAM_BLOCK_COUNT;
        blk_size = RAM_BLOCK_SIZE;
        LOG_INF("RAM Disk: Block count %u, Sector size %u", blk_count, blk_size);
#endif

        u64_t memory_size = (u64_t)blk_count * blk_size;
        LOG_INF("Memory Size: 0x%x%x", (u32_t)(memory_size >> 32),
                (u32_t)(memory_size & 0xffffffff));
    } else if (!is_ready) {
        disk_init = false;
    }

    usbd_msc_disk_ready(busid, is_ready);
}

static struct usbd_interface intf0;
void msc_ram_init(uint8_t busid, uint32_t reg_base)
{
    usbd_desc_register(busid, &msc_descriptor);
    usbd_add_interface(busid, usbd_msc_init_intf(busid, &intf0, MSC_OUT_EP, MSC_IN_EP));
    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int main(void)
{
    while (1) {
        k_sleep(K_MSEC(1000));
    }
    return 0;
}

#include <zephyr/shell/shell.h>
static int shell_msc_media_test(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "start")) {
        msc_ram_init(0, USB_REG_BASE);
    } else if (!strcmp(argv[1], "stop")) {
        usbd_deinitialize(0);
    } else if (!strcmp(argv[1], "ready")) {
        usbd_msc_is_ready(0, true);
    } else if (!strcmp(argv[1], "unready")) {
        usbd_msc_is_ready(0, false);
    }
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_msc_media,
                               SHELL_CMD(test, NULL, "Control MSC media: start|stop|ready|unready",
                                         shell_msc_media_test), );
SHELL_CMD_REGISTER(msc, &usb_msc_media, "MSC media control commands", NULL);
