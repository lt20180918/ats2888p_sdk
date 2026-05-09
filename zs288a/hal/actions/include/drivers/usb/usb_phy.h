/* usb_phy.h - USB otg controller driver interface */

/*
 * Copyright (c) 2020 Actions Corporation.
 * Author: Guo pai wei<weiguopai@actions-semi.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief USB OTG/PHY layer APIs
 *
 * This file contains the USB OTG/PHY layer APIs. All otg controller
 * drivers should implement the APIs described in this file.
 */

#ifndef __USB_PHY_H__
#define __USB_PHY_H__

enum usb_otg_state {
	OTG_STATE_UNDEFINED = 0,

	/* single-role peripheral, and dual-role default-b */
	OTG_STATE_B_IDLE,
	OTG_STATE_B_SRP_INIT,
	OTG_STATE_B_PERIPHERAL,

	/* extra dual-role default-b states */
	OTG_STATE_B_WAIT_ACON,
	OTG_STATE_B_HOST,

	/* dual-role default-a */
	OTG_STATE_A_IDLE,
	OTG_STATE_A_WAIT_VRISE,
	OTG_STATE_A_WAIT_BCON,
	OTG_STATE_A_HOST,
	OTG_STATE_A_SUSPEND,
	OTG_STATE_A_PERIPHERAL,
	OTG_STATE_A_WAIT_VFALL,
	OTG_STATE_A_VBUS_ERR,
};

/* Vbus */
enum {
	USB_VBUS_LOW = 0,
	USB_VBUS_HIGH,
	USB_VBUS_INVALID,
};

/**
 * @brief USB PHY Vbus state
 *
 * @return USB_VBUS_HIGH if high, USB_VBUS_LOW if low, else USB_VBUS_INVALID.
 */
uint8_t udc_phy_get_vbus(void);

/**
 * @brief USB PHY device mode is attached
 *
 * @return true if attached, otherwise false.
 */
bool udc_phy_attached(void);

/**
 * @brief USB device controller is detached to host
 *
 * @return true if detached, otherwise false.
 */
bool udc_phy_detached(void);

/**
 * @brief USB device controller is connected to host
 *
 * @return true if connected, otherwise false.
 */
bool udc_phy_connected(void);

/**
 * @brief USB PHY device mode disconnected
 *
 * @return true if disconnected, otherwise false.
 */
bool udc_phy_disconnected(void);

/**
 * @brief USB PHY disconnect device mode
 */
void udc_phy_disconnect(void);

/**
 * @brief USB PHY enter b_idle state to prepare for device mode
 *
 * @return always 0, not used yet.
 */
int udc_phy_enter_b_idle(void);

/**
 * @brief USB PHY enter a_wait_bcon state to prepare for a_host state
 *
 * @return always 0, not used yet.
 */
int udc_phy_enter_a_wait_bcon(void);

/**
 * @brief reset USB PHY
 *
 * @return always 0, not used yet.
 */
int udc_phy_reset(void);

/**
 * @brief initialize USB PHY (call once!)
 *
 * @return always 0, not used yet.
 */
int udc_phy_init(void);

/**
 * @brief de-initialize USB PHY
 *
 * @return always 0, not used yet.
 */
int udc_phy_exit(void);

#endif

