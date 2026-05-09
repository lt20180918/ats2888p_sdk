/*
 * Copyright (c) 2023, Artinchip Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbd_core.h"
#include "usbd_mtp.h"
#include "usb_osal.h"

#define WCID_VENDOR_CODE 0x01
#define USB0_REG_BASE    DT_REG_ADDR(DT_NODELABEL(usb))

__ALIGN_BEGIN const uint8_t WCID_StringDescriptor_MSOS[18] __ALIGN_END = {
    ///////////////////////////////////////
    /// MS OS string descriptor
    ///////////////////////////////////////
    0x12,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    /* MSFT100 */
    'M', 0x00, 'S', 0x00, 'F', 0x00, 'T', 0x00, /* wcChar_7 */
    '1', 0x00, '0', 0x00, '0', 0x00,            /* wcChar_7 */
    WCID_VENDOR_CODE,                           /* bVendorCode */
    0x00,                                       /* bReserved */
};

__ALIGN_BEGIN const uint8_t WINUSB_WCIDDescriptor[40] __ALIGN_END = {
    ///////////////////////////////////////
    /// WCID descriptor
    ///////////////////////////////////////
    0x28, 0x00, 0x00, 0x00,                   /* dwLength */
    0x00, 0x01,                               /* bcdVersion */
    0x04, 0x00,                               /* wIndex */
    0x01,                                     /* bCount */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, /* bReserved_7 */

    ///////////////////////////////////////
    /// WCID function descriptor
    ///////////////////////////////////////
    0x00, /* bFirstInterfaceNumber */
    0x01, /* bReserved */
    /* MTP */
    'M', 'T', 'P', 0x00, 0x00, 0x00, 0x00, 0x00, /* cCID_8 */
    /*  */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, /* cSubCID_8 */
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00,             /* bReserved_6 */
};

__ALIGN_BEGIN const uint8_t WINUSB_IF0_WCIDProperties[142] __ALIGN_END = {
    ///////////////////////////////////////
    /// WCID property descriptor
    ///////////////////////////////////////
    0x8e, 0x00, 0x00, 0x00, /* dwLength */
    0x00, 0x01,             /* bcdVersion */
    0x05, 0x00,             /* wIndex */
    0x01, 0x00,             /* wCount */

    ///////////////////////////////////////
    /// registry propter descriptor
    ///////////////////////////////////////
    0x84, 0x00, 0x00, 0x00, /* dwSize */
    0x01, 0x00, 0x00, 0x00, /* dwPropertyDataType */
    0x28, 0x00,             /* wPropertyNameLength */
    /* DeviceInterfaceGUID */
    'D', 0x00, 'e', 0x00, 'v', 0x00, 'i', 0x00,  /* wcName_20 */
    'c', 0x00, 'e', 0x00, 'I', 0x00, 'n', 0x00,  /* wcName_20 */
    't', 0x00, 'e', 0x00, 'r', 0x00, 'f', 0x00,  /* wcName_20 */
    'a', 0x00, 'c', 0x00, 'e', 0x00, 'G', 0x00,  /* wcName_20 */
    'U', 0x00, 'I', 0x00, 'D', 0x00, 0x00, 0x00, /* wcName_20 */
    0x4e, 0x00, 0x00, 0x00,                      /* dwPropertyDataLength */

    /* {1D4B2365-4749-48EA-B38A-7C6FDDDD7E26} */
    '{', 0x00, '1', 0x00, 'D', 0x00, '4', 0x00, /* wcData_39 */
    'B', 0x00, '2', 0x00, '3', 0x00, '6', 0x00, /* wcData_39 */
    '5', 0x00, '-', 0x00, '4', 0x00, '7', 0x00, /* wcData_39 */
    '4', 0x00, '9', 0x00, '-', 0x00, '4', 0x00, /* wcData_39 */
    '8', 0x00, 'E', 0x00, 'A', 0x00, '-', 0x00, /* wcData_39 */
    'B', 0x00, '3', 0x00, '8', 0x00, 'A', 0x00, /* wcData_39 */
    '-', 0x00, '7', 0x00, 'C', 0x00, '6', 0x00, /* wcData_39 */
    'F', 0x00, 'D', 0x00, 'D', 0x00, 'D', 0x00, /* wcData_39 */
    'D', 0x00, '7', 0x00, 'E', 0x00, '2', 0x00, /* wcData_39 */
    '6', 0x00, '}', 0x00, 0x00, 0x00,           /* wcData_39 */

};

struct usb_msosv1_descriptor msosv1_desc = {
    .string = (uint8_t *)WCID_StringDescriptor_MSOS,
    .vendor_code = WCID_VENDOR_CODE,
    .compat_id = (uint8_t *)WINUSB_WCIDDescriptor,
    .comp_id_property = (const uint8_t **)&WINUSB_IF0_WCIDProperties,
};

/*!< endpoint address */
#define MTP_IN_EP  0x81
#define MTP_OUT_EP 0x02
#define MTP_INT_EP 0x83

#define USBD_VID           0x33C3
#define USBD_PID           0xFFFF
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

/*!< config descriptor size */
#define USB_CONFIG_SIZE (9 + MTP_DESCRIPTOR_LEN)

#ifdef CONFIG_USB_HS
#define MTP_MAX_MPS 512
#else
#define MTP_MAX_MPS 64
#endif

const uint8_t mtp_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_1, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0201, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, 0x01, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    MTP_DESCRIPTOR_INIT(0x00, MTP_OUT_EP, MTP_IN_EP, MTP_INT_EP, MTP_MAX_MPS, 0x02),
    ///////////////////////////////////////
    /// string0 descriptor
    ///////////////////////////////////////
    USB_LANGID_INIT(USBD_LANGID_STRING),
    ///////////////////////////////////////
    /// string1 descriptor
    ///////////////////////////////////////
    0x14,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'C', 0x00,                  /* wcChar0 */
    'h', 0x00,                  /* wcChar1 */
    'e', 0x00,                  /* wcChar2 */
    'r', 0x00,                  /* wcChar3 */
    'r', 0x00,                  /* wcChar4 */
    'y', 0x00,                  /* wcChar5 */
    'U', 0x00,                  /* wcChar6 */
    'S', 0x00,                  /* wcChar7 */
    'B', 0x00,                  /* wcChar8 */
    ///////////////////////////////////////
    /// string2 descriptor
    ///////////////////////////////////////
    0x26,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'C', 0x00,                  /* wcChar0 */
    'h', 0x00,                  /* wcChar1 */
    'e', 0x00,                  /* wcChar2 */
    'r', 0x00,                  /* wcChar3 */
    'r', 0x00,                  /* wcChar4 */
    'y', 0x00,                  /* wcChar5 */
    'U', 0x00,                  /* wcChar6 */
    'S', 0x00,                  /* wcChar7 */
    'B', 0x00,                  /* wcChar8 */
    ' ', 0x00,                  /* wcChar9 */
    'M', 0x00,                  /* wcChar10 */
    'T', 0x00,                  /* wcChar11 */
    'P', 0x00,                  /* wcChar12 */
    ' ', 0x00,                  /* wcChar13 */
    'D', 0x00,                  /* wcChar14 */
    'E', 0x00,                  /* wcChar15 */
    'M', 0x00,                  /* wcChar16 */
    'O', 0x00,                  /* wcChar17 */
    ///////////////////////////////////////
    /// string3 descriptor
    ///////////////////////////////////////
    0x16,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    '2', 0x00,                  /* wcChar0 */
    '0', 0x00,                  /* wcChar1 */
    '2', 0x00,                  /* wcChar2 */
    '1', 0x00,                  /* wcChar3 */
    '0', 0x00,                  /* wcChar4 */
    '3', 0x00,                  /* wcChar5 */
    '1', 0x00,                  /* wcChar6 */
    '0', 0x00,                  /* wcChar7 */
    '0', 0x00,                  /* wcChar8 */
    '0', 0x00,                  /* wcChar9 */
#ifdef CONFIG_USB_HS
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x02, 0x02, 0x01, 0x40, 0x01, 0x00,
#endif
    0x00};

uint8_t bos_descriptor[] = {0x05, 0x0f, 0x16, 0x00, 0x02, 0x07, 0x10, 0x02, 0x06, 0x00, 0x00,
                            0x00, 0x0a, 0x10, 0x03, 0x00, 0x0f, 0x00, 0x01, 0x01, 0xf4, 0x01};

void usbd_event_handler(uint8_t busid, uint8_t event)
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

#include <string.h>
#include <string.h>
#include "ff.h" /* Declarations of FatFs API */
#include <zephyr/fs/littlefs.h>
/* ELM FatFs provide a DIR struct */
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include <assert.h>

struct usbd_interface intf0;

struct usb_bos_descriptor bos_desc = {.string = bos_descriptor, .string_len = 22};

int usbd_mtp_get_cap(uint64_t *max_capability, uint64_t *free_space)
{
    int ret;
    // struct usbd_mtp_fs_p *usbd_mtp_fs = get_usbd_mtp_fs();
    struct fs_statvfs stat;

    ret = fs_statvfs(ROOT_PATH, &stat);
    if (ret < 0) {
        return ret;
    }

    *max_capability = (uint64_t)stat.f_bsize * stat.f_blocks;
    *free_space = (uint64_t)stat.f_bsize * stat.f_bfree;

    USB_LOG_DBG("max_capability:%lld free_space:%lld\n", *max_capability, *free_space);
    return 0;
}

/* directory operation */
int usbd_mtp_make_dir(const char *path)
{
    return fs_mkdir(path);
}

int usbd_mtp_remove_dir(const char *path)
{
    return fs_unlink(path);
}

void *usbd_mtp_open_dir(const char *path)
{
    int err;
    struct fs_dir_t *dir = usb_osal_malloc(sizeof(struct fs_dir_t));
    fs_dir_t_init(dir);
    err = fs_opendir(dir, path);
    if (err != 0) {
        usb_osal_free(dir);
        return NULL;
    }
    return dir;
}

int usbd_mtp_close_dir(void *d)
{
    int ret;
    struct fs_dir_t *dir = (struct fs_dir_t *)d;
    ret = fs_closedir(dir);
    usb_osal_free(dir);
    return ret;
}

int usbd_mtp_get_file_info(void *d, char *file_name, uint8_t *file_name_len,
                           uint32_t *protection_status)
{
    int ret;
    struct fs_dir_t *dir = (struct fs_dir_t *)d;
    struct fs_dirent entry;

    ret = fs_readdir(dir, &entry);
    if (ret < 0) {
        return 0;
    }
    if (ret || entry.name[0] == 0) {
        return 0;
    }

    *file_name_len = strlen(entry.name);
    strcpy(file_name, entry.name);
    *protection_status = 0;

    return 1; /* if still read the file, please return 1 */
}

static int usbd_mtp_open_file(const char *file, fs_mode_t flag)
{
    int ret;
    struct fs_file_t *pf = usb_osal_malloc(sizeof(struct fs_file_t));
    if (pf == NULL) {
        return -ENOMEM;
    }

    fs_file_t_init(pf);
    ret = fs_open(pf, file, flag);
    if (ret < 0) {
        usb_osal_free(pf);
        return ret;
    }
    return (int)pf;
}

/* file operation */
int usbd_mtp_create_file(const char *path)
{
    return usbd_mtp_open_file(path, FS_O_RDWR | FS_O_CREATE);
}

int usbd_mtp_unlink_file(const char *pathname)
{
    return fs_unlink(pathname);
}

int usbd_mtp_open_file_rdonly(const char *file)
{
    return usbd_mtp_open_file(file, FS_O_READ);
}

int usbd_mtp_open_file_wronly(const char *file)
{
    return usbd_mtp_open_file(file, FS_O_WRITE);
}

int usbd_mtp_close_file(int fd)
{
    int ret = fs_close((struct fs_file_t *)fd);
    usb_osal_free((void *)fd);
    return ret;
}

int usbd_mtp_read_file(int fd, void *buf, size_t len)
{
    int ret = fs_read((struct fs_file_t *)fd, (char *)buf, len);
    return ret;
}

int usbd_mtp_write_file(int fd, const void *buf, size_t len)
{
    int ret = fs_write((struct fs_file_t *)fd, buf, len);
    return ret;
}

uint32_t usbd_mtp_get_file_size(const char *file)
{
    int err;
    struct fs_dirent s;
    err = fs_stat(file, &s);
    if (err < 0) {
        return err;
    }

    return s.size;
}

char *mtp_normalize_path(const char *directory, const char *filename)
{
    char *fullpath;
    char *dst0, *dst, *src;

    /* check parameters */
    assert(filename != NULL);
    assert(directory != NULL);

    if (filename[0] != '/') /* it's a absolute path, use it directly */
    {
        fullpath = usb_osal_malloc(strlen(directory) + strlen(filename) + 2);

        if (fullpath == NULL) {
            return NULL;
        }

        /* join path and file name */
        snprintf(fullpath, strlen(directory) + strlen(filename) + 2, "%s/%s", directory, filename);
    } else {
        fullpath = strdup(filename); /* copy string */

        if (fullpath == NULL) {
            return NULL;
        }
    }

    src = fullpath;
    dst = fullpath;

    dst0 = dst;
    while (1) {
        char c = *src;

        if (c == '.') {
            if (!src[1]) {
                src++; /* '.' and ends */
            } else if (src[1] == '/') {
                /* './' case */
                src += 2;

                while ((*src == '/') && (*src != '\0')) {
                    src++;
                }
                continue;
            } else if (src[1] == '.') {
                if (!src[2]) {
                    /* '..' and ends case */
                    src += 2;
                    goto up_one;
                } else if (src[2] == '/') {
                    /* '../' case */
                    src += 3;

                    while ((*src == '/') && (*src != '\0')) {
                        src++;
                    }
                    goto up_one;
                }
            }
        }

        /* copy up the next '/' and erase all '/' */
        while ((c = *src++) != '\0' && c != '/') {
            *dst++ = c;
        }

        if (c == '/') {
            *dst++ = '/';
            while (c == '/') {
                c = *src++;
            }

            src--;
        } else if (!c) {
            break;
        }

        continue;

    up_one:
        dst--;
        if (dst < dst0) {
            usb_osal_free(fullpath);
            return NULL;
        }
        while (dst0 < dst && dst[-1] != '/') {
            dst--;
        }
    }

    *dst = '\0';

    /* remove '/' in the end of path if exist */
    dst--;
    if ((dst != fullpath) && (*dst == '/')) {
        *dst = '\0';
    }

    return fullpath;
}

int usbd_mtp_get_fullpath(char *buf, const char *directory, const char *filename)
{
    char *fullpath;
    fullpath = mtp_normalize_path(directory, filename);
    strcpy(buf, fullpath);
    usb_osal_free(fullpath);
    return 0;
}

#if 1
static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {.type = FS_FATFS, .fs_data = &fat_fs, .mnt_point = "/SD:"};
int usbd_mtp_fs_init(char *path)
{
    int ret;
    mp.mnt_point = path;
    ret = fs_mount(&mp);
    if (ret != 0) {
        printk("Mount %s failed.\r\n", path);
        k_msleep(1000);
    }
    return 0;
}
#else
#define DISK_NAME "SD"
struct fs_littlefs lfsfs;
static struct fs_mount_t __mp = {
    .type = FS_LITTLEFS,
    .fs_data = &lfsfs,
    .flags = FS_MOUNT_FLAG_USE_DISK_ACCESS,
};
struct fs_mount_t *mountpoint = &__mp;

static int littlefs_mount(struct fs_mount_t *mp)
{
    static const char *disk_mount_pt = ROOT_PATH;
    static const char *disk_pdrv = DISK_NAME;

    mp->storage_dev = (void *)disk_pdrv;
    mp->mnt_point = disk_mount_pt;

    return fs_mount(mp);
}

int usbd_mtp_fs_init(char *path)
{
    int ret;

    ret = littlefs_mount(mountpoint);
    if (ret != 0) {
        printk("Mount %s failed.\r\n", path);
        k_msleep(1000);
    }
    return 0;
}
#endif

void mtp_init(uint8_t busid, uint32_t reg_base)
{

    usbd_mtp_fs_init(ROOT_PATH);
    usbd_desc_register(busid, mtp_descriptor);
    usbd_msosv1_desc_register(busid, &msosv1_desc);
    usbd_bos_desc_register(busid, &bos_desc);
    usbd_add_interface(busid, usbd_mtp_init_intf(busid, &intf0, MTP_OUT_EP, MTP_IN_EP, MTP_INT_EP));
    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int main(void)
{
    mtp_init(0, USB0_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);

    return 0;
}
