/* usb_dc.h - USB device controller driver interface */

/*
 * Copyright (c) 2016 Intel Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief USB device controller APIs
 *
 * This file contains the USB device controller APIs. All device controller
 * drivers should implement the APIs described in this file.
 */

#ifndef __USB_DC_H__
#define __USB_DC_H__
#include <zephyr/device.h>
#include <usb/usb_ch9.h>

/** setup packet definitions */
struct usb_setup_packet {
	uint8_t bmRequestType;  /**< characteristics of the specific request */
	uint8_t bRequest;       /**< specific request */
	uint16_t wValue;        /**< request specific parameter */
	uint16_t wIndex;        /**< request specific parameter */
	uint16_t wLength;       /**< length of data transferred in data phase */
} __packed;

/**
 * USB Endpoint Callback Status Codes
 */
enum usb_dc_ep_cb_status_code {
	USB_DC_EP_SETUP,    /* SETUP received */
	/* Out transaction on this EP, data is available for read */
	USB_DC_EP_DATA_OUT,
	USB_DC_EP_DATA_IN,  /* In transaction done on this EP */
	/** Out transaction on this EP, data has been received */
	USB_DC_EP_DATA_OUT_DONE,
};

/**
 * USB Driver Status Codes
 */
enum usb_dc_status_code {
	USB_DC_ERROR,		 /* USB error reported by the controller */
	USB_DC_RESET,		 /* USB reset */
	/* USB connection established, hardware enumeration is completed */
	USB_DC_CONNECTED,
	USB_DC_CONFIGURED,	 /* USB configuration done */
	USB_DC_DISCONNECTED, /* USB connection lost */
	USB_DC_SUSPEND, 	 /* USB connection suspended by the HOST */
	USB_DC_RESUME,		 /* USB connection resumed by the HOST */
	USB_DC_INTERFACE,	 /* USB interface selected */
	USB_DC_ALTSETTING,	 /* get USB altsetting */
	USB_DC_FULLSPEED,	 /* USB high-speed mode */
	USB_DC_HIGHSPEED,	 /* USB high-speed mode */
	USB_DC_SOF, 		 /* Start of Frame received */
	USB_DC_UNKNOWN		 /* Initial USB connection status */
};

/**
 * USB Endpoint type
 */
enum usb_dc_ep_type {
	USB_DC_EP_CONTROL = 0,  /* Control type endpoint */
	USB_DC_EP_ISOCHRONOUS,  /* Isochronous type endpoint */
	USB_DC_EP_BULK,         /* Bulk type endpoint */
	USB_DC_EP_INTERRUPT     /* Interrupt type endpoint  */
};

#define CLASS_REQUEST_LEN 3

/**
 * USB Endpoint Configuration.
 */
struct usb_dc_ep_cfg_data {
	/** The number associated with the EP in the device
	 *  configuration structure
	 *       IN  EP = 0x80 | \<endpoint number\>
	 *       OUT EP = 0x00 | \<endpoint number\>
	 */
	uint8_t ep_addr;
	uint16_t ep_mps;             /** Endpoint max packet size */
	enum usb_dc_ep_type ep_type; /** Endpoint type */
};

/**
 * Callback function signature for the USB Endpoint status
 */
typedef void (*usb_dc_ep0_callback)(uint8_t ep, const struct usb_ctrlrequest *ctrl_req, enum usb_dc_ep_cb_status_code cb_status);
typedef void (*usb_dc_epx_callback)(uint8_t ep, uint32_t *ret_bytes, enum usb_dc_ep_cb_status_code cb_status);

/**
 * Callback function signature for the device
 */
typedef void (*usb_dc_status_callback)(enum usb_dc_status_code cb_status, uint8_t *param);

int usb_dc_set_status_callback(const usb_dc_status_callback cb);
int dwc2_udc_ep_read(uint8_t ep_addr, uint8_t *data, uint32_t dat_len, uint32_t * const ret_bytes);
int dwc2_udc_ep_write(uint8_t ep_addr, uint8_t *data, uint32_t dat_len, uint32_t * const ret_bytes);
int dwc2_udc_software_reset(void);
enum usb_device_speed dwc2_udc_speed_mode(void);

int dwc2_udc_ep_enable(const struct usb_dc_ep_cfg_data * const ep_cfg);
int dwc2_udc_ep_configure(const struct usb_dc_ep_cfg_data * const ep_cfg);
int dwc2_udc_ep_stall(uint8_t ep_add, int flag);

/**
 * @brief flush the selected endpoint
 *
 * @param[in] ep Endpoint address corresponding to the one
 *               listed in the device configuration table
 *
 * @return 0 on success, negative errno code on fail.
 */
int dwc2_udc_ep_flush(const uint8_t ep);


#endif /* __USB_DC_H__ */


