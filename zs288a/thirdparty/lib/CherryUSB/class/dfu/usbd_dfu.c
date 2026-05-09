/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbd_core.h"
#include "usbd_dfu.h"

struct usbd_dfu_priv {
    struct dfu_info info;
    union {
        uint32_t d32[USBD_DFU_XFER_SIZE / 4U];
        uint8_t d8[USBD_DFU_XFER_SIZE];
    } buffer;

    uint32_t wblock_num;
    uint32_t wlength;
    uint32_t data_ptr;
    uint32_t alt_setting;

    uint8_t dev_status[6];
    uint8_t ReservedForAlign[2];
    uint8_t dev_state;
    uint8_t manif_state;
    uint8_t firmwar_flag;

    uint8_t mode;
    uint8_t dnload_state;
} g_usbd_dfu;

static const char * const dfu_state_name[] = {
    [DFU_STATE_APP_IDLE]                    = "APP_IDLE",
    [DFU_STATE_APP_DETACH]                  = "APP_DETACH",
    [DFU_STATE_DFU_IDLE]                    = "DFU_IDLE",
    [DFU_STATE_DFU_DNLOAD_SYNC]             = "DFU_DNLOAD_SYNC",
    [DFU_STATE_DFU_DNLOAD_BUSY]             = "DFU_DNLOAD_BUSY",
    [DFU_STATE_DFU_DNLOAD_IDLE]             = "DFU_DNLOAD_IDLE",
    [DFU_STATE_DFU_MANIFEST_SYNC]           = "DFU_MANIFEST_SYNC",
    [DFU_STATE_DFU_MANIFEST]                = "DFU_MANIFEST",
    [DFU_STATE_DFU_MANIFEST_WAIT_RESET]     = "DFU_MANIFEST_WAIT_RESET",
    [DFU_STATE_DFU_UPLOAD_IDLE]             = "DFU_UPLOAD_IDLE",
    [DFU_STATE_DFU_ERROR]                   = "DFU_STATE_DFU_ERROR"
};

static void usbd_dfu_state_change(uint8_t state)
{
    if (g_usbd_dfu.dev_state != state) {
        printk(" %s -> %s\n", dfu_state_name[g_usbd_dfu.dev_state], dfu_state_name[state]);
        g_usbd_dfu.dev_state = state;
    }
}

static void usbd_dfu_status_set(uint8_t Status, uint16_t polltime)
{
    g_usbd_dfu.dev_status[0] = Status;
    g_usbd_dfu.dev_status[1] = (uint8_t)polltime;
    g_usbd_dfu.dev_status[2] = (uint8_t)(polltime << 8);
    g_usbd_dfu.dev_status[3] = 0U;
    g_usbd_dfu.dev_status[4] = g_usbd_dfu.dev_state;
    g_usbd_dfu.dev_status[5] = 0U;
}

static void dfu_reset(void)
{
    uint8_t mode = g_usbd_dfu.mode;
    memset(&g_usbd_dfu, 0, sizeof(g_usbd_dfu));

    g_usbd_dfu.mode = mode;
    g_usbd_dfu.alt_setting = 0U;
    g_usbd_dfu.data_ptr = USBD_DFU_APP_DEFAULT_ADD;
    g_usbd_dfu.wblock_num = 0U;
    g_usbd_dfu.wlength = 0U;

    g_usbd_dfu.manif_state = DFU_MANIFEST_COMPLETE;

    if (g_usbd_dfu.mode == DFU_MODE_RUNTIME) {
        usbd_dfu_state_change(DFU_STATE_APP_IDLE);
    } else {
        usbd_dfu_state_change(DFU_STATE_DFU_IDLE);
    }

    usbd_dfu_status_set(DFU_STATUS_OK, 0);
}

static void dfu_request_detach(void)
{
    usbd_dfu_state_change(DFU_STATE_APP_DETACH);
    g_usbd_dfu.dev_status[0] = DFU_STATUS_OK;
    g_usbd_dfu.dev_status[1] = 0U;
    g_usbd_dfu.dev_status[2] = 0U;
    g_usbd_dfu.dev_status[3] = 0U; /*bwPollTimeout=0ms*/
    g_usbd_dfu.dev_status[4] = g_usbd_dfu.dev_state;
    g_usbd_dfu.dev_status[5] = 0U; /*iString*/
    g_usbd_dfu.wblock_num = 0U;
    g_usbd_dfu.wlength = 0U;

}

static void dfu_request_upload(struct usb_setup_packet *setup, uint8_t **data, uint32_t *len)
{
    struct usb_setup_packet *req = setup;
    uint32_t addr;
    uint8_t *phaddr;
    /* Data setup request */
#if (USBD_DFU_VERSION == 0x11a)
    if (req->wLength > 0U) {
        if ((g_usbd_dfu.dev_state == DFU_STATE_DFU_IDLE) || (g_usbd_dfu.dev_state == DFU_STATE_DFU_UPLOAD_IDLE)) {
            /* Update the global length and block number */
            g_usbd_dfu.wblock_num = req->wValue;
            g_usbd_dfu.wlength = MIN(req->wLength, USBD_DFU_XFER_SIZE);

            /* DFU Get Command */
            if (g_usbd_dfu.wblock_num == 0U) {
                /* Update the state machine */
                g_usbd_dfu.dev_state = (g_usbd_dfu.wlength > 3U) ? DFU_STATE_DFU_IDLE : DFU_STATE_DFU_UPLOAD_IDLE;

                usbd_dfu_status_set(DFU_STATUS_OK, 0);

                /* Store the values of all supported commands */
                g_usbd_dfu.buffer.d8[0] = DFU_CMD_GETCOMMANDS;
                g_usbd_dfu.buffer.d8[1] = DFU_CMD_SETADDRESSPOINTER;
                g_usbd_dfu.buffer.d8[2] = DFU_CMD_ERASE;

                /* Send the status data over EP0 */
                memcpy(*data, g_usbd_dfu.buffer.d8, 3);
                *len = 3;
            } else if (g_usbd_dfu.wblock_num > 1U) {
                usbd_dfu_state_change(DFU_STATE_DFU_UPLOAD_IDLE);

                usbd_dfu_status_set(DFU_STATUS_OK, 0);

                addr = ((g_usbd_dfu.wblock_num - 2U) * USBD_DFU_XFER_SIZE) + g_usbd_dfu.data_ptr;

                /* Return the physical address where data are stored */
                phaddr = usbd_dfu_read_flash((uint8_t *)addr, g_usbd_dfu.buffer.d8, g_usbd_dfu.wlength);

                /* Send the status data over EP0 */
                memcpy(*data, g_usbd_dfu.buffer.d8, g_usbd_dfu.wlength);
                *len = g_usbd_dfu.wlength;
            } else /* unsupported g_usbd_dfu.wblock_num */
            {
                usbd_dfu_state_change(DFU_STATUS_ERR_STALLEDPKT);

                usbd_dfu_status_set(DFU_STATUS_ERR_STALLEDPKT, 0); 

                /* Call the error management function (command will be NAKed */
                USB_LOG_ERR("Dfu_request_upload unsupported g_usbd_dfu.wblock_num\r\n");
            }
        }
        /* Unsupported state */
        else {
            g_usbd_dfu.wlength = 0U;
            g_usbd_dfu.wblock_num = 0U;

            /* Call the error management function (command will be NAKed */
            USB_LOG_ERR("Dfu_request_upload unsupported state\r\n");
        }
    }
    /* No Data setup request */
    else {
        usbd_dfu_state_change(DFU_STATE_DFU_IDLE);

        usbd_dfu_status_set(DFU_STATUS_OK, 0);
    }
#elif (USBD_DFU_VERSION == 0x110)
    if (req->wLength > 0U) {
        if ((g_usbd_dfu.dev_state == DFU_STATE_DFU_IDLE) || (g_usbd_dfu.dev_state == DFU_STATE_DFU_UPLOAD_IDLE)) {
            g_usbd_dfu.wblock_num = req->wValue;
            usbd_dfu_state_change(DFU_STATE_DFU_UPLOAD_IDLE);

            if ((g_usbd_dfu.wblock_num + 1) * USBD_DFU_XFER_SIZE > USBD_DFU_UPLOAD_FILE_LENGTH) {
                /* upload the last short packet */
                g_usbd_dfu.wlength = USBD_DFU_UPLOAD_FILE_LENGTH % USBD_DFU_XFER_SIZE;
            } else {
                /* the packet length USBD_DFU_XFER_SIZE */
                g_usbd_dfu.wlength = MIN(req->wLength, USBD_DFU_XFER_SIZE);      
            }            
            addr = (g_usbd_dfu.wblock_num) * USBD_DFU_XFER_SIZE + g_usbd_dfu.data_ptr;

            /* Return the physical address where data are stored */
            phaddr = usbd_dfu_read_flash((uint8_t *)addr, g_usbd_dfu.buffer.d8, g_usbd_dfu.wlength);

            /* Send the status data over EP0 */
            memcpy(*data, g_usbd_dfu.buffer.d8, g_usbd_dfu.wlength);
            *len = g_usbd_dfu.wlength;
        } else {
            g_usbd_dfu.wlength = 0U;
            g_usbd_dfu.wblock_num = 0U;
            USB_LOG_ERR("Dfu_request_upload unsupported state\r\n");
        }
    } else {
        usbd_dfu_state_change(DFU_STATE_DFU_IDLE);

        usbd_dfu_status_set(DFU_STATUS_OK, 0);        
    }
#endif
}

static void dfu_request_dnload(struct usb_setup_packet *setup, uint8_t **data, uint32_t *len)
{
    /* Data setup request */
    struct usb_setup_packet *req = setup;
    if (req->wLength > 0U) {
        if ((g_usbd_dfu.dev_state == DFU_STATE_DFU_IDLE) || (g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_IDLE)) {
            /* Update the global length and block number */
            g_usbd_dfu.wblock_num = req->wValue;
            g_usbd_dfu.wlength = MIN(req->wLength, USBD_DFU_XFER_SIZE);

            /* Update the state machine */
            usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_SYNC);
            g_usbd_dfu.dev_status[4] = g_usbd_dfu.dev_state;

            /*!< Data has received complete */
            memcpy((uint8_t *)g_usbd_dfu.buffer.d8, (uint8_t *)*data, g_usbd_dfu.wlength);
            /*!< Set flag = 1 Write the firmware to the flash in the next dfu_request_getstatus */
            g_usbd_dfu.firmwar_flag = 1;
        }
        /* Unsupported state */
        else {
            USB_LOG_ERR("Dfu_request_dnload unsupported state\r\n");
        }
    }
    /* 0 Data DNLOAD request */
    else {
        /* End of DNLOAD operation*/
        if ((g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_IDLE) || (g_usbd_dfu.dev_state == DFU_STATE_DFU_IDLE)) {
            USB_LOG_DBG("Dfu_Dnload_End\r\n");

            g_usbd_dfu.manif_state = DFU_MANIFEST_IN_PROGRESS;

            usbd_dfu_state_change(DFU_STATE_DFU_MANIFEST_SYNC);

            usbd_dfu_status_set(DFU_STATUS_OK, 0);
        } else {
            /* Call the error management function (command will be NAKed */
            USB_LOG_ERR("Dfu_request_dnload End of DNLOAD operation but dev_state %02x \r\n", g_usbd_dfu.dev_state);
        }
    }
}

static int8_t dfu_getstatus_special_handler(void)
{
    uint32_t addr;
#if (USBD_DFU_VERSION == 0x11a)
    if (g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_BUSY) {
        /* Decode the Special Command */
        if (g_usbd_dfu.wblock_num == 0U) {
            if (g_usbd_dfu.wlength == 1U) {
                if (g_usbd_dfu.buffer.d8[0] == DFU_CMD_GETCOMMANDS) {
                    /* Nothing to do */
                }
            } else if (g_usbd_dfu.wlength == 5U) {
                if (g_usbd_dfu.buffer.d8[0] == DFU_CMD_SETADDRESSPOINTER) {
                    g_usbd_dfu.data_ptr = g_usbd_dfu.buffer.d8[1];
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[2] << 8;
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[3] << 16;
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[4] << 24;
                } else if (g_usbd_dfu.buffer.d8[0] == DFU_CMD_ERASE) {
                    g_usbd_dfu.data_ptr = g_usbd_dfu.buffer.d8[1];
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[2] << 8;
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[3] << 16;
                    g_usbd_dfu.data_ptr += (uint32_t)g_usbd_dfu.buffer.d8[4] << 24;

                    USB_LOG_DBG("Erase start add %08x \r\n", g_usbd_dfu.data_ptr);
                    /*!< Erase */
                    usbd_dfu_erase_flash(g_usbd_dfu.data_ptr);
                } else {
                    return -1;
                }
            } else {
                /* Reset the global length and block number */
                g_usbd_dfu.wlength = 0U;
                g_usbd_dfu.wblock_num = 0U;
                /* Call the error management function (command will be NAKed) */
                USB_LOG_ERR("Reset the global length and block number\r\n");
            }
        }
        /* Regular Download Command */
        else {
            if (g_usbd_dfu.wblock_num > 1U) {
                /* Decode the required address */
                addr = ((g_usbd_dfu.wblock_num - 2U) * USBD_DFU_XFER_SIZE) + g_usbd_dfu.data_ptr;

                /* Perform the write operation */
                /* Write flash */
                USB_LOG_DBG("Write start add %08x length %d\r\n", addr, g_usbd_dfu.wlength);
                usbd_dfu_write_flash(g_usbd_dfu.buffer.d8, (uint8_t *)addr, g_usbd_dfu.wlength);
            }
        }

        /* Reset the global length and block number */
        g_usbd_dfu.wlength = 0U;
        g_usbd_dfu.wblock_num = 0U;

        usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_SYNC);
        g_usbd_dfu.dev_status[1] = 0U;
        g_usbd_dfu.dev_status[2] = 0U;
        g_usbd_dfu.dev_status[3] = 0U;
        g_usbd_dfu.dev_status[4] = g_usbd_dfu.dev_state;
    }
#elif (USBD_DFU_VERSION == 0x110)
    if (g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_BUSY) {
        addr = g_usbd_dfu.wblock_num * USBD_DFU_XFER_SIZE + g_usbd_dfu.data_ptr;
        /* Perform the write operation */
        USB_LOG_DBG("DFU Write Add %08x length %d\r\n", addr, g_usbd_dfu.wlength);
        usbd_dfu_write_flash(g_usbd_dfu.buffer.d8, (uint8_t *)addr, g_usbd_dfu.wlength);

        /* Reset the global length and block number */
        g_usbd_dfu.wlength = 0U;
        g_usbd_dfu.wblock_num = 0U;

    }
#endif

    return 0;
}

static void dfu_request_getstatus(struct usb_setup_packet *setup, uint8_t **data, uint32_t *len)
{
    /*!< Determine whether to leave DFU mode */
    if (g_usbd_dfu.manif_state == DFU_MANIFEST_IN_PROGRESS &&
        g_usbd_dfu.dev_state == DFU_STATE_DFU_MANIFEST_SYNC &&
        g_usbd_dfu.dev_status[1] == 0U &&
        g_usbd_dfu.dev_status[2] == 0U &&
        g_usbd_dfu.dev_status[3] == 0U &&
        g_usbd_dfu.dev_status[4] == g_usbd_dfu.dev_state) {
        g_usbd_dfu.manif_state = DFU_MANIFEST_COMPLETE;

        if ((0x0B & DFU_MANIFEST_MASK) != 0U) {
            usbd_dfu_state_change(DFU_STATE_DFU_MANIFEST_SYNC);

            usbd_dfu_status_set(DFU_STATUS_OK, 0);
            return;
        } else {
            usbd_dfu_state_change(DFU_STATE_DFU_MANIFEST_WAIT_RESET);

            usbd_dfu_status_set(DFU_STATUS_OK, 0);
            /* Generate system reset to allow jumping to the user code */
            usbd_dfu_leave();
        }
    }

    switch (g_usbd_dfu.dev_state) {
        case DFU_STATE_DFU_DNLOAD_SYNC:
            if (g_usbd_dfu.wlength != 0U) {
                usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_BUSY);
#if (USBD_DFU_VERSION == 0x11a)
                if ((g_usbd_dfu.wblock_num == 0U) && (g_usbd_dfu.buffer.d8[0] == DFU_CMD_ERASE)) {
                    usbd_dfu_status_set(DFU_STATUS_OK, FLASH_ERASE_TIME);
                } else {
                    usbd_dfu_status_set(DFU_STATUS_OK, FLASH_PROGRAM_TIME);
                }
#elif (USBD_DFU_VERSION == 0x110)
                usbd_dfu_status_set(DFU_STATUS_OK, FLASH_PROGRAM_TIME);
#endif
            } else /* (g_usbd_dfu.wlength==0)*/
            {
                usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_IDLE);

                usbd_dfu_status_set(DFU_STATUS_OK, 0);
            }
            break;

        case DFU_STATE_DFU_DNLOAD_BUSY:
            if (g_usbd_dfu.dnload_state == DFU_DNLOAD_STATE_DONE) {
                usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_SYNC);

                usbd_dfu_status_set(DFU_STATUS_OK, 0);
            } else if (g_usbd_dfu.dnload_state == DFU_DNLOAD_STATE_BUSY) {
                usbd_dfu_state_change(DFU_STATE_DFU_DNLOAD_BUSY);

                usbd_dfu_status_set(DFU_STATUS_OK, FLASH_PROGRAM_TIME);
            } else if (g_usbd_dfu.dnload_state == DFU_DNLOAD_STATE_ERROR) {
                usbd_dfu_state_change(DFU_STATE_DFU_ERROR);

                usbd_dfu_status_set(DFU_STATUS_ERR_WRITE, FLASH_PROGRAM_TIME);                
            }

            break;

        case DFU_STATE_DFU_MANIFEST_SYNC:
            if (g_usbd_dfu.manif_state == DFU_MANIFEST_IN_PROGRESS) {
                usbd_dfu_state_change(DFU_STATE_DFU_MANIFEST);

                usbd_dfu_status_set(DFU_STATUS_OK, MANIFEST_TIME);
            } else {
                if ((g_usbd_dfu.manif_state == DFU_MANIFEST_COMPLETE) &&
                    ((0x0B & DFU_MANIFEST_MASK) != 0U)) {
                    usbd_dfu_state_change(DFU_STATE_DFU_IDLE);
                    usbd_dfu_status_set(DFU_STATUS_OK, 0);
                }
            }
            break;

        default:
            break;
    }

    /* Send the status data over EP0 */
    memcpy(*data, g_usbd_dfu.dev_status, 6);
    *len = 6;

    if (g_usbd_dfu.firmwar_flag == 1) {
        if (dfu_getstatus_special_handler() != 0) {
            USB_LOG_ERR("dfu_getstatus_special_handler error \r\n");
        }
        g_usbd_dfu.firmwar_flag = 0;
    }
}

static void dfu_request_clrstatus(void)
{
    if (g_usbd_dfu.dev_state == DFU_STATE_DFU_ERROR) {
        usbd_dfu_state_change(DFU_STATE_DFU_IDLE);

        usbd_dfu_status_set(DFU_STATUS_OK, 0);
    } else {
        /* State Error */
        usbd_dfu_state_change(DFU_STATE_DFU_ERROR);

        usbd_dfu_status_set(DFU_STATUS_ERR_UNKNOWN, 0);
    }
}

static void dfu_request_getstate(struct usb_setup_packet *setup, uint8_t **data, uint32_t *len)
{
    /* Return the current state of the DFU interface */
    (*data)[0] = g_usbd_dfu.dev_state;
    *len = 1;
}

void dfu_request_abort(void)
{
    if ((g_usbd_dfu.dev_state == DFU_STATE_DFU_IDLE) ||
        (g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_SYNC) ||
        (g_usbd_dfu.dev_state == DFU_STATE_DFU_DNLOAD_IDLE) ||
        (g_usbd_dfu.dev_state == DFU_STATE_DFU_MANIFEST_SYNC) ||
        (g_usbd_dfu.dev_state == DFU_STATE_DFU_UPLOAD_IDLE)) {
        usbd_dfu_state_change(DFU_STATE_DFU_IDLE);

        usbd_dfu_status_set(DFU_STATUS_OK, 0);
        g_usbd_dfu.wblock_num = 0U;
        g_usbd_dfu.wlength = 0U;
    }
}

static int dfu_class_interface_request_handler(uint8_t busid, struct usb_setup_packet *setup, uint8_t **data, uint32_t *len)
{
    USB_LOG_DBG("DFU Class request: "
                "bRequest 0x%02x\r\n",
                setup->bRequest);

    switch (setup->bRequest) {
        case DFU_REQUEST_DETACH:
            dfu_request_detach();
            usbd_dfu_detach();
            break;
        case DFU_REQUEST_DNLOAD:
            dfu_request_dnload(setup, data, len);
            break;
        case DFU_REQUEST_UPLOAD:
            dfu_request_upload(setup, data, len);
            break;
        case DFU_REQUEST_GETSTATUS:
            dfu_request_getstatus(setup, data, len);
            break;
        case DFU_REQUEST_CLRSTATUS:
            dfu_request_clrstatus();
            break;
        case DFU_REQUEST_GETSTATE:
            dfu_request_getstate(setup, data, len);
            break;
        case DFU_REQUEST_ABORT:
            dfu_request_abort();
            break;
        default:
            USB_LOG_WRN("Unhandled DFU Class bRequest 0x%02x\r\n", setup->bRequest);
            return -1;
    }

    return 0;
}

static void dfu_notify_handler(uint8_t busid, uint8_t event, void *arg)
{
    switch (event) {
        case USBD_EVENT_RESET:
            dfu_reset();
            break;
        default:
            break;
    }
}

struct usbd_interface *usbd_dfu_init_intf(struct usbd_interface *intf)
{
    intf->class_interface_handler = dfu_class_interface_request_handler;
    intf->class_endpoint_handler = NULL;
    intf->vendor_handler = NULL;
    intf->notify_handler = dfu_notify_handler;

    return intf;
}

void usbd_dfu_mode_set(uint8_t mode)
{
    g_usbd_dfu.mode = mode;
}

void usbd_dfu_dnload_state_set(uint8_t state)
{
    g_usbd_dfu.dnload_state = state;
}

__WEAK uint8_t *usbd_dfu_read_flash(uint8_t *src, uint8_t *dest, uint32_t len)
{
    return dest;
}

__WEAK uint16_t usbd_dfu_write_flash(uint8_t *src, uint8_t *dest, uint32_t len)
{
    return 0;
}

__WEAK uint16_t usbd_dfu_erase_flash(uint32_t add)
{
    return 0;
}

__WEAK void usbd_dfu_leave(void)
{
}

__WEAK void usbd_dfu_detach(void)
{

}