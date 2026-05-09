/*
 * Copyright (c) 2024 Actions Corporation.
 * Author:  weiguopai<weiguopai@actions-semi.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions USB OTG controller driver
 *
 * Actions USB OTG controller driver. The driver implements
 * the low level control routines to deal directly with the hardware.
 */
#include <drivers/usb/usb_aotg_dc.h>
#include <drivers/usb/usb_hotplug.h>
#include "drivers/usb/usb_dma.h"
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <drivers/dma_acts.h>
#include "drivers/clock_control.h"

#include "usbd_core.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(usb_aotg_dc, LOG_LEVEL_INF);

/* Driver state */
struct usb_udc {
    volatile uint8_t dev_addr;
    __attribute__((aligned(32))) struct usb_setup_packet setup;
    struct usb_dc_ep_state in_ep[USB_AOTG_IN_EP_NUM];   /*!< IN endpoint parameters*/
    struct usb_dc_ep_state out_ep[USB_AOTG_OUT_EP_NUM]; /*!< OUT endpoint parameters */
    uint8_t attached;
    uint8_t speed;
} g_usb_udc;

static volatile uint8_t usb_ep0_state = USB_EP0_STATE_SETUP;

#ifdef CONFIG_USB_AOTG_DC_DMA
#define USB_EP_OUT_DMA_CAP(ep_idx) (ep_idx == USB_AOTG_OUT_EP_2)
#define USB_EP_IN_DMA_CAP(ep_idx)  (ep_idx == USB_AOTG_IN_EP_1)
#else
#define USB_EP_OUT_DMA_CAP(ep) (false)
#define USB_EP_IN_DMA_CAP(ep)  (false)
#endif

#ifdef CONFIG_USB_AOTG_DC_DMA
struct usb_aotg_dma_prv {
    struct device *dma_dev;
    int epin_dma;
    int epout_dma;

    struct dma_config epin_dma_config;
    struct dma_config epout_dma_config;
    struct dma_block_config epin_dma_block;
    struct dma_block_config epout_dma_block;
};

#define DMA_WRITE_TIMEOUT_CNT   30000
#define DMA_WRITE_REPEAT_NUM_MAX    127

static struct usb_aotg_dma_prv usb_aotg_dma;

static inline void usbd_aotg_dma_reset(uint8_t busid);
static inline void usbd_aotg_epin_dma_reset(uint8_t busid);
static inline void usbd_aotg_epout_dma_reset(uint8_t busid);

#endif

__WEAK void usb_dc_low_level_init(void)
{
}

__WEAK void usb_dc_low_level_deinit(void)
{
}

static inline int usbd_aotg_ep0_write_fifo(uint8_t busid, const uint8_t *data, uint32_t data_len);
static inline int usbd_aotg_ep_write_fifo(uint8_t busid, uint8_t ep, const uint8_t *const data,
                                          uint32_t data_len);

static void usbd_aotg_prep_rx(uint8_t busid, uint8_t ep_idx);

/* Enable soft disconnect */
void usbd_aotg_connect(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_clear_bit8(base, DC_USBCS, DC_USBCS_DISCONN);
}

/* Disable soft disconnect */
void usbd_aotg_disconnect(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_set_bit8(base, DC_USBCS, DC_USBCS_DISCONN);
}

/*
 * Switch FIFO clock to make sure it is available for AOTG
 */
int usbd_aotg_fifo_clk_enable(uint8_t busid)
{
    uint8_t ram_clk_en = usb_get_config_value(busid, USB_DEVICE, AOTG_RAM_CLK_EN);
    uint8_t ram_clk_src = usb_get_config_value(busid, USB_DEVICE, AOTG_RAM_CLK_SRC);

    usb_set_bit32(USBD_MEM_CLK_EN, ram_clk_en);
    usb_set_bit32(USBD_MEM_CLK_SRC, ram_clk_src);

    return 0;
}

int usbd_aotg_fifo_clk_disable(uint8_t busid)
{
    uint8_t ram_clk_en = usb_get_config_value(busid, USB_DEVICE, AOTG_RAM_CLK_EN);
    uint8_t ram_clk_src = usb_get_config_value(busid, USB_DEVICE, AOTG_RAM_CLK_SRC);

    usb_clear_bit32(USBD_MEM_CLK_EN, ram_clk_en);
    usb_clear_bit32(USBD_MEM_CLK_SRC, ram_clk_src);

    return 0;
}

void usbd_aotg_force_fs(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_set_bit8(base, DC_BKDOOR, DC_HS_DISABLE);
}

int usbd_aotg_hardware_init(uint8_t busid)
{
    // uint8_t clk_id = CLOCKSRC_ID_SPLL48M;
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    struct device *dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    const struct usb_config *config = usb_aotg_dev->config;
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;

    if (!dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return -1;
    }

    k_usleep(100);
    // clock_control_on(dev, &clk_id);
    k_usleep(100);

    acts_reset_peripheral(config->reset_id + 1);
    acts_reset_peripheral(config->reset_id);

    acts_clock_peripheral_enable(config->clock_id + 1);
    acts_clock_peripheral_enable(config->clock_id);

    /* enable uram */
    usbd_aotg_fifo_clk_enable(busid);

    /* Connect pins to the peripheral */
    api->pincfg_default(usb_aotg_dev);

    IO_OR(DC_MRCR0, (3 << 14) | (1 << 0));

    //	printk("AVDDLDO_CTL:0x%x\n", usb_read32(AVDDLDO_CTL));
    //	printk("CMU_DEVCLKEN0:0x%x\n", usb_read32(CMU_DEVCLKEN0));
    //	printk("DC_MRCR0:0x%x\n", usb_read32(DC_MRCR0));
    //	printk("SPLL_CTL:0x%x\n", usb_read32(SPLL_CTL));
    return 0;
}

int usbd_aotg_hardware_deinit(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    struct device *dev = NULL;
    const struct usb_config *config = NULL;

    usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbd_aotg_hardware_deinit: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("usbd_aotg_hardware_deinit: usb_aotg_dev->config is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!config->irq_disable_func) {
        USB_LOG_ERR("usbd_aotg_hardware_deinit: config->irq_disable_func is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }
    if (config->clock_id > UINT32_MAX - 1) {
        USB_LOG_ERR("usbd_aotg_hardware_deinit: invalid config->clock_id: %u (busid: %u)\n", config->clock_id, busid);
        return -EINVAL;
    }

    dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    if (!dev) {
        USB_LOG_ERR("usbd_aotg_hardware_deinit: cannot find Clock control Device (CMU) (busid: %u)\n", busid);
        return -ENODEV;
    }

    config->irq_disable_func();

    usbd_aotg_disconnect(busid);

    usb_dc_reset(busid);

    acts_clock_peripheral_disable(config->clock_id + 1);
    acts_clock_peripheral_disable(config->clock_id);

    usbd_aotg_fifo_clk_disable(busid);

    USB_LOG_DBG("usbd_clock_control_off (busid: %u)\n", busid);
    // clock_control_off(dev, &clk_id);

    return 0;
}

/*
 * Reset USB controller
 */
int usb_dc_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t reset_id = usb_get_config_value(busid, USB_DEVICE, AOTG_RESET_ID);

    acts_reset_peripheral(reset_id);

    /* Wait for USB controller until reset done */
    while (usb_read8(base, DC_LINESTATUS) & BIT(DC_OTGRESET)) {
        ;
    }

    return 0;
}

static inline void usbd_aotg_handle_otg(uint8_t busid)
{
    uint8_t tmp;
    uint8_t state;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear OTG IRQ(s) */
    tmp = usb_read8(base, DC_OTGIEN) & usb_read8(base, DC_OTGIRQ);
    usb_write8(base, DC_OTGIRQ, tmp);

    state = usb_read8(base, DC_OTGSTATE);

    /* If AOTG enters b_peripheral state, enable Core interrupts */
    if (state == DC_OTG_B_PERIPHERAL) {
#ifndef CONFIG_USB_AOTG_DC_FS
        usb_set_bit8(base, DC_USBIEN, DC_USBIEN_HS);
#endif
        usb_set_bit8(base, DC_USBIEN, DC_USBIEN_RESET);
        usb_set_bit8(base, DC_USBIEN, DC_USBIEN_SETUP);
    }

    USB_LOG_DBG("State: 0x%x, irq: 0x%x\n", state, tmp);
    USB_LOG_DBG("USBIEN: 0x%x", usb_read8(base, DC_USBIEN));
}

static inline void usbd_aotg_handle_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB Reset IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_RESET));

    usb_ep0_state = USB_EP0_STATE_SETUP;

    /* Clear USB SOF IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SOF));
    /* Enable USB SOF IRQ */
    usb_set_bit8(base, DC_USBIEN, DC_USBIEN_SOF);

    USB_LOG_DBG("");

#ifdef CONFIG_USB_AOTG_DC_DMA
    usbd_aotg_dma_reset(busid);
#endif

    /* to upper layer */
    usbd_event_reset_handler(0);
}

static inline void usbd_aotg_handle_suspend(uint8_t busid, uint8_t usbeien)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    USB_LOG_DBG("usbd_aotg_handle_suspend\n");
    /* Clear Suspend IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SUSPEND));

    /* Clear Resume IRQ */
    usb_write8(base, DC_USBEIRQ, BIT(DC_USBEIRQ_RESUME) | usbeien);

    /* Enable Resume IEN */
    usb_write8(base, DC_USBEIEN, BIT(DC_USBEIEN_RESUME) | usbeien);

    /* to upper layer */
    usbd_event_suspend_handler(busid);
}

static inline void usbd_aotg_handle_resume(uint8_t busid, uint8_t usbeien)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    USB_LOG_DBG("usbd_aotg_handle_resume\n");
    /* Clear Resume IRQ */
    usb_write8(base, DC_USBEIRQ, BIT(DC_USBEIRQ_RESUME) | usbeien);

    /* Disable Resume IEN */
	usb_write8(base, DC_USBEIEN, (~BIT(DC_USBEIEN_RESUME)) & usbeien);

    /* to upper layer */
    usbd_event_resume_handler(busid);
}

static inline void usbd_aotg_handle_sof(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB SOF IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SOF));
    /* Disable USB SOF IRQ */
    usb_clear_bit8(base, DC_USBIEN, DC_USBIEN_SOF);

    /* Enable Suspend */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SUSPEND));

    usb_set_bit8(base, DC_USBIEN, DC_USBIEN_SUSPEND);
    if (g_usb_udc.speed == USB_SPEED_UNKNOWN) {
        g_usb_udc.speed = USB_SPEED_FULL;
    }
}

/*
 * Handle SETUP packet
 */
static inline void usbd_aotg_handle_setup(uint8_t busid)
{
    uint32_t addr = DC_SETUP_FIFO;
    uint8_t i;
    uint8_t setup_pkg[8];
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear SETUP IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SETUP));

    /* Fetch setup packet */
    for (i = 0; i < sizeof(struct usb_setup_packet); i++, addr++) {
        setup_pkg[i] = usb_read8(base, addr);
    }

    memcpy(&g_usb_udc.setup, setup_pkg, sizeof(struct usb_setup_packet));

    g_usb_udc.setup.wValue = sys_le16_to_cpu(g_usb_udc.setup.wValue);
    g_usb_udc.setup.wIndex = sys_le16_to_cpu(g_usb_udc.setup.wIndex);
    g_usb_udc.setup.wLength = sys_le16_to_cpu(g_usb_udc.setup.wLength);
    //	printk("setup: ");
    //	printk("%02x ", g_usb_udc.setup.bmRequestType);
    //	printk("%02x ", g_usb_udc.setup.bRequest);
    //	printk("%04x ", g_usb_udc.setup.wValue);
    //	printk("%04x ", g_usb_udc.setup.wIndex);
    //	printk("%04x ", g_usb_udc.setup.wLength);
    //	printk("\n");

    usb_ep0_state = USB_EP0_STATE_SETUP;
    usbd_event_ep0_setup_complete_handler(0, (uint8_t *)&g_usb_udc.setup);

    if (g_usb_udc.setup.wLength && ((g_usb_udc.setup.bmRequestType & 0x80) == 0x00)) {
        usbd_aotg_prep_rx(busid, 0);
    }
}

static inline int usbd_aotg_epout_alloc_fifo_specific(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    switch (ep_idx) {
    case USB_AOTG_OUT_EP_1:
        usb_write32(base, DC_EP1OUT_STADDR, DC_EP1OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_2:
        usb_write32(base, DC_EP2OUT_STADDR, DC_EP2OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_3:
        usb_write32(base, DC_EP3OUT_STADDR, DC_EP3OUT_FIFO_START);
        break;
    case USB_AOTG_OUT_EP_4:
        usb_write32(base, DC_EP4OUT_STADDR, DC_EP4OUT_FIFO_START);
        break;
    default:
        return -EINVAL;
    }

    return 0;
}

static inline int usbd_aotg_epin_alloc_fifo_specific(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    switch (ep_idx) {
    case USB_AOTG_IN_EP_1:
        usb_write32(base, DC_EP1IN_STADDR, DC_EP1IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_2:
        usb_write32(base, DC_EP2IN_STADDR, DC_EP2IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_3:
        usb_write32(base, DC_EP3IN_STADDR, DC_EP3IN_FIFO_START);
        break;
    case USB_AOTG_IN_EP_4:
        usb_write32(base, DC_EP4IN_STADDR, DC_EP4IN_FIFO_START);
        break;
    default:
        return -EINVAL;
    }

    return 0;
}

#ifndef CONFIG_USB_AOTG_DC_FS
static inline void usbd_aotg_handle_hs(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB high-speed IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_HS));
    g_usb_udc.speed = USB_SPEED_HIGH;
}
#endif

/*
 * Read data from EP FIFO
 *
 * @return  Actual length
 */
static inline int usbd_aotg_ep_read_fifo(uint8_t busid, uint8_t ep, uint8_t *data,
                                         uint32_t data_len)
{
    uint32_t i;
    uint32_t len;
    uint8_t left;
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    uint32_t addr = DC_FIFOxDAT(ep_idx);
    uint8_t *buf = (uint8_t *)data;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Check Busy */
    if (usb_read8(base, DC_OUTxCS(ep_idx)) & BIT(DC_EPCS_BUSY)) {
        USB_LOG_ERR("EP 0x%x still busy", ep);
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

/*
 * Data stage: read data from EP0 FIFO
 *
 * @return  Actual length
 */
static inline int usbd_aotg_ep0_read_fifo(uint8_t busid, uint8_t *data, uint32_t data_len)
{
    uint32_t i;
    uint8_t j;
    uint8_t len;
    uint32_t addr = DC_EP0OUT_FIFO;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Check Busy */
    if (usb_read8(base, DC_EP0CS) & BIT(DC_EP0CS_OUTBUSY)) {
        USB_LOG_ERR("ep0 out still busy");
        return -EBUSY;
    }

    /* Get Actual length */
    len = usb_read8(base, DC_OUT0BC);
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
 * Status stage
 */
static inline void usbd_aotg_handle_status(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_set_bit8(base, DC_EP0CS, DC_EP0CS_NAK);
}

/*
 * Handle EPxIN data
 */
static inline void usbd_aotg_handle_epin(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint16_t write_count;

    /* Clear EPxIN IRQ */
    usb_write8(base, DC_INIRQ, BIT(ep_idx));

    /* Write multiple package */
    if (g_usb_udc.in_ep[ep_idx].xfer_len > g_usb_udc.in_ep[ep_idx].ep_mps) {
        g_usb_udc.in_ep[ep_idx].xfer_buf += g_usb_udc.in_ep[ep_idx].ep_mps;
        g_usb_udc.in_ep[ep_idx].actual_xfer_len += g_usb_udc.in_ep[ep_idx].ep_mps;
        g_usb_udc.in_ep[ep_idx].xfer_len -= g_usb_udc.in_ep[ep_idx].ep_mps;
    } else {
        /* xfer_len is the initial length, if it is less than the maximum packet size of the
         * endpoint, it will only be written once.
         */
        g_usb_udc.in_ep[ep_idx].xfer_buf += g_usb_udc.in_ep[ep_idx].xfer_len;
        g_usb_udc.in_ep[ep_idx].actual_xfer_len += g_usb_udc.in_ep[ep_idx].xfer_len;
        g_usb_udc.in_ep[ep_idx].xfer_len = 0;
    }

    /* process the last package */
    if (g_usb_udc.in_ep[ep_idx].xfer_len == 0) {
        //		LOG_INF("write the last pkg, total transfer:%d\n",
        //g_usb_udc.in_ep[ep_idx].actual_xfer_len);
        usbd_event_ep_in_complete_handler(0, ep_idx | 0x80,
                                          g_usb_udc.in_ep[ep_idx].actual_xfer_len);

        if (ep_idx == 0) {
            /* Case 1: Setup, In Data, Out Status */
            usbd_aotg_handle_status(busid);
            usb_ep0_state = USB_EP0_STATE_OUT_STATUS;
        }
    } else { /* Write multiple package */
             //		LOG_INF("g_usb_udc.in_ep[%d].xfer_len:%d\n", ep_idx,
             //g_usb_udc.in_ep[ep_idx].xfer_len);
        write_count = MIN(g_usb_udc.in_ep[ep_idx].xfer_len, g_usb_udc.in_ep[ep_idx].ep_mps);

        if (ep_idx == 0) {
            usbd_aotg_ep0_write_fifo(busid, g_usb_udc.in_ep[ep_idx].xfer_buf, write_count);
        } else {
            usbd_aotg_ep_write_fifo(busid, 0x80 | ep_idx, g_usb_udc.in_ep[ep_idx].xfer_buf,
                                    write_count);
        }
    }
}

static inline void usbd_aotg_handle_out_token_internal(uint8_t busid, uint8_t ep_idx)
{
    USB_LOG_DBG("usb_ep0_state:%d", usb_ep0_state);
    if (ep_idx == USB_AOTG_OUT_EP_0) {
        /*
         * We may get one or more OUT token(s) even though
         * we have set ACK bit already, filter the case!
         */
        if (usb_ep0_state == USB_EP0_STATE_OUT_STATUS) {
            return;
        }

        if (usb_ep0_state == USB_EP0_STATE_OUT_DATA) {
            return;
        }

        /*
         * Case 1: Setup, In Data, Out Status
         *
         * Status stage: no need to check busy
         */
        if (usb_ep0_state == USB_EP0_STATE_IN_DATA) {
            usbd_aotg_handle_status(busid);
            usb_ep0_state = USB_EP0_STATE_OUT_STATUS;
            return;
        }
    }

    /* Do nothing */
    return;
}

/*
 * Handle EPxOUT Token
 */
static inline void usbd_aotg_handle_out_token(uint8_t busid)
{
    // printk("usbd_aotg_handle_out_token\n");
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_msk, i;

    /* Get endpoint mask */
    ep_msk = (usb_read8(base, DC_OUT_TOKIRQ) & usb_read8(base, DC_OUT_TOKIEN));

    /* NOTE: There may be more than one out token irqs simutaneously */
    for (i = 0; i < DC_EPOUT_TOKEN_NUM; i++) {
        if (ep_msk & BIT(i)) {
            /* Clear IRQ */
            usb_write8(base, DC_OUT_TOKIRQ, BIT(i));
            usbd_aotg_handle_out_token_internal(busid, i);
        }
    }
}

static void usbd_aotg_prep_rx(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Set busy */
    if (!ep_idx) {
        usb_write8(base, DC_OUT0BC, 0x0);
    } else {
        if (!(usb_read8(base, DC_OUTXCS(ep_idx)) & BIT(DC_EPCS_BUSY))) {
            usb_set_bit8(base, DC_OUTXCS(ep_idx), DC_EPCS_BUSY);
        }
    }
}

/*
 * Handle EPxOUT data
 */
static inline void usbd_aotg_handle_epout(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep = USB_EP_GET_ADDR(ep_idx, USB_EP_DIR_OUT);
    uint16_t read_count;

    /* Clear EPxOUT IRQ */
    usb_write8(base, DC_OUTIRQ, BIT(ep_idx));

    /* Get Actual Length */
    if (!ep_idx) {
        /* Check phase before checking byte counter */
        if (usb_ep0_state == USB_EP0_STATE_OUT_STATUS) {
            return;
        }

        /*
         * EP0OUT data irq may come before EPxOUT token irq in
         * out-status phase, filter it otherwise it will be disturbed.
         * It may come even in in-data phase, can't explain!
         *
         * Keep it (only for record), we will check setup packet!
         */
        if (usb_ep0_state == USB_EP0_STATE_IN_DATA) {
            return;
        }

        /* Filter by direction and length of setup packet */
        if (USB_EP_DIR_IS_IN(g_usb_udc.setup.bmRequestType)) {
            return;
        } else if (g_usb_udc.setup.wLength == 0) {
            return;
        }

        /* NOTICE: OUT0BC will be set in setup phase and data phase */
        read_count = usb_read8(base, DC_OUT0BC);
        if (read_count == 0) {
            return;
        }
        usb_ep0_state = USB_EP0_STATE_OUT_DATA;

        USB_LOG_DBG("ep_idx:%d read_count:%d", ep_idx, read_count);
        if (g_usb_udc.out_ep[ep_idx].xfer_buf) {
            usbd_aotg_ep0_read_fifo(busid, g_usb_udc.out_ep[ep_idx].xfer_buf, read_count);
            usbd_aotg_prep_rx(busid, ep_idx);

            g_usb_udc.out_ep[ep_idx].xfer_buf += read_count;
            g_usb_udc.out_ep[ep_idx].actual_xfer_len += read_count;
            g_usb_udc.out_ep[ep_idx].xfer_len -= read_count;

            //				LOG_INF("xfer_len:%d", g_usb_udc.out_ep[ep_idx].xfer_len);
            //				LOG_INF("actual_xfer_len:%d",
            //g_usb_udc.out_ep[ep_idx].actual_xfer_len);
            if ((read_count < g_usb_udc.out_ep[ep_idx].ep_mps) ||
                (g_usb_udc.out_ep[ep_idx].xfer_len == 0)) {
                usbd_event_ep_out_complete_handler(0, ep, g_usb_udc.out_ep[ep_idx].actual_xfer_len);
            }
        }
    } else {
        read_count = usb_read16(base, DC_OUTxBC(ep_idx));
        if (read_count == 0) {
            USB_LOG_ERR("ep 0x%x recv zero-length packet", ep);
        }

        USB_LOG_DBG("ep_idx:%d read_count:%d", ep_idx, read_count);

        if (g_usb_udc.out_ep[ep_idx].xfer_buf) {
            usbd_aotg_ep_read_fifo(busid, ep, g_usb_udc.out_ep[ep_idx].xfer_buf, read_count);
            usbd_aotg_prep_rx(busid, ep_idx);

            g_usb_udc.out_ep[ep_idx].xfer_buf += read_count;
            g_usb_udc.out_ep[ep_idx].actual_xfer_len += read_count;
            g_usb_udc.out_ep[ep_idx].xfer_len -= read_count;
            if ((read_count < g_usb_udc.out_ep[ep_idx].ep_mps) ||
                (g_usb_udc.out_ep[ep_idx].xfer_len == 0)) {
                /* Disable endpoint interrupt */
                usb_clear_bit8(base, DC_OUTIEN, ep_idx);
                usbd_event_ep_out_complete_handler(0, ep, g_usb_udc.out_ep[ep_idx].actual_xfer_len);
            } else {
                ;
            }
        }
    }
}

static inline bool usbd_aotg_ep_addr_valid(uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (USB_EP_DIR_IS_OUT(ep) && (ep_idx < USB_AOTG_OUT_EP_NUM)) {
        return true;
    } else if (USB_EP_DIR_IS_IN(ep) && (ep_idx < USB_AOTG_IN_EP_NUM)) {
        return true;
    } else {
        ;
    }

    return false;
}

void usbd_aotg_isr_dispatch(uint8_t busid, uint8_t vector)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t usbeien = usb_read8(base, DC_USBEIEN) & DC_USBEIEN_MASK;

    /* USB Resume */
    if (vector == DC_UIV_RESUME) {
        usbd_aotg_handle_resume(busid, usbeien);
        return;
    }

    /*
     * Make sure external IRQ has been cleared right!
     *
     * TODO: If two or more IRQs are pending simultaneously,
     * EIRQ will be pending immediately after cleared or not?
     */
    while (usb_read8(base, DC_USBEIRQ) & BIT(DC_USBEIRQ_EXTERN)) {
        usb_write8(base, DC_USBEIRQ, BIT(DC_USBEIRQ_EXTERN) | usbeien);
    }

    USB_LOG_DBG("dc-vector: 0x%x", vector);
    switch (vector) {
    /* OTG */
    case DC_UIV_OTGIRQ:
        usbd_aotg_handle_otg(busid);
        break;

    /* USB Reset */
    case DC_UIV_USBRST:
        usbd_aotg_handle_reset(busid);
        break;

#ifndef CONFIG_USB_AOTG_DC_FS
    /* High-speed */
    case DC_UIV_HSPEED:
        usbd_aotg_handle_hs(busid);
        break;
#endif

    /* SOF */
    case DC_UIV_SOF:
        usbd_aotg_handle_sof(busid);
        break;

    /* USB Suspend */
    case DC_UIV_SUSPEND:
        usbd_aotg_handle_suspend(busid, usbeien);
        break;

    /* SETUP */
    case DC_UIV_SUDAV:
        usbd_aotg_handle_setup(busid);
        break;

    /* EPxOUT */
    case DC_UIV_EP0OUT:
    case DC_UIV_EP1OUT:
    case DC_UIV_EP2OUT:
    case DC_UIV_EP3OUT:
    case DC_UIV_EP4OUT:
    case DC_UIV_EP5OUT:
    case DC_UIV_EP6OUT:
        usbd_aotg_handle_epout(busid, DC_UIV_EPOUT_VEC2ADDR(vector));
        break;

    /* EPxIN */
    case DC_UIV_EP0IN:
    case DC_UIV_EP1IN:
    case DC_UIV_EP2IN:
    case DC_UIV_EP3IN:
    case DC_UIV_EP4IN:
    case DC_UIV_EP5IN:
    case DC_UIV_EP6IN:
        usbd_aotg_handle_epin(busid, DC_UIV_EPIN_VEC2ADDR(vector));
        break;

    /* EPxIN empty */
    case DC_UIV_HCOUTEMPTY:
        break;

    /*
     * Using OUT Token for EP0OUT data transfer for assistance.
     *
     * AOTG handles in/out status by software (handle_status()),
     * which means it depends on USB core totally. But USB core
     * thinks that controller should take care of out status by
     * itself (excluding int status phase). That means EP0 Data
     * IRQ will never be pending until handle_status() called!
     */
    case DC_UIV_OUTTOKEN:
        usbd_aotg_handle_out_token(busid);
        break;

    case DC_UIV_INTOKEN:
        // aotg_dc_handle_in_token();
        break;

    /* Short Packet */
    case DC_UIV_EPOUTSHTPKT:
        // aotg_dc_handle_short_packet();
        break;

    default:
        break;
    }
}

/*
 * Dump aotg registers
 */
void usbd_aotg_reg_dump(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    USB_LOG_INFO("USB DC registers:");

    USB_LOG_INFO("IDVBUSCTRL: 0x%x", usb_read8(base, DC_IDVBUSCTRL));
    USB_LOG_INFO("DPDMCTRL: 0x%x", usb_read8(base, DC_DPDMCTRL));
    USB_LOG_INFO("LINESTATUS: 0x%x", usb_read8(base, DC_LINESTATUS));
    USB_LOG_INFO("USBIEN: 0x%x", usb_read8(base, DC_USBIEN));
    USB_LOG_INFO("OTGIEN: 0x%x", usb_read8(base, DC_OTGIEN));
    USB_LOG_INFO("USBEIEN: 0x%x", usb_read8(base, DC_USBEIEN));
    USB_LOG_INFO("USBIRQ: 0x%x", usb_read8(base, DC_USBIRQ));
    USB_LOG_INFO("OTGIRQ: 0x%x", usb_read8(base, DC_OTGIRQ));
    USB_LOG_INFO("USBEIRQ: 0x%x", usb_read8(base, DC_USBEIRQ));
    USB_LOG_INFO("OTGSTATE: 0x%x", usb_read8(base, DC_OTGSTATE));
}

/*
 * Prepare for the next OUT transaction
 *
 * There are two ways: write OUTxBC or set busy for EPxCS.
 * I don't know which one is better really, just keep it both.
 */
static inline void usbd_aotg_prepare_rx(uint8_t busid, uint8_t ep_idx)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Set busy */
    if (!ep_idx) {
#if 0
		usb_set_bit8(EP0CS, EP0CS_OUTBUSY);
#endif
        usb_write8(base, DC_OUT0BC, 0x0);
    } else {
#if 0
		usb_write8(OUTxCS(ep_idx), 0);
#endif
        if (!(usb_read8(base, DC_OUTxCS(ep_idx)) & BIT(DC_EPCS_BUSY))) {
            usb_set_bit8(base, DC_OUTxCS(ep_idx), DC_EPCS_BUSY);
        }
    }
}

int usbd_set_address(uint8_t busid, const uint8_t addr)
{
    return 0;
}

int usbd_set_remote_wakeup(uint8_t busid)
{
    return -1;
}

/*
 * Dump aotg endpoint registers
 */
static inline void usbd_aotg_ep_reg_dump(uint8_t busid, uint8_t ep)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    ARG_UNUSED(ep_idx);

    USB_LOG_INFO("USB DC EP 0x%x registers:", ep);

    if (USB_EP_DIR_IS_OUT(ep)) {
        USB_LOG_INFO("HCINCTRL: 0x%x", usb_read8(base, DC_HCINxCTRL(ep_idx)));
        USB_LOG_INFO("STADDR: 0x%x", usb_read32(base, DC_EPxOUT_STADDR(ep_idx)));
        USB_LOG_INFO("OUT_CTRL: 0x%x", usb_read8(base, DC_OUTxCTRL(ep_idx)));
        USB_LOG_INFO("OUT_MAXPKT: 0x%x", usb_read16(base, DC_OUTxMAXPKT(ep_idx)));
        USB_LOG_INFO("OUT_IEN: 0x%x", usb_read8(base, DC_OUTIEN));
        USB_LOG_INFO("OUT_CS: 0x%x", usb_read8(base, DC_OUTxCS(ep_idx)));
        USB_LOG_INFO("OUT_SHTPKT: 0x%x", usb_read8(base, DC_OUT_SHTPKT));
        USB_LOG_INFO("OUT_BC: 0x%x", usb_read16(base, DC_OUTxBC(ep_idx)));
        USB_LOG_INFO("OUT_IRQ: 0x%x", usb_read8(base, DC_OUTIRQ));
    } else {
        USB_LOG_INFO("HCOUTCTRL: 0x%x", usb_read8(base, DC_HCOUTxCTRL(ep_idx)));
        USB_LOG_INFO("STADDR: 0x%x", usb_read32(base, DC_EPxIN_STADDR(ep_idx)));
        USB_LOG_INFO("IN_CTRL: 0x%x", usb_read8(base, DC_INxCTRL(ep_idx)));
        USB_LOG_INFO("IN_MAXPKT: 0x%x", usb_read16(base, DC_INxMAXPKT(ep_idx)));
        USB_LOG_INFO("IN_IEN: 0x%x", usb_read8(base, DC_INIEN));
        USB_LOG_INFO("IN_CS: 0x%x", usb_read8(base, DC_INxCS(ep_idx)));
        USB_LOG_INFO("IN_IRQ: 0x%x", usb_read8(base, DC_INIRQ));
    }
}

/*
 * Max Packet Size Limit
 */
static inline int usbd_aotg_ep_set_max_packet(uint8_t busid, uint8_t ep, uint16_t ep_mps)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (USB_EP_DIR_IS_OUT(ep)) {
        usb_write16(base, DC_OUTxMAXPKT(ep_idx), ep_mps);
    } else {
        usb_write16(base, DC_INxMAXPKT(ep_idx), ep_mps);
    }

    return 0;
}

/*
 * Reset specific endpoint
 */
static inline int usbd_aotg_ep_reset(uint8_t busid, uint8_t aotg_ep, uint8_t type)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_idx = USB_EP_GET_IDX(aotg_ep);

    if (!ep_idx) {
        USB_LOG_DBG("Ep reset all endpoints");
    }

    /* Select specific endpoint */
    if (USB_EP_DIR_IS_OUT(aotg_ep)) {
        usb_write8(base, DC_EPRST, ep_idx);
    } else {
        usb_write8(base, DC_EPRST, ep_idx | BIT(DC_EPRST_IO_IN));
    }

    if (type == USB_AOTG_EP_FIFO_RESET) {
        usb_set_bit8(base, DC_EPRST, DC_EPRST_FIFORST);
    } else if (type == USB_AOTG_EP_TOGGLE_RESET) {
        usb_set_bit8(base, DC_EPRST, DC_EPRST_TOGRST);
    } else if (type == USB_AOTG_EP_RESET) {
        usb_set_bit8(base, DC_EPRST, DC_EPRST_FIFORST);
        usb_set_bit8(base, DC_EPRST, DC_EPRST_TOGRST);
    } else {
        USB_LOG_ERR("Ep reset type: %d", type);
        return -EINVAL;
    }

    return 0;
}

int usbd_aotg_ep_enable(uint8_t busid, const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    bool dir_out = USB_EP_DIR_IS_OUT(ep);
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    if (!g_usb_udc.attached || !usbd_aotg_ep_addr_valid(ep)) {
        USB_LOG_ERR("err!, return\n");
        return -EINVAL;
    }

    if (usbd_aotg_ep_reset(busid, ep, USB_AOTG_EP_RESET)) {
        return -EINVAL;
    }

    /* Enable EP interrupts */
    if (dir_out) {
        /* EP0 OUT uses OUT Token IRQ for assistance */
        if (!ep_idx) {
            usb_set_bit8(base, DC_OUT_TOKIEN, DC_EP0OUT_TOKEN);
        }
        if (!USB_EP_OUT_DMA_CAP(ep_idx)) {
            usb_set_bit8(base, DC_OUTIEN, ep_idx);
        }
    } else {
        if (!USB_EP_IN_DMA_CAP(ep_idx)) {
            usb_set_bit8(base, DC_INIEN, ep_idx);
        }
#if CONFIG_USB_AOTG_DC_DMA
        else if (usb_aotg_dma.epin_dma_config.complete_callback_en == 0) {
            usb_set_bit8(base, DC_INIEN, ep_idx);
        }
#endif

    }

    //	usbd_aotg_ep_reg_dump(busid, ep);

    /* Endpoint 0 */
    if (!ep_idx) {
        return 0;
    }

    if (dir_out) {
        /* Activate Ep */
        usb_set_bit8(base, DC_OUTxCTRL(ep_idx), DC_EPCTRL_VALID);
        /* Short Packet */
        /* usb_set_bit8(OUT_SHTPKT, ep_idx); */
    } else {
        usb_set_bit8(base, DC_INxCTRL(ep_idx), DC_EPCTRL_VALID);
    }

    /* Prepare EP for rx */
    if (dir_out) {
        usbd_aotg_prepare_rx(busid, ep_idx);
    }

    //	usbd_aotg_ep_reg_dump(busid, ep);

    return 0;
}

int usbd_aotg_ep_disable(uint8_t busid, const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    bool dir_out = USB_EP_DIR_IS_OUT(ep);
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    if (!g_usb_udc.attached || !usbd_aotg_ep_addr_valid(ep)) {
        USB_LOG_ERR("err!, return\n");
        return -EINVAL;
    }

    /* Disable EP interrupts */
    if (dir_out) {
        if (!ep_idx) {
            usb_clear_bit8(base, DC_OUT_TOKIEN, DC_EP0OUT_TOKEN);
        }
        usb_clear_bit8(base, DC_OUTIEN, ep_idx);
    } else {
        usb_clear_bit8(base, DC_INIEN, ep_idx);
    }

    /* Endpoint 0 */
    if (!ep_idx) {
        return 0;
    }

    /* De-activate Ep */
    if (dir_out) {
        usb_clear_bit8(base, DC_OUTxCTRL(ep_idx), DC_EPCTRL_VALID);
    } else {
        usb_clear_bit8(base, DC_INxCTRL(ep_idx), DC_EPCTRL_VALID);
    }

    return 0;
}

/*
 * Using single FIFO for every endpoint (except for ep0) by default
 */
static inline int usbd_aotg_ep_alloc_fifo(uint8_t busid, uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);

    if (!ep_idx) {
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            return -EINVAL;
        }

        return usbd_aotg_epout_alloc_fifo_specific(busid, ep_idx);
    }

    if (ep_idx >= USB_AOTG_IN_EP_NUM) {
        return -EINVAL;
    }

    return usbd_aotg_epin_alloc_fifo_specific(busid, ep_idx);
}

/*
 * Check if the MaxPacketSize of endpoint is valid
 */
static inline bool usbd_aotg_ep_mps_valid(uint16_t ep_mps, uint8_t ep_type)
{
    uint8_t usbd_speed = g_usb_udc.speed;

    switch (ep_type) {
    case USB_ENDPOINT_TYPE_CONTROL:
        return ep_mps <= USB_CTRL_EP_MPS;

    case USB_ENDPOINT_TYPE_BULK:
        if (usbd_speed == USB_SPEED_HIGH) {
            return ep_mps == USB_BULK_EP_MPS_HS;
        } else {
            return ep_mps <= USB_BULK_EP_MPS_FS;
        }

    case USB_ENDPOINT_TYPE_INTERRUPT:
        if (usbd_speed == USB_SPEED_HIGH) {
            return ep_mps <= USB_INTR_EP_MPS_HS;
        } else {
            return ep_mps <= USB_INTR_EP_MPS_FS;
        }

    case USB_ENDPOINT_TYPE_ISOCHRONOUS:
        if (usbd_speed == USB_SPEED_HIGH) {
            return ep_mps <= USB_ISO_EP_MPS_HS;
        } else {
            return ep_mps <= USB_ISO_EP_MPS_FS;
        }
    }

    return false;
}

/*
 * Initialize AOTG hardware endpoint.
 *
 * Set FIFO address, endpoint type, FIFO type, max packet size
 */
static inline int usbd_aotg_ep_set(uint8_t busid, uint8_t ep, uint16_t ep_mps, uint8_t ep_type)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    int ret;

    USB_LOG_INFO("Ep setup 0x%x, mps %d, type %d", ep, ep_mps, ep_type);

    /* Set FIFO address */
    ret = usbd_aotg_ep_alloc_fifo(busid, ep);
    if (ret) {
        return ret;
    }

    /* Set Max Packet */
    ret = usbd_aotg_ep_set_max_packet(busid, ep, ep_mps);
    if (ret) {
        return ret;
    }

    /* No need to set for endpoint 0 */
    if (!ep_idx) {
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(ep)) {
        usb_write8(base, DC_OUTxCTRL(ep_idx), (ep_type << 2) | USB_AOTG_FIFO_SINGLE);
        /* Set FIFOCTRL */
        if (USB_EP_OUT_DMA_CAP(ep_idx)) {
            usb_write8(base, DC_FIFOCTRL, ep_idx | BIT(DC_FIFOCTRL_AUTO));
        } else {
            usb_write8(base, DC_FIFOCTRL, ep_idx);
        }
    } else {
        usb_write8(base, DC_INxCTRL(ep_idx), (ep_type << 2) | USB_AOTG_FIFO_SINGLE);
        if (USB_EP_IN_DMA_CAP(ep_idx)) {
            usb_write8(base, DC_FIFOCTRL, ep_idx | BIT(DC_FIFOCTRL_IO_IN) | BIT(DC_FIFOCTRL_AUTO));
        } else {
            usb_write8(base, DC_FIFOCTRL, ep_idx | BIT(DC_FIFOCTRL_IO_IN));
        }
    }

    return 0;
}

uint8_t usbd_get_port_speed(uint8_t busid)
{
    return USB_SPEED_FULL;
}

int usbd_ep_open(uint8_t busid, const struct usb_endpoint_descriptor *ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep->bEndpointAddress);

    USB_LOG_INFO("usbd_ep_open, ep_idx:%d", ep_idx);

    /* config epx */
    if (ep_idx > (USB_AOTG_IN_EP_NUM - 1)) {
        USB_LOG_ERR("Ep addr %02x overflow\r\n", ep->bEndpointAddress);
        return -1;
    }

    if (USB_EP_DIR_IS_OUT(ep->bEndpointAddress)) {
        g_usb_udc.out_ep[ep_idx].ep_mps = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);
        g_usb_udc.out_ep[ep_idx].ep_type = USB_GET_ENDPOINT_TYPE(ep->bmAttributes);
        // config hardware
        usbd_aotg_ep_set(busid, ep->bEndpointAddress, g_usb_udc.out_ep[ep_idx].ep_mps,
                         g_usb_udc.out_ep[ep_idx].ep_type);
#if CONFIG_USB_AOTG_DC_DMA
        /**
         * DMA callback transfers data to USB FIFO, then application initiates next
         * transfer via ep_start_write. To prevent DMA from overwriting FIFO data prematurely,
         * we wait for the busy bit = 0 during dma_write.(controller has sent previous data).
         *
         * For ISO transfers, host may delay IN token significantly. In this case, waiting for
         * busy bit during dma_write may timeout and exit, causing errors as application won't retry.
         *
         * Solution:
         * ISO transfers send full packets per transaction. Instead of DMA callback, we use in_ep
         * completion intteupt.This ensures FIFO has been transmitted before notifying application
         * to send next packet.
         */
        if (USB_GET_ENDPOINT_TYPE(ep->bmAttributes) == USB_ENDPOINT_TYPE_ISOCHRONOUS &&
            USB_EP_IN_DMA_CAP(ep_idx)) {
            usb_aotg_dma.epin_dma_config.complete_callback_en = 0;
        }
#endif

    } else {
        g_usb_udc.in_ep[ep_idx].ep_mps = USB_GET_MAXPACKETSIZE(ep->wMaxPacketSize);
        g_usb_udc.in_ep[ep_idx].ep_type = USB_GET_ENDPOINT_TYPE(ep->bmAttributes);
        // config hardware
        usbd_aotg_ep_set(busid, ep->bEndpointAddress, g_usb_udc.in_ep[ep_idx].ep_mps,
                         g_usb_udc.in_ep[ep_idx].ep_type);
    }

    usbd_aotg_ep_enable(busid, ep->bEndpointAddress);

    return 0;
}

int usbd_ep_close(uint8_t busid, const uint8_t ep)
{
    return 0;
}

int usbd_ep_set_stall(uint8_t busid, const uint8_t ep)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    bool dir_out = USB_EP_DIR_IS_OUT(ep);
    unsigned int key;
    uintptr_t base = 0;

    if (!usbd_aotg_ep_addr_valid(ep)) {
        USB_LOG_ERR("usbd_ep_set_stall: invalid ep address 0x%02x (busid: %u)\n", ep, busid);
        return -EINVAL;
    }

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbd_ep_set_stall: out ep_idx %u exceed max %u (busid: %u, ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_OUT_EP_NUM, busid, ep);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbd_ep_set_stall: in ep_idx %u exceed max %u (busid: %u, ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_IN_EP_NUM, busid, ep);
            return -EINVAL;
        }
    }

    base = usb_get_base(busid, USB_DEVICE);
    if (base == 0) {
        USB_LOG_ERR("usbd_ep_set_stall: get usb base failed (busid: %u, ep: 0x%02x)\n", busid, ep);
        return -ENODEV;
    }

    key = irq_lock();

    if (!g_usb_udc.attached) {
        USB_LOG_ERR("usbd_ep_set_stall: usb udc not attached (busid: %u, ep: 0x%02x)\n", busid, ep);
        irq_unlock(key);
        return -ENODEV;
    }

    if (!ep_idx) {
        usb_set_bit8(base, DC_EP0CS, DC_EP0CS_STALL);
        irq_unlock(key);
        return 0;
    }

    if (dir_out) {
        usb_set_bit8(base, DC_OUTxCTRL(ep_idx), DC_EPCTRL_STALL);
        /* clear pending in case data received before stalled */
        usb_write8(base, DC_OUTIRQ, BIT(ep_idx));
    } else {
        usb_set_bit8(base, DC_INxCTRL(ep_idx), DC_EPCTRL_STALL);
    }

    /* Reset the data toggle */
    usbd_aotg_ep_reset(busid, ep, USB_AOTG_EP_TOGGLE_RESET);

    irq_unlock(key);
    return 0;
}

int usbd_ep_clear_stall(uint8_t busid, const uint8_t ep)
{
    u8_t ep_idx = USB_EP_GET_IDX(ep);
    bool dir_out = USB_EP_DIR_IS_OUT(ep);
    unsigned int key;
    uintptr_t base = 0;

    if (!usbd_aotg_ep_addr_valid(ep)) {
        USB_LOG_ERR("usbd_ep_clear_stall: invalid ep address 0x%02x (busid: %u)\n", ep, busid);
        return -EINVAL;
    }

    if (dir_out) {
        if (ep_idx >= USB_AOTG_OUT_EP_NUM) {
            USB_LOG_ERR("usbd_ep_clear_stall: out ep_idx %u exceed max %u (busid: %u, ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_OUT_EP_NUM, busid, ep);
            return -EINVAL;
        }
    } else {
        if (ep_idx >= USB_AOTG_IN_EP_NUM) {
            USB_LOG_ERR("usbd_ep_clear_stall: in ep_idx %u exceed max %u (busid: %u, ep: 0x%02x)\n",
                        ep_idx, USB_AOTG_IN_EP_NUM, busid, ep);
            return -EINVAL;
        }
    }

    base = usb_get_base(busid, USB_DEVICE);
    if (base == 0) {
        USB_LOG_ERR("usbd_ep_clear_stall: get usb base failed (busid: %u, ep: 0x%02x)\n", busid, ep);
        return -ENODEV;
    }

    key = irq_lock();

    if (!g_usb_udc.attached) {
        USB_LOG_ERR("usbd_ep_clear_stall: usb udc not attached (busid: %u, ep: 0x%02x)\n", busid, ep);
        irq_unlock(key);
        return -ENODEV;
    }

    if (!ep_idx) {
        /*
         * case 1: EP0 stall will be cleared when SETUP token comes
         * case 2: we can clear EP0CS_STALL bit to clear stall
         */
        usb_clear_bit8(base, DC_EP0CS, DC_EP0CS_STALL);
        irq_unlock(key);
        return 0;
    }

    if (dir_out) {
        usb_clear_bit8(base, DC_OUTxCTRL(ep_idx), DC_EPCTRL_STALL);
    } else {
        usb_clear_bit8(base, DC_INxCTRL(ep_idx), DC_EPCTRL_STALL);
    }

    irq_unlock(key);
    return 0;
}

int usbd_ep_is_stalled(uint8_t busid, const uint8_t ep, uint8_t *stalled)
{
    u8_t ep_idx = USB_EP_GET_IDX(ep);
    unsigned int key;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    if (!usbd_aotg_ep_addr_valid(ep)) {
        return -EINVAL;
    }

    if (!stalled) {
        return -EINVAL;
    }

    key = irq_lock();
    if (!g_usb_udc.attached) {
        irq_unlock(key);
        return -ENODEV;
    }

    *stalled = 0;

    /* Endpoint 0 */
    if (!ep_idx && (usb_read8(base, DC_EP0CS) & BIT(DC_EP0CS_STALL))) {
        *stalled = 1;
        irq_unlock(key);
        return 0;
    }

    if (USB_EP_DIR_IS_OUT(ep)) {
        if (usb_read8(base, DC_OUTxCTRL(ep_idx)) & BIT(DC_EPCTRL_STALL)) {
            *stalled = 1;
        }
    } else {
        if (usb_read8(base, DC_INxCTRL(ep_idx)) & BIT(DC_EPCTRL_STALL)) {
            *stalled = 1;
        }
    }

    irq_unlock(key);
    return 0;
}

int usbd_ep_flush(uint8_t busid, const u8_t ep)
{
    unsigned int key;
    int ret;

    if (!usbd_aotg_ep_addr_valid(ep)) {
        return -EINVAL;
    }

    key = irq_lock();
    ret = usbd_aotg_ep_reset(busid, ep, USB_AOTG_EP_FIFO_RESET);
    irq_unlock(key);

#ifdef CONFIG_USB_AOTG_DC_DMA
    u8_t ep_idx = USB_EP_GET_IDX(ep);
    if (USB_EP_DIR_IS_OUT(ep) && USB_EP_OUT_DMA_CAP(ep_idx)) {
        usbd_aotg_epout_dma_reset(busid);
    } else if (USB_EP_DIR_IS_IN(ep) && USB_EP_IN_DMA_CAP(ep_idx)) {
        usbd_aotg_epin_dma_reset(busid);
    }
#endif

    return ret;
}

/*
 * Data stage: write data to EP0 FIFO
 *
 * @return  Actual length
 */
static inline int usbd_aotg_ep0_write_fifo(uint8_t busid, const uint8_t *data, uint32_t data_len)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint32_t addr = DC_EP0IN_FIFO;
    uint32_t i;
    uint8_t j;

    /* Check Busy */
    if (usb_read8(base, DC_EP0CS) & BIT(DC_EP0CS_INBUSY)) {
        USB_LOG_ERR("ep0 in still busy");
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
    usb_write8(base, DC_IN0BC, data_len);

    return data_len;
}

/*
 * Write data to EP FIFO
 *
 * @return  Actual length
 */
static inline int usbd_aotg_ep_write_fifo(uint8_t busid, uint8_t ep, const uint8_t *const data,
                                          uint32_t data_len)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    const uint8_t *buf = (const uint8_t *)data;
    uint32_t i;
    uint32_t len;
    uint8_t left;

    /* Check Busy */
    if (usb_read8(base, DC_INXCS(ep_idx)) & BIT(DC_EPCS_BUSY)) {
        USB_LOG_ERR("EP 0x%x still busy", ep);
        return -EAGAIN;
    }

    if (USB_EP_IN_DMA_CAP(ep_idx)) {
        usb_write8(base, DC_INIRQ, BIT(ep_idx));
        usb_set_bit8(base, DC_INIEN, ep_idx);
    }

    /* 32-bit alignment */
    if (((long)buf & 0x3) == 0) {
        len = data_len >> 2;
        left = data_len & 0x3;
        for (i = 0; i < len; i++, buf += 4) {
            usb_write32(base, DC_FIFOxDAT(ep_idx), *(uint32_t *)buf);
        }
    }
    /* 16-bit alignment */
    else if (((long)buf & 0x1) == 0) {
        len = data_len >> 1;
        left = data_len & 0x1;
        for (i = 0; i < len; i++, buf += 2) {
            usb_write16(base, DC_FIFOxDAT(ep_idx), *(uint16_t *)buf);
        }
    } else {
        len = data_len;
        left = 0;
        for (i = 0; i < len; i++, buf++) {
            usb_write8(base, DC_FIFOxDAT(ep_idx), *buf);
        }
    }

    /* Handle left byte(s) */
    for (i = 0; i < left; i++, buf++) {
        usb_write8(base, DC_FIFOxDAT(ep_idx), *buf);
    }

    /* Set Byte Counter */
    usb_write16(base, DC_INXBC(ep_idx), data_len);

    /* Set busy */
    usb_set_bit8(base, DC_INXCS(ep_idx), DC_EPCS_BUSY);

    return data_len;
}

static int usbd_aotg_tx(uint8_t busid, uint8_t ep, const uint8_t *const data, uint16_t data_len)
{
    uint32_t act_len = 0;

    /* Endpoint 0 */
    if (!USB_EP_GET_IDX(ep)) {
        if ((usb_ep0_state == USB_EP0_STATE_IN_DATA) && !data_len) {
            /* Handling zero-length packet for In-data phase */
            act_len = usbd_aotg_ep0_write_fifo(busid, data, data_len);
        } else if (!data_len) {
            /* Handling in-status stage
             * Case 2: Setup, In Status
             * Case 3: Setup, Out Data, In Status
             */
            USB_LOG_DBG("handle in status, ep0_state:%d\n", usb_ep0_state);
            usbd_aotg_handle_status(busid);
        } else {
            act_len = usbd_aotg_ep0_write_fifo(busid, data, data_len);
            usb_ep0_state = USB_EP0_STATE_IN_DATA;
        }
        k_busy_wait(50);
    } else {
        act_len = usbd_aotg_ep_write_fifo(busid, ep, data, data_len);
    }

    return act_len;
}

#ifdef CONFIG_USB_AOTG_DC_DMA
static inline void usbd_aotg_dma_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_write8(base, OUT2_DMACTL, 0);
    usb_write8(base, DC_EPRST, USB_AOTG_OUT_EP_2);
    usb_write8(base, DC_EPRST, BIT(DC_EPRST_TOGRST) | USB_AOTG_OUT_EP_2);
    usb_write8(base, OUT2_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, OUT2_DMACTL, 0);

    usb_write8(base, IN1_DMACTL, 0);
    usb_write8(base, DC_EPRST, BIT(DC_EPRST_IO_IN) | USB_AOTG_IN_EP_1);
    usb_write8(base, DC_EPRST, BIT(DC_EPRST_TOGRST) | BIT(DC_EPRST_IO_IN) | USB_AOTG_IN_EP_1);
    usb_write8(base, IN1_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, IN1_DMACTL, 0);

    dma_stop(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma);
    dma_stop(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma);
}

static inline void usbd_aotg_epout_dma_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_write8(base, OUT2_DMACTL, 0);
    usb_write8(base, DC_EPRST, USB_AOTG_OUT_EP_2);
    usb_write8(base, OUT2_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, OUT2_DMACTL, 0);

    dma_stop(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma);
}

static inline void usbd_aotg_epin_dma_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    usb_write8(base, IN1_DMACTL, 0);
    usb_write8(base, DC_EPRST, BIT(DC_EPRST_IO_IN) | USB_AOTG_IN_EP_1);
    usb_write8(base, IN1_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, IN1_DMACTL, 0);

    dma_stop(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma);
}

static inline int usbd_aotg_dma_write(uint8_t dma_mode, uintptr_t base, uint8_t ep_idx,
                                      const uint8_t *buf, uint32_t data_len, uint32_t max_size)
{
    uint32_t len;
    uint32_t timeout_cnt = 0;
    int ret;

    if (data_len >= USB_AOTG_DMA_SINGLE_MAX_LEN) {
        len = USB_AOTG_DMA_SINGLE_MAX_LEN;
    } else {
        len = data_len;
    }

    while((usb_read8(base, DC_INXCS(ep_idx)) & BIT(DC_EPCS_BUSY))) {
        if (++timeout_cnt == DMA_WRITE_TIMEOUT_CNT) {
            USB_LOG_ERR("dma write still busy\n");
            return -EBUSY;
        }
    }

    /* Disable EP interrupt */
    usb_write8(base, IN1_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, IN1_DMACTL, 0);
    usb_write8(base, DC_FIFOCTRL, BIT(DC_FIFOCTRL_AUTO) | BIT(DC_FIFOCTRL_IO_IN) | ep_idx);
    usb_write8(base, IN1_DMALEN2L, 0);
    usb_write8(base, IN1_DMALEN2M, 0);
    usb_write8(base, IN1_DMALEN2H, 0);
    if (dma_mode == DMA_SINGLE_MODE) {
        usb_write8(base, IN1_DMALEN1L, (uint8_t)(len > max_size) ? max_size : len);
        usb_write8(base, IN1_DMALEN1M, (uint8_t)(((len > max_size) ? max_size : len) >> 8));
        usb_write8(base, IN1_DMALEN1H, (uint8_t)(((len > max_size) ? max_size : len) >> 16));
        usb_write8(base, IN1_DMACTL, BIT(DMACTL_MODE) | BIT(DMACTL_START));

        usb_aotg_dma.epin_dma_config.source_data_size = 1;
        usb_aotg_dma.epin_dma_config.source_burst_length = 1;
    } else {
        usb_write8(base, IN1_DMALEN1L, (uint8_t)len);
        usb_write8(base, IN1_DMALEN1M, (uint8_t)(len >> 8));
        usb_write8(base, IN1_DMALEN1H, ((uint8_t)(len >> 16) | (1 << 1)));
        usb_write8(base, IN1_DMACTL, BIT(DMACTL_START));

        usb_aotg_dma.epin_dma_config.source_data_size = 4;
        usb_aotg_dma.epin_dma_config.source_burst_length = 0;
    }
    ret = dma_config(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma, &usb_aotg_dma.epin_dma_config);
    if (ret) {
        USB_LOG_DBG("%s epin dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    dma_reload(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma, (uint32_t)buf, DC_FIFO1DAT, len);
    dma_start(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma);

    // set software flag
    g_usb_udc.in_ep[ep_idx].actual_xfer_len += data_len;
    g_usb_udc.in_ep[ep_idx].xfer_buf += data_len;
    g_usb_udc.in_ep[ep_idx].xfer_len -= data_len;

    return len;
}

static inline int usbd_aotg_dma_read(uint8_t dma_mode, uintptr_t base, uint8_t ep_idx,
                                     const uint8_t *buf, uint32_t data_len)
{
    uint32_t len;
    int ret;

    if (data_len >= USB_AOTG_DMA_SINGLE_MAX_LEN) {
        len = USB_AOTG_DMA_SINGLE_MAX_LEN;
    } else {
        len = data_len;
    }

    usb_write8(base, OUT2_DMACTL, BIT(DMACTL_FIFORST));
    usb_write8(base, OUT2_DMACTL, 0);
    usb_write8(base, DC_FIFOCTRL, BIT(DC_FIFOCTRL_AUTO) | ep_idx);
    usb_write8(base, OUT2_DMALENL, (uint8_t)len);
    usb_write8(base, OUT2_DMALENM, (uint8_t)(len >> 8));

    if (dma_mode == DMA_SINGLE_MODE) {
        usb_write8(base, OUT2_DMALENH, (uint8_t)(len >> 16));
        usb_write8(base, OUT2_DMACTL, BIT(DMACTL_MODE) | BIT(DMACTL_START));

        usb_aotg_dma.epout_dma_config.source_data_size = 1;
        usb_aotg_dma.epout_dma_config.source_burst_length = 1;
    } else {
        usb_write8(base, OUT2_DMALENH, ((uint8_t)(len >> 16) | (1 << 1)));
        usb_write8(base, OUT2_DMACTL, BIT(DMACTL_START));

        usb_aotg_dma.epout_dma_config.source_data_size = 4;
        usb_aotg_dma.epout_dma_config.source_burst_length = 0;
    }

    ret = dma_config(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma, &usb_aotg_dma.epout_dma_config);
    if (ret) {
        USB_LOG_DBG("%s epout dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    dma_reload(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma, DC_FIFO2DAT, (uint32_t)buf, len);
    dma_start(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma);

    // set software flag
    g_usb_udc.out_ep[ep_idx].actual_xfer_len = data_len;
    return len;
}

#endif

int usbd_ep_start_write(uint8_t busid, const uint8_t ep, const uint8_t *data, uint32_t data_len)
{
    USB_LOG_DBG("write:%02x, len:%d", ep, data_len);
#ifdef CONFIG_USB_AOTG_DC_DMA
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t packet_multiple = 0;
#endif
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    unsigned int key;
    uint32_t len;
    int ret;

    g_usb_udc.in_ep[ep_idx].xfer_buf = (uint8_t *)data;
    g_usb_udc.in_ep[ep_idx].xfer_len = data_len;
    g_usb_udc.in_ep[ep_idx].actual_xfer_len = 0;

    if (!usbd_aotg_ep_addr_valid(ep)) {
        printk("No valid endpoint:0x%02x\n", ep);
        return -1;
    }

    key = irq_lock();

#ifdef CONFIG_USB_AOTG_DC_DMA
    if (!USB_EP_IN_DMA_CAP(ep_idx)) {
        USB_LOG_DBG("write: for DMA only %d\n", ep_idx);
        goto cpu_write;
    }
    if (!data && !data_len) {
        USB_LOG_DBG("ep%d write zlp\r\n", ep_idx | 0x80);
        goto cpu_write;
    }

    if (data_len > g_usb_udc.in_ep[ep_idx].ep_mps) {
        packet_multiple = data_len / g_usb_udc.in_ep[ep_idx].ep_mps;
        if (packet_multiple > DMA_WRITE_REPEAT_NUM_MAX) {
            packet_multiple = DMA_WRITE_REPEAT_NUM_MAX;
        }
        data_len = g_usb_udc.in_ep[ep_idx].ep_mps * packet_multiple;

        /* need 32-bit alignment */
        if ((((long)data & 0x3) == 0) && !(g_usb_udc.in_ep[ep_idx].ep_mps % USB_AOTG_DMA_BURST8_LEN)) {
            goto burst8_write;
        }
    }

    ret = usbd_aotg_dma_write(DMA_SINGLE_MODE, base, ep_idx, data, data_len,
                        g_usb_udc.in_ep[ep_idx].ep_mps);

    irq_unlock(key);

    return ret;

burst8_write:
    ret = usbd_aotg_dma_write(DMA_BURST8_MODE, base, ep_idx, data, data_len,
                        g_usb_udc.in_ep[ep_idx].ep_mps);

    irq_unlock(key);

    return ret;
cpu_write:
#endif
    len = (data_len > g_usb_udc.in_ep[ep_idx].ep_mps) ? g_usb_udc.in_ep[ep_idx].ep_mps : data_len;
    if (ep_idx != 0) {
        goto new_mode;
    }

    if (data_len == 0) {
        if (ep_idx == 0x00) {
            if (g_usb_udc.setup.wLength == 0) {
                usb_ep0_state = USB_EP0_STATE_IN_STATUS;
            } else {
                usb_ep0_state = USB_EP0_STATE_IN_ZLP;
            }
        }
    } else {
        usb_ep0_state = USB_EP0_STATE_IN_DATA;
    }

    ret = usbd_aotg_tx(busid, ep, data, len);
    if (ret < 0) {
        irq_unlock(key);
        return -EIO;
    }
    irq_unlock(key);
    return 0;

new_mode:
    ret = usbd_aotg_ep_write_fifo(busid, ep, data, len);
    if (ret < 0) {
        irq_unlock(key);
        return -EIO;
    }

    irq_unlock(key);
    return ret;
}

int usbd_ep_start_read(uint8_t busid, const uint8_t ep, uint8_t *data, uint32_t data_len)
{
    uint8_t ep_idx = USB_EP_GET_IDX(ep);
    unsigned int key;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    USB_LOG_DBG("read:%02x, len:%d", ep, data_len);

    if (!data && data_len) {
        return -1;
    }

    g_usb_udc.out_ep[ep_idx].xfer_buf = (uint8_t *)data;
    g_usb_udc.out_ep[ep_idx].xfer_len = data_len;
    g_usb_udc.out_ep[ep_idx].actual_xfer_len = 0;

    key = irq_lock();

#ifdef CONFIG_USB_AOTG_DC_DMA
    if (!USB_EP_OUT_DMA_CAP(ep_idx)) {
        USB_LOG_DBG("read: for DMA only %d\n", ep_idx);
        goto cpu_read;
    }

    /* need 32-bit alignment */
    if (((long)data & 0x3) == 0) {
        if ((data_len > g_usb_udc.out_ep[ep_idx].ep_mps) && !(data_len % USB_AOTG_DMA_BURST8_LEN)) {
            goto burst8_read;
        }
    }

    usbd_aotg_dma_read(DMA_SINGLE_MODE, base, ep_idx, data, data_len);

    irq_unlock(key);

    return 0;

burst8_read:
    usbd_aotg_dma_read(DMA_BURST8_MODE, base, ep_idx, data, data_len);

    irq_unlock(key);

    return 0;
cpu_read:
#endif

    /* Enable interrupt */
    usb_set_bit8(base, DC_OUTIEN, ep_idx);

    if (data_len == 0) {
        if (ep_idx == 0) {
            usb_ep0_state = USB_EP0_STATE_SETUP;
        }
        irq_unlock(key);
        return 0;
    }

    if (ep_idx == 0) {
        usb_ep0_state = USB_EP0_STATE_OUT_DATA;
    } else {
        ;
    }

    irq_unlock(key);
    return 0;
}

/*
 * Process status phase of controller out transfer with data
 *
 * @return
 */
int usbd_send_status_to_host(uint8_t busid)
{
    return usbd_ep_start_write(busid, USB_CONTROL_IN_EP0, NULL, 0);
}

int usb_dc_init(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    const struct usb_config *usb_config = usb_aotg_dev->config;

    if (!usb_aotg_dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return -1;
    }

    if (g_usb_udc.attached) {
        USB_LOG_INFO("already init");
        return 0;
    }

    usb_config->irq_disable_func();
    memset(&g_usb_udc, 0, sizeof(struct usb_udc));
    usb_aotg_mode = USB_OTG_DEVICE;

    usb_dc_low_level_init();

    /* Init hardware of controller */
    usbd_aotg_hardware_init(busid);

    /* Reset usb device controller */
    usb_dc_reset(busid);

    /* Init DP/DM */
    usb_write8(usb_config->base, DC_IDVBUSCTRL, DC_IDVBUS_DEVICE);
    usb_write8(usb_config->base, DC_DPDMCTRL, DC_DPDM_DEVICE);

#ifdef CONFIG_USB_AOTG_DC_FS
    usbd_aotg_force_fs(busid);
#endif

#if 0
	/* Bind interrupt service content */
	IRQ_CONNECT(USBD_AOTG_IRQ, CONFIG_USB_AOTG_OTG_IRQ_PRIO,
			USBD_IRQHandler, 0, 0);
	irq_disable(USBD_AOTG_IRQ);
#endif

    /* Enable OTG(b_peripheral) interrupt */
    usb_set_bit8(usb_config->base, DC_OTGIEN, DC_OTGIEN_PERIPHERAL);
    /* Enable external interrupt */
    usb_set_bit8(usb_config->base, DC_USBEIEN, DC_USBEIEN_EXTERN);

    /* Enable USB controller interrupts at the NVIC */
    usb_config->irq_enable_func();

    g_usb_udc.attached = 1;
    g_usb_udc.speed = USB_SPEED_UNKNOWN;

    usbd_aotg_reg_dump(busid);

    /* Enable pull-up to connect the device.  The host should enumerate us
     * some time after this
     */
    usbd_aotg_connect(busid);

    return 0;
}

int usb_dc_deinit(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    struct device *dev = NULL;
    const struct usb_config *config = NULL;
    unsigned int key;

    usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usb_dc_deinit: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    if (!dev) {
        USB_LOG_ERR("usb_dc_deinit: cannot find CMU Clock control Device (busid: %u)\n", busid);
        return -ENODEV;
    }

    config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("usb_dc_deinit: usb_aotg_dev->config is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!config->irq_disable_func) {
        USB_LOG_ERR("usb_dc_deinit: config->irq_disable_func is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (config->clock_id > UINT32_MAX - 1) {
        USB_LOG_ERR("usb_dc_deinit: invalid config->clock_id %u (busid: %u)\n", config->clock_id, busid);
        return -EINVAL;
    }

    if (!g_usb_udc.attached) {
        USB_LOG_INFO("usb_dc_deinit: already deinit (busid: %u)", busid);
        return 0;
    }

    key = irq_lock();

    config->irq_disable_func();

    usbd_aotg_disconnect(busid);

#ifdef CONFIG_USB_AOTG_DC_DMA
    usbd_aotg_dma_reset(busid);
#endif

    memset(&g_usb_udc, 0, sizeof(struct usb_udc));
    g_usb_udc.speed = USB_SPEED_UNKNOWN;
    g_usb_udc.attached = 0;
    usb_aotg_mode = OTG_STAGE_HOTPLUG_DETECT;

    usb_dc_reset(busid);

    acts_clock_peripheral_disable(config->clock_id + 1);
    acts_clock_peripheral_disable(config->clock_id);

    usbd_aotg_fifo_clk_disable(busid);

    USB_LOG_INFO("usb_dc_deinit: usb_clock_control_off (busid: %u)", busid);
    // clock_control_off(dev, &clk_id);

    irq_unlock(key);

    return 0;
}

#ifdef CONFIG_USB_AOTG_DC_DMA
static void usbd_aotg_epin_dma_callback(const struct device *dev, void *user_data, uint32_t channel,
                                        int reason)
{
    /* Currently, only the dma of one usb controller is supported */
    uint8_t busid = CONFIG_USB_DMA_BUSID;
    uint8_t dma_mode = 0;
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    const struct usb_config *config = usb_aotg_dev->config;

    if (!usb_aotg_dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return;
    }

    if (reason != DMA_IRQ_TC) {
        return;
    }

    if (g_usb_udc.in_ep[USB_AOTG_IN_EP_1].xfer_len != 0) {
        dma_mode = ((g_usb_udc.in_ep[USB_AOTG_IN_EP_1].xfer_len % USB_AOTG_DMA_BURST8_LEN)) ? DMA_SINGLE_MODE : DMA_BURST8_MODE;
        usbd_aotg_dma_write(dma_mode, config->base, USB_AOTG_IN_EP_1, g_usb_udc.in_ep[USB_AOTG_IN_EP_1].xfer_buf,
                            g_usb_udc.in_ep[USB_AOTG_IN_EP_1].xfer_len, g_usb_udc.in_ep[USB_AOTG_IN_EP_1].ep_mps);
        return;
    }
    // /* Set busy */
    // if (g_usb_udc.in_ep[USB_AOTG_IN_EP_1].xfer_len < g_usb_udc.in_ep[USB_AOTG_IN_EP_1].ep_mps) {
    //     usb_set_bit8(config->base, DC_INxCS(USB_AOTG_IN_EP_1), DC_EPCS_BUSY);
    // }

    /* callback to upper layer */
    usbd_event_ep_in_complete_handler(busid, 0x81,
                                      g_usb_udc.in_ep[USB_AOTG_IN_EP_1].actual_xfer_len);
}

static void usbd_aotg_epout_dma_callback(const struct device *dev, void *user_data,
                                         uint32_t channel, int reason)
{
    /* Currently, only the dma of one usb controller is supported */
    uint8_t busid = CONFIG_USB_DMA_BUSID;

    if (reason != DMA_IRQ_TC) {
        return;
    }

    /* callback to upper layer */
    usbd_event_ep_out_complete_handler(busid, 0x02,
                                       g_usb_udc.out_ep[USB_AOTG_OUT_EP_2].actual_xfer_len);
}

static int usbd_aotg_dma_init(uint8_t busid)
{
    int ret;
    uint8_t dma_id = usb_get_config_value(busid, USB_DEVICE, AOTG_DMA_ID);

    usb_aotg_dma.dma_dev = (struct device *)DEVICE_DT_GET(DMANODE);
    if (!usb_aotg_dma.dma_dev) {
        USB_LOG_ERR("%s no dma_dev\n", __func__);
        return -ENODEV;
    }

    /*
     * USB epout DMA
     */
    usb_aotg_dma.epout_dma = dma_request(usb_aotg_dma.dma_dev, 0xff);
    if (usb_aotg_dma.epout_dma < 0) {
        USB_LOG_ERR("epout dma_request channel(%d) fail!\n", usb_aotg_dma.epout_dma);
        return -EINVAL;
    }

    usb_aotg_dma.epout_dma_config.channel_direction = PERIPHERAL_TO_MEMORY;
    usb_aotg_dma.epout_dma_config.dma_callback = usbd_aotg_epout_dma_callback;
    usb_aotg_dma.epout_dma_config.source_data_size = 1;
    usb_aotg_dma.epout_dma_config.source_burst_length = 1;
    usb_aotg_dma.epout_dma_config.dma_slot = dma_id;
    usb_aotg_dma.epout_dma_config.complete_callback_en = 1;
    usb_aotg_dma.epout_dma_config.head_block = &usb_aotg_dma.epout_dma_block;

    ret = dma_config(usb_aotg_dma.dma_dev, usb_aotg_dma.epout_dma, &usb_aotg_dma.epout_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epout dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    /*
     * USB epin DMA
     */
    usb_aotg_dma.epin_dma = dma_request(usb_aotg_dma.dma_dev, 0xff);
    if (usb_aotg_dma.epin_dma < 0) {
        USB_LOG_ERR("epin dma_request channel(%d) fail!\n", usb_aotg_dma.epin_dma);
        return -EINVAL;
    }

    usb_aotg_dma.epin_dma_config.channel_direction = MEMORY_TO_PERIPHERAL;
    usb_aotg_dma.epin_dma_config.dma_callback = usbd_aotg_epin_dma_callback;
    usb_aotg_dma.epin_dma_config.source_data_size = 1;
    usb_aotg_dma.epin_dma_config.source_burst_length = 1;
    usb_aotg_dma.epin_dma_config.dma_slot = dma_id;
    usb_aotg_dma.epin_dma_config.complete_callback_en = 1;
    usb_aotg_dma.epin_dma_config.head_block = &usb_aotg_dma.epin_dma_block;

    ret = dma_config(usb_aotg_dma.dma_dev, usb_aotg_dma.epin_dma, &usb_aotg_dma.epin_dma_config);
    if (ret) {
        USB_LOG_ERR("%s epin dma_config %d\n", __func__, ret);
        return -EINVAL;
    }

    return 0;
}
#endif

static int usbd_aotg_pre_init(void)
{
#ifdef CONFIG_USB_AOTG_DC_DMA
    /* Currently, only the dma of one usb controller is supported */
    uint8_t busid = CONFIG_USB_DMA_BUSID;

    usbd_aotg_dma_init(busid);
#endif

    return 0;
}

SYS_INIT(usbd_aotg_pre_init, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE);
