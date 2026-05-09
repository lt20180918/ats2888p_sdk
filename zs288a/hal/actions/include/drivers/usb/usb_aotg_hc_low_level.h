/*
 * Copyright (c) 2020 Actions Corporation.
 * Author: Jinang Lv <lvjinang@actions-semi.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief USB Actions OTG controller driver private definitions
 *
 * This file contains the Actions OTG USB controller driver private
 * definitions.
 */

#ifndef __USB_AOTG_HC_LOW_LEVEL_H__
#define __USB_AOTG_HC_LOW_LEVEL_H__

#include <soc_reset.h>
#include <soc_clock.h>
#include <soc.h>
#include <usb_def.h>
#include "usb_common.h"
#include "drivers/clock_control.h"

#ifndef DIV_ROUND_UP
#define DIV_ROUND_UP(n, d)	(((n) + (d) - 1) / (d))
#endif

/* connection status */
#define USB_FILT_TIME       100
#define STATUS_PENDING      0x80
#define STATUS_IDLE         0x00
#define STATUS_CONNECT      0x01
#define STATUS_DISCONNECT   0x02

/* Max device address */
#define USB_AOTG_MAX_ADDR	0x7F
#define USB_AOTG_EP0_IDX	0
#define USB_EP_NUM_MASK		0x0f	/* in bEndpointAddress */

/* Convert from hardware endpoint index and direction to endpoint address */
#define USB_EP_IDX2ADDR(idx, dir)	((idx) | ((dir) & USB_EP_DIR_MASK))
/* Convert from endpoint address to hardware endpoint index */
#define USB_EP_ADDR2IDX(ep)	((ep) & USB_EP_NUM_MASK)
/* Get direction from endpoint address */
#define USB_EP_ADDR2DIR(ep)	((ep) & USB_EP_DIR_MASK)

/* wPortStatus bits */
#define USB_PORT_STAT_CONNECTION    0x0001
#define USB_PORT_STAT_ENABLE        0x0002
#define USB_PORT_STAT_SUSPEND       0x0004
#define USB_PORT_STAT_OVERCURRENT   0x0008
#define USB_PORT_STAT_RESET         0x0010
#define USB_PORT_STAT_POWER         0x0100
#define USB_PORT_STAT_LOW_SPEED     0x0200
#define USB_PORT_STAT_HIGH_SPEED    0x0400	/* support for EHCI */
#define USB_PORT_STAT_SUPER_SPEED   0x0600	/* faking support to XHCI */
#define USB_PORT_STAT_SPEED_MASK	\
	(USB_PORT_STAT_LOW_SPEED | USB_PORT_STAT_HIGH_SPEED)

/*
 * USB endpoint max packet size.
 */
#define USB_MAX_FS_BULK_MPS	64   /**< full speed MPS for bulk EP */
#define USB_MAX_FS_INTR_MPS	64   /**< full speed MPS for interrupt EP */
#define USB_MAX_FS_ISOC_MPS	1023 /**< full speed MPS for isochronous EP */
#define USB_MAX_HS_BULK_MPS	512  /**< high speed MPS for bulk EP */
#define USB_MAX_HS_INTR_MPS	1024 /**< high speed MPS for interrupt EP */
#define USB_MAX_HS_ISOC_MPS	1024 /**< high speed MPS for isochronous EP */

#define MAX_PACKET_SIZE0	64  /**< maximum packet size for EP 0 */
#define USB_MAX_CTRL_MPS	MAX_PACKET_SIZE0	/* alias */

#define USB_EP_TYPE_MASK	0x03	/* in bmAttributes */

/** Standard Endpoint Descriptor */
struct usb_ep_descriptor {
	uint8_t bLength;
	uint8_t bDescriptorType;
	uint8_t bEndpointAddress;
	uint8_t bmAttributes;
	uint16_t wMaxPacketSize;
	uint8_t bInterval;
} __packed;

enum usb_ep_type {
	USB_EP_CONTROL = 0,  /* Control type endpoint */
	USB_EP_ISOCHRONOUS,  /* Isochronous type endpoint */
	USB_EP_BULK,		 /* Bulk type endpoint */
	USB_EP_INTERRUPT	 /* Interrupt type endpoint  */
};

/**
 * USB Endpoint Configuration.
 */
struct usb_hc_ep_cfg_data {
	/** The number associated with the EP in the device
	 *  configuration structure
	 *       IN  EP = 0x80 | \<endpoint number\>
	 *       OUT EP = 0x00 | \<endpoint number\>
	 */
	uint8_t ep_addr;
	uint16_t ep_mps;             /** Endpoint max packet size */
	enum usb_ep_type ep_type; /** Endpoint type */
};

/**
 * There are 2 or 3 stages: Setup, Data (optional), Status
 * for control transfer.
 * There are 3 cases that may exist during control transfer
 * which we have to take care to make AOTG work fine.
 * Case 1: Setup, In Data, Out Status;
 * Case 2: Setup, In Status;
 * Case 3: Setup, Out Data, In Status;
 */
enum usb_aotg_ep0_phase {
	USB_AOTG_SETUP = 1,
	USB_AOTG_IN_DATA,
	USB_AOTG_OUT_DATA,
	USB_AOTG_IN_STATUS,
	USB_AOTG_OUT_STATUS,
	/* Special phase which is necessary */
	USB_AOTG_SET_ADDRESS
};

/**
 * USB Endpoint Callback Status Codes
 */
enum usb_dc_ep_cb_status_code {
	USB_DC_EP_SETUP,    /* SETUP received */
	/* Out transaction on this EP, data is available for read */
	USB_DC_EP_DATA_OUT,
	USB_DC_EP_DATA_IN,  /* In transaction done on this EP */
};

/**
 * USB Driver Status Codes
 */
enum usb_dc_status_code {
	USB_DC_ERROR,        /* USB error reported by the controller */
	USB_DC_RESET,        /* USB reset */
	/* USB connection established, hardware enumeration is completed */
	USB_DC_CONNECTED,
	USB_DC_CONFIGURED,   /* USB configuration done */
	USB_DC_DISCONNECTED, /* USB connection lost */
	USB_DC_SUSPEND,      /* USB connection suspended by the HOST */
	USB_DC_RESUME,       /* USB connection resumed by the HOST */
	USB_DC_INTERFACE,    /* USB interface selected */
	USB_DC_ALTSETTING,   /* get USB altsetting */
	USB_DC_HIGHSPEED,    /* USB high-speed mode */
	USB_DC_SOF,          /* Start of Frame received */
	USB_DC_UNKNOWN       /* Initial USB connection status */
};

/**
 * Callback function signature for the USB Endpoint status
 */
typedef void (*usb_dc_ep_callback)(uint8_t ep,
	enum usb_dc_ep_cb_status_code cb_status);

/**
 * Callback function signature for the device
 */
typedef void (*usb_dc_status_callback)(enum usb_dc_status_code cb_status,
					   uint8_t *param);

int usbh_aotg_phy_enter_a_wait_bcon(uint8_t busid);
int usbh_aotg_initialize(uint8_t busid);

int usbh_aotg_clock_enable(uint8_t busid);
int usbh_aotg_phy_enter_a_idle(uint8_t busid);
int usbh_aotg_low_level_enable(uint8_t busid);
void usbh_aotg_low_level_disable(uint8_t busid);

void usbh_aotg_wakeup_event_thread(uint8_t busid);
void usbh_aotg_handle_plug_out(uint8_t busid);
void usbh_aotg_handle_plug_in(uint8_t busid);

#endif /* __USB_HC_AOTG_LOW_LEVEL_H__ */
