/*
 * Copyright (c) 2024 Actions Corporation.
 * Author:  weiguopai<weiguopai@actions-semi.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions USB OTG hoplug detect driver of USB0
 *
 * Actions USB OTG controller driver. The driver implements
 * the low level control routines to deal directly with the hardware.
 */
#include <drivers/usb/usb_aotg_dc.h>
#include <drivers/usb/usb_aotg_hc_reg.h>
#include <drivers/usb/usb_hotplug.h>
#include <drivers/clock_control.h>
#include <zephyr/sys/byteorder.h>
#include <soc_pmu.h>

#include "usbd_core.h"
#include "usbh_core.h"

#include <zephyr/logging/log.h>

#define DT_DRV_COMPAT actions_aotg_usb

LOG_MODULE_REGISTER(usb_aotg_hotplug, LOG_LEVEL_INF);

struct usb_operations usb_operation = {
    .vbus_on = usb_aotg_dev_vbus_on,
    .vbus_off = usb_aotg_dev_vbus_off,
    .dpdm_switch_host = usb_aotg_dev_dpdm_switch_host,
    .dpdm_switch_device = usb_aotg_dev_dpdm_switch_device,
    .pincfg_default = usb_aotg_dev_pincfg_default,
    .pincfg_sleep = usb_aotg_dev_pincfg_sleep,
    .uninit = usb_aotg_dev_uninit,
};

struct usb_info usb_mass = {
    .ops = &usb_operation,
};

usb_controller_reg usb_controller_msg[MAX_USB_CONTROLLERS_INDEX];
uint8_t dev_busid_num;
uint8_t host_busid_num;

struct usb_udc {
    /** USB stack status clalback */
    usbd_status_callback status_cb;
    uint8_t attached;
    uint8_t speed;
} usb_device;

uint8_t usb_aotg_mode = OTG_STAGE_NORMAL;

static inline void usbd_hotplug_handle_otg(uint8_t busid)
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

static inline void usbd_hotplug_handle_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB Reset IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_RESET));

    /* Clear USB SOF IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SOF));
    /* Enable USB SOF IRQ */
    usb_set_bit8(base, DC_USBIEN, DC_USBIEN_SOF);

    /* Inform upper layers */
    if (usb_device.status_cb) {
        usb_device.status_cb(busid, USBD_EVENT_RESET, NULL);
    }
}

static inline void usbd_hotplug_handle_hs(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB high-speed IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_HS));
    usb_device.speed = USB_SPEED_HIGH;
}

static inline void usbd_hotplug_handle_sof(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Clear USB SOF IRQ */
    usb_write8(base, DC_USBIRQ, BIT(DC_USBIRQ_SOF));
    /* Disable USB SOF IRQ */
    usb_clear_bit8(base, DC_USBIEN, DC_USBIEN_SOF);

    if (usb_device.speed == USB_SPEED_UNKNOWN) {
        usb_device.speed = USB_SPEED_FULL;
    }

    /* Inform upper layers */
    if (usb_device.status_cb) {
        usb_device.status_cb(busid, USBD_EVENT_SOF, NULL);
    }
}

void usbd_hotplug_isr_dispatch(uint8_t busid, uint8_t vector)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);
    uint8_t usbeien = usb_read8(base, DC_USBEIEN) & DC_USBEIEN_MASK;

    /* USB Resume */
    if (vector == DC_UIV_RESUME) {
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

    USB_LOG_DBG("hotplug-vector: 0x%x", vector);
    switch (vector) {
    /* OTG */
    case DC_UIV_OTGIRQ:
        usbd_hotplug_handle_otg(busid);
        break;

    /* USB Reset */
    case DC_UIV_USBRST:
        usbd_hotplug_handle_reset(busid);
        break;

#ifndef CONFIG_USB_AOTG_DC_FS
    /* High-speed */
    case DC_UIV_HSPEED:
        usbd_hotplug_handle_hs(busid);
        break;
#endif

    /* SOF */
    case DC_UIV_SOF:
        usbd_hotplug_handle_sof(busid);
        break;

    /* USB Suspend */
    case DC_UIV_SUSPEND:
        break;

    default:
        break;
    }
}

uint8_t usbd_hotplug_get_vbus(void)
{
    vbus_status_t status = VBUS_LOW;
    soc_get_vbus_status(&status);
    if (status == VBUS_HIGH) {
        return USB_VBUS_HIGH;
    }

    return USB_VBUS_LOW;
}

bool usbd_hotplug_phy_detached(void)
{
#if USB_AOTG_DTS_ENABLE_DEVICE
    return usb_device.attached == 0;
#else
    return true;
#endif
}

void usbd_hotplug_phy_disconnect(uint8_t busid)
{
#if USB_AOTG_DTS_ENABLE_DEVICE
    /* software disconnect. */
    usbd_aotg_disconnect(busid);
#endif
}

int usbd_hotplug_phy_reset(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;
    uint8_t clock_id = 0;

    usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbd_hotplug_phy_reset: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usbd_hotplug_phy_reset: usb_aotg_dev->api is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!api->pincfg_default) {
        USB_LOG_ERR("usbd_hotplug_phy_reset: api->pincfg_default is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    clock_id = usb_get_config_value(busid, USB_DEVICE, AOTG_CLOCK_ID);

    acts_clock_peripheral_enable(clock_id + 1);
    acts_clock_peripheral_enable(clock_id);

    /* Connect pins to the peripheral */
    api->pincfg_default(usb_aotg_dev);

    /* Reset usb device controller */
    usb_dc_reset(busid);

    return 0;
}

int usbd_hotplug_phy_enter_b_idle(uint8_t busid)
{
    uint8_t reset_id = usb_get_config_value(busid, USB_DEVICE, AOTG_RESET_ID);
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    /* Init hardware of controller */
    usbd_aotg_hardware_init(busid);

    acts_reset_peripheral(reset_id);

    /* Init DP/DM */
    usb_write8(base, DC_IDVBUSCTRL, DC_IDVBUS_DEVICE);
    usb_write8(base, DC_DPDMCTRL, DC_DPDM_DEVICE);

    return 0;
}

int usbd_hotplug_phy_exit_b_idle(uint8_t busid)
{
    /* Init hardware of controller */
    usbd_aotg_hardware_deinit(busid);
    return 0;
}

bool usbd_hotplug_phy_connected(void)
{
#if USB_AOTG_DTS_ENABLE_DEVICE
    return usb_device.speed != USB_SPEED_UNKNOWN;
#else
    return false;
#endif
}

bool usbd_hotplug_phy_attached(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    return ((usb_read8(base, DC_DPDMCTRL) & BIT(DC_PLUGIN)) &&
            !(usb_read8(base, DC_LINESTATUS) & DC_LINESTATE_MASK));
}

int usbd_hotplug_sof_check(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    uint8_t low_value = usb_read8(base, DC_USBFRMCNTL);
    uint8_t frl_value = (low_value >> 3) & 0x1F;

    uint8_t high_value = usb_read8(base, DC_USBFRMCNTH);
    uint8_t frh_value = high_value & 0x3F;

    uint16_t sof_value = ((uint16_t)frh_value << 5) | frl_value;

    return sof_value & 0x07FF;
}

bool usbd_hotplug_phy_connect_polling(uint8_t busid)
{
    static uint16_t last_sof_num = 0xFFFF;
    static uint8_t same_sof_count = 0;
    uint16_t new_sof_num = 0;
    bool is_connected = true;

    new_sof_num = usbd_hotplug_sof_check(busid);

    if (new_sof_num == last_sof_num) {
        same_sof_count++;
        if (same_sof_count >= 5) {
            is_connected = false;
            same_sof_count = 0;
        }
    } else {
        last_sof_num = new_sof_num;
        same_sof_count = 0;
        is_connected = true;
    }

    return is_connected;
}

#if USB_AOTG_DTS_ENABLE_HOST
extern void usbh_aotg_isr_dispatch(uint8_t busid, uint8_t vector);
#endif

void USBD_IRQHandler(uint8_t busid)
{
    /* IRQ Vector */
    uint8_t vector;
    uintptr_t base = usb_get_base(busid, USB_DEVICE);

    if (usb_aotg_mode == OTG_STAGE_HOTPLUG_DETECT) {
        vector = usb_read8(base, DC_IVECT);
        usbd_hotplug_isr_dispatch(busid, vector);
    } else if (usb_aotg_mode == USB_OTG_DEVICE) {
#if USB_AOTG_DTS_ENABLE_DEVICE
        vector = usb_read8(base, DC_IVECT);
        usbd_aotg_isr_dispatch(busid, vector);
#endif
    } else if (usb_aotg_mode == USB_OTG_HOST) {
#if USB_HOST_DTS_SELECT_HOTPLUG
        vector = usb_read8(base, IVECT);
        usbh_aotg_isr_dispatch(busid, vector);
#endif
    }
}

int usbd_hotplug_detect_init(uint8_t busid, const struct usbd_cfg_data *config)
{
    struct device *usb_aotg_dev = NULL;
    const struct usb_config *usb_config = NULL;

    usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("cannot find Clock control Device! busid: %u\n", busid);
        return -ENODEV;
    }

    usb_config = usb_aotg_dev->config;
    if (!usb_config) {
        USB_LOG_ERR("usb_aotg_dev config is NULL! busid: %u\n", busid);
        return -EINVAL;
    }

    if (usb_config->base == 0 || !usb_config->irq_enable_func || !usb_config->irq_disable_func) {
        USB_LOG_ERR("usb_config has invalid members! busid: %u\n", busid);
        return -EINVAL;
    }

    /* in detect stage */
    usb_aotg_mode = OTG_STAGE_HOTPLUG_DETECT;

    memset(&usb_device, 0, sizeof(struct usb_udc));

    /* Init hardware of controller */
    usbd_aotg_hardware_init(busid);

    /* Reset usb device controller */
    usb_dc_reset(busid);

    /* Init DP/DM */
    usb_write8(usb_config->base, DC_IDVBUSCTRL, DC_IDVBUS_DEVICE);
    usb_write8(usb_config->base, DC_DPDMCTRL, DC_DPDM_HOST);

#ifdef CONFIG_USB_AOTG_DC_FS
    usbd_aotg_force_fs(busid);
#endif

#if !USB0_SELECT_HOST
    /* Bind interrupt service content */
    IRQ_CONNECT(USBD_AOTG_IRQ, usb_config->irq_priority, USBD_IRQHandler, 0, 0);
    usb_config->irq_disable_func();
#endif

    /* Enable OTG(b_peripheral) interrupt */
    usb_set_bit8(usb_config->base, DC_OTGIEN, DC_OTGIEN_PERIPHERAL);
    /* Enable external interrupt */
    usb_set_bit8(usb_config->base, DC_USBEIEN, DC_USBEIEN_EXTERN);

    /* Enable USB controller interrupts at the NVIC */
    usb_config->irq_enable_func();

    usb_device.attached = 1;
    usb_device.speed = USB_SPEED_UNKNOWN;

    /* register status callback */
    if (config->cb_usb_status != NULL) {
        usb_device.status_cb = config->cb_usb_status;
    }

    usbd_aotg_reg_dump(busid);

    /* Enable pull-up to connect the device.  The host should enumerate us
     * some time after this
     */
    usbd_aotg_connect(busid);

    USB_LOG_INFO("usbd_hotplug_detect_init");
    return 0;
}

int usbd_hotplug_detect_deinit(uint8_t busid)
{
    struct device *dev = NULL;
    struct device *usb_aotg_dev = NULL;
    const struct usb_config *config = NULL;
    uint8_t speed = USB_SPEED_UNKNOWN;
    unsigned int key;

    dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    if (!dev) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: cannot find Clock control Device (CMU) (busid: %u)\n", busid);
        return -ENODEV;
    }

    usb_aotg_dev = usb_get_dev(busid, USB_DEVICE);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: usb_aotg_dev->config is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!config->irq_disable_func) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: config->irq_disable_func is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (config->clock_id > UINT32_MAX - 1) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: invalid config->clock_id %u (busid: %u)\n", config->clock_id, busid);
        return -EINVAL;
    }

    if (!usb_device.attached) {
        USB_LOG_ERR("usbd_hotplug_detect_deinit: already deinit (busid: %u)", busid);
        return 0;
    }

    key = irq_lock();

    config->irq_disable_func();

    usbd_aotg_disconnect(busid);

    speed = usb_device.speed;
    memset(&usb_device, 0, sizeof(struct usb_udc));
    usb_device.speed = speed;
    usb_device.attached = 0;
    usb_device.status_cb = NULL;
    usb_aotg_mode = OTG_STAGE_NORMAL;

    usb_dc_reset(busid);

    acts_clock_peripheral_disable(config->clock_id + 1);
    acts_clock_peripheral_disable(config->clock_id);

    usbd_aotg_fifo_clk_disable(busid);

    USB_LOG_INFO("usbd_hotplug_detect_deinit: usbd_clock_control_off (busid: %u)", busid);
    USB_LOG_INFO("usbd_hotplug_detect_deinit: deinit success (busid: %u)", busid);

    irq_unlock(key);

    return 0;
}

int usbd_hotplug_init(uint8_t busid)
{
    /* The solution calls the cherryusb interface */
    // usb_dc_init(busid);
    usb_hotplug_handle_status(USB_HOTPLUG_STATUS_SET_PULL);

    return 0;
}

int usbd_hotplug_deinit(uint8_t busid)
{
    /* The solution calls the cherryusb interface */
    // usb_dc_deinit(busid);
    usb_hotplug_handle_status(USB_HOTPLUG_STATUS_EXIT);

    return 0;
}

#if USB_HOST_DTS_SELECT_HOTPLUG

int usbh_hotplug_init(uint8_t busid)
{
    usbh_aotg_initialize(busid);
    usb_hotplug_handle_status(USB_HOTPLUG_STATUS_SET_PULL);

    return 0;
}

int usbh_hotplug_deinit(uint8_t busid)
{
    struct usbh_bus *bus;
    bus = &g_usbhost_bus[busid];

    usb_hc_deinit(bus);
    usb_hotplug_handle_status(USB_HOTPLUG_STATUS_EXIT);

    return 0;
}

bool usbh_hotplug_phy_attached(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* full-speed or high-speed */
    if ((usb_read8(base, LINESTATUS) & LINESTATE_MASK) == LINESTATE_DP) {
        return true;
    }

    return false;
}

static inline bool usbh_hotplug_bus_reset_done(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    /* after sending a SOF packet */
    if ((usb_read8(base, USBIRQ) & (BIT(USBIRQ_SOF))) == (BIT(USBIRQ_SOF))) {
        usb_write8(base, USBIRQ, usb_read8(base, USBIRQ));
        return true;
    } else {
        return false;
    }
}

bool usbh_hotplug_phy_connected(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    if ((usb_read8(base, USBSTATE) == OTG_A_HOST) && usbh_hotplug_bus_reset_done(base)) {
        usb_aotg_mode = USB_OTG_HOST;
        USB_LOG_DBG("usb_phy_hc_connected:yes\n");
        return true;
    }
    return false;
}

bool usbh_hotplug_phy_disconnected(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);

    if (usb_read8(base, USBSTATE) != OTG_A_HOST) {
        usb_aotg_mode = OTG_STAGE_NORMAL;
        return true;
    }

    return false;
}

bool usbh_hotplug_disable_irq(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_config *config = usb_aotg_dev->config;

    config->irq_disable_func();
    return true;
}

bool usbh_hotplug_software_disconnect(uint8_t busid)
{
    usbh_hotplug_disable_irq(busid);
    usbh_aotg_handle_plug_out(busid);
    usbh_aotg_wakeup_event_thread(busid);
    return true;
}

int usbh_hotplug_phy_enter_a_idle(uint8_t busid)
{
    usb_aotg_mode = USB_OTG_HOST;

    usbh_aotg_phy_enter_a_idle(busid);

    return 0;
}

int usbh_hotplug_phy_exit_a_wait_bcon(uint8_t busid)
{
    usbh_hotplug_software_disconnect(busid);
    usbh_hotplug_phy_disconnected(busid);
    usbh_hotplug_deinit(busid);
    return 0;
}

int usbh_hotplug_phy_exit_a_host(uint8_t busid)
{
    usbh_hotplug_disable_irq(busid);
    usbh_hotplug_phy_disconnected(busid);
    return 0;
}

#endif

/* Function implementation */
bool usb_hotplug_handle_status(uint8_t action)
{
    static bool is_monitoring_pull = false;

    switch (action) {
    case USB_HOTPLUG_STATUS_GET:
        return is_monitoring_pull;

    case USB_HOTPLUG_STATUS_SET_PULL:
        is_monitoring_pull = true;
        return true;

    case USB_HOTPLUG_STATUS_EXIT:
        is_monitoring_pull = false;
        return false;

    default:
        return false;
    }
}

int usb_aotg_dev_vbus_on(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->vbus_gpios.port) {
        gpio_pin_set(config->vbus_gpios.port, config->vbus_gpios.pin, !config->vbus_gpios.dt_flags);
    }

    return 0;
}

int usb_aotg_dev_vbus_off(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->vbus_gpios.port) {
        gpio_pin_set(config->vbus_gpios.port, config->vbus_gpios.pin, config->vbus_gpios.dt_flags);
    }

    return 0;
}

int usb_aotg_dev_dpdm_switch_host(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->dpdm_gpios.port) {
        gpio_pin_set(config->dpdm_gpios.port, config->dpdm_gpios.pin, !config->dpdm_gpios.dt_flags);
    }

    return 0;
}

int usb_aotg_dev_dpdm_switch_device(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->dpdm_gpios.port) {
        gpio_pin_set(config->dpdm_gpios.port, config->dpdm_gpios.pin, config->dpdm_gpios.dt_flags);
    }

    return 0;
}

int usb_aotg_dev_pincfg_default(const struct device *dev)
{
    int ret;
    const struct usb_config *config = dev->config;

    ret = pinctrl_apply_state(config->pincfg, PINCTRL_STATE_DEFAULT);
    if (ret < 0) {
        USB_LOG_ERR("pinctrl_apply_state() => %d", ret);
        return ret;
    }

    return 0;
}

int usb_aotg_dev_pincfg_sleep(const struct device *dev)
{
    int ret;
    const struct usb_config *config = dev->config;

    ret = pinctrl_apply_state(config->pincfg, PINCTRL_STATE_SLEEP);
    if (ret < 0) {
        USB_LOG_ERR("pinctrl_apply_state() => %d", ret);
        return ret;
    }

    return 0;
}

int usb_aotg_dev_uninit(const struct device *dev)
{
    return 0;
}

uint8_t usb_get_config_value(uint8_t busid, uint8_t role, uint8_t content)
{
    if (role >= USB_ROLE_NUM) {
        return ERR_INVALID;
    }

    uint8_t index = (role == USB_DEVICE) ? USB_DEVICE_INDEX : USB_HOST_INDEX;
    struct device *usb_aotg_dev =
        (struct device *)usb_controller_msg[index + busid * USB_ROLE_NUM].dev;

    if (!usb_aotg_dev) {
        USB_LOG_ERR("Cannot find Clock control Device!\n");
        return ERR_INVALID;
    }

    const struct usb_config *config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("USB config is NULL!\n");
        return ERR_INVALID;
    }

    switch (content) {
    case AOTG_CLOCK_ID:
        return config->clock_id;
    case AOTG_RESET_ID:
        return config->reset_id;
    case AOTG_DMA_ID:
        return config->dma_id;
    case AOTG_RAM_CLK_EN:
        return config->ram_clk_en;
    case AOTG_RAM_CLK_SRC:
        return config->ram_clk_src;
    default:
        USB_LOG_DBG("Invalid content type: %d\n", content);
        return ERR_INVALID;
    }
}

uintptr_t usb_get_base(uint8_t busid, uint8_t role)
{
    if (role >= USB_ROLE_NUM) {
        return ERR_INVALID;
    }

    uint8_t index = (role == USB_DEVICE) ? USB_DEVICE_INDEX : USB_HOST_INDEX;
    struct device *usb_aotg_dev =
        (struct device *)usb_controller_msg[index + busid * USB_ROLE_NUM].dev;

    if (!usb_aotg_dev) {
        USB_LOG_ERR("Cannot find Clock control Device!\n");
        return ERR_INVALID;
    }

    const struct usb_config *config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("USB config is NULL!\n");
        return ERR_INVALID;
    }

    return config->base;
}

struct device *usb_get_dev(uint8_t busid, uint8_t role)
{
    if (role >= USB_ROLE_NUM) {
        return NULL;
    }

    uint8_t index = (role == USB_DEVICE) ? USB_DEVICE_INDEX : USB_HOST_INDEX;
    struct device *usb_aotg_dev =
        (struct device *)usb_controller_msg[index + busid * USB_ROLE_NUM].dev;

    if (!usb_aotg_dev) {
        USB_LOG_ERR("Cannot find Clock control Device!\n");
        return NULL;
    }

    return usb_aotg_dev;
}

uint8_t usb_get_dev_busid_num(void)
{
    return dev_busid_num;
}

uint8_t usb_get_host_busid_num(void)
{
    return host_busid_num;
}

__attribute__((used)) static int usb_aotg_dev_init(const struct device *dev)
{
    const struct usb_config *config = dev->config;
    int ret = 0;

    if (usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL &&
        config->config_mode == USB_HOST) {
        host_busid_num++;
    } else if (usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev != NULL &&
               config->config_mode == USB_DEVICE) {
        dev_busid_num++;
    } else if ((usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev != NULL &&
                config->config_mode == USB_BOTH) ||
               (usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL &&
                config->config_mode == USB_BOTH)) {
        dev_busid_num = (host_busid_num > dev_busid_num) ? host_busid_num : dev_busid_num;
        dev_busid_num++;
        host_busid_num = dev_busid_num;
    }

    if (host_busid_num >= ((MAX_USB_CONTROLLERS_INDEX / USB_ROLE_NUM) - 1)) {
        host_busid_num = USB_CONTROLLER_NUM - 1;
        USB_LOG_ERR("The host busid is invalid. The value is greater than the maximum value.");
    } else if (dev_busid_num >= ((MAX_USB_CONTROLLERS_INDEX / USB_ROLE_NUM) - 1)) {
        dev_busid_num = USB_CONTROLLER_NUM - 1;
        USB_LOG_ERR("The device index is invalid. The value is greater than the maximum value.");
    }

    if (config->config_mode == USB_BOTH) {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = dev;
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = dev;
    } else if (config->config_mode == USB_DEVICE) {
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = dev;
    } else if (config->config_mode == USB_HOST) {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = dev;
    } else {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = NULL;
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = NULL;
    }

    /* init vbus (if set) */
    if (config->vbus_gpios.port != NULL &&
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL) {
        if (!gpio_is_ready_dt(&config->vbus_gpios)) {
            USB_LOG_ERR("GPIO port for vbus_gpios pin is not ready");
            return -ENODEV;
        }
        ret = gpio_pin_configure_dt(&config->vbus_gpios, GPIO_OUTPUT);
        if (ret < 0) {
            USB_LOG_ERR("Couldn't configure vbus_gpios pin; (%d)", ret);
            return ret;
        }

        if (!gpio_is_ready_dt(&config->dpdm_gpios)) {
            USB_LOG_ERR("GPIO port for dpdm_gpios pin is not ready");
            return -ENODEV;
        }
        ret = gpio_pin_configure_dt(&config->dpdm_gpios, GPIO_OUTPUT);
        if (ret < 0) {
            USB_LOG_ERR("Couldn't configure dpdm_gpios pin; (%d)", ret);
            return ret;
        }
    }

    return 0;
}

#define DISK_ACCESS_USB_INIT(N)                                                                    \
    static void usb_##N##_irq_disable(void)                                                        \
    {                                                                                              \
        irq_disable(DT_INST_IRQN(N));                                                              \
    }                                                                                              \
    static void usb_##N##_irq_enable(void)                                                         \
    {                                                                                              \
        irq_enable(DT_INST_IRQN(N));                                                               \
    }                                                                                              \
    PINCTRL_DT_INST_DEFINE(N);                                                                     \
    static const struct usb_config usb_config_##N = {                                              \
        .base = DT_INST_REG_ADDR(N),                                                               \
        .irq_disable_func = usb_##N##_irq_disable,                                                 \
        .irq_enable_func = usb_##N##_irq_enable,                                                   \
        .pincfg = PINCTRL_DT_INST_DEV_CONFIG_GET(N),                                               \
        .clock_id = DT_INST_PROP(N, clock_id),                                                     \
        .reset_id = DT_INST_PROP(N, reset_id),                                                     \
        .dma_id = DT_INST_PROP(N, dma_id),                                                         \
        .ram_clk_en = DT_INST_PROP(N, ram_clk_en),                                                 \
        .ram_clk_src = DT_INST_PROP(N, ram_clk_src),                                               \
        .irq_priority = DT_INST_IRQ(N, priority),                                                  \
        .config_mode = DT_INST_PROP(N, config_mode),                                               \
        .hotplug_detect_mode = DT_INST_PROP_OR(N, hotplug_detect_mode, 1),                         \
        .vbus_gpios = GPIO_DT_SPEC_INST_GET_OR(N, usbh_vbus_gpios, {0}),                           \
        .dpdm_gpios = GPIO_DT_SPEC_INST_GET_OR(N, dpdm_switch_gpios, {0}),                         \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(N, &usb_aotg_dev_init, NULL, &usb_cur_data, &usb_config_##N,             \
                          POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &usb_operation);

DT_INST_FOREACH_STATUS_OKAY(DISK_ACCESS_USB_INIT)
