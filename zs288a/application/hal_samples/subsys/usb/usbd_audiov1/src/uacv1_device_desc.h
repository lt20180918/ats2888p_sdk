/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __UACV1_DEVICE_DESC_H__
#define __UACV1_DEVICE_DESC_H__

#include "usbd_core.h"
#include "usb_audio.h"
#include "usb_hid.h"

#include "uacv1_hid_report_desc.h"

/* Define the bit masks corresponding to each channel */
#define CHANNEL_L   (1 << 0)  /* D0: Left Front (L) */
#define CHANNEL_R   (1 << 1)  /* D1: Right Front (R) */
#define CHANNEL_C   (1 << 2)  /* D2: Center (C) */
#define CHANNEL_LFE (1 << 3)  /* D3: Low Frequency Enhancement (LFE) */
#define CHANNEL_LS  (1 << 4)  /* D4: Left Surround (LS) */
#define CHANNEL_RS  (1 << 5)  /* D5: Right Surround (RS) */
#define CHANNEL_LC  (1 << 6)  /* D6: Left of Center (LC) */
#define CHANNEL_RC  (1 << 7)  /* D7: Right of Center (RC) */
#define CHANNEL_S   (1 << 8)  /* D8: Surround (S) */
#define CHANNEL_SL  (1 << 9)  /* D9: Side Left (SL) */
#define CHANNEL_SR  (1 << 10) /* D10: Side Right (SR) */
#define CHANNEL_T   (1 << 11) /* D11: Top (T) */

#define USBD_VID           0x10D6
#define USBD_PID           0xffff
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#ifdef CONFIG_USB_HS
#define EP_INTERVAL 0x04
#else
#define EP_INTERVAL 0x01
#endif

#define EP_INTERVAL_FULL_SPEED  0x01

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define AUDIO_IN_EP 0x82
#endif
#define AUDIO_OUT_EP 0x02

#define AUDIO_IN_FU_ID  0x02
#define AUDIO_OUT_FU_ID 0x05

#define AUDIO_OUT_INTERFACE_NUM 0x01
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define AUDIO_IN_INTERFACE_NUM 0x02
#endif

/* AUDIO Class Config */
#define AUDIO_SPEAKER_FREQ            48000U
#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
#define AUDIO_SPEAKER_OTHER_FREQ      44100U
#define AUDIO_SPEAKER_FREQ_NUM  2
#else
#define AUDIO_SPEAKER_FREQ_NUM  1
#endif

#define AUDIO_SPEAKER_FRAME_SIZE_BYTE 3u
#define AUDIO_SPEAKER_RESOLUTION_BIT  24u
#define SPEAKER_RESOLUTION            (AUDIO_SPEAKER_RESOLUTION_BIT >> 3)

#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
/* Audio speaker AlternateSetting */
#define AUDIO_SPEAKER_FRAME_SIZE_BYTE_ALTER 2u
#define AUDIO_SPEAKER_RESOLUTION_BIT_ALTER  16u
#define SPEAKER_RESOLUTION_ALTER            (AUDIO_SPEAKER_RESOLUTION_BIT_ALTER >> 3)
#endif

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define AUDIO_SPEAKER_CH 2
#define CHANNEL_CONFIG   (CHANNEL_L | CHANNEL_R)

#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG 0x03
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG 0x00
#else
#define AUDIO_SPEAKER_CH 6
#define CHANNEL_CONFIG   (CHANNEL_L | CHANNEL_R | CHANNEL_C | CHANNEL_LFE | CHANNEL_LS | CHANNEL_RS)

#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG 0x03
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH03_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH04_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH05_CONFIG 0x00
#define CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH06_CONFIG 0x00
#endif

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define AUDIO_MIC_FREQ            48000U

#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
#define AUDIO_MIC_OTHER_FREQ      44100U
#define AUDIO_MIC_FREQ_NUM  2
#else
#define AUDIO_MIC_FREQ_NUM  1
#endif

#define AUDIO_MIC_FRAME_SIZE_BYTE 3u
#define AUDIO_MIC_RESOLUTION_BIT  24u
#define MIC_RESOLUTION            (AUDIO_MIC_RESOLUTION_BIT >> 3)
#define AUDIO_MIC_CH              2

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
/* Audio MIC AlternateSetting */
#define AUDIO_MIC_FRAME_SIZE_BYTE_ALTER 2u
#define AUDIO_MIC_RESOLUTION_BIT_ALTER  16u
#define MIC_RESOLUTION_ALTER            (AUDIO_MIC_RESOLUTION_BIT_ALTER >> 3)
#endif

#endif

#define AUDIO_SAMPLE_FREQ(frq) (uint8_t)(frq), (uint8_t)((frq >> 8)), (uint8_t)((frq >> 16))

/* AudioFreq * DataSize (2 bytes) * NumChannels (Stereo: 2) */
#define AUDIO_OUT_PACKET                                                                           \
    ((uint32_t)((AUDIO_SPEAKER_FREQ * SPEAKER_RESOLUTION * AUDIO_SPEAKER_CH) / 1000))
#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
#define AUDIO_OUT_OTHER_PACKET                                                                     \
    ((uint32_t)((AUDIO_SPEAKER_OTHER_FREQ * SPEAKER_RESOLUTION * AUDIO_SPEAKER_CH) / 1000))
#endif

#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
#define AUDIO_OUT_PACKET_ALTER                                                                     \
    ((uint32_t)((AUDIO_SPEAKER_FREQ * SPEAKER_RESOLUTION_ALTER * AUDIO_SPEAKER_CH) / 1000))
#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
#define AUDIO_OUT_OTHER_PACKET_ALTER                                                               \
    ((uint32_t)((AUDIO_SPEAKER_OTHER_FREQ * SPEAKER_RESOLUTION_ALTER * AUDIO_SPEAKER_CH) / 1000))
#endif
#endif

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define AUDIO_IN_PACKET ((uint32_t)((AUDIO_MIC_FREQ * MIC_RESOLUTION * AUDIO_MIC_CH) / 1000))

#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
#define AUDIO_IN_OTHER_PACKET ((uint32_t)((AUDIO_MIC_OTHER_FREQ * MIC_RESOLUTION * AUDIO_MIC_CH) / 1000))
#endif

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
#define AUDIO_IN_PACKET_ALTER ((uint32_t)((AUDIO_MIC_FREQ * MIC_RESOLUTION_ALTER * AUDIO_MIC_CH) / 1000))
#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
#define AUDIO_IN_OTHER_PACKET_ALTER ((uint32_t)((AUDIO_MIC_OTHER_FREQ * MIC_RESOLUTION_ALTER * AUDIO_MIC_CH) / 1000))
#endif
#endif

#endif

/* HID INTERFACE */
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define HID_INTERFACE_NUM 3
#else
#define HID_INTERFACE_NUM 2
#endif
/*!< endpoint address */
#define HID_INT_EP      0x81
#define HID_INT_EP_SIZE 64
#ifdef CONFIG_USB_HID_VENDOR_REPORT
#define HID_OUT_EP      0x03
#define HID_CONFIG_DESC_SIZE    (8 + 9 + 9 + 7 + 7)
#define HID_ENDPOINT_NUM        (2)
#else
#define HID_CONFIG_DESC_SIZE    (8 + 9 + 9 + 7)
#define HID_ENDPOINT_NUM        (1)
#endif

#ifdef CONFIG_USB_HS
#define HID_INT_EP_INTERVAL 4
#else
#define HID_INT_EP_INTERVAL 1
#endif

#define HID_STATE_IDLE 0
#define HID_STATE_BUSY 1

/* COMPOSITE DEVICE */
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
#define UAC_TOTAL_INTERFACE_NUM (3)
#else
#define UAC_TOTAL_INTERFACE_NUM (2)
#endif
#define HID_TOTAL_INTERFACE_NUM           (1)
#define COMPOSITE_DEV_TOTAL_INTERFACE_NUM (UAC_TOTAL_INTERFACE_NUM + HID_TOTAL_INTERFACE_NUM)

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER

#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
#define AUDIO_OUT_SIZEOF_AS_ALTTER_DESC_LEN AUDIO_AS_DESCRIPTOR_ALT_SETTING_LEN(AUDIO_SPEAKER_FREQ_NUM)
#else
#define AUDIO_OUT_SIZEOF_AS_ALTTER_DESC_LEN 0
#endif

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
#define AUDIO_IN_SIZEOF_AS_ALTTER_DESC_LEN AUDIO_AS_DESCRIPTOR_ALT_SETTING_LEN(AUDIO_MIC_FREQ_NUM)
#else
#define AUDIO_IN_SIZEOF_AS_ALTTER_DESC_LEN 0
#endif

#define USB_AUDIO_CONFIG_DESC_SIZ                                                                  \
    (unsigned long)(9 + AUDIO_AC_DESCRIPTOR_INIT_LEN(2) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +    \
                    AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +                                      \
                    AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +   \
                    AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +                                      \
                    AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_AS_DESCRIPTOR_INIT_LEN(AUDIO_SPEAKER_FREQ_NUM) +       \
                    AUDIO_AS_DESCRIPTOR_INIT_LEN(AUDIO_MIC_FREQ_NUM) +                                              \
                    AUDIO_OUT_SIZEOF_AS_ALTTER_DESC_LEN + AUDIO_IN_SIZEOF_AS_ALTTER_DESC_LEN +     \
                    HID_CONFIG_DESC_SIZE)

#define AUDIO_AC_SIZ                                                                               \
    (AUDIO_SIZEOF_AC_HEADER_DESC(2) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +                        \
     AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) + AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC +              \
     AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC + AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +               \
     AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC)
#else
#define USB_AUDIO_CONFIG_DESC_SIZ                                                                  \
    (unsigned long)(9 + AUDIO_AC_DESCRIPTOR_INIT_LEN(1) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +    \
                    AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(6, 1) +                                      \
                    AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_AS_DESCRIPTOR_INIT_LEN(1) +       \
                    HID_CONFIG_DESC_SIZE)

#define AUDIO_AC_SIZ                                                                               \
    (AUDIO_SIZEOF_AC_HEADER_DESC(1) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +                        \
     AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(6, 1) + AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC)
#endif

/* Implement UAC1.0 protocol version */
static const uint8_t audio_v1_descriptor[] = {
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0xef, 0x02, 0x01, USBD_VID, USBD_PID, 0x0001, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, COMPOSITE_DEV_TOTAL_INTERFACE_NUM, 0x01,
                               USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    AUDIO_AC_DESCRIPTOR_INIT(0x00, UAC_TOTAL_INTERFACE_NUM, AUDIO_AC_SIZ, 0x00, 0x01, 0x02),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_TERMINAL_STREAMING, AUDIO_SPEAKER_CH,
                                            CHANNEL_CONFIG),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(
        AUDIO_OUT_FU_ID, 0x04, 0x01, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_OUTTERM_SPEAKER, AUDIO_OUT_FU_ID),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x01, AUDIO_INTERM_MIC, AUDIO_MIC_CH, 0x0003),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x02, 0x01, 0x01, 0x03, 0x00, 0x00),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x03, AUDIO_TERMINAL_STREAMING, 0x02),

#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
/* double speaker freq */
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

/* speaker alternate_setting config */
#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
/* double speaker freq */
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_OUT_INTERFACE_NUM, 0x02, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE_ALTER, AUDIO_SPEAKER_RESOLUTION_BIT_ALTER,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET_ALTER, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_OUT_INTERFACE_NUM, 0x02, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE_ALTER, AUDIO_SPEAKER_RESOLUTION_BIT_ALTER,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET_ALTER, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

#endif

#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
/* double mic freq */
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_IN_INTERFACE_NUM, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                             AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                             EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_IN_INTERFACE_NUM, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                             AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                             EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#endif

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
/* double mic freq */
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_IN_INTERFACE_NUM, 0x02, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE_ALTER,
                             AUDIO_MIC_RESOLUTION_BIT_ALTER, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET_ALTER,
                             EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_IN_INTERFACE_NUM, 0x02, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE_ALTER,
                             AUDIO_MIC_RESOLUTION_BIT_ALTER, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET_ALTER,
                             EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#endif
#endif

#else
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0xef, 0x02, 0x01, USBD_VID, USBD_PID, 0x0001, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, COMPOSITE_DEV_TOTAL_INTERFACE_NUM, 0x01,
                               USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    AUDIO_AC_DESCRIPTOR_INIT(0x00, UAC_TOTAL_INTERFACE_NUM, AUDIO_AC_SIZ, 0x00, 0x01),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_TERMINAL_STREAMING, AUDIO_SPEAKER_CH,
                                            CHANNEL_CONFIG),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(
        AUDIO_OUT_FU_ID, 0x04, 0x01, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH03_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH04_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH05_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH06_CONFIG),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_OUTTERM_SPEAKER, AUDIO_OUT_FU_ID),
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

    /* Interface Association Descriptor */
    0x08, USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    HID_INTERFACE_NUM, /* bFirstInterface: Interface 3  */
    0x01,              /* bInterfaceCount: 1 Interface */
    0x03,              /* bFunctionClass:0x03 */
    0x00, 0x00, 0x00,

    /************** Descriptor of hid device interface ****************/
    0x09,                         /* bLength: Interface Descriptor size */
    USB_DESCRIPTOR_TYPE_INTERFACE,/* bDescriptorType: Interface descriptor type */
    HID_INTERFACE_NUM,            /* bInterfaceNumber: Number of Interface */
    0x00,                         /* bAlternateSetting: Alternate setting */
    HID_ENDPOINT_NUM,             /* bNumEndpoints */
    0x03,                         /* bInterfaceClass: HID */
    0x00,                         /* bInterfaceSubClass : 1=BOOT, 0=no boot */
    0x00,                         /* nInterfaceProtocol : 0=none, 1=keyboard, 2=mouse */
    0,                            /* iInterface: Index of string descriptor */

    0x09,                         /* bLength: HID Descriptor size */
    HID_DESCRIPTOR_TYPE_HID,      /* bDescriptorType: HID */
    0x11,                         /* bcdHID: HID Class Spec release number */
    0x01, 0x00,                   /* bCountryCode: Hardware target country */
    0x01,                         /* bNumDescriptors: Number of HID class descriptors to follow */
    0x22,                         /* bDescriptorType */
    HID_DEV_REPORT_DESC_SIZE,     /* wItemLength: Total length of Report descriptor */
    0x00,

    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_INT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, HID_INT_EP_INTERVAL,    /* bInterval: Polling Interval */

#ifdef CONFIG_USB_HID_VENDOR_REPORT
    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_OUT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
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
    0x1c,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'U', 0x00,                  /* wcChar0 */
    'S', 0x00,                  /* wcChar1 */
    'B', 0x00,                  /* wcChar2 */
    ' ', 0x00,                  /* wcChar3 */
    'A', 0x00,                  /* wcChar4 */
    'u', 0x00,                  /* wcChar5 */
    'd', 0x00,                  /* wcChar6 */
    'i', 0x00,                  /* wcChar7 */
    'o', 0x00,                  /* wcChar8 */
    '-', 0x00,                  /* wcChar9 */
    'H', 0x00,                  /* wcChar10 */
    'I', 0x00,                  /* wcChar11 */
    'D', 0x00,                  /* wcChar12 */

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
    '1', 0x00,                  /* wcChar9 */

#ifdef CONFIG_USB_HS
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x00, 0x00, 0x00, 0x40, 0x01, 0x00,

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    USB_OTHER_SPEED_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, COMPOSITE_DEV_TOTAL_INTERFACE_NUM, 0x01,
                               USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    AUDIO_AC_DESCRIPTOR_INIT(0x00, UAC_TOTAL_INTERFACE_NUM, AUDIO_AC_SIZ, 0x00, 0x01, 0x02),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_TERMINAL_STREAMING, AUDIO_SPEAKER_CH,
                                            CHANNEL_CONFIG),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(
        AUDIO_OUT_FU_ID, 0x04, 0x01, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_OUTTERM_SPEAKER, AUDIO_OUT_FU_ID),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x01, AUDIO_INTERM_MIC, AUDIO_MIC_CH, 0x0003),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x02, 0x01, 0x01, 0x03, 0x00, 0x00),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x03, AUDIO_TERMINAL_STREAMING, 0x02),

#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
/* double speaker freq */
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL_FULL_SPEED,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL_FULL_SPEED,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

/* speaker alternate_setting config */
#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
#ifdef CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
/* double speaker freq */
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_OUT_INTERFACE_NUM, 0x02, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE_ALTER, AUDIO_SPEAKER_RESOLUTION_BIT_ALTER,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET_ALTER, EP_INTERVAL_FULL_SPEED,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_OUT_INTERFACE_NUM, 0x02, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE_ALTER, AUDIO_SPEAKER_RESOLUTION_BIT_ALTER,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET_ALTER, EP_INTERVAL_FULL_SPEED,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

#endif

#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
/* double mic freq */
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_IN_INTERFACE_NUM, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                             AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                             EP_INTERVAL_FULL_SPEED, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_IN_INTERFACE_NUM, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                             AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                             EP_INTERVAL_FULL_SPEED, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#endif

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
#ifdef CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
/* double mic freq */
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_IN_INTERFACE_NUM, 0x02, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE_ALTER,
                             AUDIO_MIC_RESOLUTION_BIT_ALTER, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET_ALTER,
                             EP_INTERVAL_FULL_SPEED, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ), AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_OTHER_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_ALT_SETTING(AUDIO_IN_INTERFACE_NUM, 0x02, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE_ALTER,
                             AUDIO_MIC_RESOLUTION_BIT_ALTER, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET_ALTER,
                             EP_INTERVAL_FULL_SPEED, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#endif
#endif

#else
    USB_OTHER_SPEED_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, COMPOSITE_DEV_TOTAL_INTERFACE_NUM, 0x01,
                               USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    AUDIO_AC_DESCRIPTOR_INIT(0x00, UAC_TOTAL_INTERFACE_NUM, AUDIO_AC_SIZ, 0x00, 0x01),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_TERMINAL_STREAMING, AUDIO_SPEAKER_CH,
                                            CHANNEL_CONFIG),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(
        AUDIO_OUT_FU_ID, 0x04, 0x01, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH00_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH01_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH02_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH03_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH04_CONFIG,
        CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH05_CONFIG, CONFIG_UAC_DEVICE_SPEAKER_LOGICALCH06_CONFIG),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_OUTTERM_SPEAKER, AUDIO_OUT_FU_ID),
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL_FULL_SPEED,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
#endif

    /* Interface Association Descriptor */
    0x08, USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    HID_INTERFACE_NUM, /* bFirstInterface: Interface 3  */
    0x01,              /* bInterfaceCount: 1 Interface */
    0x03,              /* bFunctionClass:0x03 */
    0x00, 0x00, 0x00,

    /************** Descriptor of hid device interface ****************/
    0x09,                         /* bLength: Interface Descriptor size */
    USB_DESCRIPTOR_TYPE_INTERFACE,/* bDescriptorType: Interface descriptor type */
    HID_INTERFACE_NUM,            /* bInterfaceNumber: Number of Interface */
    0x00,                         /* bAlternateSetting: Alternate setting */
    HID_ENDPOINT_NUM,             /* bNumEndpoints */
    0x03,                         /* bInterfaceClass: HID */
    0x00,                         /* bInterfaceSubClass : 1=BOOT, 0=no boot */
    0x00,                         /* nInterfaceProtocol : 0=none, 1=keyboard, 2=mouse */
    0,                            /* iInterface: Index of string descriptor */

    0x09,                         /* bLength: HID Descriptor size */
    HID_DESCRIPTOR_TYPE_HID,      /* bDescriptorType: HID */
    0x11,                         /* bcdHID: HID Class Spec release number */
    0x01, 0x00,                   /* bCountryCode: Hardware target country */
    0x01,                         /* bNumDescriptors: Number of HID class descriptors to follow */
    0x22,                         /* bDescriptorType */
    HID_DEV_REPORT_DESC_SIZE,     /* wItemLength: Total length of Report descriptor */
    0x00,

    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_INT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, 1,    /* bInterval: Polling Interval */

#ifdef CONFIG_USB_HID_VENDOR_REPORT
    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_OUT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, 1,    /* bInterval: Polling Interval */
#endif

#endif
    0x00};

#endif /* __UACV1_DEVICE_DESC_H__ */
