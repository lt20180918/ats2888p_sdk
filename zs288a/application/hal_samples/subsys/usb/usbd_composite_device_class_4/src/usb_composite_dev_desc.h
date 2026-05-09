/*
 * Copyright (c) 2024 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __USB_COMPOSITE_DEV_DESC_H__
#define __USB_COMPOSITE_DEV_DESC_H__

#include "usbd_core.h"
#include "usb_audio.h"
#include "usb_hid.h"
#include "usb_msc.h"
#include "usb_cdc.h"
#include "usb_hid_hal.h"

#define USBD_VID           0x10D6
#define USBD_PID           0xffff
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

/* UAC INTERFACE */
#define AUDIO_OUT_INTERFACE_NUM 0x01
#define AUDIO_IN_INTERFACE_NUM  0x02
/*!< endpoint address */
#define AUDIO_IN_EP             0x82
#define AUDIO_OUT_EP            0x02

#define AUDIO_IN_FU_ID                0x02
#define AUDIO_OUT_FU_ID               0x05
/* AUDIO Class Config */
#define AUDIO_SPEAKER_FREQ            48000U
#define AUDIO_SPEAKER_FRAME_SIZE_BYTE 3u
#define AUDIO_SPEAKER_RESOLUTION_BIT  24u
#define SPEAKER_RESOLUTION            (AUDIO_SPEAKER_RESOLUTION_BIT >> 3)
#define AUDIO_SPEAKER_CH              2

#define AUDIO_MIC_FREQ            48000U
#define AUDIO_MIC_FRAME_SIZE_BYTE 3u
#define AUDIO_MIC_RESOLUTION_BIT  24u
#define MIC_RESOLUTION            (AUDIO_MIC_RESOLUTION_BIT >> 3)
#define AUDIO_MIC_CH              2

#define AUDIO_SAMPLE_FREQ(frq) (uint8_t)(frq), (uint8_t)((frq >> 8)), (uint8_t)((frq >> 16))

/* AudioFreq * DataSize (2 bytes) * NumChannels (Stereo: 2) */
#define AUDIO_OUT_PACKET                                                                           \
    ((uint32_t)((AUDIO_SPEAKER_FREQ * SPEAKER_RESOLUTION * AUDIO_SPEAKER_CH) / 1000))
#define AUDIO_IN_PACKET ((uint32_t)((AUDIO_MIC_FREQ * MIC_RESOLUTION * AUDIO_MIC_CH) / 1000))

/* HID INTERFACE */
#define HID_INTERFACE_NUM 3
/*!< endpoint address */
#define HID_INT_EP        0x81
#define HID_INT_EP_SIZE   64

/* MSC INTERFACE */
#define MSC_INTERFACE_NUM 4
/*!< endpoint address */
#define MSC_IN_EP         0x83
#define MSC_OUT_EP        0x03

/* CDC INTERFACE */
#define CDC_INTERFACE_NUM 5
/*!< endpoint address */
#define CDC_INT_EP        0x85
#define CDC_IN_EP         0x84
#define CDC_OUT_EP        0x04

#ifdef CONFIG_USB_HS
#define MSC_MAX_MPS         512
#define CDC_MAX_MPS         512
#define EP_INTERVAL         0x04
#define HID_INT_EP_INTERVAL 4
#else
#define MSC_MAX_MPS         64
#define CDC_MAX_MPS         64
#define EP_INTERVAL         0x01
#define HID_INT_EP_INTERVAL 1
#endif

#define HID_STATE_IDLE 0
#define HID_STATE_BUSY 1

/* COMPOSITE DEVICE */
#define USB_AUDIO_CONFIG_DESC_SIZ                                                                  \
    (unsigned long)(9 + AUDIO_AC_DESCRIPTOR_INIT_LEN(2) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +    \
                    AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +                                      \
                    AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +   \
                    AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +                                      \
                    AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_AS_DESCRIPTOR_INIT_LEN(1) +       \
                    AUDIO_AS_DESCRIPTOR_INIT_LEN(1) + 130)

#define AUDIO_AC_SIZ                                                                               \
    (AUDIO_SIZEOF_AC_HEADER_DESC(2) + AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC +                        \
     AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) + AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC +              \
     AUDIO_SIZEOF_AC_INPUT_TERMINAL_DESC + AUDIO_SIZEOF_AC_FEATURE_UNIT_DESC(2, 1) +               \
     AUDIO_SIZEOF_AC_OUTPUT_TERMINAL_DESC)

/* Implement UAC1.0 protocol version */
static const uint8_t audio_v1_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0001, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, 7, 0x01, USB_CONFIG_BUS_POWERED,
                               USBD_MAX_POWER),
    AUDIO_AC_DESCRIPTOR_INIT(0x00, 3, AUDIO_AC_SIZ, 0x00, 0x01, 0x02),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x01, AUDIO_INTERM_MIC, AUDIO_MIC_CH, 0x0003),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x02, 0x01, 0x01, 0x03, 0x00, 0x00),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x03, AUDIO_TERMINAL_STREAMING, 0x02),
    AUDIO_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_TERMINAL_STREAMING, AUDIO_SPEAKER_CH,
                                            0x0003),
    AUDIO_AC_FEATURE_UNIT_DESCRIPTOR_INIT(AUDIO_OUT_FU_ID, 0x04, 0x01, 0x03, 0x00, 0x00),
    AUDIO_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_OUTTERM_SPEAKER, AUDIO_OUT_FU_ID),
#ifndef CONFIG_USB_IF_STR_IDX
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_OUT_INTERFACE_NUM, 0x04, AUDIO_SPEAKER_CH,
                             AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                             AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL,
                             AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
    AUDIO_AS_DESCRIPTOR_INIT(AUDIO_IN_INTERFACE_NUM, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                             AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                             EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#else
    AUDIO_AS_DESCRIPTOR_INIT_STR(AUDIO_OUT_INTERFACE_NUM, 0x04, 0x04, AUDIO_SPEAKER_CH,
                                 AUDIO_SPEAKER_FRAME_SIZE_BYTE, AUDIO_SPEAKER_RESOLUTION_BIT,
                                 AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL,
                                 AUDIO_SAMPLE_FREQ_3B(AUDIO_SPEAKER_FREQ)),
    AUDIO_AS_DESCRIPTOR_INIT_STR(AUDIO_IN_INTERFACE_NUM, 0x05, 0x03, AUDIO_MIC_CH, AUDIO_MIC_FRAME_SIZE_BYTE,
                                 AUDIO_MIC_RESOLUTION_BIT, AUDIO_IN_EP, 0x05, AUDIO_IN_PACKET,
                                 EP_INTERVAL, AUDIO_SAMPLE_FREQ_3B(AUDIO_MIC_FREQ)),
#endif /* CONFIG_USB_IF_STR_IDX */


    /* Interface Association Descriptor */
    0x08, USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    HID_INTERFACE_NUM, /* bFirstInterface: Interface 3  */
    0x01,              /* bInterfaceCount: 1 Interface */
    0x03,              /* bFunctionClass:0x03 */
    0x00, 0x00, 0x00,

    /************** Descriptor of interface ****************/
    0x09,                          /* bLength: Interface Descriptor size */
    USB_DESCRIPTOR_TYPE_INTERFACE, /* bDescriptorType: Interface descriptor type */
    HID_INTERFACE_NUM,             /* bInterfaceNumber: Number of Interface */
    0x00,                          /* bAlternateSetting: Alternate setting */
    0x01,                          /* bNumEndpoints */
    0x03,                          /* bInterfaceClass: HID */
    0x00,                          /* bInterfaceSubClass : 1=BOOT, 0=no boot */
    0x00,                          /* nInterfaceProtocol : 0=none, 1=keyboard, 2=mouse */
#ifndef CONFIG_USB_IF_STR_IDX
    0x00,                          /* iInterface: Index of string descriptor */
#else
    0x06,                          /* iInterface: Index of string descriptor */
#endif /* CONFIG_USB_IF_STR_IDX */

    0x09,                     /* bLength: HID Descriptor size */
    HID_DESCRIPTOR_TYPE_HID,  /* bDescriptorType: HID */
    0x11,                     /* bcdHID: HID Class Spec release number */
    0x01, 0x00,               /* bCountryCode: Hardware target country */
    0x01,                     /* bNumDescriptors: Number of HID class descriptors to follow */
    0x22,                     /* bDescriptorType */
    HID_DEV_REPORT_DESC_SIZE, /* wItemLength: Total length of Report descriptor */
    0x00,

    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength: Endpoint Descriptor size */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType: */
    HID_INT_EP,                   /* bEndpointAddress: Endpoint Address (IN) */
    0x03,                         /* bmAttributes: Interrupt endpoint */
    HID_INT_EP_SIZE,              /* wMaxPacketSize: 64 Byte max */
    0x00, HID_INT_EP_INTERVAL,    /* bInterval: Polling Interval */

    /* Interface Association Descriptor */
    0x08, USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    MSC_INTERFACE_NUM, /* bFirstInterface: Interface 4  */
    0x01,              /* bInterfaceCount: 1 Interface */
    0x08,              /* bFunctionClass: Mass Storage Class */
    0x06,              /* bFunctionSubClass: SCSI Transparent Command Set */
    0x50,              /* bFunctionProtocol: Bulk-Only Transport */
    0x00,

    /************** Descriptor of interface ****************/
    0x09,                          /* bLength */
    USB_DESCRIPTOR_TYPE_INTERFACE, /* bDescriptorType */
    MSC_INTERFACE_NUM,             /* bInterfaceNumber */
    0x00,                          /* bAlternateSetting */
    0x02,                          /* bNumEndpoints */
    USB_DEVICE_CLASS_MASS_STORAGE, /* bInterfaceClass */
    MSC_SUBCLASS_SCSI,             /* bInterfaceSubClass */
    MSC_PROTOCOL_BULK_ONLY,        /* bInterfaceProtocol */
#ifndef CONFIG_USB_IF_STR_IDX
    0x00,                          /* iInterface: Index of string descriptor */
#else
    0x07,                          /* iInterface: Index of string descriptor */
#endif /* CONFIG_USB_IF_STR_IDX */


    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType */
    MSC_OUT_EP,                   /* bEndpointAddress */
    0x02,                         /* bmAttributes */
    WBVAL(MSC_MAX_MPS),           /* wMaxPacketSize */
    0x00,                         /* bInterval */

    /******************** Descriptor of hid endpoint ********************/
    0x07,                         /* bLength */
    USB_DESCRIPTOR_TYPE_ENDPOINT, /* bDescriptorType */
    MSC_IN_EP,                    /* bEndpointAddress */
    0x02,                         /* bmAttributes */
    WBVAL(MSC_MAX_MPS),           /* wMaxPacketSize */
    0x00,                         /* bInterval */

#ifndef CONFIG_USB_IF_STR_IDX
    CDC_ACM_DESCRIPTOR_INIT(CDC_INTERFACE_NUM, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, CDC_MAX_MPS, 0),
#else
    CDC_ACM_DESCRIPTOR_INIT(CDC_INTERFACE_NUM, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, CDC_MAX_MPS, 0x08),
#endif /* CONFIG_USB_IF_STR_IDX */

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

#ifdef CONFIG_USB_IF_STR_IDX
    ///////////////////////////////////////
    /// string4 descriptor
    ///////////////////////////////////////
    0x18,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'U', 0x00,                  /* wcChar0 */
    'A', 0x00,                  /* wcChar1 */
    'C', 0x00,                  /* wcChar2 */
    '-', 0x00,                  /* wcChar3 */
    'S', 0x00,                  /* wcChar4 */
    'P', 0x00,                  /* wcChar5 */
    'E', 0x00,                  /* wcChar6 */
    'A', 0x00,                  /* wcChar7 */
    'K', 0x00,                  /* wcChar8 */
    'E', 0x00,                  /* wcChar9 */
    'R', 0x00,                  /* wcChar10 */

    ///////////////////////////////////////
    /// string5 descriptor
    ///////////////////////////////////////
    0x10,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'U', 0x00,                  /* wcChar0 */
    'A', 0x00,                  /* wcChar1 */
    'C', 0x00,                  /* wcChar2 */
    '-', 0x00,                  /* wcChar3 */
    'M', 0x00,                  /* wcChar4 */
    'I', 0x00,                  /* wcChar5 */
    'C', 0x00,                  /* wcChar6 */

    ///////////////////////////////////////
    /// string6 descriptor
    ///////////////////////////////////////
    0x08,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'H', 0x00,                  /* wcChar0 */
    'I', 0x00,                  /* wcChar1 */
    'D', 0x00,                  /* wcChar2 */

    ///////////////////////////////////////
    /// string7 descriptor
    ///////////////////////////////////////
    0x08,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'M', 0x00,                  /* wcChar0 */
    'S', 0x00,                  /* wcChar1 */
    'C', 0x00,                  /* wcChar2 */

    ///////////////////////////////////////
    /// string8 descriptor
    ///////////////////////////////////////
    0x08,                       /* bLength */
    USB_DESCRIPTOR_TYPE_STRING, /* bDescriptorType */
    'C', 0x00,                  /* wcChar0 */
    'D', 0x00,                  /* wcChar1 */
    'C', 0x00,                  /* wcChar2 */

#endif /* CONFIG_USB_IF_STR_IDX */

#ifdef CONFIG_USB_HS
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x00, 0x00, 0x00, 0x40, 0x01, 0x00,
#endif
    0x00};

#endif /* __USB_COMPOSITE_DEV_DESC_H__ */
