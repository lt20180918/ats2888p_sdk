/*
 * Copyright (c) 2020 Actions Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief descriptors of USB audio composite device( HID + UAC )
 */

#ifndef __USB_AUDIO_DEVICE_DESC_H__
#define __USB_AUDIO_DEVICE_DESC_H__

#include <usb/usb_common.h>
#include <usb/class/usb_audio.h>
#include <usb/class/usb_hid.h>

/* Max download/upload packet for USB audio device */
#define MAX_SINK_RESOLUTION	(32)
#define MAX_SINK_SUB_FRAME_SIZE	(MAX_SINK_RESOLUTION >> 3)
#define MAX_DOWNLOAD_PACKET	(((96000 / 1000) * MAX_SINK_RESOLUTION * CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM)>>3)
#define MAX_UPLOAD_PACKET (MAX_DOWNLOAD_PACKET)

/* The packet length of each interrupt on the bus */
#define SINK_RESOLUTION_01	CONFIG_USB_AUDIO_SINK_RESOLUTION_01
#define SINK_SUB_FRAME_SIZE_01	(SINK_RESOLUTION_01 >> 3)
#define MAX_DOWNLOAD_PACKET_01	(((CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01 / 1000) * SINK_RESOLUTION_01 * CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM)>>3)

#define SINK_RESOLUTION_02		CONFIG_USB_AUDIO_SINK_RESOLUTION_02
#define SINK_SUB_FRAME_SIZE_02	(SINK_RESOLUTION_02 >> 3)
#define MAX_DOWNLOAD_PACKET_02	(((CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02 / 1000) * SINK_RESOLUTION_02 * CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM)>>3)

#define SINK_RESOLUTION_03		CONFIG_USB_AUDIO_SINK_RESOLUTION_03
#define FORMAT_SUB_FRAME_SIZE_03	(SINK_RESOLUTION_03 >> 3)
#define MAX_DOWNLOAD_PACKET_03	(((CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03 / 1000) * SINK_RESOLUTION_03 * CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM)>>3)

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
#define SOURCE_RESOLUTION_01	CONFIG_USB_AUDIO_SOURCE_RESOLUTION_01
#define SOURCE_SUB_FRAME_SIZE_01	(SOURCE_RESOLUTION_01 >> 3)
#define MAX_UPLOAD_PACKET_01	(((CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01 / 1000) * SOURCE_RESOLUTION_01 * CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM)>>3)

#define SOURCE_RESOLUTION_02	CONFIG_USB_AUDIO_SOURCE_RESOLUTION_02
#define SOURCE_SUB_FRAME_SIZE_02	(SOURCE_RESOLUTION_02 >> 3)
#define MAX_UPLOAD_PACKET_02	(((CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02 / 1000) * SOURCE_RESOLUTION_02 * CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM)>>3)

#define SOURCE_RESOLUTION_03	CONFIG_USB_AUDIO_SOURCE_RESOLUTION_03
#define SOURCE_SUB_FRAME_SIZE_03	(SOURCE_RESOLUTION_03 >> 3)
#define MAX_UPLOAD_PACKET_03	(((CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03 / 1000) * SOURCE_RESOLUTION_03 * CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM)>>3)
#endif

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
#define AUDIO_NUM_AS_INTERFACES		2
#else
#define AUDIO_NUM_AS_INTERFACES		1
#endif

#define AUDIO_AS_INTERFACE02_NUM	2
#define AUDIO_AS_INTERFACE03_NUM	3

#ifdef CONFIG_USB_AUDIO_CONTROL_UNIT
#define UAC_SINK_FEATURE_UNIT_SIZE      UAC_DT_FEATURE_UNIT_SIZE(CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE)
#define UAC_SOURCE_FEATURE_UNIT_SIZE    UAC_DT_FEATURE_UNIT_SIZE(CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE)
#else
#define UAC_SINK_FEATURE_UNIT_SIZE  0
#define UAC_SOURCE_FEATURE_UNIT_SIZE    0
#endif

#define UAC_DT_AC_HEADER_LENGTH UAC_DT_AC_HEADER_SIZE(AUDIO_NUM_AS_INTERFACES)

#define UAC_DT_TOTAL_LENGTH (UAC_DT_AC_HEADER_LENGTH \
	+ (UAC_DT_INPUT_TERMINAL_SIZE * AUDIO_NUM_AS_INTERFACES) + (UAC_DT_OUTPUT_TERMINAL_SIZE * AUDIO_NUM_AS_INTERFACES) \
	+ UAC_SINK_FEATURE_UNIT_SIZE+UAC_SOURCE_FEATURE_UNIT_SIZE)

#ifdef CONFIG_HID_INTERRUPT_OUT
#define HID_INTERRUPT_EP_NUM	2
#else
#define HID_INTERRUPT_EP_NUM	1
#endif

#define INPUT_TERMINAL1_ID	1
#define OUTPUT_TERMINAL3_ID	3
#define INPUT_TERMINAL2_ID	2
#define OUTPUT_TERMINAL4_ID	4

#define FEATURE_UNIT1_ID	0x09

#define HID_INTER_0		0
#define HID_INTER_0_ALT		0
#define HID_CHILD_DESC_NUM	1
#define HID_COUNTRYCODE_NUM	0

#define AUDIO_CTRL_INTER1	1

#define AUDIO_STRE_INTER2	2
#define AUDIO_STRE_INTER2_ALT0	0
#define AUDIO_STRE_INTER2_ALT1	1
#define AUDIO_STRE_INTER2_ALT2	2
#define AUDIO_STRE_INTER2_ALT3	3

#define AUDIO_STRE_INTER3	3
#define AUDIO_STRE_INTER3_ALT0	0
#define AUDIO_STRE_INTER3_ALT1	1
#define AUDIO_STRE_INTER3_ALT2	2
#define AUDIO_STRE_INTER3_ALT3	3

#define LOW_BYTE(x)	((x) & 0xFF)
#define HIGH_BYTE(x)	((x) >> 8)

#define	SAM_LOW_BYTE(x)	(u8_t)(x)
#define	SAM_MIDDLE_BYTE(x)	(u8_t)(x >> 8)
#define	SAM_HIGH_BYTE(x)	(u8_t)(x >> 16)

static const u8_t usb_audio_dev_fs_desc[] = {
	/* Device Descriptor */
	USB_DEVICE_DESC_SIZE,	/* bLength */
	USB_DEVICE_DESC,	/* bDescriptorType */
	LOW_BYTE(USB_2_0),	/* bcdUSB */
	HIGH_BYTE(USB_2_0),
	0x00,			/* bDeviceClass */
	0x00,			/* bDeviceSubClass */
	0x00,			/* bDeviceProtocol */
	MAX_PACKET_SIZE0,	/* bMaxPacketSize0: 64 Bytes */
	LOW_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_VID),	/* idVendor */
	HIGH_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_VID),
	LOW_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_PID),	/* idProduct */
	HIGH_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_PID),
	LOW_BYTE(BCDDEVICE_RELNUM),	/* bcdDevice */
	HIGH_BYTE(BCDDEVICE_RELNUM),
	0x01,				/* iManufacturer */
	0x02,				/* iProduct */
	0x03,				/* iSerialNumber */
	0x01,				/* bNumConfigurations */

	/* Configuration Descriptor */
	USB_CONFIGURATION_DESC_SIZE,	/* bLength */
	USB_CONFIGURATION_DESC,		/* bDescriptorType */
#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	LOW_BYTE(0x018D),		/* wTotalLength */
	HIGH_BYTE(0x018D),
	CONFIG_USB_DEVICE_INTERFACE_NUM,				/* bNumInterfaces */
#else
	LOW_BYTE(0x008C),		/* wTotalLength */
	HIGH_BYTE(0x008C),
	CONFIG_USB_DEVICE_INTERFACE_NUM,				/* bNumInterfaces */
#endif
	0x01,				/* bConfigurationValue */
	0x00,				/* iConfiguration */
	USB_CONFIGURATION_ATTRIBUTES,	/* bmAttributes: Bus Powered */
	MAX_LOW_POWER,			/* MaxPower */

	/* Interface_0 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	CONFIG_HID_DEVICE_IF_NUM,			/* bInterfaceNumber */
	HID_INTER_0_ALT,		/* bAlternateSetting */
	HID_INTERRUPT_EP_NUM,		/* bNumEndpoints */
	HID_CLASS,			/* bInterfaceClass: HID Interface Class */
	0x00,				/* bInterfaceSubClass */
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* HID Descriptor */
	sizeof(struct usb_hid_descriptor),	/* bLength */
	USB_HID_DESC,				/* bDescriptorType */
	LOW_BYTE(USB_1_1),			/* bcdHID */
	HIGH_BYTE(USB_1_1),
	HID_COUNTRYCODE_NUM,			/* bCountryCode */
	HID_CHILD_DESC_NUM,			/* bNumDescriptors */
	USB_HID_REPORT_DESC,			/* bDescriptorType */
	LOW_BYTE(CONFIG_HID_REPORT_DESC_SIZE),	/* wDescriptorLength */
	HIGH_BYTE(CONFIG_HID_REPORT_DESC_SIZE),

	/* Endpoint Descriptor */
	USB_ENDPOINT_DESC_SIZE,			/* bLength */
	USB_ENDPOINT_DESC,			/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_HID_INTERRUPT_IN_EP_ADDR,
	USB_DC_EP_INTERRUPT,				/* bmAttributes: Interrupt Transfer Type */
	LOW_BYTE(CONFIG_HID_INTERRUPT_IN_EP_MPS),	/* wMaxPacketSize: 64 Bytes */
	HIGH_BYTE(CONFIG_HID_INTERRUPT_IN_EP_MPS),
	CONFIG_HID_INTERRUPT_EP_INTERVAL_FS,		/* bInterval */

#ifdef CONFIG_HID_INTERRUPT_OUT
	/* Endpoint Descriptor */
	USB_ENDPOINT_DESC_SIZE,			/* bLength */
	USB_ENDPOINT_DESC,			/* bDescriptorType */
	/* bEndpointAddress: Direction: OUT - EndpointID: n */
	CONFIG_HID_INTERRUPT_OUT_EP_ADDR,
	USB_DC_EP_INTERRUPT,				/* bmAttributes: Interrupt Transfer Type */
	LOW_BYTE(CONFIG_HID_INTERRUPT_OUT_EP_MPS),	/* wMaxPacketSize: 64 Bytes */
	HIGH_BYTE(CONFIG_HID_INTERRUPT_OUT_EP_MPS),
	CONFIG_HID_INTERRUPT_EP_INTERVAL_FS,		/* bInterval */
#endif
	/* Interface_01 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	CONFIG_USB_AUDIO_DEVICE_IF_NUM,		/* bInterfaceNumber */
	0x00,				/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	USB_CLASS_AUDIO,		/* bInterfaceClass: Audio Interface Class */
	USB_SUBCLASS_AUDIOCONTROL,	/* bInterfaceSubClass */
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Control Interface Header Descriptor */
	UAC_DT_AC_HEADER_LENGTH,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_HEADER,			/* bDescriptorSubtype */
	LOW_BYTE(0x0100),		/* bcdADC */
	HIGH_BYTE(0x0100),
	LOW_BYTE(UAC_DT_TOTAL_LENGTH),	/* wTotalLength */
	HIGH_BYTE(UAC_DT_TOTAL_LENGTH),
	AUDIO_NUM_AS_INTERFACES,	/* bInCollection */
#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	AUDIO_AS_INTERFACE02_NUM,	/* baInterfaceNr[1] */
	AUDIO_AS_INTERFACE03_NUM,	/* baInterfaceNr[2] */
#else
	AUDIO_AS_INTERFACE02_NUM,	/* baInterfaceNr[1] */
#endif
	/* Audio Control Input Terminal_01 Descriptor */
	UAC_DT_INPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_INPUT_TERMINAL,		/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalID */
	LOW_BYTE(UAC_TERMINAL_STREAMING),	/* wTerminalType: USB streaming */
	HIGH_BYTE(UAC_TERMINAL_STREAMING),
	0x00,					/* bAssocTerminal */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	LOW_BYTE(0x0003),			/* wChannelConfig */
	HIGH_BYTE(0x0003),
	0x00,					/* iChannelNames */
	0x00,					/* iTerminal */

	/* Audio Control Output Terminal_03 Descriptor */
	UAC_DT_OUTPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_OUTPUT_TERMINAL,		/* bDescriptorSubtype */
	OUTPUT_TERMINAL3_ID,		/* bTerminalID */
	LOW_BYTE(UAC_OUTPUT_TERMINAL_SPEAKER),	/* wTerminalType: Speaker */
	HIGH_BYTE(UAC_OUTPUT_TERMINAL_SPEAKER),
	0x00,					/* bAssocTerminal */
	FEATURE_UNIT1_ID,			/* bSourceID */
	0x00,					/* iTerminal */

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	/* Audio Control Input Terminal_02 Descriptor */
	UAC_DT_INPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_INPUT_TERMINAL,		/* bDescriptorSubtype */
	INPUT_TERMINAL2_ID,		/* bTerminalID */
	LOW_BYTE(UAC_INPUT_TERMINAL_MICROPHONE),	/* wTerminalType: Microphone */
	HIGH_BYTE(UAC_INPUT_TERMINAL_MICROPHONE),
	0x00,						/* bAssocTerminal */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,		/* bNrChannels */
	LOW_BYTE(0x0000),		/* wChannelConfig */
	HIGH_BYTE(0x0000),
	0x00,				/* iChannelNames */
	0x00,				/* iTerminal */

	/* Audio Control Output Terminal_04 Descriptor */
	UAC_DT_OUTPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_OUTPUT_TERMINAL,		/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalID */
	LOW_BYTE(UAC_TERMINAL_STREAMING),		/* wTerminalType: USB streaming */
	HIGH_BYTE(UAC_TERMINAL_STREAMING),
	0x00,				/* bAssocTerminal */
	0x05,		/* bSourceID */
	0x00,				/* iTerminal */
#endif

#ifdef CONFIG_USB_AUDIO_CONTROL_UNIT
	/* Audio Control Feature Unit_09 Descriptor */
	UAC_DT_FEATURE_UNIT_SIZE(CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE),
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FEATURE_UNIT,		/* bDescriptorSubtype */
	FEATURE_UNIT1_ID,		/* bUnitID */
	INPUT_TERMINAL1_ID,		/* bSourceID */
	CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE,			/* bControlSize */
	CONFIG_USB_AUDIO_DEVICE_SINK_MAINCH_CONFIG,		/* bmaControls[0] */
	CONFIG_USB_AUDIO_DEVICE_SINK_LOGICALCH01_CONFIG,	/* bmaControls[1] */
	CONFIG_USB_AUDIO_DEVICE_SINK_LOGICALCH02_CONFIG,	/* bmaControls[2] */
	0x00,				/* iFeature */

	/* Audio Control Feature Unit Descriptor */
	0x09,	/* bLength */
	CS_INTERFACE,	/* bDescriptorType */
	UAC_FEATURE_UNIT,	/* bDescriptorSubtype */
	0x05,	/* bUnitID */
	0x02,	/* bSourceID */
	0x01,	/* bControlSize */
	0x03, 	/* bmaControls[0] */
	0x00, 	/* bmaControls[1]*/
	0x00, 	/* iFeature */
#endif

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT0,		/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT1,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,		/* bNrChannels */
	SINK_SUB_FRAME_SIZE_01,			/* bSubframeSize */
	SINK_RESOLUTION_01,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_01),	/* wMaxPacketSize */
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_01),
	0x01,				/* bInterval: 1ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT2,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	SINK_SUB_FRAME_SIZE_02,	/* bSubframeSize */
	SINK_RESOLUTION_02,		/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress:Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes:Isochronous */
	/* wMaxPacketSize: 576 Byte = 0x0240 */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_02),
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_02),
	0x01,				/* bInterval: 1ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT3,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	FORMAT_SUB_FRAME_SIZE_03,	/* bSubframeSize */
	SINK_RESOLUTION_03,		/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress:Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes:Isochronous */
	/* wMaxPacketSize: 576 Byte = 0x0240 */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_03),
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_03),
	0x01,				/* bInterval: 1ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT0,		/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT1,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_01,			/* bSubframeSize */
	SOURCE_RESOLUTION_01,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_01),	/* wMaxPacketSize: 96 Byte */
	HIGH_BYTE(MAX_UPLOAD_PACKET_01),
	0x01,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT2,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_02,			/* bSubframeSize */
	SOURCE_RESOLUTION_02,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_02),	/* wMaxPacketSize: 96 Byte */
	HIGH_BYTE(MAX_UPLOAD_PACKET_02),
	0x01,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT3,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_03,			/* bSubframeSize */
	SOURCE_RESOLUTION_03,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_03),	/* wMaxPacketSize: 96 Byte */
	HIGH_BYTE(MAX_UPLOAD_PACKET_03),
	0x01,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),
#endif
	0x00,
};

static const u8_t usb_audio_dev_hs_desc[] = {
	/* Device Descriptor */
	USB_DEVICE_DESC_SIZE,		/* bLength */
	USB_DEVICE_DESC,		/* bDescriptorType */
	LOW_BYTE(USB_2_0),		/* bcdUSB */
	HIGH_BYTE(USB_2_0),
	0x00,				/* bDeviceClass */
	0x00,				/* bDeviceSubClass */
	0x00,				/* bDeviceProtocol */
	MAX_PACKET_SIZE0,		/* bMaxPacketSize0: 64 Bytes */
	LOW_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_VID),	/* idVendor */
	HIGH_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_VID),
	LOW_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_PID),	/* idProduct */
	HIGH_BYTE(CONFIG_APP_USB_DEVICE_AUDIO_PID),
	LOW_BYTE(BCDDEVICE_RELNUM),			/* bcdDevice */
	HIGH_BYTE(BCDDEVICE_RELNUM),
	0x01,				/* iManufacturer */
	0x02,				/* iProduct */
	0x03,				/* iSerialNumber */
	0x01,				/* bNumConfigurations */

	/* Configuration Descriptor */
	USB_CONFIGURATION_DESC_SIZE,	/* bLength */
	USB_CONFIGURATION_DESC,		/* bDescriptorType */
#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	LOW_BYTE(0x018D),		/* wTotalLength */
	HIGH_BYTE(0x018D),
	CONFIG_USB_DEVICE_INTERFACE_NUM,/* bNumInterfaces */
#else
	LOW_BYTE(0x008C),		/* wTotalLength */
	HIGH_BYTE(0x008C),
	CONFIG_USB_DEVICE_INTERFACE_NUM,/* bNumInterfaces */
#endif
	0x01,				/* bConfigurationValue */
	0x00,				/* iConfiguration */
	USB_CONFIGURATION_ATTRIBUTES,	/* bmAttributes: Bus Powered */
	MAX_LOW_POWER,			/* MaxPower */

	/* Interface_0 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,			/* bDescriptorType */
	CONFIG_HID_DEVICE_IF_NUM,	/* bInterfaceNumber */
	HID_INTER_0_ALT,			/* bAlternateSetting */
	HID_INTERRUPT_EP_NUM,		/* bNumEndpoints */
	HID_CLASS,			/* bInterfaceClass: HID Interface Class */
	0x00,				/* bInterfaceSubClass */
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* HID Descriptor */
	sizeof(struct usb_hid_descriptor),	/* bLength */
	USB_HID_DESC,			/* bDescriptorType */
	LOW_BYTE(USB_1_1),		/* bcdHID */
	HIGH_BYTE(USB_1_1),
	HID_COUNTRYCODE_NUM,		/* bCountryCode */
	HID_CHILD_DESC_NUM,		/* bNumDescriptors */
	USB_HID_REPORT_DESC,		/* bDescriptorType */
	LOW_BYTE(CONFIG_HID_REPORT_DESC_SIZE),	/* wDescriptorLength */
	HIGH_BYTE(CONFIG_HID_REPORT_DESC_SIZE),

	/* Endpoint Descriptor */
	USB_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_HID_INTERRUPT_IN_EP_ADDR,
	USB_DC_EP_INTERRUPT,				/* bmAttributes: Interrupt Transfer Type */
	LOW_BYTE(CONFIG_HID_INTERRUPT_IN_EP_MPS),	/* wMaxPacketSize: 64 Bytes */
	HIGH_BYTE(CONFIG_HID_INTERRUPT_IN_EP_MPS),
	CONFIG_HID_INTERRUPT_EP_INTERVAL_HS,		/* bInterval */

#ifdef CONFIG_HID_INTERRUPT_OUT
	/* Endpoint Descriptor */
	USB_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,		/* bDescriptorType */
	/* bEndpointAddress: Direction: OUT - EndpointID: n */
	CONFIG_HID_INTERRUPT_OUT_EP_ADDR,
	USB_DC_EP_INTERRUPT,		/* bmAttributes: Interrupt Transfer Type */
	LOW_BYTE(CONFIG_HID_INTERRUPT_OUT_EP_MPS),	/* wMaxPacketSize: 64 Bytes */
	HIGH_BYTE(CONFIG_HID_INTERRUPT_OUT_EP_MPS),
	CONFIG_HID_INTERRUPT_EP_INTERVAL_HS,		/* bInterval */
#endif
	/* Interface_01 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	CONFIG_USB_AUDIO_DEVICE_IF_NUM,		/* bInterfaceNumber */
	0x00,				/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	USB_CLASS_AUDIO,		/* bInterfaceClass: Audio Interface Class */
	USB_SUBCLASS_AUDIOCONTROL,	/* bInterfaceSubClass */
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Control Interface Header Descriptor */
	UAC_DT_AC_HEADER_LENGTH,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_HEADER,			/* bDescriptorSubtype */
	LOW_BYTE(0x0100),		/* bcdADC */
	HIGH_BYTE(0x0100),
	LOW_BYTE(UAC_DT_TOTAL_LENGTH),	/* wTotalLength */
	HIGH_BYTE(UAC_DT_TOTAL_LENGTH),
	AUDIO_NUM_AS_INTERFACES,	/* bInCollection */
#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	AUDIO_AS_INTERFACE02_NUM,	/* baInterfaceNr[1] */
	AUDIO_AS_INTERFACE03_NUM,	/* baInterfaceNr[2] */
#else
	AUDIO_AS_INTERFACE02_NUM,	/* baInterfaceNr[1] */
#endif

	/* Audio Control Input Terminal_01 Descriptor */
	UAC_DT_INPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_INPUT_TERMINAL,		/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalID */
	LOW_BYTE(UAC_TERMINAL_STREAMING),	/* wTerminalType: USB streaming */
	HIGH_BYTE(UAC_TERMINAL_STREAMING),
	0x00,					/* bAssocTerminal */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	LOW_BYTE(0x0003),			/* wChannelConfig */
	HIGH_BYTE(0x0003),
	0x00,					/* iChannelNames */
	0x00,					/* iTerminal */

	/* Audio Control Output Terminal_03 Descriptor */
	UAC_DT_OUTPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_OUTPUT_TERMINAL,		/* bDescriptorSubtype */
	OUTPUT_TERMINAL3_ID,		/* bTerminalID */
	LOW_BYTE(UAC_OUTPUT_TERMINAL_SPEAKER),	/* wTerminalType: Speaker */
	HIGH_BYTE(UAC_OUTPUT_TERMINAL_SPEAKER),
	0x00,				/* bAssocTerminal */
	FEATURE_UNIT1_ID,		/* bSourceID */
	0x00,				/* iTerminal */

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	/* Audio Control Input Terminal_02 Descriptor */
	UAC_DT_INPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_INPUT_TERMINAL,		/* bDescriptorSubtype */
	INPUT_TERMINAL2_ID,		/* bTerminalID */
	LOW_BYTE(UAC_INPUT_TERMINAL_MICROPHONE),	/* wTerminalType: Microphone */
	HIGH_BYTE(UAC_INPUT_TERMINAL_MICROPHONE),
	0x00,						/* bAssocTerminal */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,		/* bNrChannels */
	LOW_BYTE(0x0000),				/* wChannelConfig */
	HIGH_BYTE(0x0000),
	0x00,						/* iChannelNames */
	0x00,						/* iTerminal */

	/* Audio Control Output Terminal_04 Descriptor */
	UAC_DT_OUTPUT_TERMINAL_SIZE,	/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_OUTPUT_TERMINAL,		/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalID */
	LOW_BYTE(UAC_TERMINAL_STREAMING),	/* wTerminalType: USB streaming */
	HIGH_BYTE(UAC_TERMINAL_STREAMING),
	0x00,				/* bAssocTerminal */
	0x05,				/* bSourceID */
	0x00,				/* iTerminal */
#endif

#ifdef CONFIG_USB_AUDIO_CONTROL_UNIT
	/* Audio Control Feature Unit_09 Descriptor */
	UAC_DT_FEATURE_UNIT_SIZE(CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE),
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FEATURE_UNIT,		/* bDescriptorSubtype */
	FEATURE_UNIT1_ID,		/* bUnitID */
	INPUT_TERMINAL1_ID,		/* bSourceID */
	CONFIG_USB_AUDIO_DEVICE_BCONTROLSIZE,			/* bControlSize */
	CONFIG_USB_AUDIO_DEVICE_SINK_MAINCH_CONFIG,		/* bmaControls[0] */
	CONFIG_USB_AUDIO_DEVICE_SINK_LOGICALCH01_CONFIG,	/* bmaControls[1] */
	CONFIG_USB_AUDIO_DEVICE_SINK_LOGICALCH02_CONFIG,	/* bmaControls[2] */
	0x00,				/* iFeature */

	/* Audio Control Feature Unit Descriptor */
	0x09,				/* bLength */
	CS_INTERFACE,		/* bDescriptorType */
	UAC_FEATURE_UNIT,	/* bDescriptorSubtype */
	0x05,	/* bUnitID */
	0x02,	/* bSourceID */
	0x01,	/* bControlSize */
	0x03, 	/* bmaControls[0] */
	0x00, 	/* bmaControls[1]*/
	0x00, 	/* iFeature */
#endif

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT0,		/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT1,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	SINK_SUB_FRAME_SIZE_01,			/* bSubframeSize */
	SINK_RESOLUTION_01,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress: Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_01),	/* wMaxPacketSize: n byte */
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_01),
	0x04,				/* bInterval: 4ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT2,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID,		/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	SINK_SUB_FRAME_SIZE_02,	/* bSubframeSize */
	SINK_RESOLUTION_02,		/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress:Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes:Isochronous */
	/* wMaxPacketSize: 576 Byte = 0x0240 */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_02),
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_02),
	0x04,				/* bInterval: 4ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_02 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC, 	/* bDescriptorType */
	AUDIO_STRE_INTER2,		/* bInterfaceNumber */
	AUDIO_STRE_INTER2_ALT3, 	/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL, 		/* bDescriptorSubtype */
	INPUT_TERMINAL1_ID, 	/* bTerminalLink */
	0x01,				/* bDelay */
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM,	/* bNrChannels */
	FORMAT_SUB_FRAME_SIZE_03,	/* bSubframeSize */
	SINK_RESOLUTION_03,		/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SINK_SAMPLE_FREQ_TYPE,		/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress:Direction: OUT - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SINK_OUT_EP_ADDR,
	0x05,				/* bmAttributes:Isochronous */
	/* wMaxPacketSize: 576 Byte = 0x0240 */
	LOW_BYTE(MAX_DOWNLOAD_PACKET_03),
	HIGH_BYTE(MAX_DOWNLOAD_PACKET_03),
	0x04,				/* bInterval: 1ms */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE, /* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL, 		/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

#ifdef CONFIG_USB_AUDIO_SUPPORT_SOURCE
	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT0,		/* bAlternateSetting */
	0x00,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT1,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_01,			/* bSubframeSize */
	SOURCE_RESOLUTION_01,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_01),	/* wMaxPacketSize*/
	HIGH_BYTE(MAX_UPLOAD_PACKET_01),
	0x04,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT2,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_02,			/* bSubframeSize */
	SOURCE_RESOLUTION_02,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_02),	/* wMaxPacketSize */
	HIGH_BYTE(MAX_UPLOAD_PACKET_02),
	0x04,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),

	/* Interface_03 Descriptor */
	USB_INTERFACE_DESC_SIZE,	/* bLength */
	USB_INTERFACE_DESC,		/* bDescriptorType */
	AUDIO_STRE_INTER3,		/* bInterfaceNumber */
	AUDIO_STRE_INTER3_ALT3,		/* bAlternateSetting */
	0x01,				/* bNumEndpoints */
	/* bInterfaceClass: Audio Interface Class */
	USB_CLASS_AUDIO,
	/* bInterfaceSubClass: Audio Streaming Interface SubClass */
	USB_SUBCLASS_AUDIOSTREAMING,
	0x00,				/* bInterfaceProtocol */
	0x00,				/* iInterface */

	/* Audio Streaming Class Specific Interface Descriptor */
	UAC_DT_AS_HEADER_SIZE,		/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_AS_GENERAL,			/* bDescriptorSubtype */
	OUTPUT_TERMINAL4_ID,		/* bTerminalLink */
	0x01,				/* bDelay*/
	LOW_BYTE(UAC_FORMAT_TYPE_I_PCM),	/* wFormatTag: PCM */
	HIGH_BYTE(UAC_FORMAT_TYPE_I_PCM),

	/* Audio Streaming Format Type Descriptor */
	0x0B,				/* bLength */
	CS_INTERFACE,			/* bDescriptorType */
	UAC_FORMAT_TYPE,		/* bDescriptorSubtype */
	UAC_FORMAT_TYPE_I,		/* bFormatType */
	CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM,	/* bNrChannels */
	SOURCE_SUB_FRAME_SIZE_03,			/* bSubframeSize */
	SOURCE_RESOLUTION_03,			/* bBitResolution */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_SAMPLE_FREQ_TYPE,	/* bSamFreqType */
	SAM_LOW_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),	/* tSamFreq[n] */
	SAM_MIDDLE_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),
	SAM_HIGH_BYTE(CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03),

	/* Endpoint Descriptor */
	USB_ISO_ENDPOINT_DESC_SIZE,		/* bLength */
	USB_ENDPOINT_DESC,				/* bDescriptorType */
	/* bEndpointAddress: Direction: IN - EndpointID: n */
	CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR,
	0x05,				/* bmAttributes */
	LOW_BYTE(MAX_UPLOAD_PACKET_03),	/* wMaxPacketSize: 96 Byte */
	HIGH_BYTE(MAX_UPLOAD_PACKET_03),
	0x04,				/* bInterval */
	0x00,				/* bRefresh: Must be 0 */
	0x00,				/* bSynchAddress: no-0 */

	/* Audio Streaming Class Specific Audio Data Endpoint Descriptor */
	UAC_ISO_ENDPOINT_DESC_SIZE,	/* bLength */
	CS_ENDPOINT,			/* bDescriptorType */
	UAC_EP_GENERAL,			/* bDescriptorSubtype */
	0x01,				/* bmAttributes */
	0x01,				/* bLockDelayUnits */
	LOW_BYTE(0x0001),		/* wLockDelay */
	HIGH_BYTE(0x0001),
#endif
	0x00,
};

#endif /*__USB_AUDIO_DEVICE_DESC_H__*/
