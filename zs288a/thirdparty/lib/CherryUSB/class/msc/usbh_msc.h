/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef USBH_MSC_H
#define USBH_MSC_H

#include "usb_msc.h"
#include "usb_scsi.h"

struct usbh_msc {
    struct usbh_hubport *hport;
    struct usb_endpoint_descriptor *bulkin;  /* Bulk IN endpoint */
    struct usb_endpoint_descriptor *bulkout; /* Bulk OUT endpoint */
    struct usbh_urb bulkin_urb;              /* Bulk IN urb */
    struct usbh_urb bulkout_urb;             /* Bulk OUT urb */

    uint8_t intf; /* Data interface number */
    uint8_t sdchar;
    uint32_t blocknum;  /* Number of blocks on the USB mass storage device */
    uint16_t blocksize; /* Block size of USB mass storage device */

    void *user_data;
};

struct usbh_msc_modeswitch_config {
    const char *name;
    uint16_t vid; /* Vendor ID (for vendor/product specific devices) */
    uint16_t pid; /* Product ID (for vendor/product specific devices) */
    const uint8_t *message_content;
};

/**
 * MSC Retry State Machine Enumeration
 * Used to identify the current stage of the MSC capacity reading retry process
 */
typedef enum {
    MSC_STATE_TEST_UNIT_READY,  /* State 1: Perform test unit ready detection */
    MSC_STATE_READ_CAPACITY,    /* State 2: Perform storage device capacity reading */
    MSC_STATE_EXIT              /* State 3: Exit the retry process */
} msc_retry_state_e;

/**
 * MSC Retry Process Context Structure
 * Encapsulates all variables required for the state machine to avoid redundant parameter passing
 */
typedef struct {
    msc_retry_state_e current_state;  /* Current state of the state machine */
    uint8_t test_unit_retry_cnt;       /* Retry counter for test unit ready operation */
    uint8_t read_cap_retry_cnt;        /* Retry counter for read capacity operation */
    int8_t ready_ret;                  /* Cache for the result of test unit ready operation */
} msc_retry_ctx_t;

void usbh_msc_modeswitch_enable(struct usbh_msc_modeswitch_config *config);
int usbh_msc_scsi_write10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);
int usbh_msc_scsi_read10(struct usbh_msc *msc_class, uint32_t start_sector, const uint8_t *buffer, uint32_t nsectors);

void usbh_msc_run(struct usbh_msc *msc_class);
void usbh_msc_stop(struct usbh_msc *msc_class);

#ifdef __cplusplus
extern "C" {
#endif

#ifdef __cplusplus
}
#endif

#endif /* USBH_MSC_H */
