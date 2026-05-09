/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_core.h"
#include "usbh_hub.h"
#include "drivers/usb/usb_aotg_hc_reg.h"
#include "drivers/usb/usb_hotplug.h"
#include "drivers/usb/usb_dma.h"
#include <drivers/dma_acts.h>
#include <zephyr/drivers/gpio.h>

struct atog_chan {
    uint8_t ep0_state;
    uint16_t num_packets;
    uint32_t xferlen;
    uint8_t chidx;
    bool inuse;
    usb_osal_sem_t waitsem;
    struct usbh_urb *urb;
    uint32_t iso_frame_idx;
};

struct atog_hcd {
    volatile bool port_csc;
    volatile uint16_t port_connect_status;
    struct atog_chan chan_pool[CONFIG_USBHOST_PIPE_NUM];
    struct k_work_delayable work_check_connect;
} g_atog_hcd[CONFIG_USBHOST_MAX_BUS];

/*
 * USB host controller endpoint private structure.
 */
struct aotg_hc_ep_ctrl_prv {
    uint8_t ep_ena; /* Endpoint Enabled */
    uint8_t ep_type;
    uint16_t mps; /* Endpoint Max packet size */

    struct usbh_urb *urb;

    uint8_t ep_addr; /* Endpoint Address */
    uint8_t err_count;
};

/*
 * USB host controller private structure.
 */
struct usb_aotg_hc_prv {
    uint32_t port;

    struct aotg_hc_ep_ctrl_prv in_ep_ctrl[USB_AOTG_IN_EP_NUM];
    struct aotg_hc_ep_ctrl_prv out_ep_ctrl[USB_AOTG_OUT_EP_NUM];
    uint8_t attached;
    uint8_t phase; /* Control transfer stage */
    uint8_t speed;
};

struct usb_aotg_otg_prv {
    union {
        struct usb_aotg_hc_prv hc;
    };
};

#define PRY_MAP_IN_EP  1
#define PRY_MAP_OUT_EP 2

#ifdef CONFIG_USB_AOTG_HC_DMA
#define USB_HC_EP_OUT_DMA_CAP(ep_idx) (ep_idx == USB_AOTG_OUT_EP_1)
#define USB_HC_EP_IN_DMA_CAP(ep_idx)  (ep_idx == USB_AOTG_IN_EP_2)

struct usb_hc_aotg_dma_prv {
    struct device *dma_dev;
    int epin_dma;
    int epout_dma;

    struct dma_config epin_dma_config;
    struct dma_config epout_dma_config;
    struct dma_block_config epin_dma_block;
    struct dma_block_config epout_dma_block;
};

static struct usb_hc_aotg_dma_prv usb_hc_aotg_dma;

#else
#define USB_HC_EP_OUT_DMA_CAP(ep) (false)
#define USB_HC_EP_IN_DMA_CAP(ep)  (false)
#endif

static inline int usbh_aotg_disable_ep0(uint8_t busid);

#define usb_aotg_hc (usb_aotg.hc)

static struct usb_aotg_otg_prv usb_aotg;

/*
 * Map endpoint address of peripheral to controller's
 *
 * mapping rules:
 * 1. out_ep_ctrl[idx] used for peripheral's ep-in
 * 2. in_ep_ctrl[idx] used for peripheral's ep-out
 *
 * for examples:
 * 1. 0x81(peri_ep) -- 0x01(aotg_ep) -- dir_out -- out_ep_ctrl
 * 2. 0x01(peri_ep) -- 0x81(aotg_ep) -- dir_in --in_ep_ctrl
 * 3. 0x80(peri_ep) -- 0x00(aotg_ep) -- dir_out -- out_ep_ctrl
 * 4. 0x00(peri_ep) -- 0x80(aotg_ep) -- dir_in --in_ep_ctrl
 */
static inline int usbh_aotg_ep_map(uint8_t ep)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    uint8_t i;

    /* suppose ep0-in is 0x80 and ep0-out is 0x0 always */
    if (ep == USB_CONTROL_OUT_EP0) {
        usb_aotg_hc.in_ep_ctrl[0].ep_addr = ep;
        usb_aotg_hc.in_ep_ctrl[0].ep_ena = 1;
        return 0;
    } else if (ep == USB_CONTROL_IN_EP0) {
        usb_aotg_hc.out_ep_ctrl[0].ep_addr = ep;
        usb_aotg_hc.out_ep_ctrl[0].ep_ena = 1;
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (USB_AOTG_IN_EP_NUM > PRY_MAP_IN_EP) {
            ep_ctrl = &usb_aotg_hc.in_ep_ctrl[PRY_MAP_IN_EP];
            if (!ep_ctrl->ep_ena) {
                ep_ctrl->ep_addr = ep;
                ep_ctrl->ep_ena = 1;
                return 0;
            }
        }

        for (i = USB_AOTG_IN_EP_NUM - 1; i > USB_AOTG_EP0_IDX; i--) {
            if (i == PRY_MAP_IN_EP) {
                continue;
            }
            ep_ctrl = &usb_aotg_hc.in_ep_ctrl[i];
            if (ep_ctrl->ep_ena) {
                continue;
            }
            ep_ctrl->ep_addr = ep;
            ep_ctrl->ep_ena = 1;
            return 0;
        }
    } else {
        if (USB_AOTG_OUT_EP_NUM > PRY_MAP_OUT_EP) {
            ep_ctrl = &usb_aotg_hc.out_ep_ctrl[PRY_MAP_OUT_EP];
            if (!ep_ctrl->ep_ena) {
                ep_ctrl->ep_addr = ep;
                ep_ctrl->ep_ena = 1;
                return 0;
            }
        }

        for (i = USB_AOTG_OUT_EP_1; i < USB_AOTG_OUT_EP_NUM; i++) {
            if (i == PRY_MAP_OUT_EP) {
                continue;
            }
            ep_ctrl = &usb_aotg_hc.out_ep_ctrl[i];
            if (ep_ctrl->ep_ena) {
                continue;
            }
            ep_ctrl->ep_addr = ep;
            ep_ctrl->ep_ena = 1;
            return 0;
        }
    }

    return -EINVAL;
}

/*
 * Convert endpoint address of peripheral to controller's
 */
static inline uint8_t usbh_aotg_find_ep(uint8_t ep)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    uint8_t i;

    /* --------------- EP0 returns the fixed index directly --------------- */
    if (ep == USB_CONTROL_OUT_EP0) {
        return USB_AOTG_EP0_IDX | USB_EP_DIR_IN;
    } else if (ep == USB_CONTROL_IN_EP0) {
        return USB_AOTG_EP0_IDX;
    }

    /* --------------- Non-ep0 endpoints: dynamic matching --------------- */
    if (USB_EP_DIR_IS_OUT(ep)) { /* Device OUT → Host IN direction */
        for (i = 0; i < USB_AOTG_IN_EP_NUM; i++) {
            ep_ctrl = &usb_aotg_hc.in_ep_ctrl[i];
            if (ep_ctrl->ep_ena && ep_ctrl->ep_addr == ep) {
                i = i | USB_EP_DIR_IN;
                return i; /* Returns the host IN endpoint */
            }
        }
    } else { /* Device IN → Host OUT direction */
        for (i = 0; i < USB_AOTG_OUT_EP_NUM; i++) {
            ep_ctrl = &usb_aotg_hc.out_ep_ctrl[i];
            if (ep_ctrl->ep_ena && ep_ctrl->ep_addr == ep) {
                return i; /* Returns the host OUT endpoint */
            }
        }
    }

    return 0xFF;
}

static int usbh_atog_chan_alloc(struct usbh_bus *bus)
{
    size_t flags;
    int chidx;

    flags = usb_osal_enter_critical_section();
    for (chidx = 0; chidx < CONFIG_USBHOST_PIPE_NUM; chidx++) {
        if (!g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].inuse) {
            g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].inuse = true;
            usb_osal_leave_critical_section(flags);
            return chidx;
        }
    }
    usb_osal_leave_critical_section(flags);
    return -1;
}

static void usbh_atog_chan_free(struct atog_chan *chan)
{
    size_t flags;

    flags = usb_osal_enter_critical_section();
    chan->inuse = false;
    usb_osal_leave_critical_section(flags);
}

static inline void usbh_atog_urb_waitup(struct usbh_urb *urb)
{
    struct atog_chan *chan;

    chan = (struct atog_chan *)urb->hcpriv;

    /* Avoid calling a null pointer */
    if(chan == NULL) {
        return;
    }

    chan->urb = NULL;
    urb->hcpriv = NULL;

    if (urb->timeout) {
        usb_osal_sem_give(chan->waitsem);
    } else {
        usbh_atog_chan_free(chan);
    }

    if (urb->complete) {
        if (urb->errorcode < 0) {
            urb->complete(urb->arg, urb->errorcode);
        } else {
            urb->complete(urb->arg, urb->actual_length);
        }
    }
}

/*
 * Check if the address of endpoint is valid
 *
 * NOTE: we don't check if the address of control endpoint is non-zero!
 */
static inline bool usbh_aotg_ep_addr_valid(uint8_t aotg_ep)
{
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);

    if (USB_EP_DIR_IS_OUT(aotg_ep) && (ep_idx < USB_AOTG_OUT_EP_NUM)) {
        return true;
    } else if (USB_EP_DIR_IS_IN(aotg_ep) && (ep_idx < USB_AOTG_IN_EP_NUM)) {
        return true;
    }

    return false;
}

/*
 * Reset specific endpoint
 */
static inline int usbh_aotg_ep_reset(uint8_t busid, uint8_t aotg_ep, uint8_t type)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);

    if (!ep_idx) {
    }

    /* Select specific endpoint */
    if (USB_EP_DIR_IS_OUT(aotg_ep)) {
        usb_write8(base, EPRST, ep_idx);
    } else {
        usb_write8(base, EPRST, ep_idx | BIT(EPRST_IO_IN));
    }

    if (type == USB_AOTG_EP_FIFO_RESET) {
        usb_set_bit8(base, EPRST, EPRST_FIFORST);
    } else if (type == USB_AOTG_EP_TOGGLE_RESET) {
        usb_set_bit8(base, EPRST, EPRST_TOGRST);
    } else if (type == USB_AOTG_EP_RESET) {
        usb_set_bit8(base, EPRST, EPRST_FIFORST);
        usb_set_bit8(base, EPRST, EPRST_TOGRST);
    } else {
        return -EINVAL;
    }

    return 0;
}

static inline int usbh_aotg_epout_alloc_fifo_specific(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    switch (ep_idx) {
    case USB_AOTG_OUT_EP_1:
        usb_write32(base, EP1OUT_STADDR, EP1OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_2:
        usb_write32(base, EP2OUT_STADDR, EP2OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_3:
        usb_write32(base, EP3OUT_STADDR, EP3OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_4:
        usb_write32(base, EP4OUT_STADDR, EP4OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_5:
        usb_write32(base, EP5OUT_STADDR, EP5OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_6:
        usb_write32(base, EP6OUT_STADDR, EP6OUT_FIFO_START);
        break;
    default:
        return -EINVAL;
    }

    return 0;
}

static inline int usbh_aotg_epin_alloc_fifo_specific(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    switch (ep_idx) {
    case USB_AOTG_IN_EP_1:
        usb_write32(base, EP1IN_STADDR, EP1IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_2:
        usb_write32(base, EP2IN_STADDR, EP2IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_3:
        usb_write32(base, EP3IN_STADDR, EP3IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_4:
        usb_write32(base, EP4IN_STADDR, EP4IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_5:
        usb_write32(base, EP5IN_STADDR, EP5IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_6:
        usb_write32(base, EP6IN_STADDR, EP6IN_FIFO_START);
        break;
    default:
        return -EINVAL;
    }

    return 0;
}

static inline bool usbh_aotg_ep_is_enabled(uint8_t aotg_ep)
{
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);
    bool dir_in = USB_EP_DIR_IS_IN(aotg_ep);

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            return false;
        }
    } else if (dir_in) {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            return false;
        }
    }

    if (dir_out && usb_aotg_hc.out_ep_ctrl[ep_idx].ep_ena) {
        return true;
    }
    if (dir_in && usb_aotg_hc.in_ep_ctrl[ep_idx].ep_ena) {
        return true;
    }

    return false;
}

static int usbh_aotg_ep_disable(uint8_t busid, const uint8_t aotg_ep)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);
    struct usbh_urb *urb;

    if (base == 0) {
        USB_LOG_ERR("usbh_aotg_ep_disable: get usb base failed (busid: %u, aotg_ep: 0x%02x)\n",
                    busid, aotg_ep);
        return -EINVAL;
    }

    if (!usb_aotg_hc.attached || !usbh_aotg_ep_addr_valid(aotg_ep)) {
        if (!usb_aotg_hc.attached) {
            USB_LOG_ERR("usbh_aotg_ep_disable: usb_aotg_hc not attached (busid: %u, aotg_ep: 0x%02x)\n",
                        busid, aotg_ep);
        }
        if (!usbh_aotg_ep_addr_valid(aotg_ep)) {
            USB_LOG_ERR("usbh_aotg_ep_disable: invalid aotg_ep 0x%02x (busid: %u)\n",
                        aotg_ep, busid);
        }
        return -EINVAL;
    }

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_ep_disable: out ep_idx %u exceed max %u (busid: %u, aotg_ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_OUT_EP_NUM, busid, aotg_ep);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_ep_disable: in ep_idx %u exceed max %u (busid: %u, aotg_ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_IN_EP_NUM, busid, aotg_ep);
            return -EINVAL;
        }
    }

    if (dir_out) {
        ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];
    } else {
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];
    }

    /* Already disabled */
    if (ep_ctrl->ep_ena == 0) {
        return 0;
    }

    ep_ctrl->ep_ena = 0;

    /* Disable EP interrupts */
    if (dir_out) {
        usb_clear_bit8(base, OUTIEN, ep_idx);
        usb_clear_bit8(base, HCINEPERRIEN, ep_idx);
    } else {
        usb_clear_bit8(base, INIEN, ep_idx);
        usb_clear_bit8(base, HCOUTEPERRIEN, ep_idx);
    }

    /* Endpoint 0 */
    if (!ep_idx) {
        goto done;
    }

    /* De-activate Ep */
    if (dir_out) {
        usb_clear_bit8(base, OUTxCTRL(ep_idx), EPCTRL_VALID);
    } else {
        usb_clear_bit8(base, INxCTRL(ep_idx), EPCTRL_VALID);
    }

done:
    urb = ep_ctrl->urb;
    if (urb) {
        usbh_kill_urb(urb);
    }

    return 0;
}

/*
 * Check if the MaxPacketSize of endpoint is valid
 */
static inline bool usbh_aotg_ep_mps_valid(uint16_t ep_mps, enum usb_ep_type ep_type)
{
    switch (ep_type) {
    case USB_EP_CONTROL:
        /* Arbitrary: speed may be unknown */
        return ep_mps <= USB_MAX_CTRL_MPS;

    case USB_EP_BULK:
        if (usb_aotg_hc.speed == USB_SPEED_HIGH) {
            return ep_mps == USB_MAX_HS_BULK_MPS;
        } else if (usb_aotg_hc.speed == USB_SPEED_FULL) {
            return ep_mps <= USB_MAX_FS_BULK_MPS;
        }
        break;

    case USB_EP_INTERRUPT:
        if (usb_aotg_hc.speed == USB_SPEED_HIGH) {
            return ep_mps <= USB_MAX_HS_INTR_MPS;
        } else if (usb_aotg_hc.speed == USB_SPEED_FULL) {
            return ep_mps <= USB_MAX_FS_INTR_MPS;
        }
        break;

    case USB_EP_ISOCHRONOUS:
        if (usb_aotg_hc.speed == USB_SPEED_HIGH) {
            return ep_mps <= USB_MAX_HS_ISOC_MPS;
        } else if (usb_aotg_hc.speed == USB_SPEED_FULL) {
            return ep_mps <= USB_MAX_FS_ISOC_MPS;
        }
        break;
    }

    return false;
}

/*
 * Endpoint type
 */
static inline int usbh_aotg_set_ep_type(uint8_t aotg_ep, enum usb_ep_type ep_type)
{
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_set_ep_type: out ep_idx %u exceed max %u",
                    ep_idx, USB_AOTG_OUT_EP_NUM);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_set_ep_type: in ep_idx %u exceed max %u",
                    ep_idx, USB_AOTG_IN_EP_NUM);
            return -EINVAL;
        }
    }

    if (dir_out) {
        usb_aotg_hc.out_ep_ctrl[ep_idx].ep_type = ep_type;
    } else {
        usb_aotg_hc.in_ep_ctrl[ep_idx].ep_type = ep_type;
    }

    return 0;
}

/*
 * Max Packet Size Limit
 */
static inline int usbh_aotg_set_max_packet(uint8_t busid, uint8_t aotg_ep, uint16_t ep_mps,
                                           enum usb_ep_type ep_type)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);

    if (base == 0) {
        USB_LOG_ERR("usbh_aotg_set_max_packet: usb_get_base failed (busid: %u)", busid);
        return -ENODEV;
    }

    if (!usbh_aotg_ep_mps_valid(ep_mps, ep_type)) {
        USB_LOG_ERR("usbh_aotg_set_max_packet: invalid ep_mps %u (ep_type: %d, busid: %u)",
                ep_mps, ep_type, busid);
        return -EINVAL;
    }

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_set_max_packet: out ep_idx %u exceed max %u (busid: %u, aotg_ep: 0x%02x)",
                    ep_idx, USB_AOTG_OUT_EP_NUM, busid, aotg_ep);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_set_max_packet: in ep_idx %u exceed max %u (busid: %u, aotg_ep: 0x%02x)",
                    ep_idx, USB_AOTG_IN_EP_NUM, busid, aotg_ep);
            return -EINVAL;
        }
    }

    if (dir_out) {
        usb_write16(base, OUTxMAXPKT(ep_idx), ep_mps);
        usb_aotg_hc.out_ep_ctrl[ep_idx].mps = ep_mps;
    } else {
        usb_write16(base, INxMAXPKT(ep_idx), ep_mps);
        usb_aotg_hc.in_ep_ctrl[ep_idx].mps = ep_mps;
    }

    return 0;
}

/*
 * Using single FIFO for every endpoint (except for ep0) by default
 */
static inline int usbh_aotg_ep_alloc_fifo(uint8_t busid, uint8_t aotg_ep)
{
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);

    if (!ep_idx) {
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(aotg_ep)) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            return -EINVAL;
        }

        return usbh_aotg_epout_alloc_fifo_specific(busid, ep_idx);
    }

    if (ep_idx >= USB_AOTG_IN_EP_NUM) {
        return -EINVAL;
    }

    return usbh_aotg_epin_alloc_fifo_specific(busid, ep_idx);
}

static inline int usbh_aotg_ep_set(uint8_t busid, uint8_t ep, uint16_t ep_mps,
                                   enum usb_ep_type ep_type)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t aotg_ep = usbh_aotg_find_ep(ep);
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    int ret;

    /* Set FIFO address */
    ret = usbh_aotg_ep_alloc_fifo(busid, aotg_ep);
    if (ret) {
        return ret;
    }

    /* Set Max Packet */
    ret = usbh_aotg_set_max_packet(busid, aotg_ep, ep_mps, ep_type);
    if (ret) {
        return ret;
    }

    /* Set EP type */
    usbh_aotg_set_ep_type(aotg_ep, ep_type);

    /* No need to set for endpoint 0 */
    if (!ep_idx) {
        usb_write8(base, EP0MAXPKT, ep_mps);
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(aotg_ep)) {
        usb_write8(base, HCINxCTRL(ep_idx), ep);
        /* Set endpoint type and FIFO type */
        usb_write8(base, OUTxCTRL(ep_idx), (ep_type << 2) | USB_AOTG_FIFO_SINGLE);
    } else {
        usb_write8(base, HCOUTxCTRL(ep_idx), USB_EP_ADDR2IDX(ep));
        usb_write8(base, INxCTRL(ep_idx), (ep_type << 2) | USB_AOTG_FIFO_SINGLE);
    }

    return 0;
}

static inline void usbh_aotg_tx_in_pkt(uint8_t busid, uint8_t ep_idx, uint16_t num_of_pkt)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* set the number of IN Packet(s) */
    usb_write8(base, HCINxCNTL(ep_idx), (uint8_t)num_of_pkt);
    usb_write8(base, HCINxCNTH(ep_idx), (uint8_t)(num_of_pkt >> 8));

    /* set busy */
    if (!(usb_read8(base, OUTxCS(ep_idx)) & BIT(EPCS_BUSY))) {
        usb_set_bit8(base, OUTxCS(ep_idx), EPCS_BUSY);
    }

    /* short packet control */
    /* usb_set_bit8(HCINCTRL, HCINx_SHORT(ep_idx)); */

    /* send IN Token */
    usb_set_bit8(base, HCINCTRL, HCINx_START(ep_idx));
}

static inline int usbh_aotg_ep_configure(uint8_t busid,
                                         const struct usb_hc_ep_cfg_data *const ep_cfg)
{
    if (!usb_aotg_hc.attached || usbh_aotg_ep_map(ep_cfg->ep_addr)) {
        return -EINVAL;
    }

    return usbh_aotg_ep_set(busid, ep_cfg->ep_addr, ep_cfg->ep_mps, ep_cfg->ep_type);
}

static inline int usbh_aotg_ep_enable(uint8_t busid, const uint8_t ep)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t aotg_ep = usbh_aotg_find_ep(ep);
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);

    if (!usb_aotg_hc.attached || !usbh_aotg_ep_addr_valid(aotg_ep)) {
        return -EINVAL;
    }

    /* NOTE: re-enable is allowed */

    if (dir_out) {
        usb_write8(base, OUTIRQ, BIT(IRQ_EPxOUT(ep_idx)));
        if (!USB_HC_EP_IN_DMA_CAP(ep_idx)) {
            usb_set_bit8(base, OUTIEN, ep_idx);
            usb_set_bit8(base, HCINEPERRIEN, ep_idx);
        }
    } else {
        usb_write8(base, INIRQ, BIT(IRQ_EPxIN(ep_idx)));
        if (!USB_HC_EP_OUT_DMA_CAP(ep_idx)) {
            usb_set_bit8(base, INIEN, ep_idx);
            usb_set_bit8(base, HCOUTEPERRIEN, ep_idx);
        }
    }

    /* Endpoint 0 */
    if (!ep_idx) {
        return 0;
    }

    if (usbh_aotg_ep_reset(busid, aotg_ep, USB_AOTG_EP_RESET)) {
        return -EINVAL;
    }

    /* Activate endpoint and set FIFOCTRL */
    if (dir_out) {
        usb_set_bit8(base, OUTxCTRL(ep_idx), EPCTRL_VALID);
        usb_write8(base, FIFOCTRL, ep_idx);
    } else {
        usb_set_bit8(base, INxCTRL(ep_idx), EPCTRL_VALID);
        usb_write8(base, FIFOCTRL, ep_idx | BIT(FIFOCTRL_IO_IN));
    }

    return 0;
}

int usbh_aotg_enable(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_config *config = usb_aotg_dev->config;

    if (usb_aotg_hc.attached) {
        return 0;
    }

    aotg_hc_fifo_enable();

    /* Enable OTG(a_host) interrupt */
    usb_set_bit8(config->base, OTGIEN, OTGIEN_LOCSOF);

    /* Enable external interrupt */
    usb_set_bit8(config->base, USBEIEN, USBEIEN_EXTERN);

    config->irq_enable_func();

    memset(&usb_aotg_hc, 0, sizeof(usb_aotg_hc));

    return 0;
}

int usbh_aotg_disable(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_config *config = usb_aotg_dev->config;

    if (!usb_aotg_hc.attached) {
        return 0;
    }

    config->irq_disable_func();

    usbh_aotg_disable_ep0(busid);

    memset(&usb_aotg_hc, 0, sizeof(usb_aotg_hc));

    usbh_aotg_low_level_disable(busid);

    aotg_hc_fifo_disable();

    return 0;
}

int usbh_aotg_phy_enter_a_wait_bcon(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    usbh_aotg_low_level_enable(busid);

    usb_write8(base, IDVBUSCTRL, IDVBUS_HOST);
    usb_write8(base, DPDMCTRL, DPDM_HOST);

    aotg_hc_phy_init();

    usb_set_bit8(base, OTGCTRL, OTGCTRL_BUSREQ);
    return 0;
}

uint16_t usbh_get_frame_number(struct usbh_bus *bus)
{
    // TODO
    return 0;
}

int usbh_aotg_enable_endpoint(uint8_t busid, struct usb_ep_descriptor *desc)
{
    struct usb_hc_ep_cfg_data ep_cfg;
    int ret;

    ep_cfg.ep_addr = desc->bEndpointAddress;
    ep_cfg.ep_mps = desc->wMaxPacketSize;
    ep_cfg.ep_type = usb_endpoint_type(desc->bmAttributes);

    ret = usbh_aotg_ep_configure(busid, &ep_cfg);
    if (ret) {
        return ret;
    }

    ret = usbh_aotg_ep_enable(busid, ep_cfg.ep_addr);
    if (ret) {
        return ret;
    }

    return 0;
}

int usbh_aotg_disable_endpoint(uint8_t busid, struct usb_ep_descriptor *desc)
{
    unsigned int key;
    int ret;

    key = irq_lock();

    ret = usbh_aotg_ep_disable(busid, usbh_aotg_find_ep(desc->bEndpointAddress));

    irq_unlock(key);

    return ret;
}

/* Enable control EP */
static inline int usbh_aotg_enable_ep0(uint8_t busid, u8_t mps)
{
    struct usb_ep_descriptor desc;
    int ret;

    /* ep0-out */
    desc.bEndpointAddress = USB_CONTROL_OUT_EP0;
    desc.bmAttributes = USB_EP_CONTROL;
    desc.wMaxPacketSize = mps;
    ret = usbh_aotg_enable_endpoint(busid, &desc);
    if (ret) {
        return ret;
    }
    /* ep0-in */
    desc.bEndpointAddress = USB_CONTROL_IN_EP0;
    ret = usbh_aotg_enable_endpoint(busid, &desc);
    if (ret) {
        return ret;
    }

    return ret;
}

/* Disable control EP */
static inline int usbh_aotg_disable_ep0(uint8_t busid)
{
    struct usb_ep_descriptor desc;

    desc.bEndpointAddress = USB_CONTROL_OUT_EP0;
    usbh_aotg_disable_endpoint(busid, &desc);

    desc.bEndpointAddress = USB_CONTROL_IN_EP0;
    usbh_aotg_disable_endpoint(busid, &desc);

    return 0;
}

/* Enable other endpoints */
static inline int usbh_aotg_enable_other_ep(struct usbh_urb *urb)
{
    struct usb_ep_descriptor desc;
    struct usbh_bus *bus;
    bus = urb->hport->bus;
    int ret;

    /* Enable the bulk endpoint, set the maximum to 64, and just use full speed*/
    desc.bEndpointAddress = urb->ep->bEndpointAddress;
    desc.bmAttributes = USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes);
    desc.wMaxPacketSize = urb->ep->wMaxPacketSize;
    ret = usbh_aotg_enable_endpoint(bus->busid, &desc);

    return ret;
}
#ifdef CONFIG_USB_AOTG_HC_DMA
static inline void usbh_aotg_dma_restart(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    usb_write8(base, HCIN2_DMACTL, 0);
    usb_write8(base, EPRST, USB_AOTG_OUT_EP_2);
    usb_write8(base, EPRST, BIT(EPRST_TOGRST) | USB_AOTG_OUT_EP_2);
    usb_write8(base, HCIN2_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, HCIN2_DMACTL, 0);

    usb_write8(base, HCOUT1_DMACTL, 0);
    usb_write8(base, EPRST, BIT(EPRST_IO_IN) | USB_AOTG_IN_EP_1);
    usb_write8(base, EPRST, BIT(EPRST_TOGRST) | BIT(EPRST_IO_IN) | USB_AOTG_IN_EP_1);
    usb_write8(base, HCOUT1_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, HCOUT1_DMACTL, 0);

    dma_stop(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma);
    dma_stop(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma);
}

static inline int usbh_aotg_dma_write(uint8_t dma_mode, uintptr_t base, uint8_t ep_idx,
                                      const uint8_t *buf, uint32_t data_len, uint32_t max_size)
{
    uint32_t len;
    int ret;

    if (data_len >= USB_AOTG_DMA_SINGLE_MAX_LEN) {
        len = USB_AOTG_DMA_SINGLE_MAX_LEN;
    } else {
        len = data_len;
    }

    /* Disable EP interrupt */
    usb_write8(base, HCOUT1_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, HCOUT1_DMACTL, 0);
    usb_write8(base, FIFOCTRL, BIT(FIFOCTRL_AUTO) | BIT(FIFOCTRL_IO_IN) | ep_idx);
    usb_write8(base, HCOUT1_DMALEN2L, 0);
    usb_write8(base, HCOUT1_DMALEN2M, 0);
    usb_write8(base, HCOUT1_DMALEN2H, 0);
    if (dma_mode == DMA_SINGLE_MODE) {
        usb_write8(base, HCOUT1_DMALEN1L, (uint8_t)(len > max_size) ? max_size : len);
        usb_write8(base, HCOUT1_DMALEN1M, (uint8_t)(((len > max_size) ? max_size : len) >> 8));
        usb_write8(base, HCOUT1_DMALEN1H, (uint8_t)(((len > max_size) ? max_size : len) >> 16));
        usb_write8(base, HCOUT1_DMACTL, BIT(DMACTL_MODE) | BIT(DMACTL_START));

        usb_hc_aotg_dma.epin_dma_config.source_data_size = 1;
        usb_hc_aotg_dma.epin_dma_config.source_burst_length = 1;
    } else {
        usb_write8(base, HCOUT1_DMALEN1L, (uint8_t)len);
        usb_write8(base, HCOUT1_DMALEN1M, (uint8_t)(len >> 8));
        usb_write8(base, HCOUT1_DMALEN1H, ((uint8_t)(len >> 16) | (1 << 1)));
        usb_write8(base, HCOUT1_DMACTL, BIT(DMACTL_START));

        usb_hc_aotg_dma.epin_dma_config.source_data_size = 4;
        usb_hc_aotg_dma.epin_dma_config.source_burst_length = 0;
    }
    ret = dma_config(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma,
                     &usb_hc_aotg_dma.epin_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epin dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    dma_reload(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma, (uint32_t)buf, FIFO1DAT, len);
    dma_start(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma);

    return len;
}

static inline int usbh_aotg_dma_read(uint8_t dma_mode, uintptr_t base, uint8_t ep_idx,
                                     const uint8_t *buf, uint32_t data_len)
{
    uint32_t len;
    int ret;

    if (data_len >= USB_AOTG_DMA_SINGLE_MAX_LEN) {
        len = USB_AOTG_DMA_SINGLE_MAX_LEN;
    } else {
        len = data_len;
    }

    usb_write8(base, HCIN2_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, HCIN2_DMACTL, 0);
    usb_write8(base, FIFOCTRL, BIT(FIFOCTRL_AUTO) | ep_idx);
    usb_write8(base, HCIN2_DMALENL, (uint8_t)len);
    usb_write8(base, HCIN2_DMALENM, (uint8_t)(len >> 8));

    if (dma_mode == DMA_SINGLE_MODE) {
        usb_write8(base, HCIN2_DMALENH, (uint8_t)(len >> 16));
        usb_write8(base, HCIN2_DMACTL, BIT(DMACTL_MODE) | BIT(DMACTL_START));

        usb_hc_aotg_dma.epout_dma_config.source_data_size = 1;
        usb_hc_aotg_dma.epout_dma_config.source_burst_length = 1;
    } else {
        usb_write8(base, HCIN2_DMALENH, ((uint8_t)(len >> 16) | (1 << 1)));
        usb_write8(base, HCIN2_DMACTL, BIT(DMACTL_START));

        usb_hc_aotg_dma.epout_dma_config.source_data_size = 4;
        usb_hc_aotg_dma.epout_dma_config.source_burst_length = 0;
    }

    ret = dma_config(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma,
                     &usb_hc_aotg_dma.epout_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epout dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    dma_reload(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma, FIFO2DAT, (uint32_t)buf, len);
    dma_start(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma);

    return len;
}

#endif
/*
 * Data stage: write data to EP0 FIFO
 *
 * @return  Actual length
 */
static inline int usbh_aotg_ep0_write_fifo(uint8_t busid, const uint8_t *const data,
                                           uint32_t data_len)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint32_t i;
    uint8_t j;
    uint32_t addr = EP0IN_FIFO;

    /* Check Busy */
    if (usb_read8(base, EP0CS) & BIT(EP0CS_INBUSY)) {
        return -EBUSY;
    }

    /* 32-bit alignment */
    if (((long)data & 0x3) == 0) {
        for (i = 0; i < (data_len & ~0x3); i += 4) {
            usb_write32(base, addr + i, *(uint32_t *)(data + i));
        }
        for (j = 0; j < (data_len & 0x3); j++) {
            usb_write8(base, addr + i + j, *(data + i + j));
        }
        /* 16-bit alignment */
    } else if (((long)data & 0x1) == 0) {
        for (i = 0; i < (data_len & ~0x1); i += 2) {
            usb_write16(base, addr + i, *(uint16_t *)(data + i));
        }
        /* The last byte */
        if (data_len & 0x1) {
            usb_write8(base, addr + i, *(data + i));
        }
    } else {
        for (i = 0; i < data_len; i++) {
            usb_write8(base, addr + i, *(data + i));
        }
    }

    /* Set Byte Counter: set busy */
    usb_write8(base, IN0BC, data_len);

    return data_len;
}

/*
 * Write data to EPx FIFO
 *
 * @return  Actual length
 */
static inline int usbh_aotg_ep_write_fifo(uint8_t busid, uint8_t aotg_ep, const uint8_t *const data,
                                          uint32_t data_len)
{
    uint32_t i;
    uint32_t len;
    uint8_t left;
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    const uint8_t *buf = (const uint8_t *)data;
    uintptr_t base = usb_get_base(busid, USB_HOST);
#ifdef CONFIG_USB_AOTG_HC_DMA
    uint32_t count = 0;
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];

    /* Check Busy */
    while (usb_read8(base, INxCS(ep_idx)) & BIT(EPCS_BUSY)) {
        /* Release the execution right of this thread so that other threads can execute. */
        k_usleep(1);
        if (++count >= 1000000 || !usb_aotg_hc.attached) {
            return -EBUSY;
        }
    }
#else
    if (usb_read8(base, INxCS(ep_idx)) & BIT(EPCS_BUSY)) {
        return -EBUSY;
    }
#endif

#ifdef CONFIG_USB_AOTG_HC_DMA
    if (!USB_HC_EP_OUT_DMA_CAP(ep_idx)) {
        USB_LOG_DBG("write: for DMA only %d\n", ep_idx);
        goto cpu_write;
    }

    /* need 32-bit alignment */
    if (((long)buf & 0x3) == 0) {
        if ((data_len > ep_ctrl->mps) && !(data_len % USB_AOTG_DMA_BURST8_LEN)) {
            goto burst8_write;
        }
    }

    len = usbh_aotg_dma_write(DMA_SINGLE_MODE, base, ep_idx, buf, data_len, ep_ctrl->mps);
    return len;

burst8_write:
    len = usbh_aotg_dma_write(DMA_BURST8_MODE, base, ep_idx, buf, data_len, ep_ctrl->mps);
    return len;
cpu_write:
#endif

    /* 32-bit alignment */
    if (((long)buf & 0x3) == 0) {
        len = data_len >> 2;
        left = data_len & 0x3;
        for (i = 0; i < len; i++, buf += 4) {
            usb_write32(base, FIFOxDAT(ep_idx), *(uint32_t *)buf);
        }
        /* 16-bit alignment */
    } else if (((long)buf & 0x1) == 0) {
        len = data_len >> 1;
        left = data_len & 0x1;
        for (i = 0; i < len; i++, buf += 2) {
            usb_write16(base, FIFOxDAT(ep_idx), *(uint16_t *)buf);
        }
    } else {
        len = data_len;
        left = 0;
        for (i = 0; i < len; i++, buf++) {
            usb_write8(base, FIFOxDAT(ep_idx), *buf);
        }
    }

    /* Handle left byte(s) */
    for (i = 0; i < left; i++, buf++) {
        usb_write8(base, FIFOxDAT(ep_idx), *buf);
    }

    /* Set Byte Counter */
    usb_write16(base, INxBC(ep_idx), data_len);

    /* Set busy */
    usb_set_bit8(base, INxCS(ep_idx), EPCS_BUSY);

    return data_len;
}

/*
 * Data stage: read data from EP0 FIFO
 *
 * @return  Actual length
 */
static inline int usbh_aotg_ep0_read_fifo(uint8_t busid, uint8_t *data, uint32_t data_len)
{
    uint32_t i;
    uint8_t j;
    uint8_t len;
    uint32_t addr = EP0OUT_FIFO;
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* Check Busy */
    if (usb_read8(base, EP0CS) & BIT(EP0CS_OUTBUSY)) {
        return -EBUSY;
    }

    /* Get Actual length */
    len = usb_read8(base, OUT0BC);
    if (data_len < len) {
        len = data_len;
    }

    /* 32-bit alignment */
    if (((long)data & 0x3) == 0) {
        for (i = 0; i < (len & ~0x3); i += 4) {
            *(uint32_t *)(data + i) = usb_read32(base, addr + i);
        }
        for (j = 0; j < (len & 0x3); j++) {
            *(data + i + j) = usb_read8(base, addr + i + j);
        }
        /* 16-bit alignment */
    } else if (((long)data & 0x1) == 0) {
        for (i = 0; i < (len & ~0x1); i += 2) {
            *(uint16_t *)(data + i) = usb_read16(base, addr + i);
        }
        /* The last byte */
        if (len & 0x1) {
            *(data + i) = usb_read8(base, addr + i);
        }
    } else {
        for (i = 0; i < len; i++) {
            *(data + i) = usb_read8(base, addr + i);
        }
    }

    return len;
}

/*
 * Read data from EP FIFO
 *
 * @return  Actual length
 */
static inline int usbh_aotg_ep_read_fifo(uint8_t busid, uint8_t aotg_ep, uint8_t *data,
                                         uint32_t data_len)
{
    uint32_t i;
    uint32_t len;
    uint8_t left;
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    uint32_t addr = FIFOxDAT(ep_idx);
    uint8_t *buf = (uint8_t *)data;
    uintptr_t base = usb_get_base(busid, USB_HOST);

#ifdef CONFIG_USB_AOTG_HC_DMA
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];

    if (!USB_HC_EP_IN_DMA_CAP(ep_idx)) {
        USB_LOG_DBG("read: for DMA only %d\n", ep_idx);
        goto cpu_read;
    }

    /* need 32-bit alignment */
    if (((long)buf & 0x3) == 0) {
        if ((data_len > ep_ctrl->mps) && !(data_len % USB_AOTG_DMA_BURST8_LEN)) {
            goto burst8_read;
        }
    }

    len = usbh_aotg_dma_read(DMA_SINGLE_MODE, base, ep_idx, buf, data_len);

    return len;

burst8_read:
    len = usbh_aotg_dma_read(DMA_BURST8_MODE, base, ep_idx, buf, data_len);

    return len;
cpu_read:
#endif
    if (usb_read8(base, OUTxCS(ep_idx)) & BIT(EPCS_BUSY)) {
        return -EBUSY;
    }

    /* 32-bit alignment */
    if (((long)buf & 0x3) == 0) {
        len = data_len >> 2;
        left = data_len & 0x3;
        for (i = 0; i < len; i++, buf += 4) {
            *(uint32_t *)buf = usb_read32(base, addr);
        }
        /* 16-bit alignment */
    } else if (((long)buf & 0x1) == 0) {
        len = data_len >> 1;
        left = data_len & 0x1;
        for (i = 0; i < len; i++, buf += 2) {
            *(uint16_t *)buf = usb_read16(base, addr);
        }
    } else {
        len = data_len;
        left = 0;
        for (i = 0; i < len; i++, buf++) {
            *buf = usb_read8(base, addr);
        }
    }

    /* Handle left byte(s) */
    for (i = 0; i < left; i++, buf++) {
        *buf = usb_read8(base, addr);
    }

    return data_len;
}

static void usb_hotplug_filt_handler(struct k_work *work)
{
    struct usbh_bus *bus;

    for (uint8_t busid = 0; busid < CONFIG_USBHOST_MAX_BUS; busid++)
    {
        bus = &g_usbhost_bus[busid];

        if ((g_atog_hcd[bus->hcd.hcd_id].port_connect_status & 0x80) != STATUS_PENDING) {
            continue;
        }

        if ((g_atog_hcd[bus->hcd.hcd_id].port_connect_status & 0x7F) == STATUS_CONNECT) {
            usbh_aotg_handle_plug_in(busid);
            usbh_aotg_wakeup_event_thread(busid);
        } else if ((g_atog_hcd[bus->hcd.hcd_id].port_connect_status & 0x7F) == STATUS_DISCONNECT){
            usbh_aotg_handle_plug_out(busid);
            usbh_aotg_wakeup_event_thread(busid);
        } else {
            USB_LOG_ERR("USB processing event error\n");
        }

        g_atog_hcd[bus->hcd.hcd_id].port_connect_status = STATUS_IDLE;
    }
}

static void usb_hotplug_kick_filt(uint8_t busid, uint32_t delay)
{
    struct usbh_bus *bus;
    bus = &g_usbhost_bus[busid];

    if ((g_atog_hcd[bus->hcd.hcd_id].port_connect_status & 0x80) == STATUS_PENDING) {
        return;
    }

    g_atog_hcd[bus->hcd.hcd_id].port_connect_status |= STATUS_PENDING;

    k_work_schedule(&g_atog_hcd[bus->hcd.hcd_id].work_check_connect,
              K_MSEC(delay));
}

void usbh_aotg_wakeup_event_thread(uint8_t busid)
{
    struct usbh_bus *bus;
    bus = &g_usbhost_bus[busid];

    g_atog_hcd[bus->hcd.hcd_id].port_csc = 1;
    bus->hcd.roothub.int_buffer[0] = (1 << 1);
    usbh_hub_thread_wakeup(&bus->hcd.roothub);
}

void usbh_aotg_handle_plug_out(uint8_t busid)
{
    u8_t i;
    struct usbh_bus *bus;
    bus = &g_usbhost_bus[busid];

#if USB_HOST_DTS_SELECT_HOTPLUG
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_config *config = usb_aotg_dev->config;

    /* Prevent the insertion from being detected before the metastable state has switched back to
     * a_idle*/
    config->irq_disable_func();
#endif

    /* Clear all registered usb information */
    for (i = 0; i < USB_AOTG_IN_EP_NUM; i++) {
        usbh_aotg_ep_disable(bus->busid, USB_EP_IDX2ADDR(i, USB_EP_DIR_IN));
    }
    for (i = 0; i < USB_AOTG_OUT_EP_NUM; i++) {
        usbh_aotg_ep_disable(bus->busid, USB_EP_IDX2ADDR(i, USB_EP_DIR_OUT));
    }
    for (i = 0; i < CONFIG_USBHOST_PIPE_NUM; i++) {
        usbh_atog_chan_free(&g_atog_hcd[bus->hcd.hcd_id].chan_pool[i]);
    }
    memset(&usb_aotg_hc, 0, sizeof(usb_aotg_hc));
    usbh_aotg_disable_ep0(bus->busid);
#ifdef CONFIG_USB_AOTG_HC_DMA
    usbh_aotg_dma_restart(bus->busid);
#endif
}

void usbh_aotg_handle_plug_in(uint8_t busid)
{
    struct usbh_bus *bus;
    struct atog_chan *chan;
    bus = &g_usbhost_bus[busid];
    chan = &g_atog_hcd[bus->hcd.hcd_id].chan_pool[busid];

    usb_osal_sem_reset(chan->waitsem);
    memset(&usb_aotg_hc, 0, sizeof(usb_aotg_hc));
    usb_set_bit8(bus->hcd.reg_base, OTGSTATE_IEN, OTGSTATE_A_WAIT_BCON);
    usb_aotg_hc.port |= USB_PORT_STAT_POWER | USB_PORT_STAT_CONNECTION;
    usb_aotg_hc.attached = 1;
    usbh_aotg_enable_ep0(bus->busid, USB_MAX_CTRL_MPS);
}

static inline void usbh_aotg_handle_otg_state(uint8_t busid)
{
    struct usbh_bus *bus;

    bus = &g_usbhost_bus[busid];

    /* clear interrupt request */
    usb_set_bit8(bus->hcd.reg_base, OTGSTATE_IRQ, OTGSTATE_A_WAIT_BCON);

    if (usb_read8(bus->hcd.reg_base, OTGSTATE) == OTG_A_WAIT_BCON && usb_aotg_hc.attached) {
        USB_LOG_DBG("USB plug out\n");
        g_atog_hcd[bus->hcd.hcd_id].port_connect_status = STATUS_DISCONNECT;
        usb_hotplug_kick_filt(busid, USB_FILT_TIME);
    }
}

static inline void usbh_aotg_handle_reset(uint8_t busid)
{
    uint8_t usbcs;

    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* Clear USB Reset IRQ */
    usb_write8(base, USBIRQ, BIT(USBIRQ_RESET));

    usb_aotg_hc.port &= ~USB_PORT_STAT_RESET;
    usb_aotg_hc.port |= USB_PORT_STAT_ENABLE;

    /* reset all ep-in */
    usbh_aotg_ep_reset(busid, 0x80, USB_AOTG_EP_RESET);
    /* reset all ep-out */
    usbh_aotg_ep_reset(busid, 0x0, USB_AOTG_EP_RESET);

    usbcs = usb_read8(base, USBCS);
    if (usbcs & BIT(USBCS_SPEED)) {
        usb_aotg_hc.speed = USB_SPEED_HIGH;
        usb_aotg_hc.port |= USB_PORT_STAT_HIGH_SPEED;
    } else if (usb_read8(base, USBCS) & BIT(USBCS_LS)) {
        usb_aotg_hc.speed = USB_SPEED_LOW;
        usb_aotg_hc.port |= USB_PORT_STAT_LOW_SPEED;
    } else {
        usb_aotg_hc.speed = USB_SPEED_FULL;
    }
}

static inline void usbh_aotg_handle_otg(uint8_t busid)
{
    u8_t tmp;
    u8_t state;
    struct usbh_bus *bus;

    bus = &g_usbhost_bus[busid];

    /* Clear OTG IRQ(s) */
    tmp = usb_read8(bus->hcd.reg_base, OTGIEN) & usb_read8(bus->hcd.reg_base, OTGIRQ);
    usb_write8(bus->hcd.reg_base, OTGIRQ, tmp);

    state = usb_read8(bus->hcd.reg_base, OTGSTATE);

    /* If AOTG enters a_host state, enable state change irq(a_host->a_wait_bcon) */
    if (state == OTG_A_HOST && !usb_aotg_hc.attached) {
        USB_LOG_DBG("USB insertion\n");
        g_atog_hcd[bus->hcd.hcd_id].port_connect_status = STATUS_CONNECT;
        usb_hotplug_kick_filt(busid, USB_FILT_TIME);
    }
}

static inline void usbh_aotg_handle_sof(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    usb_set_bit8(base, USBIRQ, USBIRQ_SOF);
}

static inline void usbh_aotg_handle_ep0out(uint8_t busid)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint8_t rx_len, mps;
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* find urb */
    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[USB_AOTG_EP0_IDX];
    urb = ep_ctrl->urb;
    if (!urb) {
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX];
        urb = ep_ctrl->urb;
        if (!urb) {
            return;
        }
    }
    ep_ctrl->err_count = 0;

    switch (usb_aotg_hc.phase) {
    case USB_AOTG_IN_DATA:
        mps = usb_aotg_hc.out_ep_ctrl[USB_AOTG_EP0_IDX].mps;
        rx_len = urb->transfer_buffer_length > mps ? mps : urb->transfer_buffer_length;

        rx_len = usbh_aotg_ep0_read_fifo(busid, urb->transfer_buffer, rx_len);
        urb->transfer_buffer += rx_len;
        urb->actual_length += rx_len;

        /* FIXME: handle babble */

        /* short packet or complete */
        if ((rx_len < mps) || (urb->actual_length == urb->transfer_buffer_length)) {
            usb_aotg_hc.phase = USB_AOTG_OUT_STATUS;

            usb_clear_bit8(base, EP0CS, EP0CS_HCSET);
            usb_set_bit8(base, EP0CS, EP0CS_SETTOGGLE);
            usb_write8(base, IN0BC, 0);
        } else {
            usb_write8(base, OUT0BC, 0x0);
        }
        break;

    case USB_AOTG_IN_STATUS:
        usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX].urb = NULL;
        urb->errorcode = 0;
        usbh_atog_urb_waitup(urb);
        break;

    default:
        break;
    }
}

/*
 * Handle EPxOUT data
 */
static inline void usbh_aotg_handle_epout(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    bool done = false;
    uint16_t rx_len;
    uint8_t aotg_ep;

    usb_write8(base, OUTIRQ, BIT(IRQ_EPxOUT(ep_idx)));

    if (!ep_idx) {
        return usbh_aotg_handle_ep0out(busid);
    }

    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }
    ep_ctrl->err_count = 0;

    aotg_ep = USB_EP_IDX2ADDR(ep_idx, USB_EP_DIR_OUT);

    rx_len = usb_read16(base, OUTxBC(ep_idx));

    usbh_aotg_ep_read_fifo(busid, aotg_ep, urb->transfer_buffer + urb->actual_length, rx_len);
    urb->actual_length += rx_len;

    if (USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes) == USB_ENDPOINT_TYPE_ISOCHRONOUS) {
        urb->iso_packet[0].actual_length = urb->actual_length;
    }

    if (urb->actual_length > urb->transfer_buffer_length) {
        urb->errorcode = -EIO;
        done = true;
    } else if (urb->actual_length == urb->transfer_buffer_length) {
        urb->errorcode = 0;
        done = true;
    } else if (rx_len < ep_ctrl->mps) {
        urb->errorcode = 0;
        done = true;
    } else {
        usb_set_bit8(base, OUTxCS(ep_idx), EPCS_BUSY);
    }

    if (done) {
        ep_ctrl->urb = NULL;
        usbh_atog_urb_waitup(urb);
    }
}

static inline void usbh_aotg_handle_ep0in(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint8_t tx_len, mps;

    /* find urb */
    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[USB_AOTG_EP0_IDX];
    urb = ep_ctrl->urb;
    if (!urb) {
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX];
        urb = ep_ctrl->urb;
        if (!urb) {
            return;
        }
    }
    ep_ctrl->err_count = 0;

    switch (usb_aotg_hc.phase) {
    case USB_AOTG_SETUP:
        if (urb->transfer_buffer_length == 0) {
            usb_aotg_hc.phase = USB_AOTG_IN_STATUS;

            usb_set_bit8(base, EP0CS, EP0CS_SETTOGGLE);
            usb_write8(base, OUT0BC, 0x0);

            break;
        }
        if ((urb->setup->bmRequestType & 0x80) == USB_CONTROL_IN_EP0) {
            usb_aotg_hc.phase = USB_AOTG_IN_DATA;

            /* send IN token */
            usb_write8(base, OUT0BC, 0x0);
        } else {
            usb_aotg_hc.phase = USB_AOTG_OUT_DATA;

            mps = usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX].mps;
            urb->actual_length =
                urb->transfer_buffer_length > mps ? mps : urb->transfer_buffer_length;

            usb_clear_bit8(base, EP0CS, EP0CS_HCSET);
            usbh_aotg_ep0_write_fifo(busid, urb->transfer_buffer, urb->actual_length);
            urb->transfer_buffer += urb->actual_length;
        }
        break;

    case USB_AOTG_OUT_DATA:
        if (urb->actual_length == urb->transfer_buffer_length) {
            usb_aotg_hc.phase = USB_AOTG_IN_STATUS;

            usb_set_bit8(base, EP0CS, EP0CS_SETTOGGLE);
            usb_write8(base, OUT0BC, 0x0);
        } else {
            mps = usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX].mps;
            tx_len = urb->transfer_buffer_length > mps ? mps : urb->transfer_buffer_length;
            if ((urb->transfer_buffer_length - urb->actual_length) > mps) {
                tx_len = mps;
            } else {
                tx_len = urb->transfer_buffer_length - urb->actual_length;
            }

            usb_clear_bit8(base, EP0CS, EP0CS_HCSET);
            usbh_aotg_ep0_write_fifo(busid, urb->transfer_buffer, tx_len);
            urb->transfer_buffer += tx_len;
            urb->actual_length += tx_len;
        }
        break;

    case USB_AOTG_OUT_STATUS:
        usb_aotg_hc.out_ep_ctrl[USB_AOTG_EP0_IDX].urb = NULL;

        urb->errorcode = 0;
        usbh_atog_urb_waitup(urb);
        break;

    default:
        break;
    }
}

/*
 * Handle EPxIN data
 */
static inline void usbh_aotg_handle_epin(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint16_t tx_len;
    uint8_t aotg_ep;

    usb_write8(base, INIRQ, BIT(IRQ_EPxIN(ep_idx)));

    if (!ep_idx) {
        return usbh_aotg_handle_ep0in(busid);
    }

    ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }
    ep_ctrl->err_count = 0;

    if (urb->actual_length == urb->transfer_buffer_length) {
        ep_ctrl->urb = NULL;
        urb->errorcode = 0;
        if (USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes) == USB_ENDPOINT_TYPE_ISOCHRONOUS) {
            urb->iso_packet[0].actual_length = urb->actual_length;
        }
        usbh_atog_urb_waitup(urb);
        return;
    }

    aotg_ep = USB_EP_IDX2ADDR(ep_idx, USB_EP_DIR_IN);

    tx_len = urb->transfer_buffer_length - urb->actual_length;
    tx_len = tx_len > ep_ctrl->mps ? ep_ctrl->mps : tx_len;

    usbh_aotg_ep_write_fifo(busid, aotg_ep, urb->transfer_buffer, tx_len);
    urb->transfer_buffer += tx_len;
    urb->actual_length += tx_len;
}

static inline void usbh_aotg_handle_epout_err(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint8_t type;

    usb_write8(base, HCINEPERRIRQ, BIT(HCEPxERRIRQ(ep_idx)));

    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }

    type = usb_read8(base, HCINxERR(ep_idx)) & HCEPERR_TYPE_MASK;

    switch (type) {
    default:
        if (++ep_ctrl->err_count < ERR_COUNT_MAX) {
            /* resend or try again */
            usb_set_bit8(base, HCINxERR(ep_idx), HCEPERR_RESEND);
        } else {
            usb_clear_bit8(base, HCINCTRL, HCINx_START(ep_idx));
            ep_ctrl->err_count = 0;
            ep_ctrl->urb = NULL;
            urb->errorcode = -USB_ERR_IO;
            usbh_atog_urb_waitup(urb);
        }
        break;

    /* could it happen? */
    case NO_ERR:
        break;

    /* stall */
    case ERR_STALL:
        usb_clear_bit8(base, HCINCTRL, HCINx_START(ep_idx));
        ep_ctrl->urb = NULL;
        urb->errorcode = -USB_ERR_STALL;
        usbh_atog_urb_waitup(urb);
        break;
    }
}

static inline void usbh_aotg_handle_epin_err(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint8_t type;

    usb_write8(base, HCOUTEPERRIRQ, BIT(HCEPxERRIRQ(ep_idx)));

    ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }

    type = usb_read8(base, HCOUTxERR(ep_idx)) & HCEPERR_TYPE_MASK;

    switch (usb_read8(base, HCOUTxERR(ep_idx)) & HCEPERR_TYPE_MASK) {
    default:
        if (++ep_ctrl->err_count < ERR_COUNT_MAX) {
            /* resend or try again */
            usb_set_bit8(base, HCOUTxERR(ep_idx), HCEPERR_RESEND);
        } else {
            ep_ctrl->err_count = 0;
            ep_ctrl->urb = NULL;
            urb->errorcode = -USB_ERR_IO;
            usbh_atog_urb_waitup(urb);
        }
        break;

    /* could it happen? */
    case NO_ERR:
        break;

    /* stall */
    case ERR_STALL:
        ep_ctrl->urb = NULL;
        urb->errorcode = -USB_ERR_STALL;
        usbh_atog_urb_waitup(urb);
        break;
    }
}

void usbh_aotg_isr_dispatch(uint8_t busid, uint8_t vector)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t usbeien = usb_read8(base, USBEIEN) & USBEIEN_MASK;

    /*
     * Make sure external IRQ has been cleared right!
     *
     * TODO: If two or more IRQs are pending simultaneously,
     * EIRQ will be pending immediately after cleared or not?
     */
    while (usb_read8(base, USBEIRQ) & BIT(USBEIRQ_EXTERN)) {
        usb_write8(base, USBEIRQ, BIT(USBEIRQ_EXTERN) | usbeien);
    }

    USB_LOG_DBG("hc-vector: 0x%x", vector);
    switch (vector) {
    /* OTG */
    case UIV_OTGIRQ:
        usbh_aotg_handle_otg(busid);

        USB_LOG_DBG("usbh_aotg_handle_otg\r\n");
        break;

    case UIV_OTGSTATE:
        usbh_aotg_handle_otg_state(busid);

        USB_LOG_DBG("usbh_aotg_handle_otg_state\r\n");
        break;

    /* USB Reset */
    case UIV_USBRST:
        usbh_aotg_handle_reset(busid);

        USB_LOG_DBG("UIV_USBRST\r\n");
        break;

    case UIV_SOF:
        usbh_aotg_handle_sof(busid);

        USB_LOG_DBG("UIV_SOF\r\n");
        break;

    /* HCINx */
    case UIV_EP0OUT:
    case UIV_EP1OUT:
    case UIV_EP2OUT:
    case UIV_EP3OUT:
    case UIV_EP4OUT:
    case UIV_EP5OUT:
    case UIV_EP6OUT:
        usbh_aotg_handle_epout(busid, UIV_EPOUT_VEC2ADDR(vector));

        USB_LOG_DBG("UIV_EPOUT\r\n");
        break;

    /* HCOUTx */
    case UIV_EP0IN:
    case UIV_EP1IN:
    case UIV_EP2IN:
    case UIV_EP3IN:
    case UIV_EP4IN:
    case UIV_EP5IN:
    case UIV_EP6IN:
        usbh_aotg_handle_epin(busid, UIV_EPIN_VEC2ADDR(vector));

        USB_LOG_DBG("UIV_EPIN\r\n");
        break;

    /* HCINxERR */
    case UIV_HCIN0ERR:
    case UIV_HCIN1ERR:
    case UIV_HCIN2ERR:
    case UIV_HCIN3ERR:
    case UIV_HCIN4ERR:
    case UIV_HCIN5ERR:
    case UIV_HCIN6ERR:
        usbh_aotg_handle_epout_err(busid, UIV_HCINERR_VEC2ADDR(vector));

        USB_LOG_DBG("UIV_HCINERR\r\n");
        break;

    /* HCOUTxERR */
    case UIV_HCOUT0ERR:
    case UIV_HCOUT1ERR:
    case UIV_HCOUT2ERR:
    case UIV_HCOUT3ERR:
    case UIV_HCOUT4ERR:
    case UIV_HCOUT5ERR:
    case UIV_HCOUT6ERR:
        usbh_aotg_handle_epin_err(busid, UIV_HCOUTERR_VEC2ADDR(vector));

        USB_LOG_DBG("UIV_HCOUTERR\r\n");
        break;

    default:
        break;
    }
}

static inline int usbh_aotg_control_urb(struct usbh_urb *urb)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_bus *bus;
    bus = urb->hport->bus;

    if (urb->transfer_buffer_length == 0) {
        /* setup, in status */
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX];
    } else if ((urb->setup->bmRequestType & 0x80) == USB_CONTROL_OUT_EP0) {
        /* setup, out data, in status */
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[USB_AOTG_EP0_IDX];
    } else {
        /* setup, in data, out status */
        ep_ctrl = &usb_aotg_hc.out_ep_ctrl[USB_AOTG_EP0_IDX];
    }

    if (ep_ctrl->urb != NULL) {
        return -EBUSY;
    }
    ep_ctrl->urb = urb;

    /* SETUP */
    usb_aotg_hc.phase = USB_AOTG_SETUP;
    usb_set_bit8(bus->hcd.reg_base, EP0CS, EP0CS_HCSET);

    usbh_aotg_ep0_write_fifo(bus->busid, (const uint8_t *const)urb->setup,
                             sizeof(struct usb_setup_packet));

    return 0;
}

int usbh_aotg_submit_urb(struct usbh_urb *urb)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_bus *bus;
    uint8_t aotg_ep = usbh_aotg_find_ep(urb->ep->bEndpointAddress);
    uint8_t ep_idx;
    int ret;
#ifndef CONFIG_USB_AOTG_HC_DMA
    unsigned int key;
#endif

    bus = urb->hport->bus;

    /* disconnect may happen */
#ifndef CONFIG_USB_AOTG_HC_DMA
    key = irq_lock();
#endif

    /* Check if ep enabled */
    if (aotg_ep == 0xFF || !usbh_aotg_ep_is_enabled(aotg_ep)) {
        if (usbh_aotg_enable_other_ep(urb) != 0) {
#ifndef CONFIG_USB_AOTG_HC_DMA
            irq_unlock(key);
#endif
            return -ENODEV;
        }

        aotg_ep = usbh_aotg_find_ep(urb->ep->bEndpointAddress);
    }

    if (!usb_aotg_hc.attached) {
#ifndef CONFIG_USB_AOTG_HC_DMA
        irq_unlock(key);
#endif
        return -EINVAL;
    }

    ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    if (!ep_idx) {
        ret = usbh_aotg_control_urb(urb);
#ifndef CONFIG_USB_AOTG_HC_DMA
        irq_unlock(key);
#endif
        return ret;
    }

    if (USB_EP_DIR_IS_IN(aotg_ep)) {
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];
        if (ep_ctrl->urb != NULL) {
#ifndef CONFIG_USB_AOTG_HC_DMA
            irq_unlock(key);
#endif
            return -EBUSY;
        }

        ep_ctrl->urb = urb;
#ifdef CONFIG_USB_AOTG_HC_DMA
        if (USB_HC_EP_OUT_DMA_CAP(ep_idx)) {
            urb->actual_length = urb->transfer_buffer_length > USB_AOTG_DMA_MAX_SIZE
                                     ? USB_AOTG_DMA_MAX_SIZE
                                     : urb->transfer_buffer_length;
        } else {
            urb->actual_length = urb->transfer_buffer_length > ep_ctrl->mps
                                     ? ep_ctrl->mps
                                     : urb->transfer_buffer_length;
        }
#else
        urb->actual_length =
            urb->transfer_buffer_length > ep_ctrl->mps ? ep_ctrl->mps : urb->transfer_buffer_length;
#endif
        /* set actual before write, actual may not correct if error */
        if (usbh_aotg_ep_write_fifo(bus->busid, aotg_ep, urb->transfer_buffer, urb->actual_length) <
            0) {
            ep_ctrl->urb = NULL; /* reset if failed */
            urb->actual_length = 0;
#ifndef CONFIG_USB_AOTG_HC_DMA
            irq_unlock(key);
#endif
            return -EAGAIN;
        }
        urb->transfer_buffer += urb->actual_length;
    } else {
        ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];
        if (ep_ctrl->urb != NULL) {
#ifndef CONFIG_USB_AOTG_HC_DMA
            irq_unlock(key);
#endif
            return -EBUSY;
        }
        ep_ctrl->urb = urb;
        usbh_aotg_tx_in_pkt(bus->busid, ep_idx,
                            DIV_ROUND_UP(urb->transfer_buffer_length, ep_ctrl->mps));
#ifdef CONFIG_USB_AOTG_HC_DMA
        if (USB_HC_EP_IN_DMA_CAP(ep_idx)) {
            urb->actual_length = urb->transfer_buffer_length > USB_AOTG_DMA_MAX_SIZE
                                     ? USB_AOTG_DMA_MAX_SIZE
                                     : urb->transfer_buffer_length;
            if (usbh_aotg_ep_read_fifo(bus->busid, aotg_ep, urb->transfer_buffer,
                                       urb->actual_length) < 0) {
                ep_ctrl->urb = NULL; /* reset if failed */
                urb->actual_length = 0;
#ifndef CONFIG_USB_AOTG_HC_DMA
                irq_unlock(key);
#endif
                return -EAGAIN;
            }
        }
#endif
    }
#ifndef CONFIG_USB_AOTG_HC_DMA
    irq_unlock(key);
#endif
    return 0;
}

int usbh_aotg_cancel_urb(struct usbh_urb *urb)
{
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    uint8_t aotg_ep = usbh_aotg_find_ep(urb->ep->bEndpointAddress);
    uint8_t ep_idx = USB_EP_ADDR2IDX(aotg_ep);
    bool dir_out = USB_EP_DIR_IS_OUT(aotg_ep);
    struct usbh_bus *bus;

    bus = urb->hport->bus;

    if (!usb_aotg_hc.attached || !usbh_aotg_ep_addr_valid(aotg_ep)) {
        USB_LOG_ERR("usbh_aotg_cancel_urb: invalid state - usb_aotg_hc.attached: %d, aotg_ep: 0x%02x, ep_idx: %u\n",
               usb_aotg_hc.attached, aotg_ep, ep_idx);
        return -EINVAL;
    }

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_cancel_urb: out ep_idx %u exceed max %u (AOTG_OUT_EP_NUM)",
                    ep_idx, USB_AOTG_OUT_EP_NUM);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbh_aotg_cancel_urb: in ep_idx %u exceed max %u (AOTG_IN_EP_NUM)",
                    ep_idx, USB_AOTG_IN_EP_NUM);
            return -EINVAL;
        }
    }

    if (dir_out) {
        ep_ctrl = &usb_aotg_hc.out_ep_ctrl[ep_idx];
    } else {
        ep_ctrl = &usb_aotg_hc.in_ep_ctrl[ep_idx];
    }

    /* Already disabled */
    if (ep_ctrl->ep_ena == 0) {
        return 0;
    }

    if (!ep_idx) {
        goto done;
    }

    if (dir_out) {
        usb_clear_bit8(bus->hcd.reg_base, HCINCTRL, HCINx_START(ep_idx));
    }

    usbh_aotg_ep_reset(bus->busid, aotg_ep, USB_AOTG_EP_FIFO_RESET);

done:
    ep_ctrl->urb = NULL;
    usbh_atog_urb_waitup(urb);

    return 0;
}

__WEAK void usb_hc_low_level_init(struct usbh_bus *bus)
{
}

__WEAK void usb_hc_low_level_deinit(struct usbh_bus *bus)
{
}

#ifdef CONFIG_USB_AOTG_HC_DMA
static void usbh_aotg_epin_dma_callback(const struct device *dev, void *user_data, uint32_t channel,
                                        int reason)
{
    /* Currently, only the dma of one usb controller is supported */
    uint8_t busid = CONFIG_USB_DMA_BUSID;
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint16_t tx_len;
    uint8_t aotg_ep;

    ep_ctrl = &usb_aotg_hc.in_ep_ctrl[USB_AOTG_IN_EP_1];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }
    ep_ctrl->err_count = 0;

    if (urb->actual_length == urb->transfer_buffer_length) {
        dma_stop(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma);
        ep_ctrl->urb = NULL;
        urb->errorcode = 0;
        if (USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes) == USB_ENDPOINT_TYPE_ISOCHRONOUS) {
            urb->iso_packet[0].actual_length = urb->actual_length;
        }
        usbh_atog_urb_waitup(urb);
        return;
    }

    aotg_ep = USB_EP_IDX2ADDR(USB_AOTG_IN_EP_1, USB_EP_DIR_IN);

    tx_len = urb->transfer_buffer_length - urb->actual_length;
    tx_len = tx_len > USB_AOTG_DMA_SINGLE_MAX_LEN ? USB_AOTG_DMA_SINGLE_MAX_LEN : tx_len;
    urb->actual_length += tx_len;
    usbh_aotg_ep_write_fifo(busid, aotg_ep, urb->transfer_buffer, tx_len);
    urb->transfer_buffer += tx_len;
}

static void usbh_aotg_epout_dma_callback(const struct device *dev, void *user_data,
                                         uint32_t channel, int reason)
{
    /* Currently, only the dma of one usb controller is supported */
    uint8_t busid = CONFIG_USB_DMA_BUSID;
    uintptr_t base = usb_get_base(busid, USB_HOST);
    struct aotg_hc_ep_ctrl_prv *ep_ctrl;
    struct usbh_urb *urb;
    uint16_t rx_len;
    uint8_t aotg_ep;
    bool done = false;

    ep_ctrl = &usb_aotg_hc.out_ep_ctrl[USB_AOTG_OUT_EP_2];
    urb = ep_ctrl->urb;
    if (!urb) {
        return;
    }
    ep_ctrl->err_count = 0;

    aotg_ep = USB_EP_IDX2ADDR(USB_AOTG_OUT_EP_2, USB_EP_DIR_OUT);

    if (urb->actual_length > urb->transfer_buffer_length) {
        dma_stop(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma);
        urb->errorcode = -EIO;
        done = true;
    } else if (urb->actual_length == urb->transfer_buffer_length) {
        urb->errorcode = 0;
        done = true;
    } else {
        usb_set_bit8(base, OUTxCS(USB_AOTG_OUT_EP_2), EPCS_BUSY);
    }

    if (done) {
        dma_stop(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma);
        ep_ctrl->urb = NULL;
        if (USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes) == USB_ENDPOINT_TYPE_ISOCHRONOUS) {
            urb->iso_packet[0].actual_length = urb->actual_length;
        }
        usbh_atog_urb_waitup(urb);
        return;
    }

    rx_len = usb_read16(base, OUTxBC(USB_AOTG_OUT_EP_2));
    urb->transfer_buffer += rx_len;
    usbh_aotg_ep_read_fifo(busid, aotg_ep, urb->transfer_buffer, rx_len);
    urb->actual_length += rx_len;
}

static int usbh_aotg_dma_init(uint8_t busid)
{
    int ret;
    uint8_t dma_id = usb_get_config_value(busid, USB_HOST, AOTG_DMA_ID);

    usb_hc_aotg_dma.dma_dev = (struct device *)DEVICE_DT_GET(DMANODE);
    if (!usb_hc_aotg_dma.dma_dev) {
        USB_LOG_ERR("%s no dma_dev\n", __func__);
        return -ENODEV;
    }

    /*
     * USB epout single DMA
     */
    usb_hc_aotg_dma.epout_dma = dma_request(usb_hc_aotg_dma.dma_dev, 0xff);
    if (usb_hc_aotg_dma.epout_dma < 0) {
        USB_LOG_ERR("epout single dma_request channel(%d) fail!\n", usb_hc_aotg_dma.epout_dma);
        return -EINVAL;
    }

    usb_hc_aotg_dma.epout_dma_config.channel_direction = PERIPHERAL_TO_MEMORY;
    usb_hc_aotg_dma.epout_dma_config.dma_callback = usbh_aotg_epout_dma_callback;
    usb_hc_aotg_dma.epout_dma_config.source_data_size = 1;
    usb_hc_aotg_dma.epout_dma_config.source_burst_length = 1;
    usb_hc_aotg_dma.epout_dma_config.dma_slot = dma_id;
    usb_hc_aotg_dma.epout_dma_config.complete_callback_en = 1;
    usb_hc_aotg_dma.epout_dma_config.head_block = &usb_hc_aotg_dma.epout_dma_block;

    ret = dma_config(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epout_dma,
                     &usb_hc_aotg_dma.epout_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epout single dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    /*
     * USB epin single DMA
     */
    usb_hc_aotg_dma.epin_dma = dma_request(usb_hc_aotg_dma.dma_dev, 0xff);
    if (usb_hc_aotg_dma.epin_dma < 0) {
        USB_LOG_ERR("epin burst8 dma_request channel(%d) fail!\n", usb_hc_aotg_dma.epin_dma);
        return -EINVAL;
    }

    usb_hc_aotg_dma.epin_dma_config.channel_direction = MEMORY_TO_PERIPHERAL;
    usb_hc_aotg_dma.epin_dma_config.dma_callback = usbh_aotg_epin_dma_callback;
    usb_hc_aotg_dma.epin_dma_config.source_data_size = 1;
    usb_hc_aotg_dma.epin_dma_config.source_burst_length = 1;
    usb_hc_aotg_dma.epin_dma_config.dma_slot = dma_id;
    usb_hc_aotg_dma.epin_dma_config.complete_callback_en = 1;
    usb_hc_aotg_dma.epin_dma_config.head_block = &usb_hc_aotg_dma.epin_dma_block;

    ret = dma_config(usb_hc_aotg_dma.dma_dev, usb_hc_aotg_dma.epin_dma,
                     &usb_hc_aotg_dma.epin_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epin dma_config %d\n", __func__, ret);
        return -EINVAL;
    }
    return 0;
}
#endif

#if !USB_HOST_DTS_SELECT_HOTPLUG
void USBH_IRQHandler(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* IRQ Vector */
    uint8_t vector = usb_read8(base, IVECT);

    usbh_aotg_isr_dispatch(busid, vector);
}

int usb_hc_init(struct usbh_bus *bus)
{
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;
    uint8_t busid;

    if (!bus) {
        USB_LOG_ERR("usb_hc_init: bus pointer is NULL\n");
        return -EINVAL;
    }
    busid = bus->busid;

    if (bus->hcd.hcd_id >= CONFIG_USBHOST_MAX_BUS) {
        USB_LOG_ERR("usb_hc_init: invalid hcd_id %u (busid: %u)\n",
                    bus->hcd.hcd_id, busid);
        return -EINVAL;
    }

    usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usb_hc_init: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usb_hc_init: usb_aotg_dev->api is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!api->vbus_on) {
        USB_LOG_ERR("usb_hc_init: api->vbus_on is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }
    if (!api->dpdm_switch_host) {
        USB_LOG_ERR("usb_hc_init: api->dpdm_switch_host is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    memset(&g_atog_hcd[bus->hcd.hcd_id], 0, sizeof(struct atog_hcd));

    for (uint8_t chidx = 0; chidx < CONFIG_USBHOST_PIPE_NUM; chidx++) {
        g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem = usb_osal_sem_create(0);
        if (!g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem) {
            USB_LOG_ERR("usb_hc_init: create sem failed (chidx: %u, busid: %u)\n",
                        chidx, busid);
            for (uint8_t i = 0; i < chidx; i++) {
                usb_osal_sem_delete(g_atog_hcd[bus->hcd.hcd_id].chan_pool[i].waitsem);
            }
            return -ENOMEM;
        }
    }

    usb_hc_low_level_init(bus);

#ifdef CONFIG_USB_AOTG_HC_DMA
    usbh_aotg_dma_init(busid);
#endif

    api->vbus_on(usb_aotg_dev);
    api->dpdm_switch_host(usb_aotg_dev);

    /* After the VBUS is enabled, the SOF packet needs to be sent about 10ms */
    k_sleep(K_MSEC(10));

    usbh_aotg_phy_enter_a_idle(busid);
    usbh_aotg_phy_enter_a_wait_bcon(busid);
    usbh_aotg_enable(busid);

    k_work_init_delayable(&g_atog_hcd[bus->hcd.hcd_id].work_check_connect,
                          usb_hotplug_filt_handler);

    return 0;
}

#else

int usbh_aotg_initialize(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;
    struct usbh_bus *bus = NULL;

    if (busid >= CONFIG_USBHOST_MAX_BUS) {
        USB_LOG_ERR("usbh_aotg_initialize: invalid busid %u (max: %u)\n",
                    busid, CONFIG_USBHOST_MAX_BUS - 1);
        return -EINVAL;
    }

    bus = &g_usbhost_bus[busid];

    if (bus->hcd.hcd_id >= CONFIG_USBHOST_MAX_BUS) {
        USB_LOG_ERR("usbh_aotg_initialize: invalid hcd_id %u (busid: %u)\n",
                    bus->hcd.hcd_id, busid);
        return -EINVAL;
    }

    usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbh_aotg_initialize: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usbh_aotg_initialize: usb_aotg_dev->api is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!api->vbus_on) {
        USB_LOG_ERR("usbh_aotg_initialize: api->vbus_on is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }
    if (!api->dpdm_switch_host) {
        USB_LOG_ERR("usbh_aotg_initialize: api->dpdm_switch_host is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    memset(&g_atog_hcd[bus->hcd.hcd_id], 0, sizeof(struct atog_hcd));

    for (uint8_t chidx = 0; chidx < CONFIG_USBHOST_PIPE_NUM; chidx++) {
        g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem = usb_osal_sem_create(0);
        if (!g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem) {
            USB_LOG_ERR("usbh_aotg_initialize: create sem failed (chidx: %u, busid: %u)\n",
                        chidx, busid);
            for (uint8_t i = 0; i < chidx; i++) {
                usb_osal_sem_delete(g_atog_hcd[bus->hcd.hcd_id].chan_pool[i].waitsem);
            }
            return -ENOMEM;
        }
    }

    usb_hc_low_level_init(bus);

    api->vbus_on(usb_aotg_dev);
    api->dpdm_switch_host(usb_aotg_dev);

    /* After the VBUS is enabled, the SOF packet needs to be sent about 10ms */
    k_sleep(K_MSEC(10));

    usbh_aotg_phy_enter_a_idle(bus->busid);
    usbh_aotg_phy_enter_a_wait_bcon(bus->busid);
    usbh_aotg_enable(bus->busid);

    k_work_init_delayable(&g_atog_hcd[bus->hcd.hcd_id].work_check_connect,
                          usb_hotplug_filt_handler);

    return 0;
}

int usb_hc_init(struct usbh_bus *bus)
{
    (void)bus;
#ifdef CONFIG_USB_AOTG_HC_DMA
    usbh_aotg_dma_init(bus->busid);
#endif

    return 0;
}

#endif

int usb_hc_deinit(struct usbh_bus *bus)
{
    struct device *dev = NULL;
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;
    unsigned int key;

    usb_aotg_dev = usb_get_dev(bus->busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_DBG("usb_hc_deinit: cannot find USB AOTG device (busid: %u)\n", bus->busid);
        return -ENODEV;
    }

    dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    if (!dev) {
        USB_LOG_DBG("usb_hc_deinit: cannot find Clock control Device (CMU)\n");
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usb_hc_deinit: usb_aotg_dev->api is NULL (busid: %u)\n", bus->busid);
        return -EINVAL;
    }

    key = irq_lock();

    memset(&usb_aotg_hc, 0, sizeof(usb_aotg_hc));

    api->vbus_off(usb_aotg_dev);
    api->dpdm_switch_device(usb_aotg_dev);

    usbh_aotg_disable(bus->busid);

    usb_hc_low_level_deinit(bus);

    for (uint8_t chidx = 0; chidx < CONFIG_USBHOST_PIPE_NUM; chidx++) {
        if (g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem) {
            usb_osal_sem_delete(g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem);
            g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx].waitsem = NULL;
        }
    }

    irq_unlock(key);

    return 0;
}

int usbh_roothub_control(struct usbh_bus *bus, struct usb_setup_packet *setup, uint8_t *buf)
{
    uint8_t nports;
    uint8_t port;
    uint32_t status;
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;

    if (!bus) {
        USB_LOG_ERR("usbh_roothub_control: bus pointer is NULL\n");
        return -EINVAL;
    }
    if (!setup) {
        USB_LOG_ERR("usbh_roothub_control: setup packet is NULL (busid: %u)\n", bus->busid);
        return -EINVAL;
    }

    if ((setup->bRequest == HUB_REQUEST_GET_STATUS) && !buf) {
        USB_LOG_ERR("usbh_roothub_control: buf is NULL for GET_STATUS (busid: %u)\n", bus->busid);
        return -EINVAL;
    }

    usb_aotg_dev = usb_get_dev(bus->busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbh_roothub_control: cannot find USB AOTG device (busid: %u)\n", bus->busid);
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usbh_roothub_control: usb_aotg_dev->api is NULL (busid: %u)\n", bus->busid);
        return -EINVAL;
    }

    nports = CONFIG_USBHOST_MAX_RHPORTS;
    port = setup->wIndex;

    if (setup->bmRequestType & USB_REQUEST_RECIPIENT_DEVICE) {
        switch (setup->bRequest) {
        case HUB_REQUEST_CLEAR_FEATURE:
            switch (setup->wValue) {
            case HUB_FEATURE_HUB_C_LOCALPOWER:
                break;
            case HUB_FEATURE_HUB_C_OVERCURRENT:
                break;
            default:
                return -USB_ERR_NOTSUPP;
            }
            break;
        case HUB_REQUEST_SET_FEATURE:
            switch (setup->wValue) {
            case HUB_FEATURE_HUB_C_LOCALPOWER:
                break;
            case HUB_FEATURE_HUB_C_OVERCURRENT:
                break;
            default:
                return -USB_ERR_NOTSUPP;
            }
            break;
        case HUB_REQUEST_GET_DESCRIPTOR:
            break;
        case HUB_REQUEST_GET_STATUS:
            if (buf) {
                memset(buf, 0, 4);
            }
            break;
        default:
            break;
        }
    } else if (setup->bmRequestType & USB_REQUEST_RECIPIENT_OTHER) {
        switch (setup->bRequest) {
        case HUB_REQUEST_CLEAR_FEATURE:
            if (!port || port > nports) {
                USB_LOG_ERR("usbh_roothub_control: invalid port %u (max: %u, busid: %u)\n",
                            port, nports, bus->busid);
                return -USB_ERR_INVAL;
            }

            switch (setup->wValue) {
            case HUB_PORT_FEATURE_ENABLE:
                usb_aotg_hc.port &= ~USB_PORT_STAT_ENABLE;
                break;
            case HUB_PORT_FEATURE_SUSPEND:
            case HUB_PORT_FEATURE_C_SUSPEND:
                break;
            case HUB_PORT_FEATURE_POWER:
                if (!api->vbus_off) {
                    USB_LOG_ERR("usbh_roothub_control: api->vbus_off is NULL (busid: %u)\n", bus->busid);
                    return -EINVAL;
                }
                if (!api->dpdm_switch_device) {
                    USB_LOG_ERR("usbh_roothub_control: api->dpdm_switch_device is NULL (busid: %u)\n", bus->busid);
                    return -EINVAL;
                }
                api->vbus_off(usb_aotg_dev);
                api->dpdm_switch_device(usb_aotg_dev);
                usb_aotg_hc.port &= ~USB_PORT_STAT_POWER;
                break;
            case HUB_PORT_FEATURE_C_CONNECTION:
                g_atog_hcd[bus->hcd.hcd_id].port_csc = 0;
                break;
            case HUB_PORT_FEATURE_C_ENABLE:
                break;
            case HUB_PORT_FEATURE_C_OVER_CURREN:
                break;
            case HUB_PORT_FEATURE_C_RESET:
                break;
            default:
                return -USB_ERR_NOTSUPP;
            }
            break;
        case HUB_REQUEST_SET_FEATURE:
            if (!port || port > nports) {
                USB_LOG_ERR("usbh_roothub_control: invalid port %u (max: %u, busid: %u)\n",
                            port, nports, bus->busid);
                return -USB_ERR_INVAL;
            }

            switch (setup->wValue) {
            case HUB_PORT_FEATURE_SUSPEND:
                break;
            case HUB_PORT_FEATURE_POWER:
                if (!api->vbus_on) {
                    USB_LOG_ERR("usbh_roothub_control: api->vbus_on is NULL (busid: %u)\n", bus->busid);
                    return -EINVAL;
                }
                if (!api->dpdm_switch_host) {
                    USB_LOG_ERR("usbh_roothub_control: api->dpdm_switch_host is NULL (busid: %u)\n", bus->busid);
                    return -EINVAL;
                }
                api->vbus_on(usb_aotg_dev);
                api->dpdm_switch_host(usb_aotg_dev);
                usb_aotg_hc.port |= USB_PORT_STAT_POWER;
                break;
            case HUB_PORT_FEATURE_RESET:
                usb_aotg_hc.port &=
                    ~(USB_PORT_STAT_ENABLE | USB_PORT_STAT_LOW_SPEED | USB_PORT_STAT_HIGH_SPEED);

                usb_aotg_hc.port |= USB_PORT_STAT_RESET;
                if (bus->hcd.reg_base == 0) {
                    USB_LOG_ERR("usbh_roothub_control: bus->hcd.reg_base is NULL (busid: %u)\n", bus->busid);
                    return -EINVAL;
                }
                usb_set_bit8(bus->hcd.reg_base, HCPORTCTRL, PORTRST);
                break;

            default:
                return -USB_ERR_NOTSUPP;
            }
            break;
        case HUB_REQUEST_GET_STATUS:
            if (!port || port > nports) {
                USB_LOG_ERR("usbh_roothub_control: invalid port %u (max: %u, busid: %u)\n",
                            port, nports, bus->busid);
                return -USB_ERR_INVAL;
            }
            status = 0;

            if (!(usb_aotg_hc.port & USB_PORT_STAT_ENABLE)) {
                usbh_aotg_handle_reset(bus->busid);
                USB_LOG_ERR("usbh_aotg_handle_reset (busid: %u)\n", bus->busid);
            }

            if (g_atog_hcd[bus->hcd.hcd_id].port_csc) {
                status |= (1 << HUB_PORT_FEATURE_C_CONNECTION);
            }

            if (usb_aotg_hc.port & USB_PORT_STAT_CONNECTION) {
                status |= (1 << HUB_PORT_FEATURE_CONNECTION);
            }

            if (usb_aotg_hc.port & USB_PORT_STAT_OVERCURRENT) {
                status |= (1 << HUB_PORT_FEATURE_OVERCURRENT);
            }
            if (usb_aotg_hc.port & USB_PORT_STAT_RESET) {
                status |= (1 << HUB_PORT_FEATURE_RESET);
            }
            if (usb_aotg_hc.port & USB_PORT_STAT_POWER) {
                status |= (1 << HUB_PORT_FEATURE_POWER);
            }

            if (usb_aotg_hc.port & USB_PORT_STAT_ENABLE) {
                status |= (1 << HUB_PORT_FEATURE_ENABLE);
            }

            if (buf) {
                memcpy(buf, &status, 4);
            }
            break;
        default:
            break;
        }
    }

    return 0;
}

int usbh_submit_urb(struct usbh_urb *urb)
{
    struct atog_chan *chan;
    struct usbh_bus *bus;
    size_t flags;
    int chidx;

    chan = (struct atog_chan *)urb->hcpriv;
    int ret;

    bus = urb->hport->bus;

    if (!urb->hport->connected || !usb_aotg_hc.attached) {
        return -USB_ERR_NOTCONN;
    }

    if (urb->errorcode == -USB_ERR_BUSY) {
        return -USB_ERR_BUSY;
    }

    chidx = usbh_atog_chan_alloc(bus);

    if (chidx == -1) {
        return -USB_ERR_NOMEM;
    }

    flags = usb_osal_enter_critical_section();

    chan = &g_atog_hcd[bus->hcd.hcd_id].chan_pool[chidx];
    chan->chidx = chidx;
    chan->urb = urb;

    urb->hcpriv = chan;
    urb->errorcode = -USB_ERR_BUSY;
    urb->actual_length = 0;

    usb_osal_leave_critical_section(flags);

    switch (USB_GET_ENDPOINT_TYPE(urb->ep->bmAttributes)) {
        case USB_ENDPOINT_TYPE_CONTROL:
        case USB_ENDPOINT_TYPE_BULK:
            ret = usbh_aotg_submit_urb(urb);
            break;

        case USB_ENDPOINT_TYPE_INTERRUPT:
            ret = usbh_aotg_submit_urb(urb);
            urb->errorcode = 0;
            usbh_atog_chan_free(chan);
            break;

        case USB_ENDPOINT_TYPE_ISOCHRONOUS:
            chan->iso_frame_idx = 0;
            urb->transfer_buffer_length = urb->iso_packet[chan->iso_frame_idx].transfer_buffer_length;
            urb->transfer_buffer = urb->iso_packet[chan->iso_frame_idx].transfer_buffer;
            ret = usbh_aotg_submit_urb(urb);
            break;
        default:
            break;
    }

    if (ret) {
        usbh_kill_urb(urb);
        return ret;
    }

    if (urb->timeout > 0) {
        /* Semaphore will be released by the transfer completion callback */
        ret = usb_osal_sem_take(chan->waitsem, urb->timeout);

        if (urb->setup->bRequest == USB_REQUEST_SET_ADDRESS) {
            usb_write8(bus->hcd.reg_base, FNADDR, urb->setup->wValue);
        }

        if (ret == -EAGAIN) {
            usbh_kill_urb(urb);
        } else {
            urb->timeout = 0;
            ret = urb->errorcode;
            /* we can free chan when waitsem is done */
            usbh_atog_chan_free(chan);
        }
    }

    return ret;
}

int usbh_kill_urb(struct usbh_urb *urb)
{
    struct atog_chan *chan;
    struct usbh_bus *bus;
    size_t flags;

    if (!urb || !urb->hcpriv || !urb->hport->bus) {
        return -USB_ERR_INVAL;
    }

    bus = urb->hport->bus;

    flags = usb_osal_enter_critical_section();

    chan = (struct atog_chan *)urb->hcpriv;

    usbh_aotg_cancel_urb(urb);

    chan->urb = NULL;
    urb->hcpriv = NULL;
    urb->errorcode = -USB_ERR_SHUTDOWN;

    if (urb->timeout) {
        usb_osal_sem_give(chan->waitsem);
    } else {
        usbh_atog_chan_free(chan);
    }

    usb_osal_leave_critical_section(flags);

    return 0;
}

#ifdef CONFIG_PM_DEVICE

static int usbh_aotg_pm_control(const struct device *dev, enum pm_device_action action)
{
    uint8_t busid_num = usb_get_host_busid_num();

    for (uint8_t busid = 0; busid <= busid_num; busid++) {
        struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
        const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;
        struct usbh_bus *bus;
        bus = &g_usbhost_bus[busid];

        switch (action) {
        case PM_DEVICE_ACTION_RESUME:
            USB_LOG_DBG("usbh_aotg: PM_DEVICE_ACTION_RESUME\n");

            /* Wake up the hub thread to process the clearing message */
            usbh_aotg_wakeup_event_thread(busid);

            api->vbus_on(usb_aotg_dev);
            api->dpdm_switch_host(usb_aotg_dev);

            /* Enable the close clock again */
            usbh_aotg_phy_enter_a_wait_bcon(busid);
            usbh_aotg_enable(busid);
            break;

        case PM_DEVICE_ACTION_SUSPEND:
            USB_LOG_DBG("usbh_aotg: PM_DEVICE_ACTION_SUSPEND\n");

            /* Clear all registered usb information */
            if (usb_aotg_hc.attached) {
                usbh_aotg_handle_plug_out(busid);
            }
            g_atog_hcd[bus->hcd.hcd_id].port_connect_status = STATUS_IDLE;
            api->pincfg_sleep(usb_aotg_dev);
            api->vbus_off(usb_aotg_dev);
            api->dpdm_switch_device(usb_aotg_dev);
            break;

        default:
            break;
        }
    }
    return 0;
}

PM_DEVICE_DEFINE(usbh_aotg, usbh_aotg_pm_control);
DEVICE_DEFINE(usbh_aotg, "USB", NULL, PM_DEVICE_GET(usbh_aotg), NULL, NULL, POST_KERNEL, 35, NULL);

#endif
