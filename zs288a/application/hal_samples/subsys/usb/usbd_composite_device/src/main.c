/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usb_composite_handler, LOG_LEVEL_INF);

#include "usbd_core.h"
#include "usbd_hid.h"
#include "usbd_audio.h"

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#define USBD_VID           0x10D6
#define USBD_PID           0xffff
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#ifdef CONFIG_USB_HS
#define EP_INTERVAL 0x01
#else
#define EP_INTERVAL 0x01
#endif

#define AUDIO_OUT_EP   0x02
#define AUDIO_IN_EP    0x82
#define AUDIO_FB_IN_EP 0x83

#define AUDIO_OUT_CLOCK_ID 0x01
#define AUDIO_OUT_FU_ID    0x03
#define AUDIO_IN_CLOCK_ID  0x05
#define AUDIO_IN_FU_ID     0x07

#define AUDIO_FREQ      48000
#define HALF_WORD_BYTES 4  // 2  //2 half word (one channel)
#define SAMPLE_BITS     32 // 16 //16 bit per channel

// #define BMCONTROL (AUDIO_V2_FU_CONTROL_MUTE | AUDIO_V2_FU_CONTROL_VOLUME)
#define BMCONTROL (AUDIO_V2_FU_CONTROL_UNDEF)

#define IN_CHANNEL_NUM 2

#if IN_CHANNEL_NUM == 1
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000000
#elif IN_CHANNEL_NUM == 2
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000003
#elif IN_CHANNEL_NUM == 3
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000007
#elif IN_CHANNEL_NUM == 4
#define INPUT_CTRL                                                                                 \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000000f
#elif IN_CHANNEL_NUM == 5
#define INPUT_CTRL                                                                                 \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000001f
#elif IN_CHANNEL_NUM == 6
#define INPUT_CTRL                                                                                 \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000003F
#elif IN_CHANNEL_NUM == 7
#define INPUT_CTRL                                                                                 \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000007f
#elif IN_CHANNEL_NUM == 8
#define INPUT_CTRL                                                                                 \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x000000ff
#endif

#define OUT_CHANNEL_NUM 2

#if OUT_CHANNEL_NUM == 1
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x00000000
#elif OUT_CHANNEL_NUM == 2
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x00000003
#elif OUT_CHANNEL_NUM == 3
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x00000007
#elif OUT_CHANNEL_NUM == 4
#define OUTPUT_CTRL                                                                                \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x0000000f
#elif OUT_CHANNEL_NUM == 5
#define OUTPUT_CTRL                                                                                \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x0000001f
#elif OUT_CHANNEL_NUM == 6
#define OUTPUT_CTRL                                                                                \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x0000003F
#elif OUT_CHANNEL_NUM == 7
#define OUTPUT_CTRL                                                                                \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x0000007f
#elif OUT_CHANNEL_NUM == 8
#define OUTPUT_CTRL                                                                                \
    DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL),      \
        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE 0x000000ff
#endif

/* AudioFreq * DataSize (2 bytes) * NumChannels */
#define AUDIO_OUT_PACKET                                                                           \
    (((uint32_t)((AUDIO_FREQ * HALF_WORD_BYTES * OUT_CHANNEL_NUM) / 1000 / 8)) + 8)
#define AUDIO_IN_PACKET ((uint32_t)((AUDIO_FREQ * HALF_WORD_BYTES * IN_CHANNEL_NUM) / 1000 / 8))

/* HID INTERFACE */
#define HID_INTERFACE_NUM 3
/*!< endpoint address */
#define HID_INT_EP        0x81
#define HID_INT_EP_SIZE   64

#define HID_INT_EP_INTERVAL 5

/*!< report descriptor size */
#define HID_DEV_REPORT_DESC_SIZE 35

#define HID_STATE_IDLE 0
#define HID_STATE_BUSY 1

#define REPORT_ID_6       6
#define HID_SIZE_CONSUMER 2

#define PLAYING_NEXTSONG   0x10
#define PLAYING_PREVSONG   0x20
#define PLAYING_VOLUME_INC 0x01
#define PLAYING_VOLUME_DEC 0x02
#define PLAYING_AND_PAUSE  0x08

/* COMPOSITE DEVICE */
#define UAC_TOTAL_INTERFACE_NUM           (3)
#define HID_TOTAL_INTERFACE_NUM           (1)
#define COMPOSITE_DEV_TOTAL_INTERFACE_NUM (UAC_TOTAL_INTERFACE_NUM + HID_TOTAL_INTERFACE_NUM)

#define USB_AUDIO_CONFIG_DESC_SIZ                                                                  \
    (9 + AUDIO_V2_AC_DESCRIPTOR_INIT_LEN + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +                  \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(OUT_CHANNEL_NUM) +                                       \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +              \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(IN_CHANNEL_NUM) +                                        \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_INIT_LEN +          \
     AUDIO_V2_AS_DESCRIPTOR_INIT_LEN + 8 + 9 + 9 + 7)

#define AUDIO_AC_SIZ                                                                               \
    (AUDIO_V2_SIZEOF_AC_HEADER_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +                       \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(OUT_CHANNEL_NUM) +                                       \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +              \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(IN_CHANNEL_NUM) +                                        \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC)

uint8_t audio_v2_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0x00, 0x00, 0x00, USBD_VID, USBD_PID, 0x0001, 0x01),
    USB_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, COMPOSITE_DEV_TOTAL_INTERFACE_NUM, 0x01,
                               USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),

    AUDIO_V2_AC_DESCRIPTOR_INIT(0x00, UAC_TOTAL_INTERFACE_NUM, AUDIO_AC_SIZ, AUDIO_CATEGORY_UNDEF,
                                0x00, 0x00),

    AUDIO_V2_AC_CLOCK_SOURCE_DESCRIPTOR_INIT(0x01, 0x03, 0x03),
    AUDIO_V2_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x02, AUDIO_TERMINAL_STREAMING, 0x01,
                                               OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE, 0x0000),
    AUDIO_V2_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x03, 0x02, OUTPUT_CTRL),
    AUDIO_V2_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_OUTTERM_SPEAKER, 0x03, 0x01, 0x0000),
    AUDIO_V2_AC_CLOCK_SOURCE_DESCRIPTOR_INIT(0x05, 0x03, 0x03),
    AUDIO_V2_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_INTERM_MIC, 0x05, IN_CHANNEL_NUM,
                                               INPUT_CH_ENABLE, 0x0000),
    AUDIO_V2_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x07, 0x06, INPUT_CTRL),
    AUDIO_V2_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x08, AUDIO_TERMINAL_STREAMING, 0x07, 0x05, 0x0000),
    // AUDIO_V2_AS_DESCRIPTOR_INIT(0x01, 0x02, OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE, HALF_WORD_BYTES,
    // SAMPLE_BITS, AUDIO_OUT_EP, 0x09, AUDIO_OUT_PACKET, EP_INTERVAL),
    AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_INIT(0x01, 0x02, OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE,
                                         HALF_WORD_BYTES, SAMPLE_BITS, AUDIO_OUT_EP,
                                         (AUDIO_OUT_PACKET), EP_INTERVAL, AUDIO_FB_IN_EP),
    AUDIO_V2_AS_DESCRIPTOR_INIT(0x02, 0x08, IN_CHANNEL_NUM, INPUT_CH_ENABLE, HALF_WORD_BYTES,
                                SAMPLE_BITS, AUDIO_IN_EP, 0x0D, (AUDIO_IN_PACKET), EP_INTERVAL),
    // AUDIO_V2_AS_DESCRIPTOR_INIT(0x02, 0x08, IN_CHANNEL_NUM, INPUT_CH_ENABLE, HALF_WORD_BYTES,
    // SAMPLE_BITS, AUDIO_IN_EP, 0x05, (AUDIO_IN_PACKET + 48), EP_INTERVAL),
    /* Interface Association Descriptor */
    0x08, USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    HID_INTERFACE_NUM, /* bFirstInterface: Interface 3  */
    0x01,              /* bInterfaceCount: 1 Interface */
    0x03,              /* bFunctionClass:0x03 */
    0x00, 0x00, 0x00,

    /************** Descriptor of hid device interface ****************/
    /* 09 */
    0x09,                          /* bLength: Interface Descriptor size */
    USB_DESCRIPTOR_TYPE_INTERFACE, /* bDescriptorType: Interface descriptor type */
    HID_INTERFACE_NUM,             /* bInterfaceNumber: Number of Interface */
    0x00,                          /* bAlternateSetting: Alternate setting */
    0x01,                          /* bNumEndpoints */
    0x03,                          /* bInterfaceClass: HID */
    0x00,                          /* bInterfaceSubClass : 1=BOOT, 0=no boot */
    0x00,                          /* nInterfaceProtocol : 0=none, 1=keyboard, 2=mouse */
    0,                             /* iInterface: Index of string descriptor */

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
#endif
    0x00};

/*!< hid device report descriptor */
static const uint8_t hid_dev_report_desc[HID_DEV_REPORT_DESC_SIZE] = {
    /*
     * Report ID: 6
     * USB Audio Volume Control
     */
    0x05, 0x0c,        /* USAGE_PAGE (Consumer) */
    0x09, 0x01,        /* USAGE (Consumer Control) */
    0xa1, 0x01,        /* COLLECTION (Application) */
    0x85, REPORT_ID_6, /* Report ID*/
    0x15, 0x00,        /* Logical Minimum (0x00) */
    0x25, 0x01,        /* Logical Maximum (0x01) */
    0x09, 0xe9,        /* USAGE (Volume Up) */
    0x09, 0xea,        /* USAGE (Volume Down) */
    0x09, 0xe2,        /* USAGE (Mute) */
    0x09, 0xcd,        /* USAGE (Play/Pause) */
    0x09, 0xb5,        /* USAGE (Scan Next Track) */
    0x09, 0xb6,        /* USAGE (Scan Previous Track) */
    0x09, 0xb3,        /* USAGE (Fast Forward) */
    0x09, 0xb7,        /* USAGE (Stop) */
    0x75, 0x01,        /* Report Size (0x01) */
    0x95, 0x08,        /* Report Count (0x08) */
    0x81, 0x42,        /* Input() */
    0xc0,              /* END_COLLECTION */
};

/*!< hid state ! Data can be sent only when state is idle  */
static volatile uint8_t hid_state = HID_STATE_IDLE;

static const uint8_t speaker_default_sampling_freq_table[] = {
    AUDIO_SAMPLE_FREQ_NUM(1),

    AUDIO_SAMPLE_FREQ_4B(48000),
    AUDIO_SAMPLE_FREQ_4B(48000),
    AUDIO_SAMPLE_FREQ_4B(0x00),
};

static const uint8_t mic_default_sampling_freq_table[] = {
    AUDIO_SAMPLE_FREQ_NUM(1),
    AUDIO_SAMPLE_FREQ_4B(48000),
    AUDIO_SAMPLE_FREQ_4B(48000),
    AUDIO_SAMPLE_FREQ_4B(0x00),
};

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[AUDIO_OUT_PACKET];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[AUDIO_IN_PACKET];

volatile bool tx_flag = 0;
volatile bool rx_flag = 0;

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

static uint64_t rev_nbytes = 0;
static uint64_t tx_nbytes = 0;
extern int speaker_out_put_data(void *buf, uint32_t len);
extern int mic_in_get_data(void *buf, uint32_t len);

extern int speaker_interface_enable_audio_player(void);
extern int speaker_interface_disable_audio_player(void);

extern int mic_interface_enable_audio_record(void);
extern int mic_interface_disable_audio_record(void);

void usbd_audio_open(uint8_t busid, uint8_t intf, uint8_t alt_setting)
{
    if (intf == 1) {
        rx_flag = 1;
        /* setup first out ep read transfer */
        usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, AUDIO_OUT_PACKET);
        USB_LOG_RAW("OPEN1\r\n");
    } else {
        tx_flag = 1;
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, AUDIO_IN_PACKET);
        USB_LOG_RAW("OPEN2\r\n");
    }
}

void usbd_audio_close(uint8_t busid, uint8_t intf)
{
    if (intf == 1) {
        rx_flag = 0;
        USB_LOG_RAW("CLOSE1\r\n");
    } else {
        tx_flag = 0;
        USB_LOG_RAW("CLOSE2\r\n");
    }
}

void usbd_audio_get_sampling_freq_table(uint8_t busid, uint8_t ep, uint8_t **sampling_freq_table)
{
    if (ep == AUDIO_OUT_EP) {
        *sampling_freq_table = (uint8_t *)speaker_default_sampling_freq_table;
    } else if (ep == AUDIO_IN_EP) {
        *sampling_freq_table = (uint8_t *)mic_default_sampling_freq_table;
    } else {
    }
}

void usbd_audio_set_sampling_freq(uint8_t busid, uint8_t ep, uint32_t sampling_freq)
{
    uint32_t packet_size = 0;
    // uint16_t ps_u16 = 0;
    // uint16_t ext_ps = 0;

    if (ep == AUDIO_OUT_EP) {
        packet_size = ((sampling_freq * HALF_WORD_BYTES * OUT_CHANNEL_NUM) / 8000) + 8;
        USB_LOG_RAW("out,packet_size=%d\r\n", packet_size);
        // if (packet_size > 2048){
        //     ps_u16 = (packet_size + 2) / 3;
        //     ext_ps = 2 << 11;
        // } else if (packet_size > 1024) {
        //     ps_u16 = (packet_size + 1) / 2;
        //     ext_ps = 1 << 11;
        // } else {
        //     ps_u16 = (uint16_t)packet_size;
        // }
        // USB_LOG_RAW("out,ps_u16=%d, ext_ps=%d\r\n", ps_u16, ext_ps);
        // audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ - AUDIO_V2_AS_DESCRIPTOR_INIT_LEN -
        // (8+9+9+7) - 11] = ps_u16; audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ -
        // AUDIO_V2_AS_DESCRIPTOR_INIT_LEN - (8+9+9+7) - 10] = (ps_u16 >> 8) + ext_ps;

        audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ - AUDIO_V2_AS_DESCRIPTOR_INIT_LEN -
                            (8 + 9 + 9 + 7) - 11] = packet_size;
        audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ - AUDIO_V2_AS_DESCRIPTOR_INIT_LEN -
                            (8 + 9 + 9 + 7) - 10] = (packet_size >> 8);
    } else if (ep == AUDIO_IN_EP) {
        packet_size = ((sampling_freq * HALF_WORD_BYTES * IN_CHANNEL_NUM) / 8000);
        USB_LOG_RAW("in,packet_size=%d\r\n", packet_size);
        audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ - (8 + 9 + 9 + 7) - 11] = packet_size;
        audio_v2_descriptor[18 + USB_AUDIO_CONFIG_DESC_SIZ - (8 + 9 + 9 + 7) - 10] =
            packet_size >> 8;
    }
}

void usbd_audio_iso_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // USB_LOG_RAW("out\r\n");
    //  USB_LOG_RAW("actual out len:%d\r\n", nbytes);
    speaker_out_put_data(read_buffer, nbytes);
    rev_nbytes += nbytes;
    usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, AUDIO_OUT_PACKET);
}

void usbd_audio_iso_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    if (tx_flag) {
        // USB_LOG_RAW("actual in len:%d-%d\r\n", nbytes, AUDIO_IN_PACKET);
        tx_nbytes += nbytes;
        mic_in_get_data(write_buffer, AUDIO_IN_PACKET);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, AUDIO_IN_PACKET);
    }
}

void usbd_audio_iso_fb_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    USB_LOG_RAW("fb_in\r\n");
}

static void usbd_hid_int_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    printk("usbd_hid_int_callback\n");
    hid_state = HID_STATE_IDLE;
}

/*!< hid endpoint call back */
static struct usbd_endpoint hid_in_ep = {.ep_cb = usbd_hid_int_callback, .ep_addr = HID_INT_EP};

static struct usbd_endpoint audio_out_ep = {.ep_cb = usbd_audio_iso_out_callback,
                                            .ep_addr = AUDIO_OUT_EP};

static struct usbd_endpoint audio_in_ep = {.ep_cb = usbd_audio_iso_in_callback,
                                           .ep_addr = AUDIO_IN_EP};

static struct usbd_endpoint audio_fb_in_ep = {.ep_cb = usbd_audio_iso_fb_in_callback,
                                              .ep_addr = AUDIO_FB_IN_EP};

struct usbd_interface intf0;
struct usbd_interface intf1;
struct usbd_interface intf2;
struct usbd_interface intf3;

struct audio_entity_info audio_entity_table[] = {
    {.bEntityId = AUDIO_OUT_CLOCK_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_CLOCK_SOURCE,
     .ep = AUDIO_OUT_EP},

    {.bEntityId = AUDIO_OUT_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_OUT_EP},

    {.bEntityId = AUDIO_IN_CLOCK_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_CLOCK_SOURCE,
     .ep = AUDIO_IN_EP},

    {.bEntityId = AUDIO_IN_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_IN_EP},
};

void usb_composite_dev_init(uint8_t busid, uintptr_t reg_base)
{
    for (int i = 0; i < AUDIO_IN_PACKET; i++) {
        // memset(write_buffer, 'a', AUDIO_IN_PACKET);
        write_buffer[i] = i % 256;
    }
    usbd_desc_register(busid, audio_v2_descriptor);
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf0, 0x0200, audio_entity_table, 4));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf1, 0x0200, audio_entity_table, 4));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf2, 0x0200, audio_entity_table, 4));
    usbd_add_interface(
        busid, usbd_hid_init_intf(busid, &intf3, hid_dev_report_desc, HID_DEV_REPORT_DESC_SIZE));

    usbd_add_endpoint(busid, &audio_in_ep);
    usbd_add_endpoint(busid, &audio_out_ep);
    usbd_add_endpoint(busid, &audio_fb_in_ep);
    usbd_add_endpoint(busid, &hid_in_ep);

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

void audio_v2_test(uint8_t busid)
{
    if (tx_flag) {
    }
    if (rx_flag) {
    }
}

extern int audio_sample_main(void);
int main(void)
{
    static uint32_t timing = 0;
    usb_composite_dev_init(0, USB_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);
    audio_sample_main();
    while (1) {
        if (tx_flag) {
            mic_interface_enable_audio_record();
        } else {
            mic_interface_disable_audio_record();
        }
        if (rx_flag) {
            speaker_interface_enable_audio_player();
        } else {
            speaker_interface_disable_audio_player();
        }
        k_msleep(1000);
        timing++;
        if (timing % 10 == 0) {
            printk("rev speaker data: %lld k/s\n", (rev_nbytes / 1024));
            printk("tx mic data: %lld k/s\n", (tx_nbytes / 1024));
        }
        rev_nbytes = tx_nbytes = 0;
    }
    return 0;
}

static int usb_hid_tx(u8_t *buf, u16_t len)
{
    printk("usb_hid_tx:%02x %02x\n", buf[0], buf[1]);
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

static int usb_hid_tx_command(u8_t hid_cmd)
{
    u8_t data[HID_SIZE_CONSUMER], ret;

    memset(data, 0, sizeof(data));
    data[0] = REPORT_ID_6;
    data[1] = hid_cmd;

    ret = usb_hid_tx(data, HID_SIZE_CONSUMER);
    if (ret == 0) {
        memset(data, 0, sizeof(data));
        data[0] = REPORT_ID_6;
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
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_hid_media,
                               SHELL_CMD(hid, NULL, "hid media key control",
                                         shell_hid_media_key_trl), );

SHELL_CMD_REGISTER(key, &usb_hid_media, "hid media key ctrl", NULL);
