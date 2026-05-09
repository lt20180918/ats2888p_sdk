#include <types.h>
#include <soc.h>
#include "usbh_core.h"
#include <zephyr/drivers/gpio.h>
#include <drivers/usb/usb_dwc2_reg.h>
#include <drivers/usb/usb_hotplug.h>

/*
 * Turn USB controller power on
 */
static void usb_dwc2_power_on(void)
{
    uint32_t reg_val;
    // VCC SET TO 3.3V
    reg_val =
        (sys_read32(VOUT_CTL0) & (~VOUT_CTL0_VCC_SET_MASK)) | (0x2 << VOUT_CTL0_VCC_SET_SHIFT);
    sys_write32(reg_val, VOUT_CTL0);
    k_sleep(K_MSEC(1));

    // USBVDD enable
    reg_val = sys_read32(VOUT_CTL0) | (1 << usb_get_config_value(0, USB_HOST, DWC2_VDD_EN));
    sys_write32(reg_val, VOUT_CTL0);
    k_sleep(K_MSEC(1));

    // Disable USBVDD pull down
    reg_val = sys_read32(VOUT_CTL0) & (~(1 << usb_get_config_value(0, USB_HOST, DWC2_VDD_PD)));
    sys_write32(reg_val, VOUT_CTL0);
    k_sleep(K_MSEC(1));
}

/*
 * Enable USB controller clock
 */
static void usb_dwc2_clock_enable(void)
{
    uint32_t reg_val;
    reg_val =
        sys_read32(CMU_DEVCLKEN0) | ((1 << usb_get_config_value(0, USB_HOST, DWC2_PHY_CLOCK_ID)) |
                                     (1 << usb_get_config_value(0, USB_HOST, DWC2_DWC_HCLOCK_ID)) |
                                     (1 << usb_get_config_value(0, USB_HOST, DWC2_PMU_HCLOCK_ID)));
    sys_write32(reg_val, CMU_DEVCLKEN0);
    k_sleep(K_MSEC(1));
}

/*
 * Reset USB controller
 */
static void usb_dwc2_phy_reset(void)
{
    uint32_t reg_val;
    // set to normal mode
    reg_val = sys_read32(MRCR0) | (1 << usb_get_config_value(0, USB_HOST, DWC2_DPHY_RESET_ID)) |
              (1 << usb_get_config_value(0, USB_HOST, DWC2_PHY_RESET_ID)) |
              (1 << usb_get_config_value(0, USB_HOST, DWC2_DWC_RESET1_ID)) |
              (1 << usb_get_config_value(0, USB_HOST, DWC2_DWC_RESET0_ID));
    sys_write32(reg_val, MRCR0);
}

#if (!USB_HOST_DTS_SELECT_HOTPLUG)
extern void USBH_IRQHandler(uint8_t busid);
#else
extern void usb_mode_set(uint8_t mode);
#endif
void usb_hc_low_level_init(struct usbh_bus *bus)
{
    struct device * usb_dwc2_dev = usb_get_dev(bus->busid, USB_HOST);
    const struct usb_config *config = usb_dwc2_dev->config;
    const struct usb_operations *api = (const struct usb_operations *)usb_dwc2_dev->api;

    api->vbus_on(usb_dwc2_dev);
    usb_dwc2_power_on();
    k_msleep(100);
    usb_dwc2_clock_enable();
    k_msleep(100);
    usb_dwc2_phy_reset();
    k_msleep(100);
    // softID=0 scale down Dpdm pulldown
    sys_write32(0xE40, USBCTL);

    USB_LOG_INFO("enable USB pwr & clk.\n");

#if (!USB_HOST_DTS_SELECT_HOTPLUG)
    IRQ_CONNECT(USB_DWC2_IRQ, 0, USBH_IRQHandler, 0, 0);
#else
    usb_mode_set(USB_OTG_HOST);
    usb_hotplug_irq_conntect(bus->busid);
#endif
    config->irq_enable_func();
}

void usb_hc_low_level_deinit(struct usbh_bus *bus)
{
    struct device *usb_dwc2_dev = usb_get_dev(bus->busid, USB_HOST);

    if (usb_dwc2_dev == NULL) {
        USB_LOG_ERR("Failed to get USB host\n");
        return;
    }

    const struct usb_operations *api = (const struct usb_operations *)usb_dwc2_dev->api;

    api->vbus_off(usb_dwc2_dev);
    api->dpdm_switch_device(usb_dwc2_dev);
}