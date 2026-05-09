/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usb_hid_handler, LOG_LEVEL_INF);

#include "usbd_core.h"
#include "usbd_hid.h"

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#ifdef CONFIG_USB_SELF_DEFINED_REPORT
#define HID_INT_OUT_EP 0x02
#endif
/*!< endpoint address */
#define HID_INT_EP      0x82
#define HID_INT_EP_SIZE 64

#define HID_INT_EP_INTERVAL 4

#define USBD_VID           0x10D6
#define USBD_PID           0xffff
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#define HID_STATE_IDLE 0
#define HID_STATE_BUSY 1

#define REPORT_ID_1       1
#define REPORT_ID_2       2
#define HID_SIZE_CONSUMER 2

#define PLAYING_NEXTSONG   0x10
#define PLAYING_PREVSONG   0x20
#define PLAYING_VOLUME_INC 0x01
#define PLAYING_VOLUME_DEC 0x02
#define PLAYING_AND_PAUSE  0x08

#ifndef CONFIG_USB_SELF_DEFINED_REPORT
/*!< config descriptor size */
#define USB_HID_CONFIG_DESC_SIZ 34

/*!< report descriptor size */
#define HID_DEV_REPORT_DESC_SIZE 35
#else
/*!< config descriptor size */
#define USB_HID_CONFIG_DESC_SIZ 41

#define HID_DEV_REPORT_DESC_SIZE 62

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[HID_INT_EP_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[HID_INT_EP_SIZE];
#endif
/*!< global descriptor */
const uint8_t hid_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0002, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_HID_CONFIG_DESC_SIZ, 0x01, 0x01, USB_CONFIG_BUS_POWERED,
                               USBD_MAX_POWER),

    /************** Descriptor of hid device interface ****************/
    /* 09 */
    0x09,                          /* bLength: Interface Descriptor size */
    USB_DESCRIPTOR_TYPE_INTERFACE, /* bDescriptorType: Interface descriptor type */
    0x00,                          /* bInterfaceNumber: Number of Interface */
    0x00,                          /* bAlternateSetting: Alternate setting */
#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    0x02, /* bNumEndpoints */
#else
    0x01, /* bNumEndpoints */
#endif
    0x03, /* bInterfaceClass: HID */
    0x00, /* bInterfaceSubClass : 1=BOOT, 0=no boot */
    0x00, /* nInterfaceProtocol : 0=none, 1=keyboard, 2=mouse */
    0,    /* iInterface: Index of string descriptor */

    /* 18 */
    0x09,                     /* bLength: HID Descriptor size */
    HID_DESCRIPTOR_TYPE_HID,  /* bDescriptorType: HID */
    0x11,                     /* bcdHID: HID Class Spec release number */
    0x01, 0x00,               /* bCountryCode: Hardware target country */
    0x01,                     /* bNumDescriptors: Number of HID class descriptors to follow */
    0x22,                     /* bDescriptorType */
    HID_DEV_REPORT_DESC_SIZE, /* wItemLength: Total length of Report descriptor */
    0x00,

    /******************** Descriptor of Mouse endpoint ********************/
    /* 27 */
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_INT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, HID_INT_EP_INTERVAL,    /* bInterval: Polling Interval */

#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_INT_OUT_EP,               /* bEndpointAddress: Endpoint Address (OUT) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, HID_INT_EP_INTERVAL,    /* bInterval: Polling Interval */
#endif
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
    'H', 0x00,                  /* wcChar4 */
    'I', 0x00,                  /* wcChar5 */
    'D', 0x00,                  /* wcChar6 */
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

/*!< hid device report descriptor */
static const uint8_t hid_dev_report_desc[HID_DEV_REPORT_DESC_SIZE] = {
    /*
     * Report ID: 6
     * USB Audio Volume Control
     */
    0x05,
    0x0c, /* USAGE_PAGE (Consumer) */
    0x09,
    0x01, /* USAGE (Consumer Control) */
    0xa1,
    0x01, /* COLLECTION (Application) */
    0x85,
    REPORT_ID_1, /* Report ID*/
    0x15,
    0x00, /* Logical Minimum (0x00) */
    0x25,
    0x01, /* Logical Maximum (0x01) */
    0x09,
    0xe9, /* USAGE (Volume Up) */
    0x09,
    0xea, /* USAGE (Volume Down) */
    0x09,
    0xe2, /* USAGE (Mute) */
    0x09,
    0xcd, /* USAGE (Play/Pause) */
    0x09,
    0xb5, /* USAGE (Scan Next Track) */
    0x09,
    0xb6, /* USAGE (Scan Previous Track) */
    0x09,
    0xb3, /* USAGE (Fast Forward) */
    0x09,
    0xb7, /* USAGE (Stop) */
    0x75,
    0x01, /* Report Size (0x01) */
    0x95,
    0x08, /* Report Count (0x08) */
    0x81,
    0x42, /* Input() */
    0xc0, /* END_COLLECTION */

#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    /*
     * Report ID: 2
     * User-defined: 63-byte input/output
     */
    /* 0x06, 0xff01,    USAGE_PAGE (Undefined) */
    0x06,
    0x01,
    0xff,
    /* 0x09, 0x00,  USAGE (0) */
    0x09,
    0x0,
    /* 0xa1, 0x80,  COLLECTION (Reserved) */
    0xa1,
    0x80,
    /* 0x85, 0x02,  REPORT_ID (2) */
    0x85,
    REPORT_ID_2,
    /* 0x15, 0x00,  LOGICAL_MINIMUM (0x0) */
    0x15,
    0x00,
    /* 0x26, 0x00ff,    LOGICAL_MAXIMUM (0x00ff) */
    0x26,
    0xff,
    0x00,
    /* 0x75, 0x08,  REPORT_SIZE (8) */
    0x75,
    0x08,
    /* 0x95, 0x3f,  REPORT_COUNT (63) */
    0x95,
    0x3f,
    /* 0x09, 0x00,  USAGE (0) */
    0x09,
    0x0,
    /* 0x81, 0x02,  INPUT (Data, Var, Abs) */
    0x81,
    0x02,
    /* 0x09, 0x00,  USAGE (0) */
    0x09,
    0x0,
    /* 0x91, 0x02,  OUTPUT (Data, Var, Abs) */
    0x91,
    0x02,
    /* 0xc0 ,   END_COLLECTION */
    0xc0,
#endif /* CONFIG_USB_SELF_DEFINED_REPORT */

};

/*!< hid state ! Data can be sent only when state is idle  */
static volatile uint8_t hid_state = HID_STATE_IDLE;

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
        hid_state = HID_STATE_IDLE;
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

/* function ------------------------------------------------------------------*/
static void usbd_hid_int_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    printk("usbd_hid_int_callback\n");
    hid_state = HID_STATE_IDLE;
}

/*!< endpoint call back */
static struct usbd_endpoint hid_in_ep = {.ep_cb = usbd_hid_int_callback, .ep_addr = HID_INT_EP};

static int usb_hid_tx(u8_t *buf, u16_t len)
{
    int ret = usbd_ep_start_write(0, HID_INT_EP, buf, len);
    if (ret < 0) {
        return -1;
    }

    hid_state = HID_STATE_BUSY;
    while (hid_state == HID_STATE_BUSY) {
        ;
    }

    return 0;
}

#ifdef CONFIG_USB_SELF_DEFINED_REPORT
static void usbd_hid_int_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    printk("usbd_hid_int_out_callback\n");
    // usbd_ep_start_read(busid, HID_INT_OUT_EP, read_buffer, HID_INT_EP_SIZE);
}

/*!< endpoint call back */
static struct usbd_endpoint hid_out_ep = {.ep_cb = usbd_hid_int_out_callback,
                                          .ep_addr = HID_INT_OUT_EP};

static int usb_self_hid_tx(u8_t *buf, u16_t len)
{
    if (len >= HID_INT_EP_SIZE) {
        len = HID_INT_EP_SIZE - 1;
    } else if (len < 2) {
        return -1;
    }

    write_buffer[0] = REPORT_ID_2;
    memcpy(&write_buffer[1], buf, len);
    usb_hid_tx(write_buffer, HID_INT_EP_SIZE);
    return 0;
}
#endif

struct usbd_interface intf0;

void hid_dev_init(uint8_t busid, uint32_t reg_base)
{
    usbd_desc_register(busid, hid_descriptor);
    usbd_add_interface(
        busid, usbd_hid_init_intf(busid, &intf0, hid_dev_report_desc, HID_DEV_REPORT_DESC_SIZE));
    usbd_add_endpoint(busid, &hid_in_ep);
#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    usbd_add_endpoint(busid, &hid_out_ep);
#endif
    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int main(void)
{
    hid_dev_init(0, USB_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);
#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    while (1) {
        usbd_ep_start_read(0, HID_INT_OUT_EP, read_buffer, HID_INT_EP_SIZE);
        k_sleep(K_MSEC(20));
    }
#endif
    return 0;
}

static int usb_hid_tx_command(u8_t hid_cmd)
{
    u8_t data[HID_SIZE_CONSUMER], ret;

    memset(data, 0, sizeof(data));
    data[0] = REPORT_ID_1;
    data[1] = hid_cmd;

    ret = usb_hid_tx(data, HID_SIZE_CONSUMER);
    if (ret == 0) {
        memset(data, 0, sizeof(data));
        data[0] = REPORT_ID_1;
        ret = usb_hid_tx(data, HID_SIZE_CONSUMER);
    }

    return ret;
}

int usb_hid_control_pause_play(void)
{
    return usb_hid_tx_command(PLAYING_AND_PAUSE);
}

int usb_hid_control_volume_down(void)
{
    return usb_hid_tx_command(PLAYING_VOLUME_DEC);
}

int usb_hid_control_volume_up(void)
{
    return usb_hid_tx_command(PLAYING_VOLUME_INC);
}

int usb_hid_control_play_next(void)
{
    return usb_hid_tx_command(PLAYING_NEXTSONG);
}

int usb_hid_control_play_prev(void)
{
    return usb_hid_tx_command(PLAYING_PREVSONG);
}

static int shell_hid_media_key_trl(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "down")) {
        usb_hid_control_volume_down();
    } else if (!strcmp(argv[1], "up")) {
        usb_hid_control_volume_up();
    } else if (!strcmp(argv[1], "next")) {
        usb_hid_control_play_next();
    } else if (!strcmp(argv[1], "pre")) {
        usb_hid_control_play_prev();
    } else if (!strcmp(argv[1], "pause")) {
        usb_hid_control_pause_play();
    }
#ifdef CONFIG_USB_SELF_DEFINED_REPORT
    else if (!strcmp(argv[1], "looping")) {
        usb_self_hid_tx(read_buffer, HID_INT_EP_SIZE);
    }
#endif
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_hid_media,
                               SHELL_CMD(hid, NULL, "hid media key control",
                                         shell_hid_media_key_trl), );

SHELL_CMD_REGISTER(key, &usb_hid_media, "hid media key ctrl", NULL);
