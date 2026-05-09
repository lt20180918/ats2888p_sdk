/*
 * Copyright (c) 2022, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "usbh_core.h"
#include "usbh_hub.h"
#include <drivers/usb/usb_hotplug.h>
#include "drivers/usb/usb_aotg_hc_reg.h"

#if !USB_HOST_DTS_SELECT_HOTPLUG
void USBH_IRQHandler(uint8_t busid);
#endif

/*
 * Enable USB controller clock
 */
int usbh_aotg_clock_enable(uint8_t busid)
{
    uint8_t clock_id = usb_get_config_value(busid, USB_HOST, AOTG_CLOCK_ID);

    acts_clock_peripheral_enable(clock_id + 1);
    acts_clock_peripheral_enable(clock_id);

    return 0;
}

/*
 * Disable USB controller clock
 */
static inline int usbh_aotg_clock_disable(uint8_t busid)
{
    uint8_t clock_id = usb_get_config_value(busid, USB_HOST, AOTG_CLOCK_ID);

    acts_clock_peripheral_disable(clock_id + 1);
    acts_clock_peripheral_disable(clock_id);

    return 0;
}

/*
 * Reset USB controller
 */
static inline int usbh_aotg_reset(uint8_t busid)
{
    uintptr_t base = usb_get_base(busid, USB_HOST);
    uint8_t reset_id = usb_get_config_value(busid, USB_HOST, AOTG_RESET_ID);

    acts_reset_peripheral(reset_id);

    usb_aotg_reset_specific();

    /* Wait for USB controller until reset done */
    while (usb_read8(base, LINESTATUS) & BIT(OTGRESET)) {
        ;
    }
    USB_LOG_DBG("usbh_aotg_reset\n");

    return 0;
}

/*
 * Enable controller
 */
int usbh_aotg_low_level_enable(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;

    usb_aotg_power_on();

    usbh_aotg_clock_enable(busid);

    /* Connect pins to the peripheral */
    api->pincfg_default(usb_aotg_dev);

    usbh_aotg_reset(busid);

    return 0;
}

/*
 * Disable controller
 */
void usbh_aotg_low_level_disable(uint8_t busid)
{
    usb_aotg_disable_specific();

    usbh_aotg_clock_disable(busid);

    usb_aotg_power_off();
}

static inline int usbh_aotg_exit(uint8_t busid)
{
    usbh_aotg_low_level_enable(busid);

    usbh_aotg_low_level_disable(busid);

    return 0;
}

/*
 * Switch FIFO clock to make sure it is available for AOTG
 */
static inline int usbh_aotg_fifo_clk_enable(uint8_t busid)
{
    uint8_t ram_clk_en = usb_get_config_value(busid, USB_HOST, AOTG_RAM_CLK_EN);
    uint8_t ram_clk_src = usb_get_config_value(busid, USB_HOST, AOTG_RAM_CLK_SRC);

    usb_set_bit32(USB_MEM_CLK_EN, ram_clk_en);
    usb_set_bit32(USB_MEM_CLK_SRC, ram_clk_src);

    return 0;
}

static inline int usbh_aotg_fifo_clk_disable(uint8_t busid)
{
    uint8_t ram_clk_en = usb_get_config_value(busid, USB_HOST, AOTG_RAM_CLK_EN);
    uint8_t ram_clk_src = usb_get_config_value(busid, USB_HOST, AOTG_RAM_CLK_SRC);

    usb_clear_bit32(USB_MEM_CLK_EN, ram_clk_en);
    usb_clear_bit32(USB_MEM_CLK_SRC, ram_clk_src);

    return 0;
}

static int usbh_aotg_hardware_init(uint8_t busid)
{
    // uint8_t clk_id = CLOCKSRC_ID_SPLL48M;

    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    struct device *dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;
    uint8_t reset_id = usb_get_config_value(busid, USB_HOST, AOTG_RESET_ID);

    if (!usb_aotg_dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return -1;
    }

    if (!dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return -1;
    }

    k_msleep(1);
    // clock_control_on(dev, &clk_id);
    k_msleep(1);

    acts_reset_peripheral(reset_id + 1);
    acts_reset_peripheral(reset_id);

    usbh_aotg_clock_enable(busid);

    usbh_aotg_fifo_clk_enable(busid);
    /* Connect pins to the peripheral */
    api->pincfg_default(usb_aotg_dev);
    return 0;
}

static int usbh_aotg_hardware_deinit(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    struct device *dev = NULL;
    const struct usb_config *config = NULL;

    usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbh_aotg_hardware_deinit: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    config = usb_aotg_dev->config;
    if (!config) {
        USB_LOG_ERR("usbh_aotg_hardware_deinit: usb_aotg_dev->config is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!config->irq_disable_func) {
        USB_LOG_ERR("usbh_aotg_hardware_deinit: config->irq_disable_func is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(cmu)));
    if (!dev) {
        USB_LOG_ERR("usbh_aotg_hardware_deinit: cannot find CMU Clock control Device (busid: %u)\n", busid);
        return -ENODEV;
    }

    config->irq_disable_func();
    usbh_aotg_reset(busid);

    usbh_aotg_clock_disable(busid);

    usbh_aotg_fifo_clk_disable(busid);

    // clock_control_off(dev, &clk_id);

    return 0;
}

int usbh_aotg_phy_enter_a_idle(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    const struct usb_config *config = usb_aotg_dev->config;
    const struct usb_operations *api = (const struct usb_operations *)usb_aotg_dev->api;

    usbh_aotg_hardware_init(busid);

    usbh_aotg_clock_enable(busid);

    api->pincfg_default(usb_aotg_dev);

    acts_reset_peripheral(config->reset_id);

    usb_write8(config->base, IDVBUSCTRL, IDVBUS_HOST);
    usb_write8(config->base, DPDMCTRL, DPDM_HOST);
    USB_LOG_DBG("usbh_aotg_phy_enter_a_idle\n");

    return 0;
}

static int usbh_aotg_phy_init(uint8_t busid)
{
    struct device *usb_aotg_dev = usb_get_dev(busid, USB_HOST);

#if !USB_HOST_DTS_SELECT_HOTPLUG
    const struct usb_config *config = usb_aotg_dev->config;
#endif

    if (!usb_aotg_dev) {
        USB_LOG_ERR("cannot found Clock control Device!\n");
        return -1;
    }

    usbh_aotg_exit(busid);

#if !USB_HOST_DTS_SELECT_HOTPLUG
    /* Bind interrupt service content */
#if (!CONFIG_CHERRYUSB_DEVICE && (CONFIG_USBHOST_MAX_BUS > 1))
    /* USB0 for busid0, USB1 for busid1*/
    IRQ_CONNECT(DT_IRQN(DT_NODELABEL(usb)), CONFIG_USB_AOTG_OTG_IRQ_PRIO, USBH_IRQHandler, 0, 0);
    IRQ_CONNECT(DT_IRQN(DT_NODELABEL(usb1)), CONFIG_USB_AOTG_OTG_IRQ_PRIO, USBH_IRQHandler, 1, 0);
#else
    IRQ_CONNECT(USB_AOTG_IRQ, CONFIG_USB_AOTG_OTG_IRQ_PRIO, USBH_IRQHandler, 0, 0);
#endif
    config->irq_disable_func();
#endif

    return 0;
}

static int usbh_aotg_phy_exit(uint8_t busid)
{
    struct device *usb_aotg_dev = NULL;
    const struct usb_operations *api = NULL;

    usb_aotg_dev = usb_get_dev(busid, USB_HOST);
    if (!usb_aotg_dev) {
        USB_LOG_ERR("usbh_aotg_phy_exit: cannot find USB AOTG device (busid: %u)\n", busid);
        return -ENODEV;
    }

    api = (const struct usb_operations *)usb_aotg_dev->api;
    if (!api) {
        USB_LOG_ERR("usbh_aotg_phy_exit: usb_aotg_dev->api is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    if (!api->pincfg_sleep) {
        USB_LOG_ERR("usbh_aotg_phy_exit: api->pincfg_sleep is NULL (busid: %u)\n", busid);
        return -EINVAL;
    }

    usbh_aotg_exit(busid);
    api->pincfg_sleep(usb_aotg_dev);

    return 0;
}

void usb_hc_low_level_init(struct usbh_bus *bus)
{
    usbh_aotg_phy_init(bus->busid);

    USB_LOG_DBG("usb_hc_low_level_init\n");
}

void usb_hc_low_level_deinit(struct usbh_bus *bus)
{
    usbh_aotg_hardware_deinit(bus->busid);

    usbh_aotg_phy_exit(bus->busid);
}
